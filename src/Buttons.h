// The two user buttons of the board (KEY and BOOT). A small task samples them
// every 10 ms so that no press is lost while a page is being drawn.
#pragma once
#include <Arduino.h>
#include "Board.h"
#include "PageManager.h"

class Buttons {
public:
    void begin() {
        pinMode(BTN_KEY_PIN, INPUT_PULLUP);
        pinMode(BTN_BOOT_PIN, INPUT_PULLUP);
        queue = xQueueCreate(10, sizeof(int));
        xTaskCreate(taskFunction, "buttons", 3072, this, 3, NULL);
    }
    // returns true and the event if a button event is pending
    bool read(ButtonEvent &ev) {
        int code = 0;
        if (queue == NULL || xQueueReceive(queue, &code, 0) != pdTRUE) return false;
        ev = (ButtonEvent)code;
        return true;
    }

private:
    static const uint32_t DEBOUNCE_MS = 30;
    static const uint32_t LONG_MS = 700;
    struct State {
        uint8_t pin;
        ButtonEvent shortEvent;
        ButtonEvent longEvent;
        bool down;
        bool longSent;
        uint32_t since;
    };
    QueueHandle_t queue = NULL;

    void send(ButtonEvent ev) {
        int code = (int)ev;
        xQueueSend(queue, &code, 0);
    }
    void poll(State &s, uint32_t now) {
        bool pressed = digitalRead(s.pin) == LOW;
        if (pressed && !s.down) {
            s.down = true;
            s.longSent = false;
            s.since = now;
        } else if (pressed && s.down) {
            if (!s.longSent && now - s.since >= LONG_MS) {
                s.longSent = true;      // long press fires while the button is still held
                send(s.longEvent);
            }
        } else if (!pressed && s.down) {
            s.down = false;
            if (!s.longSent && now - s.since >= DEBOUNCE_MS) send(s.shortEvent);
        }
    }
    static void taskFunction(void *param) {
        Buttons *self = (Buttons *)param;
        State key = {BTN_KEY_PIN, BTN_KEY_SHORT, BTN_KEY_LONG, false, false, 0};
        State boot = {BTN_BOOT_PIN, BTN_BOOT_SHORT, BTN_BOOT_LONG, false, false, 0};
        // a button that is held during start must be released first
        while (digitalRead(BTN_KEY_PIN) == LOW || digitalRead(BTN_BOOT_PIN) == LOW) vTaskDelay(pdMS_TO_TICKS(20));
        while (true) {
            uint32_t now = millis();
            self->poll(key, now);
            self->poll(boot, now);
            vTaskDelay(pdMS_TO_TICKS(10));
        }
    }
};
