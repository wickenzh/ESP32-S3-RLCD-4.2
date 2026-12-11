// 验证OCV查表、充电偏移、显示平滑和大差距追赶恢复。
// Verify OCV table mapping, charge offset, EMA seeding, display monotonic rules,
// and large-gap catch-up after a false charging clear.
#include "battery_soc_estimate.h"

#include <assert.h>
#include <math.h>
#include <stdio.h>

namespace {
bool near(float a, float b, float eps = 0.0005f)
{
    return fabsf(a - b) <= eps;
}
} // namespace

int main()
{
    static_assert(kBatteryDischargeOcvTableCount >= 6,
                  "discharge OCV table should stay piecewise");
    static_assert(kBatterySocEmptyVoltage == 3.00f, "empty rail");
    static_assert(kBatterySocFullVoltage == 4.12f, "full rail");
    static_assert(kBatteryChargeVoltageOffset > 0.0f, "charge offset");
    static_assert(kBatteryDisplayMaxStepDown > 0, "down step");
    static_assert(kBatteryDisplayMaxStepUpWhileCharging > 0, "up step");
    static_assert(kBatteryDisplayCatchUpGapPercent > kBatteryDisplayNoiseDeadbandPercent,
                  "catch-up gap must exceed noise deadband");
    static_assert(kBatteryDisplayCatchUpSamplesRequired >= 1, "catch-up samples");
    static_assert(kBatteryDisplayMaxStepUpCatchUp > 0, "catch-up step");

    assert(battery_soc_from_discharge_ocv(2.90f) == 0);
    assert(battery_soc_from_discharge_ocv(3.00f) == 0);
    assert(battery_soc_from_discharge_ocv(4.12f) == 100);
    assert(battery_soc_from_discharge_ocv(4.30f) == 100);
    assert(battery_soc_from_discharge_ocv(3.70f) == 50);
    assert(battery_soc_from_discharge_ocv(3.65f) == 40);

    {
        const int mid = battery_soc_from_discharge_ocv(3.85f);
        assert(mid == 77 || mid == 78);
    }

    const int rest = battery_soc_instant_from_voltage(3.90f, false);
    const int charge = battery_soc_instant_from_voltage(3.90f, true);
    assert(rest == 85);
    assert(charge < rest);
    assert(charge == battery_soc_from_discharge_ocv(3.80f));

    BatteryDisplaySocTracker tracker;
    int shown = battery_display_soc_update(&tracker, 3.70f, false);
    assert(shown == 50);
    assert(near(tracker.ema_voltage, 3.70f));

    // Discharge: small upward noise must not raise the icon.
    shown = battery_display_soc_update(&tracker, 3.72f, false);
    assert(shown == 50);
    assert(tracker.catch_up_samples == 0);

    // Discharge: gap below catch-up threshold still rejects upward drift.
    shown = battery_display_soc_update(&tracker, 3.75f, false);
    assert(shown == 50);

    // Discharge: large drop is rate-limited.
    shown = battery_display_soc_update(&tracker, 3.30f, false);
    assert(shown == 50 - kBatteryDisplayMaxStepDown);

    for (int i = 0; i < 20 && tracker.displayed_percent > 5; ++i) {
        shown = battery_display_soc_update(&tracker, 3.30f, false);
    }
    assert(shown == 5);

    reset_battery_display_soc_tracker(&tracker);
    shown = battery_display_soc_update(&tracker, 3.60f, true);
    assert(shown == 15);

    shown = battery_display_soc_update(&tracker, 3.95f, true);
    assert(shown == 15 + kBatteryDisplayMaxStepUpWhileCharging);

    const int before_dip = shown;
    for (int i = 0; i < 8; ++i) {
        shown = battery_display_soc_update(&tracker, 3.95f, true);
    }
    const int stable = shown;
    shown = battery_display_soc_update(&tracker, 3.94f, true);
    assert(shown >= stable - kBatteryDisplayNoiseDeadbandPercent);
    assert(shown >= before_dip);

    assert(battery_display_soc_update(nullptr, 4.12f, false) == 100);

    // Z stuck-low: display frozen in the mid-teens after a false charge clear,
    // while terminal voltage later sits at 4.04V. Catch-up must recover without
    // reboot; small noise must not climb beforehand.
    reset_battery_display_soc_tracker(&tracker);
    shown = battery_display_soc_update(&tracker, 3.40f, false);
    assert(shown >= 5 && shown <= 15);

    for (int i = 0; i < 8; ++i) {
        shown = battery_display_soc_update(&tracker, 3.62f, true);
    }
    assert(shown >= 13 && shown <= 25);

    // Settle EMA near the frozen display while !charging so the icon stays put.
    for (int i = 0; i < 20; ++i) {
        shown = battery_display_soc_update(&tracker, 3.52f, false);
    }
    const int stuck = shown;
    assert(stuck <= 25);
    assert(tracker.catch_up_samples == 0);

    // One sample with a modest upward gap (< catch-up threshold) stays frozen.
    shown = battery_display_soc_update(&tracker, 3.58f, false);
    assert(shown == stuck);

    // First large-gap sample only arms catch-up.
    shown = battery_display_soc_update(&tracker, 4.04f, false);
    assert(shown == stuck);
    assert(tracker.catch_up_samples == 1);

    const int ocv_404 = battery_soc_from_discharge_ocv(4.04f);
    assert(ocv_404 >= 95);
    for (int i = 0; i < 80; ++i) {
        shown = battery_display_soc_update(&tracker, 4.04f, false);
    }
    assert(shown >= ocv_404 - 3);
    assert(shown >= 90);
    assert(shown > stuck);

    const int recovered = shown;
    shown = battery_display_soc_update(&tracker, 4.05f, false);
    assert(shown == recovered);

    printf("battery_soc_estimate_host_test: ok\n");
    return 0;
}
