// 为聚合时钟日期区计算农历两行文案：节气日显示「今日」和节气名。
#pragma once

#include "app_text_format.h"
#include "calendar_lunar.h"

#include <stdio.h>
#include <string.h>

inline constexpr const char *kAggregateClockTodayText = "今日";
inline constexpr const char *kAggregateClockDatePlaceholder = "--";
inline constexpr size_t kAggregateClockDayTextSize = 8;
inline constexpr size_t kAggregateClockLunarTextSize = 16;

struct AggregateClockDateText {
    char day[kAggregateClockDayTextSize];
    char month[kAggregateClockLunarTextSize];
    char lunar[kAggregateClockLunarTextSize];
    bool compact_month_font;
};

inline void set_aggregate_clock_date_field(char *out, size_t out_len, const char *text)
{
    if (!app_text::output_buffer_available(out, out_len)) {
        return;
    }
    const char *value = (text && text[0]) ? text : kAggregateClockDatePlaceholder;
    const int written = snprintf(out, out_len, "%s", value);
    if (app_text::format_failed(written, out_len)) {
        snprintf(out, out_len, "%s", kAggregateClockDatePlaceholder);
    }
}

inline bool fill_aggregate_clock_date_text(int gregorian_day,
                                           bool lunar_ok,
                                           const CalendarDayInfo &info,
                                           AggregateClockDateText *out)
{
    if (!out) {
        return false;
    }
    memset(out, 0, sizeof(*out));
    out->compact_month_font = false;

    const int day_written = snprintf(out->day, sizeof(out->day), "%d", gregorian_day);
    if (app_text::format_failed(day_written, sizeof(out->day))) {
        set_aggregate_clock_date_field(out->day, sizeof(out->day), nullptr);
    }

    const char *term = calendar_solar_term(info);
    if (term && term[0]) {
        set_aggregate_clock_date_field(out->month, sizeof(out->month), kAggregateClockTodayText);
        set_aggregate_clock_date_field(out->lunar, sizeof(out->lunar), term);
        return true;
    }

    if (!lunar_ok) {
        set_aggregate_clock_date_field(out->month, sizeof(out->month), kAggregateClockDatePlaceholder);
        set_aggregate_clock_date_field(out->lunar, sizeof(out->lunar), kAggregateClockDatePlaceholder);
        return false;
    }

    if (info.lunar_leap) {
        const int written = snprintf(out->month, sizeof(out->month), "闰%s",
                                     calendar_lunar_month_text(info));
        if (app_text::format_failed(written, sizeof(out->month))) {
            set_aggregate_clock_date_field(out->month, sizeof(out->month), nullptr);
        }
        out->compact_month_font = true;
    } else {
        set_aggregate_clock_date_field(out->month, sizeof(out->month),
                                       calendar_lunar_month_text(info));
    }
    set_aggregate_clock_date_field(out->lunar, sizeof(out->lunar),
                                   calendar_lunar_day_text(info));
    return true;
}
