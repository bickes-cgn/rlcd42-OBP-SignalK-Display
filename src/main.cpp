// Signal K display for the Waveshare ESP32-S3-RLCD-4.2
// Shows the page layouts of the OBP60 (Open Boat Projects) with data from a
// Signal K server that is reached over WiFi.
#include <Arduino.h>
#include <WiFi.h>
#include <ESPmDNS.h>
#include <LittleFS.h>
#include <Preferences.h>
#include <Wire.h>
#include <ArduinoOTA.h>
#include "Board.h"
#include "AppConfig.h"
#include "PageManager.h"
#include "RlcdPanel.h"
#include "Buttons.h"
#include "SkClient.h"
#include "WebUI.h"
#include "Audio.h"
#include "Light.h"
#include "Anchor.h"

// drawing a page needs far more stack than the 8 kB of the default loop task
SET_LOOP_TASK_STACK_SIZE(32 * 1024);

static const char *CONFIG_FILE = "/config.json";

static AppConfig cfg;
static PageManager *pm = nullptr; // created in setup(): nothing touches the hardware during static initialisation
static RlcdPanel panel;
static Buttons buttons;
static SkClient signalk;
static Preferences prefs;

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
        Serial.println("LittleFS not available, using defaults");
        return;
    }
    File f = LittleFS.open(CONFIG_FILE, "r");
    if (!f) return;
    String json = f.readString();
    f.close();
    String error;
    if (!cfg.fromJson(json, error)) {
        Serial.println("config.json ignored: " + error);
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
    staConfigured = cfg.wifiSsid.length() > 0;
    apOn = false;
    staPaused = false;
    everConnected = false;
    autoSystemPage = false;
    if (staConfigured) {
        WiFi.mode(WIFI_STA);
        WiFi.setAutoReconnect(true);
        WiFi.begin(cfg.wifiSsid.c_str(), cfg.wifiPass.c_str());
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
            WiFi.begin(cfg.wifiSsid.c_str(), cfg.wifiPass.c_str());
            staPaused = false;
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
    st.wifiClientSSID = cfg.wifiSsid;
    st.wifiClientIp = connected ? WiFi.localIP().toString() : String();
    st.skConnected = signalk.connected();
    st.skServer = signalk.server();
    systemInfo.rssi = connected ? WiFi.RSSI() : 0;
    systemInfo.freeHeap = ESP.getFreeHeap();
    systemInfo.skState = signalk.stateText();
}

// -------------------------------------------------------------------- OTA --
// Update over WiFi from PlatformIO: pio run -e rlcd42-ota -t upload
// (password = password of the device's own access point)
static void startOta() {
    ArduinoOTA.setHostname(cfg.hostname.c_str());
    ArduinoOTA.setPassword(cfg.apPass.c_str());
    ArduinoOTA.onStart([]() {
        ObpDisplay &d = getdisplay();
        d.fillScreen(GxEPD_WHITE);
        d.setTextColor(GxEPD_BLACK);
        d.setFont(&Ubuntu_Bold20pt8b);
        drawTextCenter(200, 140, "Update ...");
        d.setFont(&Ubuntu_Bold8pt8b);
        drawTextCenter(200, 180, "do not switch off");
        d.nextPage();
    });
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
    // 18650 cell: 1:3 divider at the ADC pin
    uint32_t mv = 0;
    for (int i = 0; i < 8; i++) mv += analogReadMilliVolts(BATTERY_ADC_PIN);
    systemInfo.boardBattery = (mv / 8) * 3 / 1000.0f;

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
static void bootScreen(const String &line) {
    ObpDisplay &d = getdisplay();
    d.fillScreen(GxEPD_WHITE);
    d.setTextColor(GxEPD_BLACK);
    d.setFont(&Ubuntu_Bold20pt8b);
    drawTextCenter(200, 110, "Signal K Display");
    d.setFont(&Ubuntu_Bold10pt8b);
    drawTextCenter(200, 160, String("RLCD42  v") + FW_VERSION);
    d.setFont(&Ubuntu_Bold8pt8b);
    drawTextCenter(200, 200, line);
    drawTextCenter(200, 270, "page layouts: Open Boat Projects OBP60");
    d.nextPage();
}

void setup() {
    Serial.begin(115200);

    bool panelOk = panel.begin();
    getdisplay().setFlush([](const uint8_t *frame, uint16_t, uint16_t) { panel.show(frame); });
    if (!panelOk) Serial.println("display: out of memory");

    loadConfig();
    if (cfg.setting("displayRotate") == "true") getdisplay().setRotation(2);
    bootScreen(cfg.wifiSsid.length() ? "WiFi: " + cfg.wifiSsid : "Setup WiFi: " + cfg.hostname + " / " + cfg.apPass);

    // page settings that the OBP60 keeps in its FRAM (last page, modes of some pages)
    prefs.begin("rlcd42", false);
    if (prefs.getBytesLength("fram") == FramStore::SIZE) prefs.getBytes("fram", fram.data, FramStore::SIZE);
    Light::begin(); // display light: last state from the FRAM data

    Wire.begin(I2C_SDA_PIN, I2C_SCL_PIN);
    Wire.beginTransmission(SHTC3_ADDR);
    hasShtc3 = Wire.endTransmission() == 0;
    analogSetPinAttenuation(BATTERY_ADC_PIN, ADC_11db);
    readBoardSensors();

    // speaker: the OBP60 page code and the buttons call buzzer()
    if (Audio::begin(cfg.setting("buzzerPower").toInt())) {
        buzzerHook = [](uint frequency, uint duration) { Audio::tone(frequency, duration); };
    }

    pm = new PageManager(cfg);
    startWifi();
    pm->begin();
    signalk.begin(cfg, pm->store);
    // commands of the anchor page to the Signal K plugin go through the Signal K task
    Anchor::setSkSender([](const String &path, const String &body) { return signalk.post(path, body); },
                        []() { return signalk.commandStatus(); });
    signalk.startTask();
    WebUI::begin(cfg, *pm, signalk, saveConfig);
    startOta();
    buttons.begin();

    wifiHousekeeping(millis());
    // without WiFi settings the system page tells how to reach the setup page
    if (!staConfigured) pm->showSystemPage(true);
    delay(1500); // keep the boot screen readable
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
    }
    if (now - lastSensors >= 10000) {
        lastSensors = now;
        readBoardSensors();
    }

    pm->loop();

    if (now - lastPersist >= 5000) {
        lastPersist = now;
        if (fram.dirty) {
            fram.dirty = false;
            prefs.putBytes("fram", fram.data, FramStore::SIZE);
        }
    }
    if (WebUI::restartDue()) {
        delay(200);
        ESP.restart();
    }
    delay(2);
}
