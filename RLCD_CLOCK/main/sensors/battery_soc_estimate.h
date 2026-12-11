// 提供电池SOC估算辅助：分段OCV查表、充电电压偏移、显示平滑和大差距追赶。
// Pure battery SOC estimate helpers: OCV tables, charge offset, display smoothing,
// and large-gap catch-up when charging was falsely cleared. The OCV points are a
// generic single-cell Li-ion curve for light-load display, not a per-board
// calibration. Do not persist board offsets in NVS from this module.
#pragma once

#include <stddef.h>

inline constexpr float kBatterySocEmptyVoltage = 3.00f;
inline constexpr float kBatterySocFullVoltage = 4.12f;

// While charging, terminal voltage sits above resting OCV. Subtract this before the
// discharge table so the icon does not jump high the moment USB is inferred.
inline constexpr float kBatteryChargeVoltageOffset = 0.10f;

// EMA on voltage before the table lookup. Higher alpha tracks faster (1s charge
// samples); lower alpha damps idle 1–2 minute samples. 0.40 is a middle ground.
inline constexpr float kBatteryVoltageEmaAlpha = 0.40f;

// Cap how far the published percent may move in one successful sample.
inline constexpr int kBatteryDisplayMaxStepDown = 3;
inline constexpr int kBatteryDisplayMaxStepUpWhileCharging = 2;
// When charging was cleared but OCV is far above the frozen display, allow a
// rate-limited climb so the icon recovers without reboot (Z's 15% @ 4.04V case).
inline constexpr int kBatteryDisplayCatchUpGapPercent = 10;
inline constexpr int kBatteryDisplayCatchUpSamplesRequired = 2;
inline constexpr int kBatteryDisplayMaxStepUpCatchUp = 2;
// Ignore upward noise while discharging (and downward noise while charging)
// unless the gap exceeds this deadband, in which case rate-limited correction applies.
inline constexpr int kBatteryDisplayNoiseDeadbandPercent = 1;

struct BatterySocOcvPoint {
    float voltage;
    int percent;
};

// Resting / discharge-oriented OCV → SOC. Endpoints match the historical empty/full
// clamps (3.00V / 4.12V). Mid points follow a typical Li-ion shape (flat middle).
inline constexpr BatterySocOcvPoint kBatteryDischargeOcvTable[] = {
    {3.00f, 0},
    {3.30f, 5},
    {3.50f, 15},
    {3.60f, 30},
    {3.70f, 50},
    {3.80f, 70},
    {3.90f, 85},
    {4.00f, 95},
    {4.12f, 100},
};

inline constexpr size_t kBatteryDischargeOcvTableCount =
    sizeof(kBatteryDischargeOcvTable) / sizeof(kBatteryDischargeOcvTable[0]);

struct BatteryDisplaySocTracker {
    float ema_voltage = 0.0f;
    bool ema_valid = false;
    int displayed_percent = -1;
    int catch_up_samples = 0;
};

constexpr int battery_soc_clamp_percent(int percent)
{
    if (percent < 0) {
        return 0;
    }
    if (percent > 100) {
        return 100;
    }
    return percent;
}

constexpr int battery_soc_lerp_percent(float voltage,
                                       float v0,
                                       int p0,
                                       float v1,
                                       int p1)
{
    if (v1 <= v0) {
        return p1;
    }
    const float t = (voltage - v0) / (v1 - v0);
    const float scaled = static_cast<float>(p0) + t * static_cast<float>(p1 - p0);
    return battery_soc_clamp_percent(static_cast<int>(scaled + (scaled >= 0.0f ? 0.5f : -0.5f)));
}

inline int battery_soc_from_ocv_table(float voltage,
                                     const BatterySocOcvPoint *table,
                                     size_t count)
{
    if (!table || count == 0) {
        return 0;
    }
    if (voltage <= table[0].voltage) {
        return battery_soc_clamp_percent(table[0].percent);
    }
    if (voltage >= table[count - 1].voltage) {
        return battery_soc_clamp_percent(table[count - 1].percent);
    }
    for (size_t i = 1; i < count; ++i) {
        if (voltage <= table[i].voltage) {
            return battery_soc_lerp_percent(voltage,
                                           table[i - 1].voltage,
                                           table[i - 1].percent,
                                           table[i].voltage,
                                           table[i].percent);
        }
    }
    return battery_soc_clamp_percent(table[count - 1].percent);
}

inline int battery_soc_from_discharge_ocv(float voltage)
{
    return battery_soc_from_ocv_table(voltage,
                                     kBatteryDischargeOcvTable,
                                     kBatteryDischargeOcvTableCount);
}

// Map a measured terminal voltage to an instant SOC estimate. Charging uses the
// same discharge table on (voltage - offset), clamped to the empty rail.
inline int battery_soc_instant_from_voltage(float voltage, bool charging)
{
    float lookup = voltage;
    if (charging) {
        lookup = voltage - kBatteryChargeVoltageOffset;
        if (lookup < kBatterySocEmptyVoltage) {
            lookup = kBatterySocEmptyVoltage;
        }
    }
    return battery_soc_from_discharge_ocv(lookup);
}

inline float battery_voltage_ema_update(BatteryDisplaySocTracker *tracker,
                                       float sample_voltage,
                                       float alpha)
{
    if (!tracker) {
        return sample_voltage;
    }
    if (!tracker->ema_valid) {
        tracker->ema_voltage = sample_voltage;
        tracker->ema_valid = true;
        return tracker->ema_voltage;
    }
    if (alpha < 0.0f) {
        alpha = 0.0f;
    } else if (alpha > 1.0f) {
        alpha = 1.0f;
    }
    tracker->ema_voltage =
        alpha * sample_voltage + (1.0f - alpha) * tracker->ema_voltage;
    return tracker->ema_voltage;
}

inline int battery_display_soc_step_toward(int current, int target, int max_step)
{
    if (max_step < 0) {
        max_step = 0;
    }
    if (target < current) {
        const int next = current - max_step;
        return target > next ? target : next;
    }
    if (target > current) {
        const int next = current + max_step;
        return target < next ? target : next;
    }
    return current;
}

// Publish a display percent from the latest voltage sample.
// Discharge: reject small upward noise; allow rate-limited catch-up when the
// instant OCV estimate is far above the frozen display (false charge-clear).
// Charge: prefer non-decreasing display; upward moves rate-limited; small dips
// inside the deadband are ignored so charge-voltage noise does not flicker.
inline int battery_display_soc_update(BatteryDisplaySocTracker *tracker,
                                      float sample_voltage,
                                      bool charging,
                                      float ema_alpha = kBatteryVoltageEmaAlpha,
                                      int max_step_down = kBatteryDisplayMaxStepDown,
                                      int max_step_up_charging =
                                          kBatteryDisplayMaxStepUpWhileCharging,
                                      int deadband = kBatteryDisplayNoiseDeadbandPercent,
                                      int catch_up_gap = kBatteryDisplayCatchUpGapPercent,
                                      int catch_up_samples_required =
                                          kBatteryDisplayCatchUpSamplesRequired,
                                      int max_step_up_catch_up =
                                          kBatteryDisplayMaxStepUpCatchUp)
{
    if (!tracker) {
        return battery_soc_instant_from_voltage(sample_voltage, charging);
    }
    const float smoothed =
        battery_voltage_ema_update(tracker, sample_voltage, ema_alpha);
    const int instant = battery_soc_instant_from_voltage(smoothed, charging);
    if (tracker->displayed_percent < 0) {
        tracker->displayed_percent = instant;
        tracker->catch_up_samples = 0;
        return tracker->displayed_percent;
    }

    int current = tracker->displayed_percent;
    if (!charging) {
        if (instant > current) {
            const int gap = instant - current;
            // Within noise deadband: treat as settled, do not climb.
            if (gap <= deadband) {
                tracker->catch_up_samples = 0;
                tracker->displayed_percent = current;
                return current;
            }
            if (catch_up_samples_required < 1) {
                catch_up_samples_required = 1;
            }
            // Arm catch-up only on a large sustained gap so ordinary
            // discharge noise cannot raise the icon.
            if (tracker->catch_up_samples < catch_up_samples_required) {
                if (gap < catch_up_gap) {
                    tracker->catch_up_samples = 0;
                    tracker->displayed_percent = current;
                    return current;
                }
                ++tracker->catch_up_samples;
                if (tracker->catch_up_samples < catch_up_samples_required) {
                    tracker->displayed_percent = current;
                    return current;
                }
            }
            // Once armed, keep rate-limited climbing while above deadband
            // even if the remaining gap briefly falls below catch_up_gap
            // (EMA lags the terminal voltage during a long catch-up).
            tracker->displayed_percent =
                battery_display_soc_step_toward(current, instant, max_step_up_catch_up);
            return tracker->displayed_percent;
        }
        tracker->catch_up_samples = 0;
        if (instant == current) {
            tracker->displayed_percent = current;
            return current;
        }
        tracker->displayed_percent =
            battery_display_soc_step_toward(current, instant, max_step_down);
        return tracker->displayed_percent;
    }

    tracker->catch_up_samples = 0;
    if (instant + deadband < current) {
        tracker->displayed_percent =
            battery_display_soc_step_toward(current, instant, max_step_down);
        return tracker->displayed_percent;
    }
    if (instant > current) {
        tracker->displayed_percent =
            battery_display_soc_step_toward(current, instant, max_step_up_charging);
        return tracker->displayed_percent;
    }
    tracker->displayed_percent = current;
    return current;
}

inline void reset_battery_display_soc_tracker(BatteryDisplaySocTracker *tracker)
{
    if (tracker) {
        *tracker = {};
    }
}
