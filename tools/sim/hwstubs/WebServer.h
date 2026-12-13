#pragma once
#include "esp32_stub.h"
enum HTTPMethod { HTTP_GET, HTTP_POST };
enum HTTPUploadStatus { UPLOAD_FILE_START, UPLOAD_FILE_WRITE, UPLOAD_FILE_END };
struct HTTPUpload { HTTPUploadStatus status; uint8_t *buf; size_t currentSize; };
class WebServer {
public:
    typedef std::function<void(void)> THandlerFunction;
    WebServer(int) { last() = this; }
    void on(const char *uri, HTTPMethod m, THandlerFunction fn) { routes[key(uri, m)] = fn; }
    void on(const char *uri, HTTPMethod m, THandlerFunction fn, THandlerFunction) { routes[key(uri, m)] = fn; }
    void onNotFound(THandlerFunction fn) { notFound = fn; }
    void begin() {}
    void handleClient() {}
    bool hasArg(const char *name) { return args.count(name) > 0; }
    String arg(const char *name) { return args.count(name) ? String(args[name].c_str()) : String(); }
    void send(int code, const char *type, const String &content) { status = code; contentType = type; body.assign(content.c_str(), content.length()); }
    void send_P(int code, const char *type, const char *content) { status = code; contentType = type; body = content; }
    void send_P(int code, const char *type, const char *content, size_t len) { status = code; contentType = type; body.assign(content, len); }
    void sendHeader(const char *, const char *) {}
    HTTPUpload &upload() { return up; }
    // test access
    int request(HTTPMethod m, const char *uri, std::map<std::string, std::string> a = {}) {
        args = a; status = 0; body.clear();
        auto it = routes.find(key(uri, m));
        if (it == routes.end()) { if (notFound) notFound(); } else it->second();
        return status;
    }
    int status = 0;
    std::string contentType, body;
    static WebServer *instance() { return last(); }
    static WebServer *&last() { static WebServer *p = nullptr; return p; }
private:
    std::map<std::string, THandlerFunction> routes;
    std::map<std::string, std::string> args;
    THandlerFunction notFound;
    HTTPUpload up;
    static std::string key(const char *uri, HTTPMethod m) { return std::string(m == HTTP_GET ? "G" : "P") + uri; }
};
