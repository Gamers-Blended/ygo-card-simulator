#pragma once

#include "sync/HttpClient.h"

#include <string>
#include <vector>

namespace ygo::sync::test {

// Derived HttpClient for tests:
// Never touches network,
// returns whatever `response` is set to,
// and records every URL it was asked for so a test can check what was requested
// Members are public on purpose: it's a test helper, and tests set and read them directly
class FakeHttpClient : public HttpClient {
public:
    HttpResponse response{.statusCode = 200, .body = ""};
    std::vector<std::string> requestedUrls;

    // `override` replaces get() from base class
    // If signature doesn't match, it's a compile error instead of a new, unrelated
    // function that never gets called
    HttpResponse get(const std::string& url) override
    {
        requestedUrls.push_back(url);
        return response;
    }
};

} // namespace ygo::sync::test
