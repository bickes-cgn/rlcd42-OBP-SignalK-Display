// Minimal stand-ins for the ESP32 Arduino API. They only exist to compile the
// hardware part of the firmware on a PC and to exercise the web handlers.
#pragma once
#include <Arduino.h>
#include <map>
#include <vector>
#include <string>
#include <functional>
#include <cstring>

// --- FreeRTOS ---
typedef void *QueueHandle_t;
typedef void *TaskHandle_t;
#define pdTRUE 1
#define pdMS_TO_TICKS(x) (x)
struct StubQueue { std::vector<int> items; };
inline QueueHandle_t xQueueCreate(int, int) { return new StubQueue(); }
inline int xQueueSend(QueueHandle_t q, const void *item, int) { ((StubQueue *)q)->items.push_back(*(const int *)item); return pdTRUE; }
inline int xQueueReceive(QueueHandle_t q, void *item, int) {
    StubQueue *sq = (StubQueue *)q;
    if (sq->items.empty()) return 0;
    *(int *)item = sq->items.front();
    sq->items.erase(sq->items.begin());
    return pdTRUE;
}
inline int xTaskCreate(void (*)(void *), const char *, int, void *, int, TaskHandle_t *) { return pdTRUE; }
inline void vTaskDelay(int) {}
#define SET_LOOP_TASK_STACK_SIZE(x) static const int stubLoopStack = (x)

// --- GPIO / ADC ---
#define ADC_11db 3
#ifndef OUTPUT
#define OUTPUT 1
#endif
#ifndef INPUT_PULLUP
#define INPUT_PULLUP 2
#endif
inline void analogSetPinAttenuation(int, int) {}
inline uint32_t analogReadMilliVolts(int) { return 1290; }

struct EspClass2 { uint32_t getFreeHeap() { return 200000; } void restart() { restarted = true; } bool restarted = false; };
extern EspClass2 ESP;

// --- IPAddress with toString ---
struct IPAddress2 {
    uint32_t v = 0;
    IPAddress2() {}
    IPAddress2(uint32_t x) : v(x) {}
    String toString() const { return v ? String("10.10.10.57") : String("0.0.0.0"); }
    bool operator==(const IPAddress2 &o) const { return v == o.v; }
};
#define IPAddress IPAddress2
