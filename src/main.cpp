// Signal K display for the Waveshare ESP32-S3-RLCD-4.2
// Shows the page layouts of the OBP60 (Open Boat Projects) with data from a
// Signal K server that is reached over WiFi.
#include "LogBuffer.h"
#include <Arduino.h>
#include <WiFi.h>
#include <ESPmDNS.h>
#include <LittleFS.h>
#include <Preferences.h>
#include <Wire.h>
#include <ArduinoOTA.h>
#include <esp_system.h>
#include "Board.h"
#include "AppConfig.h"
#include "PageManager.h"
#ifdef HW_OBP40
#include "EpdPanel.h"
#else
#include "RlcdPanel.h"
#endif
#include "Buttons.h"
#include "SkClient.h"
#include "SkAuth.h"
#include "WebUI.h"
#include "Audio.h"
#include "Light.h"
#include "Anchor.h"
#include "MapView.h"
#include "Ais.h"
#include "Tides.h"
#include "Weather.h"
#include "BoardRtc.h"
#include "SkBrowser.h"
#include <esp_sntp.h>
#ifdef HW_OBP40
#include <esp_ota_ops.h>

// second image descriptor behind the one of the IDF: the update page of the OBP60/OBP40
// firmware (esp32-nmea2000) only takes files that have it (name and version of the firmware)
extern "C" __attribute__((used, section(".rodata_custom_desc"))) const esp_app_desc_t obpAppDesc = {
    ESP_APP_DESC_MAGIC_WORD, 1, {0, 0}, FW_VERSION, "obp40_signalk", "00:00:00", "2026-12-29", "4.4", {}, {}};

// way back without a cable: boot the firmware in the other app partition again. Returns only
// if there is no usable firmware there.
static void bootPreviousFirmware() {
    const esp_partition_t *other = esp_ota_get_next_update_partition(nullptr);
    if (other && esp_ota_set_boot_partition(other) == ESP_OK) ESP.restart();
    logBook.println("no previous firmware");
}
#endif

// drawing a page needs far more stack than the 8 kB of the default loop task
SET_LOOP_TASK_STACK_SIZE(32 * 1024);

static const char *CONFIG_FILE = "/config.json";

static AppConfig cfg;
static PageManager *pm = nullptr; // created in setup(): nothing touches the hardware during static initialisation
#ifdef HW_OBP40
static EpdPanel panel;
#else
static RlcdPanel panel;
#endif
static Buttons buttons;
static SkClient signalk;
static Preferences prefs;
static void saveFram();
static volatile bool ntpSynced = false; // set by SNTP, handled in loop()
static bool ntpEver = false;            // internet time since the start

static bool staConfigured = false;
static bool apOn = false;
static unsigned long apSince = 0;
static unsigned long lastConnected = 0;
static unsigned long lastApClient = 0;
static bool staPaused = false;      // search for the boat network paused while the AP is in use
static bool everConnected = false;
static bool autoSystemPage = false; // system page opened by the WiFi logic
static bool hasShtc3 = false;

// ---------------------------------------------------------------- storage --
static void loadConfig() {
    if (!LittleFS.begin(true)) { // true: format the file system on first start
        logBook.println("LittleFS not available, using defaults");
        return;
    }
    File f = LittleFS.open(CONFIG_FILE, "r");
    if (!f) return;
    String json = f.readString();
    f.close();
    String error;
    if (!cfg.fromJson(json, error)) {
        logBook.println("config.json ignored: " + error);
        cfg.setDefaults();
    }
}

static bool saveConfig(const String &json) {
    if (json.length() == 0) {
        LittleFS.remove(CONFIG_FILE); // factory reset
        return true;
    }
    File f = LittleFS.open("/config.tmp", "w");
    if (!f) return false;
    size_t written = f.print(json);
    f.close();
    if (written != json.length()) {
        LittleFS.remove("/config.tmp");
        return false;
    }
    LittleFS.remove(CONFIG_FILE);
    return LittleFS.rename("/config.tmp", CONFIG_FILE);
}

// ------------------------------------------------------------------- WiFi --
// Built-in boat network (src/wifi_secrets.h, not in git): used when the configuration has no
// WiFi, and tried in turn with the configured one while neither connects (every 20 s).
#if __has_include("wifi_secrets.h")
#include "wifi_secrets.h"
#endif
#ifndef WIFI_BUILTIN_SSID
#define WIFI_BUILTIN_SSID ""
#define WIFI_BUILTIN_PASS ""
#endif
static const unsigned long WIFI_SWITCH_MS = 20000;
static bool useBuiltIn = false;
static unsigned long lastWifiTry = 0;

static void beginSta() {
    bool builtIn = useBuiltIn || cfg.wifiSsid.length() == 0;
    logBook.printf("WiFi: connecting to %s\n", builtIn ? WIFI_BUILTIN_SSID : cfg.wifiSsid.c_str());
    if (builtIn) WiFi.begin(WIFI_BUILTIN_SSID, WIFI_BUILTIN_PASS);
    else WiFi.begin(cfg.wifiSsid.c_str(), cfg.wifiPass.c_str());
    lastWifiTry = millis();
}

static void startAp() {
    if (apOn) return;
    WiFi.mode(staConfigured ? WIFI_AP_STA : WIFI_AP);
    WiFi.softAP(cfg.hostname.c_str(), cfg.apPass.c_str());
    apOn = true;
    apSince = millis();
}

static void stopAp() {
    if (!apOn) return;
    WiFi.softAPdisconnect(true);
    WiFi.mode(WIFI_STA);
    apOn = false;
}

static void startWifi() {
    WiFi.persistent(false);
    WiFi.setHostname(cfg.hostname.c_str());
    staConfigured = cfg.wifiSsid.length() > 0 || strlen(WIFI_BUILTIN_SSID) > 0;
    apOn = false;
    staPaused = false;
    everConnected = false;
    autoSystemPage = false;
    if (staConfigured) {
        WiFi.mode(WIFI_STA);
        WiFi.setAutoReconnect(true);
        beginSta();
    } else {
        startAp();
    }
    lastConnected = millis();
    lastApClient = millis();
    if (MDNS.begin(cfg.hostname.c_str())) MDNS.addService("http", "tcp", 80);
}

// The device's own access point is the way in when the boat network cannot be
// reached. It opens 15 s after the start (30 s after a lost connection) and
// the system page shows its name, password and address. While someone is
// logged in to it, the search for the boat network pauses: that search makes
// the radio hop channels, which throws the phone out of the access point.
// Once the boat network is back and nobody uses the access point, it closes.
static const unsigned long AP_AFTER_START_MS = 15000;
static const unsigned long AP_AFTER_LOSS_MS = 30000;
static const unsigned long AP_CLOSE_MS = 60000;
static const unsigned long STA_RESUME_MS = 10000;

static void wifiHousekeeping(unsigned long now) {
    bool connected = staConfigured && WiFi.status() == WL_CONNECTED;
    int apClients = apOn ? WiFi.softAPgetStationNum() : 0;
    if (apClients > 0) lastApClient = now;
    static bool wasConnected = false;
    if (connected != wasConnected) {
        wasConnected = connected;
        if (connected) logBook.printf("WiFi: connected, %s\n", WiFi.localIP().toString().c_str());
        else logBook.println("WiFi: not connected");
    }
    if (connected) {
        lastConnected = now;
        everConnected = true;
        if (autoSystemPage) {
            // the system page was opened because of the WiFi problem: back to the pages
            autoSystemPage = false;
            pm->showSystemPage(false);
        }
        if (apOn && apClients == 0 && now - apSince > AP_CLOSE_MS && now - lastApClient > AP_CLOSE_MS) stopAp();
    } else if (staConfigured) {
        unsigned long wait = everConnected ? AP_AFTER_LOSS_MS : AP_AFTER_START_MS;
        if (!apOn && now - lastConnected > wait) {
            startAp();
            if (!pm->systemPageShown()) {
                pm->showSystemPage(true);
                autoSystemPage = true;
            }
        }
        if (apOn && apClients > 0 && !staPaused) {
            WiFi.setAutoReconnect(false);
            WiFi.disconnect();
            staPaused = true;
        } else if (staPaused && apClients == 0 && now - lastApClient > STA_RESUME_MS) {
            WiFi.setAutoReconnect(true);
            beginSta();
            staPaused = false;
        } else if (!staPaused && cfg.wifiSsid.length() && strlen(WIFI_BUILTIN_SSID) &&
                   cfg.wifiSsid != WIFI_BUILTIN_SSID && now - lastWifiTry > WIFI_SWITCH_MS) {
            useBuiltIn = !useBuiltIn; // the other network
            WiFi.disconnect();
            beginSta();
        }
    }
    // the user closed the system page himself: do not take it away later
    if (autoSystemPage && !pm->systemPageShown()) autoSystemPage = false;
    GwApi::Status &st = pm->status;
    st.systemName = cfg.hostname;
    st.wifiApOn = apOn;
    st.wifiApPass = cfg.apPass;
    st.wifiApIp = apOn ? WiFi.softAPIP().toString() : String();
    st.wifiClientOn = staConfigured;
    st.wifiClientConnected = connected;
    st.wifiClientSSID = (useBuiltIn || cfg.wifiSsid.length() == 0) ? String(WIFI_BUILTIN_SSID) : cfg.wifiSsid;
    st.wifiClientIp = connected ? WiFi.localIP().toString() : String();
    st.skConnected = signalk.connected();
    st.skServer = signalk.server();
    systemInfo.rssi = connected ? WiFi.RSSI() : 0;
    systemInfo.freeHeap = ESP.getFreeHeap();
    systemInfo.skState = signalk.stateText();
    // changes of the Signal K connection and of the access request
    static String lastSk;
    String skNow = systemInfo.skState + "  " + st.skServer;
    if (SkAuth::stateKey()[0]) skNow += String("  access: ") + SkAuth::stateKey();
    if (skNow != lastSk) {
        lastSk = skNow;
        logBook.println("Signal K: " + skNow);
    }
}

// -------------------------------------------------------------------- OTA --
// Update over WiFi from PlatformIO: pio run -e rlcd42-ota -t upload
// (password = password of the device's own access point)
static void startOta() {
    ArduinoOTA.setHostname(cfg.hostname.c_str());
    ArduinoOTA.setPassword(cfg.apPass.c_str());
    ArduinoOTA.onStart([]() {
        logBook.println("update over WiFi (OTA)");
        ObpDisplay &d = getdisplay();
        d.fillScreen(GxEPD_WHITE);
        d.setTextColor(GxEPD_BLACK);
        d.setFont(&Ubuntu_Bold20pt8b);
        drawTextCenter(200, 140, "Update ...");
        d.setFont(&Ubuntu_Bold8pt8b);
        drawTextCenter(200, 180, "do not switch off");
        d.nextPage();
    });
    ArduinoOTA.onEnd([]() { saveFram(); });
    ArduinoOTA.onError([](ota_error_t) { pm->showSystemPage(false); });
    ArduinoOTA.begin();
}

// ---------------------------------------------------------- board sensors --
static bool shtc3Command(uint16_t cmd) {
    Wire.beginTransmission(SHTC3_ADDR);
    Wire.write((uint8_t)(cmd >> 8));
    Wire.write((uint8_t)(cmd & 0xFF));
    return Wire.endTransmission() == 0;
}

static void readBoardSensors() {
    // battery cell behind a divider at the ADC pin
    uint32_t mv = 0;
    for (int i = 0; i < 8; i++) mv += analogReadMilliVolts(BATTERY_ADC_PIN);
    systemInfo.boardBattery = (mv / 8) * BATTERY_DIVIDER / 1000.0f;
#ifdef HW_OBP40
    if (systemInfo.boardBattery > 4.5f) systemInfo.boardBattery = 0; // sensor not fitted
#endif

    // SHTC3 temperature / humidity sensor
    if (!hasShtc3) return;
    if (!shtc3Command(0x3517)) return;      // wake up
    delay(1);
    if (shtc3Command(0x7866)) {             // measure, temperature first
        delay(15);
        if (Wire.requestFrom((uint8_t)SHTC3_ADDR, (uint8_t)6) == 6) {
            uint8_t d[6];
            for (int i = 0; i < 6; i++) d[i] = Wire.read();
            uint16_t rawT = ((uint16_t)d[0] << 8) | d[1];
            uint16_t rawH = ((uint16_t)d[3] << 8) | d[4];
            systemInfo.boardTemp = -45.0f + 175.0f * rawT / 65536.0f;
            systemInfo.boardHum = 100.0f * rawH / 65536.0f;
        }
    }
    shtc3Command(0xB098);                   // sleep
}

// ------------------------------------------------------------------ setup --
// UTF-8 text for the display fonts: they hold Latin-1 0xA0..0xFF at 0x80..0xDF (ä, ö, ü, ß, °)
static String dispText(const String &utf8) {
    String out;
    for (size_t i = 0; i < utf8.length(); i++) {
        uint8_t c = utf8[i];
        if ((c == 0xC2 || c == 0xC3) && i + 1 < utf8.length()) {
            uint8_t latin1 = (uint8_t)utf8[++i] + (c == 0xC3 ? 0x40 : 0);
            if (latin1 >= 0xA0) out += (char)(latin1 - 0x20);
        } else if (c < 0x80) {
            out += (char)c;
        }
    }
    return out;
}

// boat position for the weather task: copied in loop(), 32-bit floats are read atomically
static volatile float boatLat = NAN, boatLon = NAN;
static bool boatPosition(double &lat, double &lon) {
    float la = boatLat, lo = boatLon;
    if (isnan(la) || isnan(lo)) return false;
    lat = la;
    lon = lo;
    return true;
}

// start screen with the key guide; it stays until any key is pressed (PageManager::holdStartScreen)
static void bootScreen(const String &line) {
    ObpDisplay &d = getdisplay();
    d.fillScreen(GxEPD_WHITE);
    d.setTextColor(GxEPD_BLACK);
    d.setFont(&Ubuntu_Bold16pt8b);
    drawTextCenter(200, 22, "Signal K Display");
    d.setFont(&Ubuntu_Bold8pt8b);
    drawTextCenter(200, 48, String(BOARD_NAME "  v") + FW_VERSION + "      " + line);
    d.drawFastHLine(8, 60, 384, GxEPD_BLACK);

    // key table: key | short press | long press
    d.setCursor(130, 80);
    d.print(dispText("kurz drücken"));
    d.setCursor(270, 80);
    d.print(dispText("lang drücken"));
    auto row = [&](int y, const char *key, const char *short1, const char *short2, const char *long1, const char *long2) {
        d.fillRoundRect(8, y - 15, 104, 28, 6, GxEPD_BLACK);
        d.setFont(&Ubuntu_Bold10pt8b);
        d.setTextColor(GxEPD_WHITE);
        drawTextCenter(60, y - 1, key);
        d.setFont(&Ubuntu_Bold8pt8b);
        d.setTextColor(GxEPD_BLACK);
        int y1 = short2[0] ? y - 4 : y + 5; // two lines are centred on the key
        d.setCursor(130, y1);
        d.print(dispText(short1));
        d.setCursor(270, y1);
        d.print(dispText(long1));
        if (short2[0]) {
            d.setCursor(130, y1 + 18);
            d.print(dispText(short2));
            d.setCursor(270, y1 + 18);
            d.print(dispText(long2));
        }
    };
#ifdef HW_OBP40
    row(106, "Drehrad", "Seite vor /", "zurück", "", "");
    row(151, "MENU", "nächster", "Menüpunkt", "Systemseite", "");
    d.setCursor(270, 101);
    d.print(dispText("drücken:"));
    d.setCursor(270, 119);
    d.print(dispText("auslösen"));
#else
    row(106, "Rechts", "nächste Seite", "", "Systemseite", "");
    row(151, "Links", "nächster", "Menüpunkt", "Menüpunkt", "auslösen");
#endif
    // table lines: below the heading, between the keys, between the columns
    d.drawFastHLine(8, 86, 384, GxEPD_BLACK);
    d.drawFastHLine(8, 126, 384, GxEPD_BLACK);
    d.drawFastVLine(120, 60, 116, GxEPD_BLACK);
    d.drawFastVLine(260, 60, 116, GxEPD_BLACK);
    d.drawFastHLine(8, 176, 384, GxEPD_BLACK);

    // what a "Menüpunkt" is: a small copy of the footer with the middle one chosen
    d.setCursor(12, 196);
    d.print(dispText("Menüpunkte stehen in der Fußzeile, der"));
    d.setCursor(12, 214);
    d.print(dispText("gewählte ist schwarz hinterlegt:"));
    const char *labels[] = {"DROP", "R -", "R +"};
    const int x0 = 60, y0 = 222, w = 92, h = 20;
    d.drawFastHLine(x0, y0, 3 * w + 1, GxEPD_BLACK);
    d.drawFastVLine(x0, y0, h, GxEPD_BLACK);
    for (int i = 0; i < 3; i++) {
        int x = x0 + i * w;
        if (i == 1) d.fillRect(x + 1, y0, w - 1, h, GxEPD_BLACK);
        d.setTextColor(i == 1 ? GxEPD_WHITE : GxEPD_BLACK);
        drawTextCenter(x + w / 2, y0 + h / 2, labels[i]);
        d.drawFastVLine(x + w, y0, h, GxEPD_BLACK);
    }

    d.fillRect(0, 254, 400, 46, GxEPD_BLACK);
    d.setTextColor(GxEPD_WHITE);
    d.setFont(&Ubuntu_Bold10pt8b);
    drawTextCenter(200, 270, "Weiter mit beliebiger Taste");
    d.setFont(&Ubuntu_Bold8pt8b);
    drawTextCenter(200, 290, "Seitenlayouts: Open Boat Projects OBP60");
    d.setTextColor(GxEPD_BLACK);
    d.nextPage();
}

// page settings of the FRAM replacement (zoom, places, modes) into the flash
static void saveFram() {
    if (!fram.dirty) return;
    fram.dirty = false;
    prefs.putBytes("fram", fram.data, FramStore::SIZE);
}

// safe mode: after 3 crashes in a row (panic or watchdog) the device starts without the
// background downloads (map, tides, weather) and on the system page, so it stays reachable over
// WiFi for a new firmware or a changed configuration. The counter survives a crash reset
// (RTC memory) and is cleared after 2 minutes of running.
RTC_NOINIT_ATTR static uint32_t crashMagic, crashCount;
static bool safeMode = false;

static void checkCrashes() {
    esp_reset_reason_t r = esp_reset_reason();
    bool crash = r == ESP_RST_PANIC || r == ESP_RST_INT_WDT || r == ESP_RST_TASK_WDT || r == ESP_RST_WDT;
    if (crashMagic != 0x5AFE0042 || !crash) crashCount = 0;
    crashMagic = 0x5AFE0042;
    if (crash) crashCount++;
    safeMode = crashCount >= 3;
    if (crash) logBook.printf("restart after crash (reason %d), %u in a row%s\n", (int)r, (unsigned)crashCount,
                             safeMode ? ": safe mode" : "");
}

static const char *resetReason() {
    switch (esp_reset_reason()) {
    case ESP_RST_POWERON: return "power on";
    case ESP_RST_SW: return "restart";
    case ESP_RST_PANIC: return "crash";
    case ESP_RST_INT_WDT:
    case ESP_RST_TASK_WDT:
    case ESP_RST_WDT: return "watchdog";
    case ESP_RST_BROWNOUT: return "low voltage";
    default: return "other";
    }
}

void setup() {
    Serial.begin(115200);
    logBook.begin();
    logBook.printf("---- start, reason: %s\n", resetReason());
    checkCrashes();
    logBook.printf(BOARD_NAME " %s starting\n", FW_VERSION);
#ifdef HW_OBP40
    for (int pin : {SD_POWER_PIN, LED_PIN}) {
        pinMode(pin, OUTPUT);
        digitalWrite(pin, LOW);
    }
    // EXIT held while switching on (2 s), or a crash loop that safe mode did not stop
    pinMode(BTN_EXIT_PIN, INPUT_PULLUP);
    int held = 0;
    while (held < 200 && digitalRead(BTN_EXIT_PIN) == LOW) {
        delay(10);
        held++;
    }
    if (held >= 200 || crashCount >= 6) {
        crashCount = 0;
        bootPreviousFirmware();
    }
#endif

    bool panelOk = panel.begin();
    getdisplay().setFlush([](const uint8_t *frame, uint16_t, uint16_t) { panel.show(frame); });
    if (!panelOk) logBook.println("display: out of memory");

    loadConfig();
    if (cfg.setting("displayRotate") == "true") getdisplay().setRotation(2);
    if (cfg.setting("startWhite") == "true") {
        // stays until a key is pressed (holdStartScreen below): nothing that could burn in
        getdisplay().fillScreen(GxEPD_WHITE);
        getdisplay().nextPage();
    } else
    bootScreen(cfg.wifiSsid.length() ? "WiFi: " + cfg.wifiSsid : "Setup WiFi: " + cfg.hostname + " / " + cfg.apPass);

    // page settings that the OBP60 keeps in its FRAM (last page, modes of some pages)
    prefs.begin("rlcd42", false);
    if (prefs.getBytesLength("fram") == FramStore::SIZE) prefs.getBytes("fram", fram.data, FramStore::SIZE);
    Light::begin(); // display light: last state from the FRAM data

    Wire.begin(I2C_SDA_PIN, I2C_SCL_PIN);
    Wire.beginTransmission(SHTC3_ADDR);
    hasShtc3 = Wire.endTransmission() == 0;
    // clock from the board RTC until the network delivers a time
    BoardRtc::begin();
    analogSetPinAttenuation(BATTERY_ADC_PIN, ADC_11db);
    readBoardSensors();

    // speaker: the OBP60 page code and the buttons call buzzer()
    if (Audio::begin(cfg.setting("buzzerPower").toInt())) {
        buzzerHook = [](uint frequency, uint duration) { Audio::tone(frequency, duration); };
    }

    pm = new PageManager(cfg);
    startWifi();
    pm->begin();
    SkAuth::begin(cfg.hostname, cfg.skToken);
    signalk.begin(cfg, pm->store);
    // commands of the anchor page to the Signal K plugin go through the Signal K task
    Anchor::setSkSender([](const String &path, const String &body) { return signalk.post(path, body); },
                        []() { return signalk.commandStatus(); });
    signalk.startTask();
    // clock from the internet when the boat WiFi has it (GPS time from Signal K comes first)
    sntp_set_time_sync_notification_cb([](struct timeval *) { ntpSynced = true; });
    configTime(0, 0, "pool.ntp.org", "time.cloudflare.com");
    // tides: only when the page is in use
    if (!safeMode) {
        for (const auto &p : cfg.pages) {
            if (p.type == "SelectValue") {
                SkBrowser::begin([]() { return signalk.server(); }, SkAuth::token, cfg.setting("useSimuData") == "true");
                break;
            }
        }
        for (const auto &p : cfg.pages) {
            if (p.type == "Tides") {
                Tides::begin(cfg.setting("tidePlaces"), []() { return signalk.server(); }, SkAuth::token,
                             []() { return pm->store.utcNow(millis()); });
                break;
            }
        }
        for (const auto &p : cfg.pages) {
            if (p.type == "Map" || p.type == "AnchorMap") {
                Ais::begin([]() { return signalk.server(); }, SkAuth::token);
                MapView::begin(cfg.setting("mapServer"), cfg.setting("mapType").toInt(), cfg.setting("mapDither").toInt());
                break;
            }
        }
        for (const auto &p : cfg.pages) {
            if (p.type == "Forecast") {
                Weather::begin(cfg.setting("weatherPlaces"), boatPosition, []() { return pm->store.utcNow(millis()); });
                break;
            }
        }
    }
    WebUI::begin(cfg, *pm, signalk, saveConfig);
    startOta();
    buttons.begin();

    wifiHousekeeping(millis());
    // without WiFi settings the system page tells how to reach the setup page
    if (!staConfigured) pm->showSystemPage(true);
    if (safeMode) pm->showSystemPage(true); // no user page that might crash again
    else pm->holdStartScreen();             // the start screen stays until a key is pressed
}

// keeps the network time in the board RTC: internet time (NTP, about hourly) first; without
// internet the time of Signal K (navigation.datetime, GPS) every 10 minutes, if plausible
static void keepTime(unsigned long now) {
    static unsigned long lastSk = 0;
    if (ntpSynced) {
        ntpSynced = false;
        ntpEver = true;
        BoardRtc::write(time(nullptr));
        return;
    }
    if (ntpEver || (lastSk && now - lastSk < 600000)) return;
    double sk = pm->store.utcNow(now);
    if (sk < BoardRtc::PLAUSIBLE) return;
    lastSk = now;
    if (time(nullptr) < BoardRtc::PLAUSIBLE) { // system clock not set yet (no RTC, no NTP)
        struct timeval tv = {(time_t)sk, 0};
        settimeofday(&tv, nullptr);
    }
    BoardRtc::write((time_t)sk);
}

void loop() {
    static unsigned long lastSecond = 0, lastSensors = 0, lastPersist = 0;
    unsigned long now = millis();

    WebUI::loop();
    ArduinoOTA.handle();

    ButtonEvent ev;
    while (buttons.read(ev)) pm->button(ev);

    if (now - lastSecond >= 1000) {
        lastSecond = now;
        wifiHousekeeping(now);
        if (now > 120000) crashCount = 0; // running long enough: not a crash loop
        double la, lo;
        if (pm->position(la, lo)) {
            boatLat = la;
            boatLon = lo;
        }
        keepTime(now);
    }
    if (now - lastSensors >= 10000) {
        lastSensors = now;
        readBoardSensors();
    }

    pm->loop();

    if (now - lastPersist >= 5000) {
        lastPersist = now;
        saveFram();
    }
    // token from an approved access request; not over a configuration that was just stored
    String newToken;
    if (!WebUI::restartPending() && SkAuth::unsavedToken(newToken)) {
        cfg.skToken = newToken;
        if (saveConfig(cfg.toJson())) SkAuth::tokenSaved();
        else SkAuth::saveFailed();
    }
    if (WebUI::restartDue()) {
        saveFram(); // zoom, places, last page: not lost by a restart within 5 s
        delay(200);
        ESP.restart();
    }
    delay(2);
}
