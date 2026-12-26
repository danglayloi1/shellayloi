#include "http.h"
#include <curl/curl.h>

static size_t write_cb(char *data, size_t size, size_t n, void *userp) {
    static_cast<std::string *>(userp)->append(data, size * n);
    return size * n;
}

Response http_request(const std::string &method, const std::string &url,
                      const std::vector<std::string> &headers, const std::string &body) {
    Response r{0, ""};
    CURL *c = curl_easy_init();
    if (!c) return {-1, "curl_easy_init failed"};

    curl_slist *hl = nullptr;
    for (const auto &h : headers) hl = curl_slist_append(hl, h.c_str());

    curl_easy_setopt(c, CURLOPT_URL, url.c_str());
    curl_easy_setopt(c, CURLOPT_CUSTOMREQUEST, method.c_str());
    curl_easy_setopt(c, CURLOPT_HTTPHEADER, hl);
    if (method != "GET") {
        curl_easy_setopt(c, CURLOPT_POSTFIELDS, body.c_str());
        curl_easy_setopt(c, CURLOPT_POSTFIELDSIZE, (long)body.size());
    }
    curl_easy_setopt(c, CURLOPT_WRITEFUNCTION, write_cb);
    curl_easy_setopt(c, CURLOPT_WRITEDATA, &r.body);
    curl_easy_setopt(c, CURLOPT_TIMEOUT, 10L);

    CURLcode rc = curl_easy_perform(c);
    if (rc != CURLE_OK) {
        r.status = -1;
        r.body = curl_easy_strerror(rc);
    } else {
        curl_easy_getinfo(c, CURLINFO_RESPONSE_CODE, &r.status);
    }

    curl_slist_free_all(hl);
    curl_easy_cleanup(c);
    return r;
}