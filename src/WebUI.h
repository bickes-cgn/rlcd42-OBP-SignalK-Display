// Web interface: page editor, value mapping, settings, live view, firmware update
#pragma once
#include <Arduino.h>
#include <functional>
#include "AppConfig.h"
#include "PageManager.h"
#include "SkClient.h"

namespace WebUI {
typedef std::function<bool(const String &json)> SaveFunction; // empty string = delete the configuration
void begin(AppConfig &cfg, PageManager &pm, SkClient &sk, SaveFunction save);
void loop();
bool restartDue(); // a handler asked for a restart and the answer has been sent
}
