// Pin map: Waveshare ESP32-S3-RLCD-4.2, or with HW_OBP40 the OBP40 V1 (Elecrow CrowPanel 4.2)
#pragma once
#ifdef HW_OBP40
// e-paper GDEY042T81
#define EPD_SCK_PIN 12
#define EPD_MOSI_PIN 11
#define EPD_CS_PIN 45
#define EPD_DC_PIN 46
#define EPD_RST_PIN 47
#define EPD_BUSY_PIN 48
#define EPD_POWER_PIN 7        // high = display powered
#define SD_POWER_PIN 42        // SD card, not used: kept off
#define LED_PIN 41             // power LED, kept off
// keys, all active low
#define BTN_MENU_PIN 2
#define BTN_EXIT_PIN 1
#define BTN_UP_PIN 6           // wheel up
#define BTN_DOWN_PIN 4         // wheel down
#define BTN_OK_PIN 5           // wheel press
#define BATTERY_ADC_PIN 3      // optional LiPo sensor, 1:2 divider
#define BATTERY_DIVIDER 2
#define I2C_SDA_PIN 21
#define I2C_SCL_PIN 38
#define SHTC3_ADDR 0x70        // not fitted on the OBP40; probed only
#define BUZZER_PIN 18
#define BOARD_NAME "OBP40"
#define DEFAULT_HOSTNAME "obp40"
#else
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
// audio: ES8311 codec (I2C 0x18) + amplifier, speaker at the MX1.25 connector
#define ES8311_ADDR 0x18
#define I2S_MCLK_PIN 16
#define I2S_BCLK_PIN 9
#define I2S_WS_PIN 45
#define I2S_DOUT_PIN 8
#define AMP_ENABLE_PIN 46
#define BATTERY_DIVIDER 3
#define BOARD_NAME "RLCD42"
#define DEFAULT_HOSTNAME "rlcd42"
#endif
