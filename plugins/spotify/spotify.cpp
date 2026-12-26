#include "plugin_api.h"
#include "auth.h"
#include "http.h"
#include <curl/curl.h>
#include <nlohmann/json.hpp>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <string>
#include <vector>

using json = nlohmann::json;

// one call to the Spotify Web API, with a fresh token
static Response api(const std::string &id, const std::string &method, const std::string &path,
                    const std::string &body = "") {
    std::vector<std::string> headers = {"Authorization: Bearer " + get_access_token(id)};
    if (!body.empty()) headers.push_back("Content-Type: application/json");
    return http_request(method, "https://api.spotify.com/v1" + path, headers, body);
}

// readable message for an error reply ({"error": {"status": ..., "message": ...}})
static int report_error(const Response &r) {
    std::string msg = r.body;
    try {
        msg = json::parse(r.body).at("error").at("message");
    } catch (const std::exception &) {}          // not JSON: keep the raw body
    if (r.status == -1) fprintf(stderr, "sp: network error: %s\n", msg.c_str());
    else fprintf(stderr, "sp: Spotify error %ld: %s\n", r.status, msg.c_str());
    return 1;
}

static std::string mmss(long ms) {                  // 83000 -> "1:23"
    long s = ms / 1000;
    std::string sec = std::to_string(s % 60);
    return std::to_string(s / 60) + ":" + (sec.size() < 2 ? "0" : "") + sec;
}

static std::string artists_of(const json &track) {   // "Artist 1, Artist 2"
    std::string out;
    for (const auto &a : track["artists"]) {
        if (!out.empty()) out += ", ";
        out += a["name"].get<std::string>();
    }
    return out;
}

static int cmd_now(const std::string &id) {
    Response r = api(id, "GET", "/me/player/currently-playing");
    if (r.status == 204) {                       // 204 No Content: nothing is playing
        printf("Nothing playing.\n");
        return 0;
    }
    if (r.status != 200) return report_error(r);

    json j = json::parse(r.body);
    if (j["item"].is_null()) {                   // e.g. an ad or a podcast episode
        printf("Playing something Spotify doesn't describe (ad or podcast).\n");
        return 0;
    }
    const json &item = j["item"];
    printf("%s %s - %s  (%s / %s)\n",
           j["is_playing"].get<bool>() ? "Playing:" : "Paused:",
           item["name"].get<std::string>().c_str(), artists_of(item).c_str(),
           mmss(j["progress_ms"].get<long>()).c_str(), mmss(item["duration_ms"].get<long>()).c_str());
    return 0;
}


// play / pause / next / prev: one request each; success is 204 (sometimes 200)
static int player(const std::string &id, const std::string &method, const std::string &path,
                  const std::string &body = "") {
    Response r = api(id, method, "/me/player/" + path, body);
    if (r.status == 200 || r.status == 204) return 0;
    if (r.status == 404) {
        fprintf(stderr, "sp: no active device: open Spotify somewhere and play something first\n");
        return 1;
    }
    return report_error(r);
}

// sp play <words...>: search, then play the first track found
static int cmd_play_search(const std::string &id, const std::string &query) {
    Response r = api(id, "GET", "/search?type=track&limit=1&q=" + url_encode(query));
    if (r.status != 200) return report_error(r);
    json reply = json::parse(r.body);                  // keep the parsed JSON alive...
    const json &items = reply.at("tracks").at("items");  // ...so this reference stays valid
    if (items.empty()) {
        fprintf(stderr, "sp: no song found for '%s'\n", query.c_str());
        return 1;
    }
    const json &track = items[0];
    json body = {{"uris", {track["uri"]}}};
    if (int rc = player(id, "PUT", "play", body.dump())) return rc;
    printf("Playing: %s - %s\n", track["name"].get<std::string>().c_str(), artists_of(track).c_str());
    return 0;
}

static int sp_main(int argc, char **argv) {
    if (argc < 2) {
        fprintf(stderr, "usage: sp login | now | play [song] | pause | next | prev\n");
        return 2;
    }
    std::string cmd = argv[1];

    const char *id = getenv("SPOTIFY_CLIENT_ID");
    if (!id || !*id) {
        fprintf(stderr, "sp: set SPOTIFY_CLIENT_ID first (export it in ~/.shellayloirc)\n");
        return 1;
    }

    if (cmd == "login") return sp_login(id);
    if (cmd == "now") return cmd_now(id);
    if (cmd == "pause") return player(id, "PUT", "pause");
    if (cmd == "next") return player(id, "POST", "next");
    if (cmd == "prev") return player(id, "POST", "previous");
    if (cmd == "play") {
        if (argc == 2) return player(id, "PUT", "play");      // resume
        std::string query;                                    // "sp play lac troi" → "lac troi"
        for (int i = 2; i < argc; i++) {
            if (i > 2) query += ' ';
            query += argv[i];
        }
        return cmd_play_search(id, query);
    }
    if (cmd == "test") {
        Response r = http_request("GET", "https://api.spotify.com/v1/me", {});
        printf("status %ld\n%s\n", r.status, r.body.c_str());
        return 0;
    }
    if (cmd == "selftest") {
        printf("%s\n", pkce_challenge("dBjftJeZ4CVP-mB92K27uhbUJU1p1r_wW1gFWFOEjXk").c_str());
        printf("%s\n", url_encode("http://127.0.0.1:8888/callback").c_str());
        printf("%s\n", random_verifier().c_str());
        return 0;
    }
    fprintf(stderr, "sp: unknown command '%s'\n", argv[1]);
    return 2;
}

// the function the shell calls: no C++ exception may escape it
static int sp(int argc, char **argv) {
    try {
        return sp_main(argc, argv);
    } catch (const std::exception &e) {
        fprintf(stderr, "sp: %s\n", e.what());
        return 1;
    }
}

extern "C" void shellayloi_plugin_init(shellayloi_register_fn reg) {
    curl_global_init(CURL_GLOBAL_DEFAULT);
    reg("sp", sp);
}