// 预报解析与页面共用的本地天气建议规则，不依赖JSON或LVGL。
#pragma once
#include "weather_types.h"
#include <stdlib.h>
#include <string.h>
namespace weather_advice_detail {
constexpr int kWeatherAdviceHotTempC = 30;
constexpr int kWeatherAdviceColdTempC = 8;
constexpr int kWeatherAdviceNearFreezingTempC = 0;
constexpr int kWeatherAdviceLargeTempGapC = 10;
constexpr int kWeatherAdviceStrongWindScale = 6;
constexpr int kWeatherAdviceMuggyHumidity = 70;
constexpr int kWeatherAdviceDryHumidity = 30;
constexpr int kWeatherAdviceHumidHumidity = 85;
constexpr const char *kWeatherAdviceThunder[] = {
    "今日有雷阵雨，出门请带伞。",
    "可能有雷电，减少户外逗留。",
    "有雷雨冰雹，注意躲避。",
};
constexpr const char *kWeatherAdviceHeavyRain[] = {
    "今日雨势较大，出行请带伞。",
    "降雨偏强，注意路面湿滑。",
};
constexpr const char *kWeatherAdviceFreezingRain = "今日有冻雨，小心路面结冰。";
constexpr const char *kWeatherAdviceSnow[] = {
    "今日有降雪，注意保暖防滑。",
    "路面可能积雪，出行慢行。",
};
constexpr const char *kWeatherAdviceLightRain[] = {
    "今日有小雨，出门建议带伞。",
    "可能有阵雨，记得随身带伞。",
};
constexpr const char *kWeatherAdviceFog[] = {
    "今日有雾，出行注意能见度。",
    "雾气较重，驾车请减速。",
};
constexpr const char *kWeatherAdviceHaze = "空气有霾，减少户外停留。";
constexpr const char *kWeatherAdviceSand = "今日有沙尘，减少户外活动。";
constexpr const char *kWeatherAdviceHazeOrSand[] = {
    kWeatherAdviceHaze,
    kWeatherAdviceSand,
};
constexpr const char *kWeatherAdviceStrongWind[] = {
    "今日风力较大，注意高空坠物。",
    "风力偏强，出门系好衣帽。",
};
constexpr const char *kWeatherAdviceMuggy = "天气闷热，注意防暑补水。";
constexpr const char *kWeatherAdviceHot[] = {
    "天气较热，注意防晒补水。",
    "气温偏高，避免长时间暴晒。",
    "天气炎热，注意防暑降温。",
};
constexpr const char *kWeatherAdviceNearFreezing = "气温接近冰点，注意防寒防滑。";
constexpr const char *kWeatherAdviceCold[] = {
    "气温偏低，注意保暖。",
    "天气较冷，出门请添衣。",
};
constexpr const char *kWeatherAdviceDry = "空气干燥，注意补水润唇。";
constexpr const char *kWeatherAdviceHumid = "空气潮湿，衣物注意防潮。";
constexpr const char *kWeatherAdviceLargeTempGap[] = {
    "早晚温差大，建议备外套。",
    "温差较大，出门请增减衣物。",
    "早晚较凉，建议随身带件外套。",
};
constexpr const char *kWeatherAdviceCalm[] = {
    "天气平稳，适合轻装出行。",
    "天气不错，适合外出走走。",
    "天气较为舒适，适宜出行。",
};

inline int weather_text_to_int(const char *text, int fallback = 0)
{
    return text && text[0] ? atoi(text) : fallback;
}

inline bool weather_text_has(const char *text, const char *keyword)
{
    return text && keyword && strstr(text, keyword);
}

inline int weather_wind_scale_max(const char *text)
{
    if (!text || !text[0]) {
        return 0;
    }
    int max_scale = 0;
    int current = 0;
    bool in_number = false;
    for (const char *p = text; *p; ++p) {
        if (*p >= '0' && *p <= '9') {
            current = in_number ? current * 10 + (*p - '0') : (*p - '0');
            in_number = true;
            continue;
        }
        if (in_number && current > max_scale) {
            max_scale = current;
        }
        in_number = false;
        current = 0;
    }
    if (in_number && current > max_scale) {
        max_scale = current;
    }
    return max_scale;
}

inline bool weather_humidity_present(const char *text, int *out)
{
    if (!text || !text[0] || !out) {
        return false;
    }
    *out = atoi(text);
    return true;
}

inline unsigned weather_advice_date_index(const char *date, unsigned count)
{
    if (count <= 1) {
        return 0;
    }
    unsigned hash = 0;
    if (date) {
        for (const char *p = date; *p; ++p) {
            hash = hash * 33u + static_cast<unsigned char>(*p);
        }
    }
    return hash % count;
}

template <unsigned N>
inline const char *weather_advice_pick(const char *const (&lines)[N], const char *date)
{
    return lines[weather_advice_date_index(date, N)];
}

} // namespace weather_advice_detail

inline const char *weather_advice_for_day(const WeatherForecastDay &today)
{
    using namespace weather_advice_detail;
    const char *text = today.text;
    const char *date = today.date;
    int temp_max = weather_text_to_int(today.temp_max);
    int temp_min = weather_text_to_int(today.temp_min, temp_max);
    int humidity = 0;
    const bool has_humidity = weather_humidity_present(today.humidity, &humidity);
    if (weather_text_has(text, "雷") || weather_text_has(text, "雹")) {
        return weather_advice_pick(kWeatherAdviceThunder, date);
    }
    if (weather_text_has(text, "大雨") || weather_text_has(text, "暴雨")) {
        return weather_advice_pick(kWeatherAdviceHeavyRain, date);
    }
    if (weather_text_has(text, "冻雨")) {
        return kWeatherAdviceFreezingRain;
    }
    if (weather_text_has(text, "雪")) {
        return weather_advice_pick(kWeatherAdviceSnow, date);
    }
    if (weather_text_has(text, "雨")) {
        return weather_advice_pick(kWeatherAdviceLightRain, date);
    }
    if (weather_text_has(text, "雾")) {
        return weather_advice_pick(kWeatherAdviceFog, date);
    }
    if (weather_text_has(text, "霾") || weather_text_has(text, "沙") || weather_text_has(text, "尘")) {
        const bool haze = weather_text_has(text, "霾");
        const bool sand = weather_text_has(text, "沙") || weather_text_has(text, "尘");
        if (haze && !sand) {
            return kWeatherAdviceHaze;
        }
        if (sand && !haze) {
            return kWeatherAdviceSand;
        }
        return weather_advice_pick(kWeatherAdviceHazeOrSand, date);
    }
    if (weather_wind_scale_max(today.wind_scale) >= kWeatherAdviceStrongWindScale) {
        return weather_advice_pick(kWeatherAdviceStrongWind, date);
    }
    if (temp_max >= kWeatherAdviceHotTempC && has_humidity &&
        humidity >= kWeatherAdviceMuggyHumidity) {
        return kWeatherAdviceMuggy;
    }
    if (temp_max >= kWeatherAdviceHotTempC) {
        return weather_advice_pick(kWeatherAdviceHot, date);
    }
    if (temp_min <= kWeatherAdviceNearFreezingTempC) {
        return kWeatherAdviceNearFreezing;
    }
    if (temp_min <= kWeatherAdviceColdTempC) {
        return weather_advice_pick(kWeatherAdviceCold, date);
    }
    if (has_humidity && humidity <= kWeatherAdviceDryHumidity) {
        return kWeatherAdviceDry;
    }
    if (has_humidity && humidity >= kWeatherAdviceHumidHumidity) {
        return kWeatherAdviceHumid;
    }
    if (temp_max - temp_min >= kWeatherAdviceLargeTempGapC) {
        return weather_advice_pick(kWeatherAdviceLargeTempGap, date);
    }
    return weather_advice_pick(kWeatherAdviceCalm, date);
}
