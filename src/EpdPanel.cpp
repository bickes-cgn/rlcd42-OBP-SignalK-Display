#ifdef HW_OBP40
#include "EpdPanel.h"
#include <SPI.h>
#include <gdey/GxEPD2_420_GDEY042T81.h>
#include "Board.h"

static const int FRAME_BYTES = 400 * 300 / 8;
static const unsigned long FULL_REFRESH_MS = 600000; // against ghosting, as in the OBP60 firmware
static const int BIG_CHANGE_BYTES = FRAME_BYTES / 10; // e.g. a page change
static const int BIG_CHANGES_PER_FULL = 8;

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
    bool first = true;
    int bigChanges = 0;
    unsigned long lastFull = 0;
    while (true) {
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        xSemaphoreTake(lock, portMAX_DELAY);
        memcpy(current, pending, FRAME_BYTES);
        xSemaphoreGive(lock);

        int changed = 0;
        for (int i = 0; i < FRAME_BYTES; i++) changed += current[i] != shown[i];
        if (!first && changed == 0) continue; // nothing new: leave the display alone
        if (changed > BIG_CHANGE_BYTES) bigChanges++;

        bool full = first || millis() - lastFull > FULL_REFRESH_MS || bigChanges >= BIG_CHANGES_PER_FULL;
        if (full) {
            epd.writeImageForFullRefresh(current, 0, 0, 400, 300);
            epd.refresh(false);
            lastFull = millis();
            bigChanges = 0;
            first = false;
        } else {
            epd.writeImage(current, 0, 0, 400, 300);
            epd.refresh(true);
        }
        epd.writeImageAgain(current, 0, 0, 400, 300); // reference for the next partial refresh
        memcpy(shown, current, FRAME_BYTES);
    }
}
#endif
