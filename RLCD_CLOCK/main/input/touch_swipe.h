// 单指横滑判定；每次接触至多触发一次。
#pragma once
#include "app_display_config.h"
#include "input_tasks.h"
#include <stdint.h>

// CST836U reports are read in five-byte blocks. An UP can still have count=1.
struct TouchReport {
    uint8_t data[10] = {};

    int count() const { return data[2] & 0x0f; }
    bool released() const { return count() == 0 || (count() == 1 && (data[3] & 0x40)); }
    bool needs_coordinates() const { return count() == 1 && !released(); }
    int id() const { return data[5] >> 4; }
    int x() const { return ((data[3] & 15) << 8) | data[4]; }
    int y() const { return ((data[5] & 15) << 8) | data[6]; }
    bool valid() const
    {
        return count() <= 2 && (!needs_coordinates() ||
            (id() < 2 && x() < kDisplayWidth && y() < kDisplayHeight));
    }
};

struct TouchSwipe {
    enum Action { None, Next, Settings, Tap };

    void cancel() { blocked = true; }

    // After a swipe keep looking briefly for lift, not indefinitely on a held finger.
    unsigned wait_ms(uint32_t ms, bool menu = false) const
    {
        if (active && (!blocked || ms - blocked_at < 100)) return 16;
        return menu ? 32 : 64;
    }

    Action update(const TouchReport &report, uint32_t ms, int page,
                  TouchSurface surface = TouchSurface::Work, SettingsTap *tap = nullptr)
    {
        if (report.released()) {
            // Release packets can contain stale coordinates. Use the contact's origin.
            const bool clicked = tap && active && !blocked && surface == origin &&
                                 surface != TouchSurface::Work && surface != TouchSurface::Disabled &&
                                 ms - start <= 500;
            if (clicked) *tap = {x, y};
            *this = {};
            return clicked ? Tap : None;
        }
        if (blocked || surface == TouchSurface::Disabled ||
            !report.needs_coordinates() || !report.valid()) {
            cancel();
            return None;
        }
        if (!active) {
            active = true;
            start = ms;
            x = report.x();
            y = report.y();
            contact = report.id();
            start_page = page;
            origin = surface;
            return None;
        }
        const int dx = report.x() - x, dy = report.y() - y;
        const int horizontal = dx < 0 ? -dx : dx;
        const int vertical = dy < 0 ? -dy : dy;
        if (surface != origin || report.id() != contact || start_page != page ||
            ms - start > 850 || vertical > 48) {
            cancel();
            return None;
        }
        if (surface != TouchSurface::Work) {
            if (horizontal > 12 || vertical > 12 || ms - start > 500) cancel();
            return None;
        }
        if (horizontal < 56 || horizontal < vertical * 2) return None;
        blocked = true;
        blocked_at = ms;
        return dx < 0 ? Next : Settings;
    }

private:
    TouchSurface origin = TouchSurface::Disabled;
    bool active = false, blocked = false;
    int x = 0, y = 0, contact = 0, start_page = 0;
    uint32_t start = 0, blocked_at = 0;
};
