#pragma once

#include <string>

namespace ygo::sync {

// What came back from one GET request
struct HttpResponse {
    int statusCode = 0; // 200 = OK, 404 = not found, ...
    std::string body;   // response bytes exactly as received
};

// Anything that can make an HTTP GET request
//
// Abstract class:
// Only describes what a client can do, not how
// The real client (next increment, using cpr) sends the request over the network
// The fake client in the tests hands back a canned response
// Code that downloads things (Downloader) only knows this interface
// So tests can swap in the fake and never touch network
class HttpClient {
public:
    // A class meant to be used through a base-class pointer needs a virtual destructor
    // Downloader holds a std::unique_ptr<HttpClient> that really points at CprHttpClient or FakeHttpClient
    // When it deletes the object, `virtual` makes sure derived class's destructor runs
    // Without it only base class's destructor ~HttpClient() runs -> undefined behaviour
    virtual ~HttpClient() = default; // virtual destructor

    // `virtual` = a call through an HttpClient pointer or reference runs derived class's version
    // Picked while program runs
    // `= 0` = "pure virtual": there's no version here at all
    // So HttpClient can't be created on its own, only classes that write get() themselves
    // Not const: a real client may keep a connection open between calls, and the fake records the URLs
    // it was asked for, so calling get() can change object
    virtual HttpResponse get(const std::string& url) = 0;
};

} // namespace ygo::sync
