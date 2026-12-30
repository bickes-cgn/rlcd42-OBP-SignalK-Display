#include "Board.h"
#include "SkAuth.h"
#include <ArduinoJson.h>
#include <Preferences.h>
#ifdef ARDUINO_ARCH_ESP32
#include <HTTPClient.h>
#include <esp_mac.h>
#endif

namespace SkAuth {

static const unsigned long POLL_MS = 5000;   // the server allows 1000 requests in 10 minutes
static const unsigned long PROBE_MS = 30000;

static SemaphoreHandle_t lock = nullptr;
static String current;                 // guarded by lock
static String name;
static volatile State st = NONE;
static volatile bool wanted = false;
static volatile bool unsaved = false;
// only used by the Signal K task (after begin)
static String href;                    // address of the running request
static unsigned long lastPoll = 0;
static unsigned long lastProbe = 0;

State state() { return st; }

String token() {
    if (!lock) return String();
    xSemaphoreTake(lock, portMAX_DELAY);
    String t = current;
    xSemaphoreGive(lock);
    return t;
}

static void setToken(const String &t) {
    xSemaphoreTake(lock, portMAX_DELAY);
    current = t;
    xSemaphoreGive(lock);
}

const char *stateKey() {
    switch (st) {
    case PENDING: return "pending";
    case GRANTED: return "granted";
    case DENIED: return "denied";
    case REFUSED: return "disabled";
    case NO_SECURITY: return "nosecurity";
    case BUSY: return "busy";
    case EXPIRED: return "expired";
    case FAILED: return "failed";
    default: return "";
    }
}

const char *stateText() {
    switch (st) {
    case PENDING: return "approve access on server";
    case DENIED: return "access denied by server";
    case REFUSED: return "server refuses requests";
    case BUSY: return "old access request on server";
    default: return "";
    }
}

void request() { wanted = true; }

// A running request survives a restart of the device: without its address the token of an
// approved request could not be fetched any more.
// (No check against the server address: the same server may be entered in another way; a
// different server answers with 404 and the request is dropped.)
static void storeRequest(const String &h) {
    href = h;
    Preferences p;
    if (!p.begin("skauth", false)) return;
    p.putString("href", h);
    p.end();
}

void begin(const String &deviceName, const String &tok) {
    if (lock) return;
    lock = xSemaphoreCreateMutex();
    name = deviceName;
    current = tok;
    Preferences p;
    if (p.begin("skauth", true)) {
        href = p.getString("href", "");
        p.end();
    }
    if (href.length()) st = PENDING;
}

bool unsavedToken(String &t) {
    if (!unsaved) return false;
    t = token();
    return true;
}

// The address of the request is kept until the token is in the configuration.
void tokenSaved() {
    unsaved = false;
    Preferences p;
    if (!p.begin("skauth", false)) return;
    p.clear();
    p.end();
}

void saveFailed() { unsaved = false; }

#ifdef ARDUINO_ARCH_ESP32
// stable id of this device in the form of a UUID, made from the MAC address
static String clientId() {
    uint8_t m[6] = {0};
    esp_read_mac(m, ESP_MAC_WIFI_STA);
    char buf[40];
    snprintf(buf, sizeof(buf), "524c4344-3432-4000-8000-%02x%02x%02x%02x%02x%02x", m[0], m[1], m[2], m[3], m[4], m[5]);
    return String(buf);
}

static int http(const String &url, const String *body, const String &tok, String &answer) {
    HTTPClient h;
    h.setConnectTimeout(3000);
    h.setTimeout(5000);
    if (!h.begin(url)) return -1;
    if (tok.length()) h.addHeader("Authorization", "Bearer " + tok);
    int code;
    if (body) {
        h.addHeader("Content-Type", "application/json");
        code = h.POST(*body);
    } else {
        code = h.GET();
    }
    if (code > 0) answer = h.getString();
    h.end();
    return code;
}

// Evaluates the answer to the request itself and to the later queries.
static bool evaluate(const String &answer) {
    JsonDocument doc;
    if (deserializeJson(doc, answer)) {
        st = FAILED;
        return false;
    }
    if (doc["state"] != "COMPLETED") {
        st = PENDING;
        return false;
    }
    JsonObject a = doc["accessRequest"];
    String t = a["token"] | "";
    if (a["permission"] == "APPROVED" && t.length()) {
        setToken(t);
        href = "";
        unsaved = true;
        st = GRANTED;
        lastProbe = millis();
        return true;
    }
    storeRequest("");
    st = DENIED;
    return false;
}

static void sendRequest(const String &server) {
    JsonDocument doc;
    doc["clientId"] = clientId();
    doc["description"] = String(BOARD_NAME " Display (") + name + ")";
    String body, answer;
    serializeJson(doc, body);
    int code = http("http://" + server + "/signalk/v1/access/requests", &body, String(), answer);
    if (code == 202 || code == 200) {
        JsonDocument r;
        String h;
        if (!deserializeJson(r, answer)) h = r["href"] | "";
        if (h.startsWith("/")) {
            storeRequest(h);
            lastPoll = millis();
            st = PENDING;
        } else {
            st = FAILED;
        }
    } else if (code == 400) st = BUSY;
    else if (code == 403) st = REFUSED;
    else if (code == 404 || code == 501) st = NO_SECURITY;
    else st = FAILED;
}

bool loop(const String &server, bool connected) {
    if (!lock || server.length() == 0) return false;
    unsigned long now = millis();
    if (wanted) {
        wanted = false;
        if (href.length() == 0) sendRequest(server);
        return false;
    }
    if (href.length()) {
        if (now - lastPoll < POLL_MS) return false;
        lastPoll = now;
        String answer;
        int code = http("http://" + server + href, nullptr, String(), answer);
        if (code == 200) return evaluate(answer);
        if (code == 404) {
            storeRequest("");
            st = EXPIRED;
        }
        return false; // everything else: try again
    }
    // Not connected: does the server want a token? After a refusal only the user asks again.
    if (connected || st == DENIED || st == REFUSED) return false;
    if (lastProbe != 0 && now - lastProbe < PROBE_MS) return false;
    lastProbe = now ? now : 1;
    String answer;
    if (http("http://" + server + "/signalk/v1/api/self", nullptr, token(), answer) == 401) sendRequest(server);
    return false;
}
#else
bool loop(const String &server, bool connected) {
    (void)server;
    (void)connected;
    return false;
}
#endif

} // namespace SkAuth
