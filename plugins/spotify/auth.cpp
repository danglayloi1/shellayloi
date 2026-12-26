#include "auth.h"
#include "http.h"
#include <nlohmann/json.hpp>
#include <openssl/evp.h>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <random>
#include <stdexcept>

using json = nlohmann::json;

static const std::string REDIRECT_URI = "http://127.0.0.1:8888/callback";
static const std::string SCOPES =
    "user-read-currently-playing user-read-playback-state user-modify-playback-state";

// ---------- helpers ----------

static std::string sha256(const std::string &s) {
    unsigned char md[EVP_MAX_MD_SIZE];
    unsigned int len = 0;
    EVP_Digest(s.data(), s.size(), md, &len, EVP_sha256(), nullptr);
    return std::string(reinterpret_cast<char *>(md), len);
}

static std::string base64url(const std::string &bytes) {
    static const char *alphabet =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
    std::string out;
    std::size_t i = 0;
    for (; i + 3 <= bytes.size(); i += 3) {
        unsigned n = (unsigned char)bytes[i] << 16 | (unsigned char)bytes[i + 1] << 8 |
                     (unsigned char)bytes[i + 2];
        out += alphabet[(n >> 18) & 63];
        out += alphabet[(n >> 12) & 63];
        out += alphabet[(n >> 6) & 63];
        out += alphabet[n & 63];
    }
    std::size_t rest = bytes.size() - i;
    if (rest == 1) {
        unsigned n = (unsigned char)bytes[i] << 16;
        out += alphabet[(n >> 18) & 63];
        out += alphabet[(n >> 12) & 63];
    } else if (rest == 2) {
        unsigned n = (unsigned char)bytes[i] << 16 | (unsigned char)bytes[i + 1] << 8;
        out += alphabet[(n >> 18) & 63];
        out += alphabet[(n >> 12) & 63];
        out += alphabet[(n >> 6) & 63];
    }
    return out;
}

std::string random_verifier() {
    static const std::string chars =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-._~";
    std::random_device rd;
    std::uniform_int_distribution<std::size_t> pick(0, chars.size() - 1);
    std::string v;
    for (int i = 0; i < 64; i++) v += chars[pick(rd)];
    return v;
}

std::string url_encode(const std::string &s) {
    static const char *hex = "0123456789ABCDEF";
    std::string out;
    for (unsigned char c : s) {
        if (std::isalnum(c) || c == '-' || c == '.' || c == '_' || c == '~') {
            out += c;
        } else {
            out += '%';
            out += hex[c >> 4];
            out += hex[c & 15];
        }
    }
    return out;
}

std::string pkce_challenge(const std::string &verifier) {
    return base64url(sha256(verifier));
}

// ---------- token file ----------

static std::filesystem::path token_path() {
    const char *home = getenv("HOME");
    return std::filesystem::path(home ? home : ".") / ".config" / "shellayloi" / "spotify.json";
}

static void save_tokens(const json &t) {
    std::filesystem::path p = token_path();
    std::filesystem::create_directories(p.parent_path());       // like mkdir -p
    std::ofstream(p) << t.dump(2);
    std::filesystem::permissions(p, std::filesystem::perms::owner_read |
                                        std::filesystem::perms::owner_write);   // chmod 600
}

static json load_tokens() {
    std::ifstream in(token_path());
    if (!in) throw std::runtime_error("not logged in: run 'sp login' first");
    return json::parse(in);
}

// value of one ?name=value / &name=value parameter in a pasted URL ("" if missing)
static std::string query_param(const std::string &url, const std::string &name) {
    std::size_t q = url.find('?');
    if (q == std::string::npos) return "";
    std::string params = url.substr(q + 1);
    std::size_t pos = 0;
    while (pos <= params.size()) {
        std::size_t amp = params.find('&', pos);
        std::string pair = params.substr(pos, amp == std::string::npos ? std::string::npos : amp - pos);
        std::size_t eq = pair.find('=');
        if (eq != std::string::npos && pair.substr(0, eq) == name) return pair.substr(eq + 1);
        if (amp == std::string::npos) break;
        pos = amp + 1;
    }
    return "";
}

// ---------- login ----------

int sp_login(const std::string &client_id) {
    std::string verifier = random_verifier();
    std::string url = "https://accounts.spotify.com/authorize"
                      "?client_id=" + client_id +
                      "&response_type=code"
                      "&redirect_uri=" + url_encode(REDIRECT_URI) +
                      "&code_challenge_method=S256"
                      "&code_challenge=" + pkce_challenge(verifier) +
                      "&scope=" + url_encode(SCOPES);

    printf("1. Open this link and click Agree:\n\n%s\n\n", url.c_str());
    printf("2. Your browser then shows an error page at 127.0.0.1. That's expected.\n");
    printf("   Copy the whole address from the address bar and paste it here:\n> ");
    fflush(stdout);

    std::string pasted;
    if (!std::getline(std::cin, pasted)) return 1;
    if (std::string err = query_param(pasted, "error"); !err.empty()) {
        fprintf(stderr, "sp: login refused (%s)\n", err.c_str());
        return 1;
    }
    std::string code = query_param(pasted, "code");
    if (code.empty()) {
        fprintf(stderr, "sp: no code= found in that address\n");
        return 1;
    }

    // exchange the code (+ the verifier only we know) for tokens
    std::string body = "grant_type=authorization_code"
                       "&code=" + code +
                       "&redirect_uri=" + url_encode(REDIRECT_URI) +
                       "&client_id=" + client_id +
                       "&code_verifier=" + verifier;
    Response r = http_request("POST", "https://accounts.spotify.com/api/token",
                              {"Content-Type: application/x-www-form-urlencoded"}, body);
    if (r.status != 200) {
        fprintf(stderr, "sp: token request failed (%ld): %s\n", r.status, r.body.c_str());
        return 1;
    }

    json reply = json::parse(r.body);
    json tokens = {
        {"access_token", reply.at("access_token")},
        {"refresh_token", reply.at("refresh_token")},
        {"expires_at", std::time(nullptr) + reply.at("expires_in").get<long>()},
    };
    save_tokens(tokens);
    printf("Logged in. Tokens saved to %s\n", token_path().c_str());
    return 0;
}

// ---------- refresh ----------

std::string get_access_token(const std::string &client_id) {
    json t = load_tokens();
    if (std::time(nullptr) < t.at("expires_at").get<long>() - 60)   // still valid for 1+ minute
        return t.at("access_token");

    std::string body = "grant_type=refresh_token"
                       "&refresh_token=" + url_encode(t.at("refresh_token")) +
                       "&client_id=" + client_id;
    Response r = http_request("POST", "https://accounts.spotify.com/api/token",
                              {"Content-Type: application/x-www-form-urlencoded"}, body);
    if (r.status != 200)
        throw std::runtime_error("session expired or revoked: run 'sp login' again");

    json reply = json::parse(r.body);
    t["access_token"] = reply.at("access_token");
    t["expires_at"] = std::time(nullptr) + reply.at("expires_in").get<long>();
    if (reply.contains("refresh_token"))                 // Spotify may rotate it
        t["refresh_token"] = reply["refresh_token"];
    save_tokens(t);
    return t.at("access_token");
}