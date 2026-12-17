// WebSocket connection to the Signal K server (stream API)
#pragma once
#include <Arduino.h>
#include "AppConfig.h"
#include "SkValues.h"

class SkClient {
public:
    void begin(AppConfig &cfg, SkStore &store);
    // The connection runs in its own task: connecting to a server that is switched
    // off blocks for seconds, which must not stall display and buttons.
    void startTask();
    bool connected() const { return isConnected; }
    String server() const;             // "host:port" or "" while unknown
    const char *stateText() const;
    // HTTP POST to the server (e.g. a plugin command), sent by the task; false if the queue is full
    bool post(const String &path, const String &jsonBody);
    // result of the last POST: "" = none yet, "sending", "ok" or an error text
    String commandStatus() const;
#ifdef SIMULATOR
    void testLoop() { loop(); }
#endif

private:
    AppConfig *cfg = nullptr;
    SkStore *store = nullptr;
    enum State : uint8_t { NO_WIFI, SEARCHING, NOT_FOUND, CONNECTING, CONNECTED, RETRYING };
    char host[64] = "";                // written once by the task before hostKnown is set
    volatile bool hostKnown = false;
    volatile int port = 3000;
    bool started = false;
    volatile bool isConnected = false;
    volatile State state = NO_WIFI;
    unsigned long lastDiscovery = 0;
    unsigned long lastOnline = 0;
    void loop();
    void sendPending();
    void *cmdQueue = nullptr;
    char cmdStatus[40] = "";
    static void taskFunction(void *param);
    bool resolveServer();
    void start();
};
