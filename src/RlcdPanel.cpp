#ifndef HW_OBP40
#include "RlcdPanel.h"
#include <SPI.h>
#include "Board.h"

// The controller packs 4 panel columns x 2 panel rows into one byte and the
// panel is mounted rotated: display x runs along the panel rows, display y
// against the panel columns. Layout and init sequence follow the reference
// driver of Waveshare for this board.
static const int PANEL_W = 400;
static const int PANEL_H = 300;
static const int PANEL_BYTES = PANEL_W * PANEL_H / 8; // 15000
static const int COLUMN_BYTES = PANEL_H / 4;          // 75 bytes per pair of display columns

void RlcdPanel::command(uint8_t cmd, const uint8_t *data, size_t len) {
    digitalWrite(RLCD_DC_PIN, LOW);
    digitalWrite(RLCD_CS_PIN, LOW);
    SPI.transfer(cmd);
    if (len > 0) {
        digitalWrite(RLCD_DC_PIN, HIGH);
        SPI.writeBytes(data, len);
    }
    digitalWrite(RLCD_CS_PIN, HIGH);
}

bool RlcdPanel::begin() {
    panelBuf = (uint8_t *)malloc(PANEL_BYTES);
    if (panelBuf == nullptr) return false;
    memset(panelBuf, 0xFF, PANEL_BYTES);

    pinMode(RLCD_DC_PIN, OUTPUT);
    pinMode(RLCD_CS_PIN, OUTPUT);
    pinMode(RLCD_RST_PIN, OUTPUT);
    digitalWrite(RLCD_CS_PIN, HIGH);
    digitalWrite(RLCD_DC_PIN, HIGH);
    digitalWrite(RLCD_RST_PIN, HIGH);
    SPI.begin(RLCD_SCK_PIN, -1, RLCD_MOSI_PIN, -1);

    // hardware reset
    delay(50);
    digitalWrite(RLCD_RST_PIN, LOW);
    delay(20);
    digitalWrite(RLCD_RST_PIN, HIGH);
    delay(50);

    static const uint8_t d6[] = {0x17, 0x02};
    static const uint8_t d1[] = {0x01};
    static const uint8_t c0[] = {0x11, 0x04};
    static const uint8_t c1[] = {0x69, 0x69, 0x69, 0x69};
    static const uint8_t c2[] = {0x19, 0x19, 0x19, 0x19};
    static const uint8_t c4[] = {0x4B, 0x4B, 0x4B, 0x4B};
    static const uint8_t d8[] = {0x80, 0xE9};
    static const uint8_t b2[] = {0x02};
    static const uint8_t b3[] = {0xE5, 0xF6, 0x05, 0x46, 0x77, 0x77, 0x77, 0x77, 0x76, 0x45};
    static const uint8_t b4[] = {0x05, 0x46, 0x77, 0x77, 0x77, 0x77, 0x76, 0x45};
    static const uint8_t timing[] = {0x32, 0x03, 0x1F};
    static const uint8_t b7[] = {0x13};
    static const uint8_t b0[] = {0x64};
    static const uint8_t c9[] = {0x00};
    static const uint8_t m36[] = {0x48};
    static const uint8_t m3a[] = {0x11};
    static const uint8_t b9[] = {0x20};
    static const uint8_t b8[] = {0x29};
    static const uint8_t winA[] = {0x12, 0x2A};
    static const uint8_t winB[] = {0x00, 0xC7};
    static const uint8_t m35[] = {0x00};
    static const uint8_t d0[] = {0xFF};

    SPI.beginTransaction(SPISettings(RLCD_SPI_HZ, MSBFIRST, SPI_MODE0));
    command(0xD6, d6, sizeof(d6));
    command(0xD1, d1, sizeof(d1));
    command(0xC0, c0, sizeof(c0));
    command(0xC1, c1, sizeof(c1));
    command(0xC2, c2, sizeof(c2));
    command(0xC4, c4, sizeof(c4));
    command(0xC5, c2, sizeof(c2));
    command(0xD8, d8, sizeof(d8));
    command(0xB2, b2, sizeof(b2));
    command(0xB3, b3, sizeof(b3));
    command(0xB4, b4, sizeof(b4));
    command(0x62, timing, sizeof(timing));
    command(0xB7, b7, sizeof(b7));
    command(0xB0, b0, sizeof(b0));
    command(0x11);              // sleep out
    SPI.endTransaction();
    delay(120);
    SPI.beginTransaction(SPISettings(RLCD_SPI_HZ, MSBFIRST, SPI_MODE0));
    command(0xC9, c9, sizeof(c9));
    command(0x36, m36, sizeof(m36));
    command(0x3A, m3a, sizeof(m3a));
    command(0xB9, b9, sizeof(b9));
    command(0xB8, b8, sizeof(b8));
    command(0x21);              // inversion on
    command(0x2A, winA, sizeof(winA));
    command(0x2B, winB, sizeof(winB));
    command(0x35, m35, sizeof(m35));
    command(0xD0, d0, sizeof(d0));
    command(0x38);              // high power mode (fast refresh)
    command(0x29);              // display on
    SPI.endTransaction();
    return true;
}

void RlcdPanel::show(const uint8_t *frame) {
    if (panelBuf == nullptr || frame == nullptr) return;
    memset(panelBuf, 0, PANEL_BYTES);
    for (int y = 0; y < PANEL_H; y++) {
        const int col = PANEL_H - 1 - y;      // panel column of this display row
        const int rowByte = col >> 2;         // byte within the 75 byte group
        const int shift = (col & 3) << 1;     // pixel pair within the byte
        const uint8_t *src = frame + y * (PANEL_W / 8);
        for (int x = 0; x < PANEL_W; x++) {
            if (src[x >> 3] & (0x80 >> (x & 7))) {
                panelBuf[(x >> 1) * COLUMN_BYTES + rowByte] |= (uint8_t)(1 << (7 - (shift | (x & 1))));
            }
        }
    }
    static const uint8_t winA[] = {0x12, 0x2A};
    static const uint8_t winB[] = {0x00, 0xC7};
    SPI.beginTransaction(SPISettings(RLCD_SPI_HZ, MSBFIRST, SPI_MODE0));
    command(0x2A, winA, sizeof(winA));
    command(0x2B, winB, sizeof(winB));
    command(0x2C, panelBuf, PANEL_BYTES);
    SPI.endTransaction();
}

void RlcdPanel::setPower(bool on) {
    SPI.beginTransaction(SPISettings(RLCD_SPI_HZ, MSBFIRST, SPI_MODE0));
    command(on ? 0x29 : 0x28);
    SPI.endTransaction();
}
#endif
