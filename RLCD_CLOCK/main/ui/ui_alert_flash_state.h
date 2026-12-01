// 声明状态栏预警闪烁开关的线程安全运行态访问接口。
#pragma once

inline constexpr bool kDefaultWeatherAlertFlashEnabled = true;

bool weather_alert_flash_enabled_load();
