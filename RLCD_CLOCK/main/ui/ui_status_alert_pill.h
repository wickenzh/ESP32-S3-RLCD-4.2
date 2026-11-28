// 声明工作页状态栏共用预警条的构建与内容刷新接口。
#pragma once

#include "lvgl.h"

bool build_status_alert_pill(lv_obj_t *parent,
                             lv_obj_t **pill,
                             lv_obj_t **icon_canvas,
                             lv_obj_t **label,
                             lv_color_t **icon_buffer);
bool apply_status_alert_pill(lv_obj_t *pill,
                             lv_obj_t *label,
                             bool show,
                             int alert_index,
                             bool low_battery_mode,
                             bool setup_active,
                             bool *visible = nullptr);
