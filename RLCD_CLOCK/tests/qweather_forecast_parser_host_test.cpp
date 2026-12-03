// 验证 QWeather 每日预报字段、裁剪和本地建议规则。
#include "qweather_forecast_parser.h"

#include "cJSON.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

namespace {

WeatherForecastDay weather_day(const char *text,
                                const char *temp_max,
                                const char *temp_min,
                                const char *date = nullptr,
                                const char *humidity = nullptr,
                                const char *wind_scale = nullptr)
{
    WeatherForecastDay day = {};
    if (text) {
        strlcpy(day.text, text, sizeof(day.text));
    }
    if (temp_max) {
        strlcpy(day.temp_max, temp_max, sizeof(day.temp_max));
    }
    if (temp_min) {
        strlcpy(day.temp_min, temp_min, sizeof(day.temp_min));
    }
    if (date) {
        strlcpy(day.date, date, sizeof(day.date));
    }
    if (humidity) {
        strlcpy(day.humidity, humidity, sizeof(day.humidity));
    }
    if (wind_scale) {
        strlcpy(day.wind_scale, wind_scale, sizeof(day.wind_scale));
    }
    return day;
}

void expect_advice(const WeatherForecastDay &day, const char *expected)
{
    const char *actual = weather_advice_for_day(day);
    if (strcmp(actual, expected) != 0) {
        fprintf(stderr,
                "advice mismatch text=%s date=%s max=%s min=%s hum=%s wind=%s\n  actual=%s\n  expected=%s\n",
                day.text, day.date, day.temp_max, day.temp_min, day.humidity, day.wind_scale,
                actual, expected);
        assert(0);
    }
}

template <unsigned N>
void expect_rotated_advice(WeatherForecastDay day, const char *const (&lines)[N])
{
    using weather_advice_detail::weather_advice_date_index;
    bool seen[N] = {};
    unsigned found = 0;
    for (int day_of_month = 1; day_of_month <= 28; ++day_of_month) {
        char date[12] = {};
        snprintf(date, sizeof(date), "2026-07-%02d", day_of_month);
        strlcpy(day.date, date, sizeof(day.date));
        const unsigned index = weather_advice_date_index(date, N);
        expect_advice(day, lines[index]);
        expect_advice(day, weather_advice_for_day(day));
        if (!seen[index]) {
            seen[index] = true;
            ++found;
        }
    }
    assert(found == N);
}

} // namespace

int main()
{
    using weather_advice_detail::kWeatherAdviceCalm;
    using weather_advice_detail::kWeatherAdviceCold;
    using weather_advice_detail::kWeatherAdviceFog;
    using weather_advice_detail::kWeatherAdviceHeavyRain;
    using weather_advice_detail::kWeatherAdviceHot;
    using weather_advice_detail::kWeatherAdviceLargeTempGap;
    using weather_advice_detail::kWeatherAdviceLightRain;
    using weather_advice_detail::kWeatherAdviceSnow;
    using weather_advice_detail::kWeatherAdviceStrongWind;
    using weather_advice_detail::kWeatherAdviceThunder;
    using weather_advice_detail::weather_wind_scale_max;

    assert(weather_wind_scale_max(nullptr) == 0);
    assert(weather_wind_scale_max("") == 0);
    assert(weather_wind_scale_max("3-4") == 4);
    assert(weather_wind_scale_max("8") == 8);
    assert(weather_wind_scale_max("5-6") == 6);
    assert(weather_wind_scale_max("微风") == 0);

    expect_advice(weather_day("小雨", "20", "12"), "今日有小雨，出门建议带伞。");
    expect_advice(weather_day("晴", "30", "20"), "天气较热，注意防晒补水。");
    expect_advice(weather_day("晴", "18", "8"), "气温偏低，注意保暖。");
    expect_advice(weather_day("晴", "25", "15"), "早晚温差大，建议备外套。");
    expect_advice(weather_day("晴", "24", "18"), "天气平稳，适合轻装出行。");

    expect_advice(weather_day("雷阵雨", "24", "18"), "今日有雷阵雨，出门请带伞。");
    expect_advice(weather_day("雷阵雨伴冰雹", "24", "18"), "今日有雷阵雨，出门请带伞。");
    expect_advice(weather_day("大雨", "24", "18"), "今日雨势较大，出行请带伞。");
    expect_advice(weather_day("暴雨", "24", "18"), "今日雨势较大，出行请带伞。");
    expect_advice(weather_day("冻雨", "1", "-2"), "今日有冻雨，小心路面结冰。");
    expect_advice(weather_day("小雪", "2", "-3"), "今日有降雪，注意保暖防滑。");
    expect_advice(weather_day("雨夹雪", "2", "-1"), "今日有降雪，注意保暖防滑。");
    expect_advice(weather_day("毛毛雨", "20", "12"), "今日有小雨，出门建议带伞。");
    expect_advice(weather_day("中雨", "20", "12"), "今日有小雨，出门建议带伞。");
    expect_advice(weather_day("雾", "20", "12"), "今日有雾，出行注意能见度。");
    expect_advice(weather_day("霾", "20", "12"), "空气有霾，减少户外停留。");
    expect_advice(weather_day("扬沙", "20", "12"), "今日有沙尘，减少户外活动。");
    expect_advice(weather_day("浮尘", "20", "12"), "今日有沙尘，减少户外活动。");
    expect_advice(weather_day("沙尘", "20", "12"), "今日有沙尘，减少户外活动。");
    expect_advice(weather_day("晴", "20", "12", nullptr, nullptr, "6"),
                  "今日风力较大，注意高空坠物。");
    expect_advice(weather_day("晴", "20", "12", nullptr, nullptr, "3-4"),
                  "天气平稳，适合轻装出行。");
    expect_advice(weather_day("晴", "32", "24", nullptr, "80"), "天气闷热，注意防暑补水。");
    expect_advice(weather_day("晴", "32", "24"), "天气较热，注意防晒补水。");
    expect_advice(weather_day("晴", "8", "0"), "气温接近冰点，注意防寒防滑。");
    expect_advice(weather_day("晴", "8", "-1"), "气温接近冰点，注意防寒防滑。");
    expect_advice(weather_day("晴", "24", "16", nullptr, "25"), "空气干燥，注意补水润唇。");
    expect_advice(weather_day("晴", "24", "18", nullptr, "90"), "空气潮湿，衣物注意防潮。");
    expect_advice(weather_day("晴", "24", "14"), "早晚温差大，建议备外套。");
    expect_advice(weather_day("小雨", "32", "24", nullptr, "90"), "今日有小雨，出门建议带伞。");

    expect_rotated_advice(weather_day("雷阵雨", "24", "18"), kWeatherAdviceThunder);
    expect_rotated_advice(weather_day("大雨", "24", "18"), kWeatherAdviceHeavyRain);
    expect_rotated_advice(weather_day("小雪", "2", "-3"), kWeatherAdviceSnow);
    expect_rotated_advice(weather_day("小雨", "20", "12"), kWeatherAdviceLightRain);
    expect_rotated_advice(weather_day("雾", "20", "12"), kWeatherAdviceFog);
    expect_rotated_advice(weather_day("晴", "20", "12", nullptr, nullptr, "6"),
                          kWeatherAdviceStrongWind);
    expect_rotated_advice(weather_day("晴", "32", "24"), kWeatherAdviceHot);
    expect_rotated_advice(weather_day("晴", "18", "8"), kWeatherAdviceCold);
    expect_rotated_advice(weather_day("晴", "25", "15"), kWeatherAdviceLargeTempGap);
    expect_rotated_advice(weather_day("晴", "24", "18"), kWeatherAdviceCalm);

    WeatherForecastDay mixed_haze = weather_day("霾转沙尘", "20", "12");
    expect_rotated_advice(mixed_haze, weather_advice_detail::kWeatherAdviceHazeOrSand);

    const char *json =
        "[{\"fxDate\":\"2026-07-13\",\"textDay\":\"小雨\",\"iconDay\":\"305\","
        "\"tempMax\":\"26\",\"tempMin\":\"20\",\"humidity\":\"70\","
        "\"windDirDay\":\"东风\",\"windScaleDay\":\"3\","
        "\"sunrise\":\"05:10\",\"sunset\":\"19:02\"},"
        "{\"fxDate\":\"2026-07-14\",\"tempMax\":\"28\"},"
        "{\"textDay\":\"晴\"}]";
    cJSON *daily = cJSON_Parse(json);
    assert(daily != nullptr);
    WeatherForecastData forecast = {};
    assert(parse_qweather_forecast_days(daily, &forecast));
    assert(forecast.ready);
    assert(forecast.count == 2);
    assert(strcmp(forecast.days[0].date, "2026-07-13") == 0);
    assert(strcmp(forecast.days[0].text, "小雨") == 0);
    assert(strcmp(forecast.days[0].icon, "305") == 0);
    assert(strcmp(forecast.days[0].temp_max, "26") == 0);
    assert(strcmp(forecast.days[0].temp_min, "20") == 0);
    assert(strcmp(forecast.days[0].humidity, "70") == 0);
    assert(strcmp(forecast.days[0].wind_dir, "东风") == 0);
    assert(strcmp(forecast.days[0].wind_scale, "3") == 0);
    assert(strcmp(forecast.days[0].sunrise, "05:10") == 0);
    assert(strcmp(forecast.days[0].sunset, "19:02") == 0);
    expect_advice(forecast.days[0], forecast.advice);
    assert(strcmp(forecast.advice,
                  kWeatherAdviceLightRain[weather_advice_detail::weather_advice_date_index(
                      "2026-07-13", 2)]) == 0);
    assert(forecast.updated_at > 0);
    cJSON_Delete(daily);

    cJSON *seven_days = cJSON_CreateArray();
    assert(seven_days != nullptr);
    for (int index = 0; index < 7; ++index) {
        cJSON *item = cJSON_CreateObject();
        assert(item != nullptr);
        cJSON_AddStringToObject(item, "fxDate", "2026-07-13");
        cJSON_AddStringToObject(item, "textDay", "晴");
        cJSON_AddItemToArray(seven_days, item);
    }
    WeatherForecastData capped = {};
    assert(parse_qweather_forecast_days(seven_days, &capped));
    assert(capped.count == kWeatherForecastDays);
    cJSON_Delete(seven_days);

    cJSON *replacement_days = cJSON_Parse(
        "[{\"fxDate\":\"2026-07-20\",\"textDay\":\"晴\","
        "\"tempMax\":\"24\",\"tempMin\":\"18\"}]");
    assert(replacement_days != nullptr);
    WeatherForecastData replacement = {};
    replacement.ready = true;
    replacement.count = 1;
    strcpy(replacement.days[0].date, "stale-date");
    strcpy(replacement.advice, "stale-advice");
    replacement.updated_at = 123;
    assert(parse_qweather_forecast_days(replacement_days, &replacement));
    assert(replacement.ready);
    assert(replacement.count == 1);
    assert(strcmp(replacement.days[0].date, "2026-07-20") == 0);
    expect_advice(replacement.days[0], replacement.advice);
    assert(strcmp(replacement.advice,
                  kWeatherAdviceCalm[weather_advice_detail::weather_advice_date_index(
                      "2026-07-20", 3)]) == 0);
    cJSON_Delete(replacement_days);

    WeatherForecastData empty = replacement;
    assert(!parse_qweather_forecast_days(nullptr, &empty));
    assert(!empty.ready);
    assert(empty.count == 0);
    assert(empty.days[0].date[0] == '\0');
    assert(empty.advice[0] == '\0');
    assert(empty.updated_at == 0);

    cJSON *object_root = cJSON_Parse(
        "{\"day\":{\"fxDate\":\"2026-07-21\",\"textDay\":\"晴\"}}");
    assert(object_root != nullptr);
    WeatherForecastData malformed = replacement;
    assert(!parse_qweather_forecast_days(object_root, &malformed));
    assert(!malformed.ready);
    assert(malformed.count == 0);
    assert(malformed.days[0].date[0] == '\0');
    assert(malformed.advice[0] == '\0');
    assert(malformed.updated_at == 0);
    cJSON_Delete(object_root);

    cJSON *empty_array = cJSON_Parse("[]");
    assert(empty_array != nullptr);
    assert(!parse_qweather_forecast_days(empty_array, nullptr));
    cJSON_Delete(empty_array);
    return 0;
}
