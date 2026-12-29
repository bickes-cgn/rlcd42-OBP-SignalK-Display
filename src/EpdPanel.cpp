#ifdef HW_OBP40
#include "EpdPanel.h"
#include <SPI.h>
#include <gdey/GxEPD2_420_GDEY042T81.h>
#include "Board.h"

static const int FRAME_BYTES = 400 * 300 / 8;
// Partial refreshes leave shadows. A full refresh with the slow, thorough waveform (flashes,
// some seconds) removes them: after a page change, and regularly.
static const unsigned long FULL_REFRESH_MS = 180000;
static const int FULL_REFRESH_PARTIALS = 120;
static const int BIG_CHANGE_BYTES = FRAME_BYTES / 10;    // e.g. a page change
static const unsigned long SETTLE_MS = 3000;             // wait while the user still turns the wheel
static const unsigned long MIN_FULL_GAP_MS = 15000;      // a moving map must not flash all the time
static const int START_CLEAN_CYCLES = 3;

static GxEPD2_420_GDEY042T81 epd(EPD_CS_PIN, EPD_DC_PIN, EPD_RST_PIN, EPD_BUSY_PIN);

bool EpdPanel::begin() {
    pending = (uint8_t *)malloc(FRAME_BYTES);
    current = (uint8_t *)malloc(FRAME_BYTES);
    shown = (uint8_t *)malloc(FRAME_BYTES);
    lock = xSemaphoreCreateMutex();
    if (!pending || !current || !shown || !lock) return false;

    pinMode(EPD_POWER_PIN, OUTPUT);
    digitalWrite(EPD_POWER_PIN, HIGH);
    delay(20);
    SPI.begin(EPD_SCK_PIN, -1, EPD_MOSI_PIN, -1); // before init(): sets the pins of the board
    epd.init(0, true, 2, false);
    // true = update sequence 0xf7, the real full refresh. With the fork "false" sends 0xff, which
    // is the partial waveform: shadows then pile up without end.
    epd.selectFastFullUpdate(true);
    return xTaskCreate(taskFunction, "epd", 4096, this, 2, &task) == pdPASS;
}

void EpdPanel::show(const uint8_t *frame) {
    if (task == nullptr || frame == nullptr) return;
    xSemaphoreTake(lock, portMAX_DELAY);
    memcpy(pending, frame, FRAME_BYTES);
    xSemaphoreGive(lock);
    xTaskNotifyGive(task);
}

void EpdPanel::taskFunction(void *self) { ((EpdPanel *)self)->run(); }

void EpdPanel::run() {
    bool first = true, cleanDue = false;
    int partials = 0;
    unsigned long lastFull = 0, lastBig = 0;
    while (true) {
        bool notified = ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(500)) > 0;
        if (first && !notified) continue;
        xSemaphoreTake(lock, portMAX_DELAY);
        memcpy(current, pending, FRAME_BYTES);
        xSemaphoreGive(lock);

        int changed = 0;
        for (int i = 0; i < FRAME_BYTES; i++) changed += current[i] != shown[i];
        unsigned long now = millis();
        if (!first && changed > BIG_CHANGE_BYTES) {
            cleanDue = true;
            lastBig = now;
        }
        bool full = first || (cleanDue && now - lastBig > SETTLE_MS && now - lastFull > MIN_FULL_GAP_MS) ||
                    now - lastFull > FULL_REFRESH_MS || partials >= FULL_REFRESH_PARTIALS;
        if (full) {
            // drive every pixel to black (and at the start several times to black and white)
            // before the image, as the OBP60 firmware does against shadows
            if (first) {
                for (int i = 0; i < START_CLEAN_CYCLES; i++) {
                    epd.clearScreen(0x00);
                    epd.clearScreen(0xFF);
                }
            } else {
                epd.clearScreen(0x00);
            }
            epd.writeImageForFullRefresh(current, 0, 0, 400, 300);
            epd.refresh(false);
            lastFull = millis();
            partials = 0;
            first = cleanDue = false;
        } else if (changed > 0) {
            epd.writeImage(current, 0, 0, 400, 300);
            epd.refresh(true);
            partials++;
        } else {
            continue; // nothing new: leave the display alone
        }
        epd.writeImageAgain(current, 0, 0, 400, 300); // reference for the next partial refresh
        memcpy(shown, current, FRAME_BYTES);
    }
}
#endif
