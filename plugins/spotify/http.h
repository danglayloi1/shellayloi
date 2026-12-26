#pragma once
#include <string>
#include <vector>

struct Response {
    long status;
    std::string body;
};

Response http_request(const std::string &method, const std::string &url,
                      const std::vector<std::string> &headers, const std::string &body = "");