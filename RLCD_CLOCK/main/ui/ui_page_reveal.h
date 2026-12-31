// 滑动翻页分带刷新。只记录已揭示的列，不复制页面或持有 LVGL 对象。
#pragma once

#include "app_display_config.h"
#include <stdint.h>

class UiPageReveal {
public:
    void start(uint32_t now_ms)
    {
        started_ = now_ms;
        step_ = 0;
    }

    bool active() const { return step_ < kSteps; }
    void cancel() { step_ = kSteps; }

    uint32_t wait_ms(uint32_t now_ms) const
    {
        const uint32_t elapsed = now_ms - started_;
        const uint32_t deadline = step_ * kStepMs;
        return active() && elapsed < deadline ? deadline - elapsed : 0;
    }

    // A delayed UI task merges missed bands rather than replaying them.
    bool advance(uint32_t now_ms, int &left, int &right)
    {
        if (!active() || wait_ms(now_ms)) return false;
        right = kDisplayWidth - kWidths[step_] - 1;
        const uint32_t due = (now_ms - started_) / kStepMs;
        step_ = due >= kSteps ? kSteps : due + 1;
        left = kDisplayWidth - kWidths[step_];
        return true;
    }

private:
    // Ease in and out, on 8-column boundaries (4 aligned RLCD column pairs).
    static constexpr int kWidths[] = {0, 24, 72, 144, 224, 296, 352, 384, 400};
    static constexpr uint32_t kSteps = sizeof(kWidths) / sizeof(kWidths[0]) - 1;
    static constexpr uint32_t kStepMs = 16;
    static_assert(kWidths[kSteps] == kDisplayWidth);
    uint32_t started_ = 0;
    uint32_t step_ = kSteps;
};
