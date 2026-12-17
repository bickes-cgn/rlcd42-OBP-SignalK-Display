#pragma once
#include "esp32_stub.h"
typedef int ota_error_t;
struct ArduinoOTAClass {
    bool started = false;
    String hostname, password;
    void setHostname(const char *h) { hostname = h; }
    void setPassword(const char *p) { password = p; }
    void onStart(std::function<void()>) {}
    void onError(std::function<void(ota_error_t)>) {}
    void begin() { started = true; }
    void handle() {}
};
extern ArduinoOTAClass ArduinoOTA;
