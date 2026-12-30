#include "LogBuffer.h"

LogBuffer logBook;

static const uint32_t SIZE = 4096;
static const uint32_t MAGIC = 0x10C0B001;
RTC_NOINIT_ATTR static uint32_t magic, head, used; // head: next byte to write
RTC_NOINIT_ATTR static char ring[SIZE];
static portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;
static bool lineStart = true;

static void put(char c) {
    ring[head] = c;
    head = (head + 1) % SIZE;
    if (used < SIZE) used++;
}

void LogBuffer::begin() {
    if (magic != MAGIC || head >= SIZE || used > SIZE) { // after power on: random content
        magic = MAGIC;
        head = used = 0;
    }
}

size_t LogBuffer::write(const uint8_t *data, size_t len) {
    Serial.write(data, len);
    char stamp[20];
    unsigned long s = millis() / 1000;
    snprintf(stamp, sizeof(stamp), "[%lu:%02lu:%02lu] ", s / 3600, (s / 60) % 60, s % 60);
    portENTER_CRITICAL(&mux);
    for (size_t i = 0; i < len; i++) {
        char c = (char)data[i];
        if (c == '\r') continue;
        if (lineStart) for (const char *p = stamp; *p; p++) put(*p);
        put(c);
        lineStart = c == '\n';
    }
    portEXIT_CRITICAL(&mux);
    return len;
}

String LogBuffer::text() {
    char *copy = (char *)malloc(SIZE + 1);
    if (!copy) return String();
    portENTER_CRITICAL(&mux);
    uint32_t n = used, start = (head + SIZE - used) % SIZE;
    for (uint32_t i = 0; i < n; i++) copy[i] = ring[(start + i) % SIZE];
    portEXIT_CRITICAL(&mux);
    copy[n] = 0;
    String out(copy);
    free(copy);
    return out;
}
