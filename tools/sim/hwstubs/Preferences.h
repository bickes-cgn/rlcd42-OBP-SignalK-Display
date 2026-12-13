#pragma once
#include "esp32_stub.h"
struct Preferences {
    std::map<std::string, std::string> store;
    bool begin(const char *, bool) { return true; }
    size_t getBytesLength(const char *k) { return store.count(k) ? store[k].size() : 0; }
    size_t getBytes(const char *k, void *buf, size_t n) { memcpy(buf, store[k].data(), n); return n; }
    size_t putBytes(const char *k, const void *buf, size_t n) { store[k] = std::string((const char *)buf, n); return n; }
};
