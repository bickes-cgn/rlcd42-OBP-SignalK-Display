#pragma once
#include "esp32_stub.h"
enum { WIFI_STA = 1, WIFI_AP = 2, WIFI_AP_STA = 3 };
enum { WL_CONNECTED = 3, WL_DISCONNECTED = 6 };
struct WiFiClass {
    int st = WL_CONNECTED;
    int stations = 0;
    bool apActive = false;
    bool autoReconnect = true;
    int begins = 0;
    void persistent(bool) {}
    void setHostname(const char *) {}
    void mode(int) {}
    void setAutoReconnect(bool a) { autoReconnect = a; }
    void begin(const char *, const char *) { begins++; }
    bool disconnect(bool = false, bool = false) { return true; }
    bool softAP(const char *, const char *) { apActive = true; return true; }
    bool softAPdisconnect(bool) { apActive = false; return true; }
    int softAPgetStationNum() { return stations; }
    IPAddress softAPIP() { return IPAddress(1); }
    IPAddress localIP() { return IPAddress(1); }
    int status() { return st; }
    int RSSI() { return -61; }
};
extern WiFiClass WiFi;
