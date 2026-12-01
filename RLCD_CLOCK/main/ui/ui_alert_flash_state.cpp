// 实现状态栏预警闪烁开关的单一原子所有权边界。
#include "ui_alert_flash_state_internal.h"

#include <atomic>

namespace {
std::atomic<bool> s_weather_alert_flash_enabled{kDefaultWeatherAlertFlashEnabled};
}

bool weather_alert_flash_enabled_load()
{
    return s_weather_alert_flash_enabled.load();
}

void weather_alert_flash_enabled_store(bool enabled)
{
    s_weather_alert_flash_enabled.store(enabled);
}
