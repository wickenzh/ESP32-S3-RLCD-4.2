// 声明日历页使用的农历、节日和节气计算接口。
#pragma once

#include <stddef.h>
#include <time.h>

constexpr size_t kCalendarLunarSubtextSize = 16;

struct CalendarDayInfo {
    int year = 0;
    int month = 0;
    int day = 0;
    int lunar_year = 0;
    int lunar_month = 0;
    int lunar_day = 0;
    bool lunar_leap = false;
    char subtext[kCalendarLunarSubtextSize] = {};
};

bool calendar_day_info(const struct tm &local, CalendarDayInfo *info);
const char *calendar_lunar_day_text(const CalendarDayInfo &info);
const char *calendar_lunar_month_text(const CalendarDayInfo &info);
const char *calendar_solar_term(const CalendarDayInfo &info);
int calendar_days_in_month(int year, int month);
int calendar_first_weekday(int year, int month);
