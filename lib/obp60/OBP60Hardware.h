// Hardware constants the OBP60 pages refer to, mapped to the Waveshare
// ESP32-S3-RLCD-4.2 (400x300 reflective LCD, same resolution as the OBP60 e-paper)
#pragma once
#define GxEPD_WIDTH 400
#define GxEPD_HEIGHT 300
#define GxEPD_BLACK 0x0000
#define GxEPD_WHITE 0xFFFF
#define SHOW_TIME 3000
#define TONE1 1500
#define TONE2 2500
#define TONE3 3500
#define TONE4 4000
#define MIN_VOLTAGE 9.0
// I2C addresses of the OBP60 power sensors (only printed on the power pages)
#define INA219_I2C_ADDR1 0x40
#define INA219_I2C_ADDR2 0x41
#define INA219_I2C_ADDR3 0x44
#define INA226_I2C_ADDR1 0x41
#define INA226_I2C_ADDR2 0x44
#define INA226_I2C_ADDR3 0x45
