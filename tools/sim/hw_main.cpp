// PC test of the hardware part of the firmware (main.cpp, web handlers, display
// driver, Signal K client) against stand-ins of the ESP32 API.
// usage: hwtest <outdir>
#include <Arduino.h>
#include <fstream>
#include <string>
#include <WiFi.h>
#include <ESPmDNS.h>
#include <LittleFS.h>
#include <Wire.h>
#include <SPI.h>
#include <Update.h>
#include <WebServer.h>
#include <WebSocketsClient.h>
#include <ArduinoOTA.h>
#include "Audio.h"
#include "OBP60Extensions.h"

WiFiClass WiFi;
MDNSResponder MDNS;
StubFs LittleFS;
TwoWire Wire;
SPIClass SPI;
UpdateClass Update;
ArduinoOTAClass ArduinoOTA;
EspClass2 ESP;

static unsigned long fakeMillis = 5;
unsigned long millis() { return fakeMillis; }
unsigned long micros() { return fakeMillis * 1000UL; }
void delay(unsigned long ms) { fakeMillis += ms; }
void yield() {}
void pinMode(uint8_t, uint8_t) {}
void digitalWrite(uint8_t, uint8_t) {}
int digitalRead(uint8_t) { return HIGH; }

static int failures = 0;
#define CHECK(cond, text) do { if (cond) printf("ok    %s\n", text); else { printf("FAIL  %s\n", text); failures++; } } while (0)

static void save(const std::string &name, const std::string &data) {
    std::ofstream(name, std::ios::binary) << data;
}

// decode the bytes sent to the panel with the layout documented for the ST7305
// reference driver and compare with the frame buffer
static bool panelMatchesFrame() {
    if (SPI.last.size() != 15000) return false;
    const uint8_t *frame = getdisplay().getBuffer();
    for (int y = 0; y < 300; y++) {
        for (int x = 0; x < 400; x++) {
            int col = 299 - y;                       // panel column
            int group = col / 12, byteInGroup = (col % 12) / 4, slot = col % 4;
            int index = (x / 2) * 75 + group * 3 + byteInGroup;
            int bit = (x & 1) ? 6 - 2 * slot : 7 - 2 * slot;
            bool panel = SPI.last[index] & (1 << bit);
            bool want = frame[y * 50 + x / 8] & (0x80 >> (x & 7));
            if (panel != want) return false;
        }
    }
    return true;
}

static void run(int ms) {
    for (int i = 0; i < ms; i += 50) {
        fakeMillis += 50;
        loop();
    }
}

int main(int argc, char **argv) {
    std::string out = argc > 1 ? argv[1] : ".";
    setup();
    WebServer &web = *WebServer::last();
    WebSocketsClient &ws = *WebSocketsClient::last();
    run(1200);
    CHECK(SPI.bytes > 15000, "display driver sends init sequence and a frame");
    CHECK(panelMatchesFrame(), "panel bytes decode back to the frame buffer");

    CHECK(web.request(HTTP_GET, "/") == 200 && web.body.find("RLCD42") != std::string::npos, "GET / delivers the web page");
    CHECK(web.request(HTTP_GET, "/screen.bmp") == 200 && web.body.size() == 62 + 52 * 300, "GET /screen.bmp");
    save(out + "/first_start.bmp", web.body);
    CHECK(web.request(HTTP_GET, "/api/meta") == 200, "GET /api/meta");
    save(out + "/meta.json", web.body);
    CHECK(web.request(HTTP_GET, "/api/config") == 200, "GET /api/config");
    std::string config = web.body;

    // configure WiFi and one more page, as the web page would do
    size_t pos = config.find("\"ssid\":\"\"");
    CHECK(pos != std::string::npos, "default config has no WiFi");
    config.replace(pos, 9, "\"ssid\":\"Alauna\"");
    pos = config.find("\"pass\":\"\"");
    config.replace(pos, 9, "\"pass\":\"geheim123\"");
    pos = config.find("\"pages\":[");
    config.insert(pos + 9, "{\"type\":\"Fluid\",\"values\":[\"xdrFuel\"],\"options\":{\"fluid\":\"1\"}},");
    CHECK(web.request(HTTP_POST, "/api/config", {{"plain", config}}) == 200, "POST /api/config accepted");
    CHECK(LittleFS.files.count("/config.json") == 1, "config.json written");
    CHECK(web.request(HTTP_POST, "/api/config", {{"plain", "{\"pages\":"}}) == 400, "broken JSON rejected");
    run(1500);
    CHECK(ESP.restarted, "device restarts after saving");

    // "restart": run setup again with the stored configuration
    ESP.restarted = false;
    setup();
    run(1200);
    web.request(HTTP_GET, "/api/config");
    save(out + "/config.json", web.body);
    CHECK(web.body.find("\"ssid\":\"Alauna\"") != std::string::npos, "WiFi name kept");
    CHECK(web.body.find("geheim123") == std::string::npos && web.body.find("********") != std::string::npos, "WiFi password is not sent back");
    CHECK(LittleFS.files["/config.json"].find("geheim123") != std::string::npos, "WiFi password stored on the device");
    CHECK(web.body.find("\"type\":\"Fluid\"") != std::string::npos, "added page kept");
    // saving again with the masked password must keep the real one
    web.request(HTTP_POST, "/api/config", {{"plain", web.body}});
    CHECK(LittleFS.files["/config.json"].find("geheim123") != std::string::npos, "masked password keeps the stored one");
    run(1500);
    ESP.restarted = false;
    setup();
    run(1200);

    // Signal K connection (the task function is not running here, so drive the client by hand)
    CHECK((bool)ws.event == false, "no connection attempt before the task runs");
    extern void hwTestSignalkLoop();
    hwTestSignalkLoop();
    CHECK((bool)ws.event && ws.url.indexOf("/signalk/v1/stream?subscribe=none") == 0, "websocket opened on the stream API");
    ws.event(WStype_CONNECTED, nullptr, 0);
    CHECK(ws.sent.indexOf("\"context\":\"vessels.self\"") > 0 && ws.sent.indexOf("navigation.speedOverGround") > 0, "subscription sent after connect");
    const char *delta = "{\"updates\":[{\"values\":[{\"path\":\"navigation.speedOverGround\",\"value\":3.2},"
                        "{\"path\":\"tanks.fuel.0.currentLevel\",\"value\":0.55},"
                        "{\"path\":\"navigation.datetime\",\"value\":\"2026-07-14T10:16:03.000Z\"}]}]}";
    ws.event(WStype_TEXT, (uint8_t *)delta, strlen(delta));
    run(1200);
    web.request(HTTP_GET, "/api/state");
    save(out + "/state.json", web.body);
    CHECK(web.body.find("{\"name\":\"SOG\",\"valid\":true,\"text\":\"6.22\",\"unit\":\"kn\"}") != std::string::npos, "SOG 3.2 m/s arrives as 6.22 kn");
    CHECK(web.body.find("\"page\":0") != std::string::npos, "page 1 shown");
    web.request(HTTP_POST, "/api/button", {{"b", "key"}, {"long", "0"}});
    run(100);
    web.request(HTTP_GET, "/api/state");
    CHECK(web.body.find("\"page\":1") != std::string::npos, "button KEY switches to page 2");
    web.request(HTTP_POST, "/api/page", {{"n", "0"}});
    run(1100);
    web.request(HTTP_GET, "/api/state");
    CHECK(web.body.find("{\"name\":\"xdrFuel\",\"valid\":true,\"text\":\"55.0\",\"unit\":\"%\"}") != std::string::npos, "tank level ratio 0.55 shown as 55 %");
    web.request(HTTP_GET, "/screen.bmp");
    save(out + "/fluid_page.bmp", web.body);
    CHECK(panelMatchesFrame(), "panel bytes still match after page change");
    ws.event(WStype_DISCONNECTED, nullptr, 0);
    run(1200);
    web.request(HTTP_GET, "/api/state");
    CHECK(web.body.find("{\"name\":\"SOG\",\"valid\":false}") != std::string::npos, "values invalid after disconnect");
    // boat network not reachable at start: own access point + system page
    WiFi.st = WL_DISCONNECTED;
    WiFi.apActive = false; // a real restart switches the radio off
    setup();
    run(10000);
    CHECK(!WiFi.apActive, "no access point in the first seconds (boat network may still come)");
    run(6000);
    web.request(HTTP_GET, "/api/state");
    CHECK(WiFi.apActive && web.body.find("\"ap\":true") != std::string::npos, "access point open 15 s after start without boat network");
    CHECK(web.body.find("\"system\":true") != std::string::npos, "system page with the access data shown");
    WiFi.stations = 1;
    run(1500);
    CHECK(!WiFi.autoReconnect, "search for the boat network paused while a phone uses the access point");
    run(60000);
    CHECK(WiFi.apActive, "access point stays open while it is in use");
    int beginsBefore = WiFi.begins;
    WiFi.stations = 0;
    run(12000);
    CHECK(WiFi.autoReconnect && WiFi.begins > beginsBefore, "search resumes 10 s after the phone has left");
    WiFi.st = WL_CONNECTED;
    run(1500);
    web.request(HTTP_GET, "/api/state");
    CHECK(web.body.find("\"system\":false") != std::string::npos, "back to the pages once the boat network is there");
    run(62000);
    CHECK(!WiFi.apActive, "access point closes 60 s after the last use");
    WiFi.st = WL_DISCONNECTED;
    run(20000);
    CHECK(!WiFi.apActive, "after a loss the access point waits 30 s");
    run(12000);
    CHECK(WiFi.apActive, "access point open 30 s after losing the boat network");

    // speaker and OTA
    CHECK(ArduinoOTA.started && ArduinoOTA.password == "rlcd4242", "OTA update enabled, protected by the access point password");
    Audio::played.clear();
    web.request(HTTP_POST, "/api/button", {{"b", "key"}, {"long", "0"}});
    CHECK(Audio::played.size() == 1 && Audio::played[0].frequency == 2500, "key tone on a button press");
    Audio::played.clear();
    CHECK(web.request(HTTP_POST, "/api/beep") == 200 && Audio::played.size() == 1, "test tone from the web page");

    CHECK(web.request(HTTP_POST, "/api/factory") == 200 && LittleFS.files.count("/config.json") == 0, "factory reset deletes the configuration");
    printf("%s\n", failures ? "FAILED" : "all checks passed");
    return failures ? 1 : 0;
}
