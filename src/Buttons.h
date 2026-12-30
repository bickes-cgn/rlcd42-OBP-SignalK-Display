// The keys of the board (two on the RLCD board, five on the OBP40). A small task samples them
// every 10 ms so that no press is lost while a page is being drawn.
#pragma once
#include <Arduino.h>
#include <vector>
#include "Board.h"
#include "PageManager.h"

class Buttons {
public:
    void begin() {
        for (const State &s : keys()) pinMode(s.pin, INPUT_PULLUP);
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
    static std::vector<State> keys() {
#ifdef HW_OBP40
        return {{BTN_MENU_PIN, BTN_BOOT_SHORT, BTN_KEY_LONG, false, false, 0},  // next item / system page
                {BTN_EXIT_PIN, BTN_BACK, BTN_BACK, false, false, 0},
                {BTN_UP_PIN, BTN_PREV, BTN_PREV, false, false, 0},              // previous page
                {BTN_DOWN_PIN, BTN_KEY_SHORT, BTN_KEY_SHORT, false, false, 0},  // next page
                {BTN_OK_PIN, BTN_BOOT_LONG, BTN_BOOT_LONG, false, false, 0}};   // press the item
#else
        return {{BTN_KEY_PIN, BTN_KEY_SHORT, BTN_KEY_LONG, false, false, 0},
                {BTN_BOOT_PIN, BTN_BOOT_SHORT, BTN_BOOT_LONG, false, false, 0}};
#endif
    }
    static void taskFunction(void *param) {
        Buttons *self = (Buttons *)param;
        std::vector<State> states = keys();
        // a button that is held during start must be released first
        for (const State &s : states)
            while (digitalRead(s.pin) == LOW) vTaskDelay(pdMS_TO_TICKS(20));
        while (true) {
            uint32_t now = millis();
            for (State &s : states) self->poll(s, now);
            vTaskDelay(pdMS_TO_TICKS(10));
        }
    }
};
