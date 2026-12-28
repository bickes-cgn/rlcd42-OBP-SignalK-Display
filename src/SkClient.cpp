#include "SkClient.h"
#include "SkAuth.h"
#include <WiFi.h>
#include <ESPmDNS.h>
#include <WebSocketsClient.h>
#ifdef ARDUINO_ARCH_ESP32
#include <HTTPClient.h>
#endif

static WebSocketsClient ws;

void SkClient::begin(AppConfig &c, SkStore &s) {
    if (cmdQueue == nullptr) cmdQueue = xQueueCreate(4, sizeof(char) * 160);
    cfg = &c;
    store = &s;
}

#ifdef SIMULATOR
void hwTestRegister(SkClient *c);
#endif

void SkClient::startTask() {
#ifdef SIMULATOR
    hwTestRegister(this);
#endif
    xTaskCreate(taskFunction, "signalk", 12288, this, 1, NULL);
}

void SkClient::taskFunction(void *param) {
    SkClient *self = (SkClient *)param;
    while (true) {
        self->loop();
        self->sendPending();
        if (self->hostKnown && WiFi.status() == WL_CONNECTED && SkAuth::loop(self->server(), self->isConnected)) {
            ws.disconnect(); // new token: connect again with it
            self->started = false;
            self->lastDiscovery = 0;
        }
        vTaskDelay(pdMS_TO_TICKS(5));
    }
}

String SkClient::server() const {
    if (!hostKnown) return String();
    return String(host) + ":" + String((int)port);
}

const char *SkClient::stateText() const {
    const char *access = SkAuth::stateText();
    if ((state == CONNECTING || state == RETRYING) && access[0]) return access;
    switch (state) {
    case NO_WIFI: return "waiting for WiFi";
    case SEARCHING: return "searching server (mDNS)";
    case NOT_FOUND: return "server not found";
    case CONNECTING: return "connecting";
    case CONNECTED: return "connected";
    default: return "disconnected, retrying";
    }
}

// --- commands to the server ---------------------------------------------------------
// queue entry: path and body in one buffer, separated by a 0 byte
bool SkClient::post(const String &path, const String &jsonBody) {
    char buf[160];
    if (cmdQueue == nullptr || path.length() + jsonBody.length() + 2 > sizeof(buf)) return false;
    memset(buf, 0, sizeof(buf));
    memcpy(buf, path.c_str(), path.length());
    memcpy(buf + path.length() + 1, jsonBody.c_str(), jsonBody.length());
    if (xQueueSend((QueueHandle_t)cmdQueue, buf, 0) != pdTRUE) return false;
    strcpy(cmdStatus, "sending");
    return true;
}

String SkClient::commandStatus() const {
    return String(cmdStatus);
}

void SkClient::sendPending() {
    char buf[160];
    if (cmdQueue == nullptr || xQueueReceive((QueueHandle_t)cmdQueue, buf, 0) != pdTRUE) return;
    if (!hostKnown || WiFi.status() != WL_CONNECTED) {
        strcpy(cmdStatus, "no server");
        return;
    }
#ifdef ARDUINO_ARCH_ESP32
    const char *path = buf;
    const char *body = buf + strlen(buf) + 1;
    HTTPClient http;
    http.setTimeout(5000);
    http.begin(String("http://") + host + ":" + String((int)port) + path);
    http.addHeader("Content-Type", "application/json");
    String token = SkAuth::token();
    if (token.length() > 0) http.addHeader("Authorization", "Bearer " + token);
    int code = http.POST((uint8_t *)body, strlen(body));
    if (code == 200 || code == 202) strcpy(cmdStatus, "ok");
    else if (code == 401) strcpy(cmdStatus, "no permission");
    else if (code == 403) {
        String r = http.getString(); // the plugin explains in "message"
        int i = r.indexOf("\"message\":\"");
        String m = i >= 0 ? r.substring(i + 11, r.indexOf('"', i + 11)) : String("refused");
        snprintf(cmdStatus, sizeof(cmdStatus), "%s", m.c_str());
    } else if (code == 404) strcpy(cmdStatus, "plugin missing");
    else if (code < 0) strcpy(cmdStatus, "not reachable");
    else snprintf(cmdStatus, sizeof(cmdStatus), "HTTP %d", code);
    http.end();
#else
    strcpy(cmdStatus, "ok");
#endif
}

// Find out where the server is: fixed address, a ".local" name or mDNS discovery.
// The mDNS queries block for up to three seconds, so they are not repeated too often.
bool SkClient::resolveServer() {
    String wanted = cfg->skHost;
    wanted.trim();
    String found;
    if (wanted.length() == 0) {
        state = SEARCHING;
        int n = MDNS.queryService("signalk-ws", "tcp");
        if (n <= 0) {
            state = NOT_FOUND;
            return false;
        }
        found = MDNS.IP(0).toString();
        port = MDNS.port(0);
    } else {
        port = cfg->skPort;
        if (wanted.endsWith(".local")) {
            IPAddress ip = MDNS.queryHost(wanted.substring(0, wanted.length() - 6));
            if (ip == IPAddress((uint32_t)0)) {
                state = NOT_FOUND;
                return false;
            }
            found = ip.toString();
        } else {
            found = wanted;
        }
    }
    strncpy(host, found.c_str(), sizeof(host) - 1);
    host[sizeof(host) - 1] = 0;
    hostKnown = true;
    return true;
}

void SkClient::start() {
    String url = "/signalk/v1/stream?subscribe=none";
    String token = SkAuth::token();
    if (token.length() > 0) url += "&token=" + token;
    ws.onEvent([this](WStype_t type, uint8_t *payload, size_t length) {
        switch (type) {
        case WStype_CONNECTED: {
            isConnected = true;
            state = CONNECTED;
            String msg = store->subscribeMessage(cfg->skPeriod);
            ws.sendTXT(msg);
            break;
        }
        case WStype_DISCONNECTED:
            if (isConnected) store->invalidateAll();
            isConnected = false;
            state = RETRYING;
            break;
        case WStype_TEXT:
            store->handleMessage((const char *)payload, length);
            break;
        default:
            break;
        }
    });
    ws.begin(host, (uint16_t)port, url.c_str());
    lastOnline = millis();
    ws.setReconnectInterval(5000);
    ws.enableHeartbeat(15000, 5000, 2); // detect a silently lost connection
    started = true;
    state = CONNECTING;
}

void SkClient::loop() {
    if (cfg == nullptr) return;
    if (WiFi.status() != WL_CONNECTED) {
        if (isConnected) {
            ws.disconnect();
            isConnected = false;
        }
        state = NO_WIFI;
        return;
    }
    if (!started) {
        unsigned long now = millis();
        if (lastDiscovery != 0 && now - lastDiscovery < 20000) return;
        lastDiscovery = now == 0 ? 1 : now;
        if (!resolveServer()) return;
        start();
    } else if (state == NO_WIFI) {
        state = RETRYING;
        lastOnline = millis();
    }
    ws.loop();
    // a server that was found by name may have got a new address: look it up again
    if (isConnected) {
        lastOnline = millis();
    } else if (millis() - lastOnline > 60000) {
        String wanted = cfg->skHost;
        wanted.trim();
        if (wanted.length() == 0 || wanted.endsWith(".local")) {
            ws.disconnect();
            hostKnown = false;
            started = false;
            lastDiscovery = 0;
        }
        lastOnline = millis();
    }
}

#ifdef SIMULATOR
// PC test only: run one pass of the connection logic without the task
static SkClient *testInstance = nullptr;
void hwTestRegister(SkClient *c) { testInstance = c; }
void hwTestSignalkLoop() {
    if (testInstance) testInstance->testLoop();
}
#endif
