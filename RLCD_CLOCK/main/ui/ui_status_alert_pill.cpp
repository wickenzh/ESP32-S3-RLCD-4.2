// 实现状态栏共用预警条的控件构建、显隐和标题刷新。
#include "ui_status_alert_pill.h"

#include "app_metadata.h"
#include "ui_bitmap.h"
#include "ui_canvas_primitives.h"
#include "ui_clock_layout.h"
#include "ui_fonts.h"
#include "ui_icons.h"
#include "ui_page_state.h"
#include "ui_widgets.h"
#include "weather_state.h"

#include <esp_log.h>

namespace {
using namespace ui_clock_layout;

#define STATUS_ALERT_PILL_CREATE_FAILED_LOG "status alert pill create failed"
#define STATUS_ALERT_ICON_CANVAS_CREATE_FAILED_LOG "status alert icon canvas create failed"
#define STATUS_ALERT_LABEL_CREATE_FAILED_LOG "status alert label create failed"

void configure_status_alert_pill(lv_obj_t *pill)
{
    if (!pill) {
        return;
    }
    lv_obj_clear_flag(pill, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_pos(pill, kClockAlertPillX, kClockAlertPillY);
    lv_obj_set_size(pill, kClockAlertPillWidth, kClockAlertPillHeight);
    lv_obj_set_style_bg_color(pill, lv_color_black(), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(pill, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_border_width(pill, 0, LV_PART_MAIN);
    lv_obj_set_style_radius(pill, kClockAlertPillRadius, LV_PART_MAIN);
    lv_obj_set_style_pad_all(pill, 0, LV_PART_MAIN);
    lv_obj_add_flag(pill, LV_OBJ_FLAG_HIDDEN);
}
} // namespace

bool build_status_alert_pill(lv_obj_t *parent,
                             lv_obj_t **pill,
                             lv_obj_t **icon_canvas,
                             lv_obj_t **label,
                             lv_color_t **icon_buffer)
{
    if (!parent || !pill || !icon_canvas || !label || !icon_buffer) {
        return false;
    }
    *pill = nullptr;
    *icon_canvas = nullptr;
    *label = nullptr;
    *pill = lv_obj_create(parent);
    if (!*pill) {
        ESP_LOGW(TAG, "%s", STATUS_ALERT_PILL_CREATE_FAILED_LOG);
        return false;
    }
    configure_status_alert_pill(*pill);
    if (ensure_canvas_buffer(icon_buffer, WARNING_ICON_WIDTH, WARNING_ICON_HEIGHT)) {
        *icon_canvas = lv_canvas_create(*pill);
        if (*icon_canvas) {
            configure_canvas_base(*icon_canvas,
                                  *icon_buffer,
                                  kClockAlertIconX,
                                  kClockAlertIconY,
                                  WARNING_ICON_WIDTH,
                                  WARNING_ICON_HEIGHT);
            draw_1bit_icon(*icon_canvas,
                           WARNING_ICON_WIDTH,
                           WARNING_ICON_HEIGHT,
                           WARNING_ICON_BYTES_PER_ROW,
                           warning_icon_bits,
                           lv_color_white(),
                           lv_color_black());
        } else {
            ESP_LOGW(TAG, "%s", STATUS_ALERT_ICON_CANVAS_CREATE_FAILED_LOG);
        }
    }
    *label = make_label_with_font(*pill,
                                  kClockAlertLabelX,
                                  kClockAlertLabelY,
                                  kClockAlertLabelWidth,
                                  kClockAlertLabelHeight,
                                  "",
                                  &zh_font_16);
    if (*label) {
        lv_obj_set_style_text_color(*label, lv_color_white(), LV_PART_MAIN);
        lv_obj_set_style_text_align(*label, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);
        lv_label_set_long_mode(*label, LV_LABEL_LONG_CLIP);
    } else {
        ESP_LOGW(TAG, "%s", STATUS_ALERT_LABEL_CREATE_FAILED_LOG);
    }
    return true;
}

bool apply_status_alert_pill(lv_obj_t *pill,
                             lv_obj_t *label,
                             bool show,
                             int alert_index,
                             bool low_battery_mode,
                             bool setup_active,
                             bool *visible)
{
    char title[kWeatherAlertTitleLen] = {};
    const bool show_pill = show &&
                           !low_battery_mode &&
                           !setup_active &&
                           get_weather_alert_title_snapshot(alert_index,
                                                            title,
                                                            sizeof(title));
    if (visible) {
        *visible = show_pill;
    }
    bool changed = set_obj_visible(pill, show_pill);
    if (show_pill) {
        changed |= set_label_text_if_changed(label, title);
    }
    return changed;
}
