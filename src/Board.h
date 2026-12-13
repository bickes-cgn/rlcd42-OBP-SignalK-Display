// Pin map of the Waveshare ESP32-S3-RLCD-4.2
#pragma once
#define RLCD_SCK_PIN 11
#define RLCD_MOSI_PIN 12
#define RLCD_DC_PIN 5
#define RLCD_CS_PIN 40
#define RLCD_RST_PIN 41
#define RLCD_SPI_HZ 10000000   // 15 kB frame = 12 ms; the panel also runs at 24 MHz
#define BTN_KEY_PIN 18         // "KEY" button, active low
#define BTN_BOOT_PIN 0         // "BOOT" button, active low
#define BATTERY_ADC_PIN 4      // 18650 cell behind a 1:3 divider
#define I2C_SDA_PIN 13
#define I2C_SCL_PIN 14
#define SHTC3_ADDR 0x70
