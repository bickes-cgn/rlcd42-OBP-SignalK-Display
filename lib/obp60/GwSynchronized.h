#pragma once
#include <cmath>
#ifndef M_TWOPI
#define M_TWOPI 6.28318530717958647692
#endif
#ifdef ARDUINO_ARCH_ESP32
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/semphr.h>
#include <esp_heap_caps.h>
class GwSynchronized {
    SemaphoreHandle_t locker = nullptr;
public:
    GwSynchronized(SemaphoreHandle_t *l) {
        if (l == nullptr) return;
        locker = *l;
        if (locker != nullptr) xSemaphoreTake(locker, portMAX_DELAY);
    }
    ~GwSynchronized() {
        if (locker != nullptr) xSemaphoreGive(locker);
    }
};
#else
// desktop simulator: single threaded
#include <cstdlib>
#define MALLOC_CAP_SPIRAM 0
inline void *heap_caps_malloc(size_t n, int) { return malloc(n); }
#define taskYIELD()
inline void heap_caps_free(void *p) { free(p); }
typedef void *SemaphoreHandle_t;
inline SemaphoreHandle_t xSemaphoreCreateMutex() { return nullptr; }
class GwSynchronized {
public:
    GwSynchronized(SemaphoreHandle_t *) {}
};
#endif
#define GWSYNCHRONIZED(locker) GwSynchronized __xlock__(locker);
