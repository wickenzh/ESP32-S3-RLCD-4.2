// Verify OCV table mapping, charge offset, EMA seeding, and display monotonic rules.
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

    assert(battery_soc_from_discharge_ocv(2.90f) == 0);
    assert(battery_soc_from_discharge_ocv(3.00f) == 0);
    assert(battery_soc_from_discharge_ocv(4.12f) == 100);
    assert(battery_soc_from_discharge_ocv(4.30f) == 100);
    assert(battery_soc_from_discharge_ocv(3.70f) == 50);
    assert(battery_soc_from_discharge_ocv(3.65f) == 40);

    // Piecewise lerp between 3.80/70 and 3.90/85; 3.85 is the segment midpoint.
    {
        const int mid = battery_soc_from_discharge_ocv(3.85f);
        assert(mid == 77 || mid == 78);
    }

    // Charge path uses offset, so the same terminal voltage maps lower.
    const int rest = battery_soc_instant_from_voltage(3.90f, false);
    const int charge = battery_soc_instant_from_voltage(3.90f, true);
    assert(rest == 85);
    assert(charge < rest);
    assert(charge == battery_soc_from_discharge_ocv(3.80f));

    BatteryDisplaySocTracker tracker;
    int shown = battery_display_soc_update(&tracker, 3.70f, false);
    assert(shown == 50);
    assert(near(tracker.ema_voltage, 3.70f));

    // Discharge: upward noise must not raise the icon.
    shown = battery_display_soc_update(&tracker, 3.85f, false);
    assert(shown == 50);

    // Discharge: large drop is rate-limited.
    shown = battery_display_soc_update(&tracker, 3.30f, false);
    assert(shown == 50 - kBatteryDisplayMaxStepDown);

    // Continue stepping down toward the lower estimate.
    for (int i = 0; i < 20 && tracker.displayed_percent > 5; ++i) {
        shown = battery_display_soc_update(&tracker, 3.30f, false);
    }
    assert(shown == 5);

    reset_battery_display_soc_tracker(&tracker);
    shown = battery_display_soc_update(&tracker, 3.60f, true);
    // 3.60 charging → lookup 3.50 → 15
    assert(shown == 15);

    // Charging: allow limited upward steps.
    shown = battery_display_soc_update(&tracker, 3.95f, true);
    assert(shown == 15 + kBatteryDisplayMaxStepUpWhileCharging);

    // Charging: tiny downward noise inside deadband is ignored.
    const int before_dip = shown;
    // Feed the same high voltage a few times so EMA catches up, then a tiny dip.
    for (int i = 0; i < 8; ++i) {
        shown = battery_display_soc_update(&tracker, 3.95f, true);
    }
    const int stable = shown;
    shown = battery_display_soc_update(&tracker, 3.94f, true);
    assert(shown >= stable - kBatteryDisplayNoiseDeadbandPercent);
    assert(shown >= before_dip);

    // nullptr tracker still returns an instant estimate.
    assert(battery_display_soc_update(nullptr, 4.12f, false) == 100);

    printf("battery_soc_estimate_host_test: ok\n");
    return 0;
}
