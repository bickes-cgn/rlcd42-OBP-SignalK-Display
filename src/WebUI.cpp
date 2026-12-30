#include "LogBuffer.h"
#include "Board.h"
#include "WebUI.h"
#include <WiFi.h>
#include <WebServer.h>
#include <Update.h>
#include <ArduinoJson.h>
#include "OBP60Extensions.h"
#include "Light.h"
#include "SkAuth.h"
#include "Anchor.h"
#include "BoardRtc.h"
#include <time.h>
#include "web_index.h"

// the log page: reloads the text every 2 s, stays at the end unless scrolled up
static const char LOG_HTML[] PROGMEM = R"LOG(<!doctype html><html lang="de"><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1"><title>Log</title>
<style>body{font-family:system-ui,sans-serif;margin:12px}pre{font-size:13px;white-space:pre-wrap;word-break:break-word}</style>
<a href="/">&larr; zur&uuml;ck</a> &middot; <a href="/api/log">als Text</a> <span id="s"></span><pre id="l">...</pre>
<script>function load(){fetch("/api/log",{cache:"no-store"}).then(function(r){return r.text()}).then(function(t){
var end=innerHeight+scrollY>=document.body.scrollHeight-40;document.getElementById("l").textContent=t;
document.getElementById("s").textContent="";if(end)scrollTo(0,document.body.scrollHeight)})
.catch(function(){document.getElementById("s").textContent=" (keine Verbindung)"}).finally(function(){setTimeout(load,2000)})}load()</script>
</html>)LOG";

namespace WebUI {

static WebServer server(80);
static AppConfig *cfg = nullptr;
static PageManager *pm = nullptr;
static SkClient *sk = nullptr;
static SaveFunction saveConfig;
static unsigned long restartAt = 0;
static const char *HIDDEN = "********";

static void scheduleRestart() {
    restartAt = millis() + 1000;
    if (restartAt == 0) restartAt = 1;
}

bool restartPending() { return restartAt != 0; }

bool restartDue() {
    return restartAt != 0 && (long)(millis() - restartAt) >= 0;
}

static void sendJson(const JsonDocument &doc) {
    String out;
    serializeJson(doc, out);
    server.send(200, "application/json", out);
}

static void handleConfigGet() {
    // secrets do not leave the device
    AppConfig copy = *cfg;
    if (copy.wifiPass.length() > 0) copy.wifiPass = HIDDEN;
    if (copy.skToken.length() > 0) copy.skToken = HIDDEN;
    server.send(200, "application/json", copy.toJson());
}

static void handleConfigPost() {
    if (!server.hasArg("plain")) {
        server.send(400, "text/plain", "no data");
        return;
    }
    AppConfig next;
    String error;
    if (!next.fromJson(server.arg("plain"), error)) {
        server.send(400, "text/plain", error);
        return;
    }
    if (next.wifiPass == HIDDEN) next.wifiPass = cfg->wifiPass;
    if (next.skToken == HIDDEN) next.skToken = cfg->skToken;
    if (!saveConfig(next.toJson())) {
        server.send(500, "text/plain", "could not write the configuration");
        return;
    }
    server.send(200, "application/json", "{\"ok\":true}");
    scheduleRestart(); // pages are built once at start
}

static void handleState() {
    JsonDocument doc;
    pm->fillState(doc);
    JsonObject wifi = doc["wifi"].to<JsonObject>();
    wifi["connected"] = pm->status.wifiClientConnected;
    wifi["ssid"] = pm->status.wifiClientSSID;
    wifi["ip"] = pm->status.wifiClientIp;
    wifi["ap"] = pm->status.wifiApOn;
    wifi["rssi"] = systemInfo.rssi;
    JsonObject jsk = doc["sk"].to<JsonObject>();
    jsk["connected"] = sk->connected();
    jsk["server"] = sk->server();
    jsk["state"] = sk->stateText();
    jsk["access"] = SkAuth::stateKey();
    jsk["token"] = SkAuth::token().length() > 0;
    jsk["rx"] = pm->store.rxMessages;
    JsonObject sys = doc["sys"].to<JsonObject>();
    sys["version"] = FW_VERSION;
    sys["uptime"] = millis() / 1000;
    sys["heap"] = systemInfo.freeHeap;
    // clocks in UTC seconds (0 = not set): system clock (NTP or board RTC), board RTC, Signal K
    time_t clk = time(nullptr);
    sys["clock"] = clk > BoardRtc::PLAUSIBLE ? (long long)clk : 0;
    sys["rtc"] = (long long)BoardRtc::read();
    sys["rtcCtrl"] = BoardRtc::control1();
    sys["skTime"] = (long long)pm->store.utcNow(millis());
#ifndef HW_OBP40
    JsonObject light = doc["light"].to<JsonObject>();
    light["on"] = Light::on();
    light["level"] = Light::level();
    light["levels"] = Light::LEVELS;
#endif
    if (Anchor::local().used || Anchor::signalk().used) {
        JsonObject a = doc["anchor"].to<JsonObject>();
        a["sounding"] = Anchor::sounding();
        auto watch = [](JsonObject o, const Anchor::Watch &w) {
            o["set"] = w.set;
            o["state"] = Anchor::stateName(w.state);
            if (!isnan(w.radius)) o["radius"] = w.radius;
            if (!isnan(w.dist)) o["dist"] = w.dist;
            o["max"] = w.maxDist;
            if (w.set) {
                o["lat"] = w.lat;
                o["lon"] = w.lon;
            }
        };
        if (Anchor::local().used) watch(a["local"].to<JsonObject>(), Anchor::local());
        if (Anchor::signalk().used) {
            JsonObject s = a["signalk"].to<JsonObject>();
            watch(s, Anchor::signalk());
            s["nextRadius"] = Anchor::skRadius();
            s["cmd"] = Anchor::skStatus();
        }
    }
    sys["battery"] = systemInfo.boardBattery;
    if (isnan(systemInfo.boardTemp)) {
        sys["temp"] = nullptr;
        sys["hum"] = nullptr;
    } else {
        sys["temp"] = systemInfo.boardTemp;
        sys["hum"] = systemInfo.boardHum;
    }
    sendJson(doc);
}

static void handleButton() {
    String b = server.arg("b");
    bool isLong = server.arg("long") == "1";
    if (b == "key") pm->button(isLong ? BTN_KEY_LONG : BTN_KEY_SHORT);
    else if (b == "boot") pm->button(isLong ? BTN_BOOT_LONG : BTN_BOOT_SHORT);
    else {
        server.send(400, "text/plain", "unknown button");
        return;
    }
    server.send(200, "text/plain", "ok");
}

// display light: on=0/1/toggle, step=-1/+1, level=1..LEVELS
static void handleLight() {
    if (server.hasArg("on")) {
        String v = server.arg("on");
        if (v == "toggle") Light::toggle();
        else Light::set(v == "1", Light::level());
    }
    if (server.hasArg("level")) Light::set(Light::on(), server.arg("level").toInt());
    if (server.hasArg("step")) Light::step(server.arg("step").toInt());
    pm->redraw();
    server.send(200, "text/plain", "ok");
}

// anchor watch: cmd=drop|raise|ack, radius=metres, step=-1/+1
// src=sk: drop/raise/step go to the Signal K plugin instead of the local watch
static void handleAnchor() {
    if (!Anchor::local().used && !Anchor::signalk().used) {
        server.send(400, "text/plain", "no anchor page configured");
        return;
    }
    String cmd = server.arg("cmd");
    if (server.arg("src") == "sk") {
        if (!Anchor::signalk().used) {
            server.send(400, "text/plain", "page AnchorSignalK not configured");
            return;
        }
        if (cmd == "drop") Anchor::skDrop();
        else if (cmd == "raise") Anchor::skRaise();
        else if (cmd == "ack") Anchor::acknowledge();
        if (server.hasArg("step")) Anchor::skStepRadius(server.arg("step").toInt());
        pm->redraw();
        server.send(200, "text/plain", "ok");
        return;
    }
    if (cmd == "drop") {
        if (!Anchor::boat().valid) {
            server.send(409, "text/plain", "no position");
            return;
        }
        Anchor::drop();
    } else if (cmd == "raise") {
        Anchor::raise();
    } else if (cmd == "ack") {
        Anchor::acknowledge();
    }
    if (server.hasArg("radius")) Anchor::setRadius(server.arg("radius").toFloat());
    if (server.hasArg("step")) Anchor::stepRadius(server.arg("step").toInt());
    pm->redraw();
    server.send(200, "text/plain", "ok");
}

// current display content as 1 bit BMP
static void handleScreen() {
    const int w = GxEPD_WIDTH, h = GxEPD_HEIGHT;
    const int rowBytes = ((w + 31) / 32) * 4; // rows are padded to 4 bytes
    const int headerSize = 62;
    const int size = headerSize + rowBytes * h;
    uint8_t *bmp = (uint8_t *)malloc(size);
    if (bmp == nullptr) {
        server.send(500, "text/plain", "out of memory");
        return;
    }
    memset(bmp, 0, size);
    auto put32 = [bmp](int pos, uint32_t v) {
        bmp[pos] = v & 0xFF;
        bmp[pos + 1] = (v >> 8) & 0xFF;
        bmp[pos + 2] = (v >> 16) & 0xFF;
        bmp[pos + 3] = (v >> 24) & 0xFF;
    };
    bmp[0] = 'B';
    bmp[1] = 'M';
    put32(2, size);
    put32(10, headerSize);
    put32(14, 40);          // BITMAPINFOHEADER
    put32(18, w);
    put32(22, h);
    bmp[26] = 1;            // planes
    bmp[28] = 1;            // bits per pixel
    put32(34, rowBytes * h);
    put32(38, 2835);
    put32(42, 2835);
    put32(46, 2);           // palette: 0 = black, 1 = white
    bmp[58] = bmp[59] = bmp[60] = 0xFF;
    ObpDisplay &d = getdisplay();
    for (int y = 0; y < h; y++) {
        uint8_t *row = bmp + headerSize + (h - 1 - y) * rowBytes; // BMP stores the bottom row first
        for (int x = 0; x < w; x++) {
            if (d.getPixel(x, y)) row[x >> 3] |= 0x80 >> (x & 7); // getPixel follows the display rotation
        }
    }
    server.sendHeader("Cache-Control", "no-store");
    server.send_P(200, "image/bmp", (const char *)bmp, size);
    free(bmp);
}

void begin(AppConfig &c, PageManager &p, SkClient &s, SaveFunction save) {
    cfg = &c;
    pm = &p;
    sk = &s;
    saveConfig = save;
    restartAt = 0;

    server.on("/", HTTP_GET, []() { server.send_P(200, "text/html", INDEX_HTML); });
    server.on("/api/config", HTTP_GET, handleConfigGet);
    server.on("/api/config", HTTP_POST, handleConfigPost);
    server.on("/api/meta", HTTP_GET, []() { server.send(200, "application/json", pm->metaJson()); });
    server.on("/api/state", HTTP_GET, handleState);
    server.on("/api/button", HTTP_POST, handleButton);
    server.on("/api/light", HTTP_POST, handleLight);
    server.on("/api/anchor", HTTP_POST, handleAnchor);
    server.on("/api/skaccess", HTTP_POST, []() { // ask the Signal K server for a token
        SkAuth::request();
        server.send(200, "text/plain", "ok");
    });
    server.on("/api/page", HTTP_POST, []() {
        pm->gotoPage(server.arg("n").toInt());
        server.send(200, "text/plain", "ok");
    });
    server.on("/api/softkey", HTTP_POST, []() { server.send(200, "text/plain", pm->sendSoftkey(server.arg("k").toInt())); });
    server.on("/screen.bmp", HTTP_GET, handleScreen);
    server.on("/api/log", HTTP_GET, []() { server.send(200, "text/plain; charset=utf-8", logBook.text()); });
    server.on("/log", HTTP_GET, []() { server.send_P(200, "text/html", LOG_HTML); });
    server.on("/api/beep", HTTP_POST, []() {
        buzzer(2500, 150);
        server.send(200, "text/plain", "ok");
    });
    server.on("/api/restart", HTTP_POST, []() {
        server.send(200, "text/plain", "ok");
        scheduleRestart();
    });
    server.on("/api/factory", HTTP_POST, []() {
        saveConfig(String());
        server.send(200, "text/plain", "ok");
        scheduleRestart();
    });
    // firmware update: upload of the firmware.bin built by PlatformIO
    server.on("/update", HTTP_POST, []() {
        server.sendHeader("Connection", "close");
        server.send(200, "text/html", Update.hasError()
            ? "<meta charset=utf-8>Update fehlgeschlagen. <a href=/>zur&uuml;ck</a>"
            : "<meta charset=utf-8>Update &uuml;bernommen, Neustart ...<script>setTimeout(function(){location='/'},10000)</script>");
        scheduleRestart();
    }, []() {
        HTTPUpload &upload = server.upload();
        if (upload.status == UPLOAD_FILE_START) {
            logBook.println("firmware upload: " + upload.filename);
            if (!Update.begin(UPDATE_SIZE_UNKNOWN)) Update.printError(logBook);
        } else if (upload.status == UPLOAD_FILE_WRITE) {
            if (Update.write(upload.buf, upload.currentSize) != upload.currentSize) Update.printError(logBook);
        } else if (upload.status == UPLOAD_FILE_END) {
            if (!Update.end(true)) Update.printError(logBook);
            else logBook.printf("firmware upload complete, %u bytes\n", (unsigned)upload.totalSize);
        }
    });
    server.onNotFound([]() { server.send(404, "text/plain", "not found"); });
    server.begin();
}

void loop() {
    server.handleClient();
}

} // namespace WebUI
