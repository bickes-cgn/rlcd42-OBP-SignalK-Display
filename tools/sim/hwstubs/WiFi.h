#pragma once
#include "esp32_stub.h"
enum { WIFI_STA = 1, WIFI_AP = 2, WIFI_AP_STA = 3 };
enum { WL_CONNECTED = 3, WL_DISCONNECTED = 6 };
struct WiFiClass {
    int st = WL_CONNECTED;
    void persistent(bool) {}
    void setHostname(const char *) {}
    void mode(int) {}
    void setAutoReconnect(bool) {}
    void begin(const char *, const char *) {}
    bool softAP(const char *, const char *) { return true; }
    bool softAPdisconnect(bool) { return true; }
    int softAPgetStationNum() { return 0; }
    IPAddress softAPIP() { return IPAddress(1); }
    IPAddress localIP() { return IPAddress(1); }
    int status() { return st; }
    int RSSI() { return -61; }
};
extern WiFiClass WiFi;
