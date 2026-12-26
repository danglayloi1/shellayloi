#pragma once
#include <string>

std::string random_verifier();
std::string pkce_challenge(const std::string &verifier);   // base64url(sha256(verifier))
std::string url_encode(const std::string &s);

int sp_login(const std::string &client_id);                 // the whole login flow; 0 = success
std::string get_access_token(const std::string &client_id); // valid token, refreshed if needed; throws if not logged in