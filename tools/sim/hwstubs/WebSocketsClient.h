#pragma once
#include "esp32_stub.h"
enum WStype_t { WStype_ERROR, WStype_DISCONNECTED, WStype_CONNECTED, WStype_TEXT, WStype_BIN, WStype_PING, WStype_PONG };
class WebSocketsClient {
public:
    WebSocketsClient() { last() = this; }
    static WebSocketsClient *&last() { static WebSocketsClient *p = nullptr; return p; }
    typedef std::function<void(WStype_t type, uint8_t *payload, size_t length)> WebSocketClientEvent;
    void begin(const char *h, uint16_t p, const char *u, const char * = "arduino") { host = h; port = p; url = u; }
    void onEvent(WebSocketClientEvent e) { event = e; }
    void setReconnectInterval(unsigned long) {}
    void enableHeartbeat(uint32_t, uint32_t, uint8_t) {}
    bool sendTXT(String &payload) { sent = payload; return true; }
    void disconnect() {}
    void loop() {}
    WebSocketClientEvent event;
    String host, url, sent;
    int port = 0;
};
