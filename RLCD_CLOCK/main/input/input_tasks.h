// 声明按键任务入口和按键事件处理接口。
#pragma once

void button_task(void *);

enum class TouchSurface { Disabled, Work, Settings, Info, Diagnostics, OtaConfirm };
bool input_touch_enabled();
struct SettingsTap {
    int x;
    int y;
};
void input_set_touch_surface(TouchSurface surface);
bool input_take_settings_tap(SettingsTap &tap);
bool input_take_page_swipe(int from, int to);
