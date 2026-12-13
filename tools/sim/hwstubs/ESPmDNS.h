#pragma once
#include "esp32_stub.h"
struct MDNSResponder {
    bool begin(const char *) { return true; }
    void addService(const char *, const char *, int) {}
    int queryService(const char *, const char *) { return 1; }
    IPAddress queryHost(const String &) { return IPAddress(1); }
    IPAddress IP(int) { return IPAddress(1); }
    uint16_t port(int) { return 3000; }
};
extern MDNSResponder MDNS;
