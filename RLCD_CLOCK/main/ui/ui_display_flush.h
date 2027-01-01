// 声明 LVGL 到 RLCD 的底层显示刷新回调。
#pragma once

#include "lvgl.h"

void flush_callback(lv_disp_drv_t *drv, const lv_area_t *area, lv_color_t *color_map);

// UI task only, while holding the LVGL lock.
void stage_swipe_frame();
void send_swipe_columns(int left, int right);
void retry_failed_display_columns();
