// Port of OBP60Extensions.cpp for the Waveshare ESP32-S3-RLCD-4.2 / Signal K firmware.
// Original: esp32-nmea2000-obp60 (Open Boat Projects, Norbert Walter and contributors), GPL-2.0
// Changes: hardware functions of the OBP60 board removed or stubbed, status line and
// soft key footer adapted to Signal K and to the two buttons of the RLCD board.

#include "LogBuffer.h"
#include <Arduino.h>
#include "SunRise.h"      // Lib for sunrise and sunset calculation
#include "Pagedata.h"
#include "OBP60Hardware.h"
#include "OBP60Extensions.h"

// Character sets
#include "fonts/DSEG7Classic-BoldItalic10pt7b.h"
#include "fonts/DSEG7Classic-BoldItalic12pt7b.h"
#include "fonts/DSEG7Classic-BoldItalic16pt7b.h"
#include "fonts/DSEG7Classic-BoldItalic20pt7b.h"
#include "fonts/DSEG7Classic-BoldItalic26pt7b.h"
#include "fonts/DSEG7Classic-BoldItalic30pt7b.h"
#include "fonts/DSEG7Classic-BoldItalic42pt7b.h"
#include "fonts/DSEG7Classic-BoldItalic60pt7b.h"
#include "fonts/Ubuntu_Bold8pt8b.h"
#include "fonts/Ubuntu_Bold10pt8b.h"
#include "fonts/Ubuntu_Bold12pt8b.h"
#include "fonts/Ubuntu_Bold16pt8b.h"
#include "fonts/Ubuntu_Bold20pt8b.h"
#include "fonts/Ubuntu_Bold32pt8b.h"
#include "fonts/Atari16px8b.h" // Key label font
#include "fonts/IBM8x8px.h"

static ObpDisplay *displayInstance = nullptr;
ObpDisplay &getdisplay() {
    // created on first use: the frame buffer must not be allocated during static init
    if (displayInstance == nullptr) displayInstance = new ObpDisplay();
    return *displayInstance;
}

FramStore fram;
bool hasFRAM = true;
bool hasSDCard = false;

void GwLog::logDebug(int level, const char *fmt, ...) {
    if (level > logLevel) return;
    char buffer[200];
    va_list args;
    va_start(args, fmt);
    vsnprintf(buffer, sizeof(buffer), fmt, args);
    va_end(args);
    logBook.print(prefix);
    logBook.println(buffer);
}

Color colorMapping(const String &colorString){
    Color color = COLOR_RED;
    if (colorString == "Orange") { color = Color(255, 153, 0); }
    if (colorString == "Yellow") { color = Color(255, 255, 0); }
    if (colorString == "Green") { color = COLOR_GREEN; }
    if (colorString == "Blue") { color = COLOR_BLUE; }
    if (colorString == "Aqua") { color = Color(51, 102, 255); }
    if (colorString == "Violet") { color = Color(255, 0, 102); }
    if (colorString == "White") { color = COLOR_WHITE; }
    return color;
}

BacklightMode backlightMapping(const String &backlightString) {
    if (backlightString == "On") { return ON; }
    if (backlightString == "Control by Sun") { return SUN; }
    if (backlightString == "Control by Bus") { return BUS; }
    if (backlightString == "Control by Time") { return TIME; }
    if (backlightString == "Control by Key") { return KEY; }
    return OFF;
}

// The RLCD board has neither backlight, flash LED nor extension port.
// Tones go to the speaker of the board through a hook set by the firmware.
void (*buzzerHook)(uint frequency, uint duration) = nullptr;
void setBacklightLED(uint, const Color &) {}
void toggleBacklightLED(uint, const Color &) {}
void stepsBacklightLED(uint, const Color &) {}
void setFlashLED(bool) {}
void blinkingFlashLED() {}
void setBlinkingLED(bool) {}
void buzzer(uint frequency, uint duration) {
    if (buzzerHook) buzzerHook(frequency, duration);
}
void setBuzzerPower(uint) {}
void setPortPin(uint, bool) {}
void togglePortPin(uint) {}

String xdrDelete(String input){
    if(input.substring(0,3) == "xdr"){
        input = input.substring(3, input.length());
    }
    return input;
}

void fillPoly4(const std::vector<Point>& p4, uint16_t color) {
    getdisplay().fillTriangle(p4[0].x, p4[0].y, p4[1].x, p4[1].y, p4[2].x, p4[2].y, color);
    getdisplay().fillTriangle(p4[0].x, p4[0].y, p4[2].x, p4[2].y, p4[3].x, p4[3].y, color);
}

void drawPoly(const std::vector<Point>& points, uint16_t color) {
    size_t polysize = points.size();
    for (size_t i = 0; i < polysize - 1; i++) {
        getdisplay().drawLine(points[i].x, points[i].y, points[i+1].x, points[i+1].y, color);
    }
    // close path
    getdisplay().drawLine(points[polysize-1].x, points[polysize-1].y, points[0].x, points[0].y, color);
}

// Split string into words, whitespace separated
std::vector<String> split(const String &s) {
    std::vector<String> words;
    String word = "";
    for (size_t i = 0; i < s.length(); i++) {
        if (s[i] == ' ' || s[i] == '\t' || s[i] == '\r' || s[i] == '\n')  {
            if (word.length() > 0) {
                words.push_back(word);
                word = "";
            }
        } else {
             word += s[i];
        }
    }
    if (word.length() > 0) {
        words.push_back(word);
    }
    return words;
}

// Wordwrap single line, monospaced font
std::vector<String> wordwrap(String &line, uint16_t maxwidth) {
    std::vector<String> lines;
    std::vector<String> words = split(line);
    String currentLine = "";
    for (const auto& word : words) {
        if (currentLine.length() + word.length() + 1 > maxwidth) {
             if (currentLine.length() > 0) {
                  lines.push_back(currentLine);
                  currentLine = "";
             }
        }
        if (currentLine.length() > 0) {
            currentLine += " ";
        }
        currentLine += word;
    }
    if (currentLine.length() > 0) {
        lines.push_back(currentLine);
    }
    return lines;
}

// Draw centered text
//   bool dsegAdjust = false  - optional, for adjustment of DSEG italic font
// returns left <x> edge of printed string
int16_t drawTextCenter(int16_t cx, int16_t cy, String text, bool dsegAdjust) {
    int16_t x1, y1;
    uint16_t w, h;
    displayGetTextBounds(text, 0, 0, &x1, &y1, &w, &h, dsegAdjust);
    int16_t cursorX = cx - (x1 + static_cast<int16_t>(w / 2));
    int16_t cursorY = cy - (y1 + static_cast<int16_t>(h / 2));
    getdisplay().setCursor(cursorX, cursorY);
    getdisplay().print(text);

    return cursorX;
}

// Draw centered button with centered text
void drawButtonCenter(int16_t cx, int16_t cy, int8_t sx, int8_t sy, String text, uint16_t fg, uint16_t bg, bool inverted) {
    int16_t x1, y1;
    uint16_t w, h;
    displayGetTextBounds(text, 0, 0, &x1, &y1, &w, &h);
    int16_t cursorX = cx - (x1 + static_cast<int16_t>(w / 2));
    int16_t cursorY = cy - (y1 + static_cast<int16_t>(h / 2));
    //getdisplay().drawPixel(cx, cy, fg);                         // Debug pixel for center position
    if (inverted) {
        getdisplay().fillRoundRect(cx - sx / 2, cy - sy / 2, sx, sy, 5, fg); // Draw button
        getdisplay().setTextColor(bg);
        getdisplay().setCursor(cursorX, cursorY);                 // Set cursor to center
        getdisplay().print(text);                               // Draw text
     }
     else{
        getdisplay().drawRoundRect(cx - sx / 2, cy - sy / 2, sx, sy, 5, fg); // Draw button
        getdisplay().setTextColor(fg);
        getdisplay().setCursor(cursorX, cursorY);                 // Set cursor to center
        getdisplay().print(text);                               // Draw text
     }
}

// Draw right aligned text
//   int16_t x                - upper right x position for text to start printing
//   int16_t y                - upper right y position for text to start printing
//   const String& text       - text to be printed
//   bool dsegAdjust = false  - optional, for adjustment of DSEG italic font
// returns left <x> edge of printed string
int16_t drawTextRalign(int16_t x, int16_t y,  const String& text, bool dsegAdjust) {
    int16_t x1 = 0, y1 = 0;
    uint16_t w = 0, h = 0;

    displayGetTextBounds(text, 0, y, &x1, &y1, &w, &h, dsegAdjust);
    int16_t cursorX = x - x1 - w;
    getdisplay().setCursor(cursorX, y);
    getdisplay().print(text);

    return cursorX;  // currently visible left edge
}

// Implementation of <printBoatValue()>; does the actual printing
static void printBoatValueImpl(const String &sBoatValue, const int16_t x, const int16_t y,
                                const int8_t align, const int8_t fontSize, bool smallDecs) {
    const GFXfont *mainFont = nullptr;
    const GFXfont *decimalFont = nullptr;
    constexpr bool dsegAdjust = true;

    String integerPart = "";
    String decimalPart = "";
    int16_t dot = 0;

    uint16_t intW = 0, decW = 0;
    int16_t decimalLeftX = 0;

    // -----------------------------------------------------------------
    // Font selection
    // -----------------------------------------------------------------
    if (sBoatValue.indexOf('"') != -1)
    {
        // LAT/LON values
        if (fontSize <= 12)
            mainFont = &Ubuntu_Bold12pt8b;
        else if (fontSize <= 16)
            mainFont = &Ubuntu_Bold16pt8b;
        else if (fontSize <= 20)
            mainFont = &Ubuntu_Bold20pt8b;
        else
            mainFont = &Ubuntu_Bold32pt8b;

        smallDecs = false; // disable small decimals for LAT/LON in any case
    }
    else if (fontSize <= 12) {
        mainFont = &DSEG7Classic_BoldItalic12pt7b;
        decimalFont = &DSEG7Classic_BoldItalic10pt7b;
    } else if (fontSize <= 16) {
        mainFont = &DSEG7Classic_BoldItalic16pt7b;
        decimalFont = &DSEG7Classic_BoldItalic12pt7b;
    } else if (fontSize <= 20) {
        mainFont = &DSEG7Classic_BoldItalic20pt7b;
        decimalFont = &DSEG7Classic_BoldItalic16pt7b;
    } else if (fontSize <= 26) {
        mainFont = &DSEG7Classic_BoldItalic26pt7b;
        decimalFont = &DSEG7Classic_BoldItalic20pt7b;
    } else if (fontSize <= 30) {
        mainFont = &DSEG7Classic_BoldItalic30pt7b;
        decimalFont = &DSEG7Classic_BoldItalic26pt7b;
    } else if (fontSize <= 42) {
        mainFont = &DSEG7Classic_BoldItalic42pt7b;
        decimalFont = &DSEG7Classic_BoldItalic30pt7b;
    } else {
        mainFont = &DSEG7Classic_BoldItalic60pt7b;
        decimalFont = &DSEG7Classic_BoldItalic42pt7b;
    }

    // separate integer and decimal part of the value
    dot = sBoatValue.indexOf('.');
    if (dot == -1) { // no decimal point found
        integerPart = sBoatValue;
        decimalPart = "";
        smallDecs = false; // print only integer part
    } else {
        integerPart = sBoatValue.substring(0, dot + 1); // keep decimal point
        decimalPart = sBoatValue.substring(dot + 1);
    }

    // Measure integer part
    int16_t ix1, iy1;
    uint16_t iw, ih;
    getdisplay().setFont(mainFont);
    displayGetTextBounds(integerPart, 0, 0, &ix1, &iy1, &iw, &ih, dsegAdjust);
    intW = ix1 + iw;

    // Measure decimal part only if one actually exists
    decW = 0;
    if (dot != -1 && decimalPart.length() > 0) {
        int16_t dx1, dy1;
        uint16_t dw, dh;
        getdisplay().setFont(smallDecs ? decimalFont : mainFont);
        displayGetTextBounds(decimalPart, 0, 0, &dx1, &dy1, &dw, &dh, dsegAdjust);
        decW = dx1 + dw;
    }

    const int16_t totalWidth = intW + decW;
    int16_t startX;
    switch (align) {
        case 0: // LEFT
            startX = x;
            break;
        case 1: // CENTER
            startX = x - totalWidth / 2;
            break;
        case 2: // RIGHT
        default:
            startX = x - totalWidth;
            break;
    }
    decimalLeftX = startX + intW;

    // Draw integer part
    getdisplay().setFont(mainFont);
    getdisplay().setCursor(startX, y);
    getdisplay().print(integerPart);

    // Draw decimal part only when present
    if (dot != -1 && decimalPart.length() > 0) {
        getdisplay().setFont(smallDecs ? decimalFont : mainFont);
        getdisplay().setCursor(decimalLeftX, y);
        getdisplay().print(decimalPart);
    }
}

// Print boat data value at x,y position with selectable alignment
// Version with <GwApi::BoatValue *bValue>; formats the boat data value and then prints the formatted value
//   GwApi::BoatValue *bValue       - boat value to print
//   CommonData &commondata         - <commondata> required for <formatValue()> function
//   int16_t x                      - upper left/right x position for text to start printing
//   int16_t y                      - upper left/right y position for text to start printing
//   int8_t align                   - alignment [0,1,2] of the value: 0 = left, 1 = center, 2 = right
//   int8_t fontSize                - font size for integer part of number or for full value, if <smallDecs> is <false>/not set
//   bool smallDecs                 - flag specifies if decimals will be printed in smaller fontsize [default = false]
void printBoatValue(GwApi::BoatValue *bValue, CommonData &commondata, const int16_t x, const int16_t y,
                     const int8_t align, const int8_t fontSize, const bool smallDecs)
{
    String sBoatValue = formatValue(bValue, commondata).svalue;
    printBoatValueImpl(sBoatValue, x, y, align, fontSize, smallDecs);
}

// Print boat data value at x,y position with selectable alignment; oerload with ready-to-print <String>; omits boat data value formatting
void printBoatValue(const String &sBoatValue, const int16_t x, const int16_t y,
                     const int8_t align, const int8_t fontSize, const bool smallDecs)
{
    printBoatValueImpl(sBoatValue, x, y, align, fontSize, smallDecs);
}

// Draw text inside box, normal or inverted
void drawTextBoxed(Rect box, String text, uint16_t fg, uint16_t bg, bool inverted, bool border) {
    if (inverted) {
        getdisplay().fillRect(box.x, box.y, box.w, box.h, fg);
        getdisplay().setTextColor(bg);
    } else {
        if (border) {
            getdisplay().fillRect(box.x + 1, box.y + 1, box.w - 2, box.h - 2, bg);
            getdisplay().drawRect(box.x, box.y, box.w, box.h, fg);
        }
        getdisplay().setTextColor(fg);
    }
    uint16_t border_offset = box.h / 4; // 25% of box height
    getdisplay().setCursor(box.x + border_offset, box.y + box.h - border_offset);
    getdisplay().print(text);
    getdisplay().setTextColor(fg);
}

// Show a triangle for trend direction high (x, y is the left edge)
void displayTrendHigh(int16_t x, int16_t y, uint16_t size, uint16_t color){
    getdisplay().fillTriangle(x, y, x+size*2, y, x+size, y-size*2, color);
}

// Show a triangle for trend direction low (x, y is the left edge)
void displayTrendLow(int16_t x, int16_t y, uint16_t size, uint16_t color){
    getdisplay().fillTriangle(x, y, x+size*2, y, x+size, y+size*2, color);
}

// Coordinates of the six soft keys in the footer (same grid as the OBP60 touch keys)
void initKeys(CommonData &commonData) {
    static const uint16_t top = 281;
    static const uint16_t width = 65;
    static const uint16_t height = 18;
    commonData.keydata[0].x = 0;
    commonData.keydata[0].y = top;
    commonData.keydata[0].w = width + 1;
    commonData.keydata[0].h = height;
    for (int i = 1; i < 6; i++) {
        commonData.keydata[i].x = commonData.keydata[i - 1].x + commonData.keydata[i - 1].w + 1;
        commonData.keydata[i].y = top;
        commonData.keydata[i].w = width;
        commonData.keydata[i].h = height;
    }
}

// Show header informations
void displayHeader(CommonData &commonData, GwApi::BoatValue *date, GwApi::BoatValue *time, GwApi::BoatValue *hdop){

    static bool heartbeat = false;
    static unsigned long skRxOld = 0;

    if(commonData.config->getBool(commonData.config->statusLine) == true){

        // Show status info
        getdisplay().setTextColor(commonData.fgcolor);
        getdisplay().setFont(&Ubuntu_Bold8pt8b);
        getdisplay().setCursor(0, 15);
        if(commonData.status.wifiApOn){
            getdisplay().print(" AP ");
        }
        if(commonData.status.wifiClientConnected){
            getdisplay().print(" WiFi ");
        }
        // If new Signal K data arrived since the last refresh then display the source name
        if(commonData.status.skConnected && commonData.status.skRx != skRxOld){
            getdisplay().print("SK ");
        }
        skRxOld = commonData.status.skRx;
        double gpshdop = formatValue(hdop, commonData).value;
        if(commonData.config->getString(commonData.config->useGPS) != "off" &&  gpshdop <= commonData.config->getInt(commonData.config->hdopAccuracy) && hdop->valid == true){
            getdisplay().print("GPS");
        }

        // Key lock or state of the 18650 cell of the board (only if a cell is fitted)
        if (commonData.keylock) {
            getdisplay().drawXBitmap(170, 1, lock_bits, icon_width, icon_height, commonData.fgcolor);
        } else if (commonData.data.BatteryChargeStatus == 1) {
            getdisplay().drawXBitmap(170, 1, battery_loading_bits, battery_width, battery_height, commonData.fgcolor);
        } else if (commonData.data.batteryLevelLiPo > 0) {
            if (commonData.data.batteryLevelLiPo < 10) {
                getdisplay().drawXBitmap(170, 1, battery_0_bits, battery_width, battery_height, commonData.fgcolor);
            } else if (commonData.data.batteryLevelLiPo < 25) {
                getdisplay().drawXBitmap(170, 1, battery_25_bits, battery_width, battery_height, commonData.fgcolor);
            } else if (commonData.data.batteryLevelLiPo < 50) {
                getdisplay().drawXBitmap(170, 1, battery_50_bits, battery_width, battery_height, commonData.fgcolor);
            } else if (commonData.data.batteryLevelLiPo < 75) {
                getdisplay().drawXBitmap(170, 1, battery_75_bits, battery_width, battery_height, commonData.fgcolor);
            } else {
                getdisplay().drawXBitmap(170, 1, battery_100_bits, battery_width, battery_height, commonData.fgcolor);
            }
        }

        // Heartbeat as page number
        if (heartbeat) {
            getdisplay().setTextColor(commonData.bgcolor);
            getdisplay().fillRect(201, 0, 23, 19, commonData.fgcolor);
        } else {
            getdisplay().setTextColor(commonData.fgcolor);
            getdisplay().drawRect(201, 0, 23, 19, commonData.fgcolor);
        }
        getdisplay().setFont(&Ubuntu_Bold8pt8b);
        drawTextCenter(211, 9, String(commonData.data.actpage));
        heartbeat = !heartbeat;

        // Date and time: the clock of the device (internet time, board RTC) or Signal K
        // navigation.datetime, see PageManager::updateSensors. Always the real time, also with
        // demo data: the formatter would put in its fixed demo time "11:36 01.01.2022".
        double tz = commonData.config->getString(commonData.config->timeZone).toDouble();
        getdisplay().setTextColor(commonData.fgcolor);
        getdisplay().setFont(&Ubuntu_Bold8pt8b);
        getdisplay().setCursor(230, 15);
        if(date->valid == true){
            String acttime = formatValue(time, commonData, true).svalue;
            acttime = acttime.substring(0, 5);
            String actdate = formatValue(date, commonData, true).svalue;
            getdisplay().print(acttime);
            getdisplay().print(" ");
            getdisplay().print(actdate);
            getdisplay().print(" ");
            getdisplay().print(tz == 0 ? "UTC" : "LOT");
        }
        else{
            if(commonData.config->getBool(commonData.config->useSimuData) == true){
                getdisplay().print("12:00 01.01.2024 LOT");
            }
            else{
                drawTextRalign(396, 15, commonData.status.skConnected ? "No time data" : "No Signal K");
            }
        }
    }
}

// Footer with the six soft keys of the current page.
// The RLCD board has two buttons only: a soft key is chosen with the buttons
// (see PageManager) and the chosen key is shown inverted.
void displayFooter(CommonData &commonData) {

    getdisplay().setFont(&Atari16px);
    getdisplay().setTextColor(commonData.fgcolor);

    // horizontal elements
    const uint16_t top = 280;
    const uint16_t bottom = 299;
    // horizontal stub lines
    getdisplay().drawLine(commonData.keydata[0].x, top, commonData.keydata[0].x+10, top, commonData.fgcolor);
    for (int i = 1; i <= 5; i++) {
        getdisplay().drawLine(commonData.keydata[i].x-10, top, commonData.keydata[i].x+10, top, commonData.fgcolor);
    }
    getdisplay().drawLine(commonData.keydata[5].x + commonData.keydata[5].w - 10, top, commonData.keydata[5].x + commonData.keydata[5].w + 1, top, commonData.fgcolor);
    // vertical key separators
    for (int i = 0; i <= 4; i++) {
        getdisplay().drawLine(commonData.keydata[i].x + commonData.keydata[i].w, top, commonData.keydata[i].x + commonData.keydata[i].w, bottom, commonData.fgcolor);
    }
    for (int i = 0; i < 6; i++) {
        uint16_t x, y;
        uint16_t color = commonData.fgcolor;
        if (commonData.keydata[i].selected) {
            getdisplay().fillRect(commonData.keydata[i].x + 1, top, commonData.keydata[i].w - 1, bottom - top + 1, commonData.fgcolor);
            color = commonData.bgcolor;
        }
        getdisplay().setTextColor(color);
        // the page arrows of the OBP60 touch keys are not shown: KEY changes the page
        bool pageArrow = commonData.keydata[i].label == "#LEFT" || commonData.keydata[i].label == "#RIGHT";
        if (commonData.keydata[i].label.length() > 0 && !pageArrow) {
            // check if icon is enabled
            String icon_name = commonData.keydata[i].label.substring(1);
            if (commonData.keydata[i].label[0] == '#') {
                if (iconmap.find(icon_name) != iconmap.end()) {
                    x = commonData.keydata[i].x + (commonData.keydata[i].w - icon_width) / 2;
                    y = commonData.keydata[i].y + (commonData.keydata[i].h - icon_height) / 2;
                    getdisplay().drawXBitmap(x, y, iconmap[icon_name], icon_width, icon_height, color);
                } else {
                    // icon is missing, use name instead
                    x = commonData.keydata[i].x + commonData.keydata[i].w / 2;
                    y = commonData.keydata[i].y + commonData.keydata[i].h / 2;
                    drawTextCenter(x, y, icon_name);
                }
            } else {
                x = commonData.keydata[i].x + commonData.keydata[i].w / 2;
                y = commonData.keydata[i].y + commonData.keydata[i].h / 2;
                drawTextCenter(x, y, commonData.keydata[i].label);
            }
        }
    }
    getdisplay().setTextColor(commonData.fgcolor);
}

// Alarm overlay, to be drawn as very last draw operation
void displayAlarm(CommonData &commonData) {

    const uint16_t x = 50;   // overlay area
    const uint16_t y = 100;
    const uint16_t w = 300;
    const uint16_t h = 150;

    getdisplay().setFont(&Atari16px);
    getdisplay().setTextColor(commonData.fgcolor);

    // overlay
    getdisplay().drawRect(x, y, w, h, commonData.fgcolor);
    getdisplay().fillRect(x + 1, y + 1, w - 1, h - 1, commonData.bgcolor);
    getdisplay().drawRect(x + 3, y + 3, w - 5, h - 5, commonData.fgcolor);

    // exclamation icon in left top corner
    getdisplay().drawXBitmap(x + 16, y + 16, exclamation_bits, exclamation_width, exclamation_height, commonData.fgcolor);

    // title
    getdisplay().setCursor(x + 64, y + 30);
    getdisplay().print("A L A R M");
    getdisplay().setCursor(x + 64, y + 48);
    getdisplay().print("#" + commonData.alarm.id);
    getdisplay().print(" from ");
    getdisplay().print(commonData.alarm.source);

    // message, but maximum 4 lines
    std::vector<String> lines = wordwrap (commonData.alarm.message, w - 16 - 8 / 8);
    int n = 0;
    for (const auto& l : lines) {
        getdisplay().setCursor(x + 16, y + 80 + n);
        getdisplay().print(l);
        n += 16;
        if (n > 64) {
            break;
        }
    }
    drawTextCenter(x + w / 2,  y + h - 16, "Press button 1 to dismiss alarm");
}

// Sunset und sunrise calculation
SunData calcSunsetSunrise(double time, double date, double latitude, double longitude, float timezone){
    SunData returnset;
    SunRise sr;
    int secPerHour = 3600;
    int secPerYear = 86400;
    sr.hasRise = false;
    sr.hasSet = false;
    time_t t = 0;
    time_t sunR = 0;
    time_t sunS = 0;

    if (!isnan(time) && !isnan(date) && !isnan(latitude) && !isnan(longitude) && !isnan(timezone)) {
        
        // Calculate local epoch
        t = (date * secPerYear) + time;
        sr.calculate(latitude, longitude, t);       // LAT, LON, EPOCH
        // Sunrise
        if (sr.hasRise) {
            sunR = (sr.riseTime + int(timezone * secPerHour) + 30) % secPerYear; // add 30 seconds: round to minutes
            returnset.sunriseHour = int (sunR / secPerHour);
            returnset.sunriseMinute = int((sunR - returnset.sunriseHour * secPerHour)/60);
        }
        // Sunset
        if (sr.hasSet)  {
            sunS = (sr.setTime  + int(timezone * secPerHour) + 30) % secPerYear; // add 30 seconds: round to minutes
            returnset.sunsetHour = int (sunS / secPerHour);
            returnset.sunsetMinute = int((sunS - returnset.sunsetHour * secPerHour)/60);      
        }
        // Sun control (return value by sun on sky = false, sun down = true)
        if ((t >= sr.riseTime) && (t <= sr.setTime))      
             returnset.sunDown = false; 
        else returnset.sunDown = true;
    }
    // Return values
    return returnset;
}

SunData calcSunsetSunriseRTC(struct tm *rtctime, double latitude, double longitude, float timezone) {
    SunData returnset;
    SunRise sr;
    const int secPerHour = 3600;
    const int secPerYear = 86400;
    sr.hasRise = false;
    sr.hasSet = false;
    time_t t =  mktime(rtctime) + timezone * 3600;;
    time_t sunR = 0;
    time_t sunS = 0;

    sr.calculate(latitude, longitude, t);       // LAT, LON, EPOCH
    // Sunrise
    if (sr.hasRise) {
        sunR = (sr.riseTime + int(timezone * secPerHour) + 30) % secPerYear; // add 30 seconds: round to minutes
        returnset.sunriseHour = int (sunR / secPerHour);
        returnset.sunriseMinute = int((sunR - returnset.sunriseHour * secPerHour) / 60);
    }
    // Sunset
    if (sr.hasSet) {
        sunS = (sr.setTime + int(timezone * secPerHour) + 30) % secPerYear; // add 30 seconds: round to minutes
        returnset.sunsetHour = int (sunS / secPerHour);
        returnset.sunsetMinute = int((sunS - returnset.sunsetHour * secPerHour) / 60);
    }
    // Sun control (return value by sun on sky = false, sun down = true)
    if ((t >= sr.riseTime) && (t <= sr.setTime))
         returnset.sunDown = false;
    else returnset.sunDown = true;
    return returnset;
}

// Battery graphic with fill level
void batteryGraphic(uint x, uint y, float percent, int pcolor, int bcolor){
    // Show battery
        int xb = x;     // X position
        int yb = y;     // Y position
        int t = 4;      // Line thickness
        // Percent limits
        if(percent < 0){
            percent = 0;
        }
         if(percent > 99){
            percent = 99;
        }
        // Battery corpus 100x80 with fill level
        int level = int((100.0 - percent) * (80-(2*t)) / 100.0);
        getdisplay().fillRect(xb, yb, 100, 80, pcolor);
        if(percent < 99){
            getdisplay().fillRect(xb+t, yb+t, 100-(2*t), level, bcolor);
        }
        // Plus pol 20x15
        int xp = xb + 20;
        int yp = yb - 15 + t;
        getdisplay().fillRect(xp, yp, 20, 15, pcolor);
        getdisplay().fillRect(xp+t, yp+t, 20-(2*t), 15-(2*t), bcolor);
        // Minus pol 20x15
        int xm = xb + 60;
        int ym = yb -15 + t;
        getdisplay().fillRect(xm, ym, 20, 15, pcolor);
        getdisplay().fillRect(xm+t, ym+t, 20-(2*t), 15-(2*t), bcolor);
}

// Solar graphic with fill level
void solarGraphic(uint x, uint y, int pcolor, int bcolor){
    // Show solar modul
        int xb = x;     // X position
        int yb = y;     // Y position
        int t = 4;      // Line thickness
        int percent = 0;
        // Solar corpus 100x80
        int level = int((100.0 - percent) * (80-(2*t)) / 100.0);
        getdisplay().fillRect(xb, yb, 100, 80, pcolor);
        if(percent < 99){
            getdisplay().fillRect(xb+t, yb+t, 100-(2*t), level, bcolor);
        }
        // Draw horizontel lines
        getdisplay().fillRect(xb, yb+28-t, 100, t, pcolor);
        getdisplay().fillRect(xb, yb+54-t, 100, t, pcolor);
        // Draw vertical lines
        getdisplay().fillRect(xb+19+t, yb, t, 80, pcolor);
        getdisplay().fillRect(xb+39+2*t, yb, t, 80, pcolor);
        getdisplay().fillRect(xb+59+3*t, yb, t, 80, pcolor);

}

// Generator graphic
void generatorGraphic(uint x, uint y, int pcolor, int bcolor){
    // Show battery
        int xb = x;     // X position
        int yb = y;     // Y position
        int t = 4;      // Line thickness

        // Generator corpus with radius 45
        getdisplay().fillCircle(xb, yb, 45, pcolor);
        getdisplay().fillCircle(xb, yb, 41, bcolor);
        // Insert G
        getdisplay().setTextColor(pcolor);
        getdisplay().setFont(&Ubuntu_Bold32pt8b);
        getdisplay().setCursor(xb-22, yb+20);
        getdisplay().print("G");
}

// Display rudder position as horizontal bargraph with configurable +/- range (degrees)
void displayRudderPosition(int rudderPosition, uint8_t rangeDeg, uint16_t cx, uint16_t cy, uint16_t fg, uint16_t bg){
    const int w = 360;
    const int h = 20;
    const int t = 3; // Line thickness
    const int halfw = w/2;
    const int halfh = h/2;
    // Calculate top-left of bar (cx,cy are center of 0°)
    int left = int(cx) - halfw;
    int top = int(cy) - halfh;

    // clamp provided range to allowed bounds [10,45]
    if (rangeDeg < 10) rangeDeg = 10;
    if (rangeDeg > 45) rangeDeg = 45;

    // Pixels per degree for +/-rangeDeg -> total span = 2*rangeDeg
    const float pxPerDeg = float(w) / (2.0f * float(rangeDeg));

    // Draw outer border (thickness t)
    for (int i = 0; i < t; i++) {
        getdisplay().drawRect(left + i, top + i, w - 2 * i, h - 2 * i, fg);
    }

    // Fill inner area with background
    getdisplay().fillRect(left + t, top + t, w - 2 * t, h - 2 * t, bg);

    // Draw center line
    getdisplay().drawRect(cx - 1, top + 1, 3 , h - 2, fg);

    // Clamp rudder position to -rangeDeg..rangeDeg
    if (rudderPosition > (int)rangeDeg) rudderPosition = (int)rangeDeg;
    if (rudderPosition < -((int)rangeDeg)) rudderPosition = -((int)rangeDeg);

    // Compute fill width in pixels
    int fillPx = int(round(rudderPosition * pxPerDeg)); // positive -> right

    // Fill area from center to position (if non-zero)
    int centerx = cx;
    int innerTop = top + t;
    int innerH = h - 2 * t;
    if (fillPx > 0) {
        // Right side
        getdisplay().fillRect(centerx, innerTop, fillPx, innerH, fg);
    } else if (fillPx < 0) {
        // Left side
        getdisplay().fillRect(centerx + fillPx, innerTop, -fillPx, innerH, fg);
    }

    
    // Draw tick marks every 5° and labels outside the bar
    getdisplay().setTextColor(fg);
    getdisplay().setFont(&Ubuntu_Bold8pt8b);
    for (int angle = -((int)rangeDeg); angle <= (int)rangeDeg; angle += 5) {
        int xpos = int(round(centerx + angle * pxPerDeg));
        // Vertical tick inside bar
        getdisplay().drawLine(xpos, top, xpos, top + h + 2, fg);
        // Label outside: below the bar
        String lbl = String(angle);
        int16_t bx, by;
        uint16_t bw, bh;
        #ifdef TFT_DISPLAY
            // LovyanGFX: compute width/height manually
            bw = getdisplay().textWidth(lbl);
            bh = getdisplay().fontHeight();
            bx = 0; by = 0;
        #else
            getdisplay().getTextBounds(lbl, 0, 0, &bx, &by, &bw, &bh);
        #endif
        int16_t tx = xpos - bw/2;
        int16_t ty = top + h + bh + 5; // A little spacing
        getdisplay().setCursor(tx, ty);
        getdisplay().print(lbl);
    }
}

double distanceBetweenCoordinates(double lat1, double lon1, double lat2, double lon2) {
    // Grad → Radiant
    double lat1Rad = lat1 * DEG_TO_RAD;
    double lon1Rad = lon1 * DEG_TO_RAD;
    double lat2Rad = lat2 * DEG_TO_RAD;
    double lon2Rad = lon2 * DEG_TO_RAD;

    // Differenzen
    double dLat = lat2Rad - lat1Rad;
    double dLon = lon2Rad - lon1Rad;

    // Haversine-Formel
    double a = sin(dLat / 2.0) * sin(dLat / 2.0) +
               cos(lat1Rad) * cos(lat2Rad) *
               sin(dLon / 2.0) * sin(dLon / 2.0);

    double c = 2.0 * atan2(sqrt(a), sqrt(1.0 - a));

    // Abstand in Metern
    return double(EARTH_RADIUS) * c;
}


