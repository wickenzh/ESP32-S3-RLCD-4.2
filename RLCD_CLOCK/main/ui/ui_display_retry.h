// 收集传输失败的列范围，每次只调度一次主动补刷。
#pragma once

// All access is serialized by the LVGL lock. A failed repair stays pending
// for a natural UI wakeup instead of scheduling a tight redraw loop.
struct DisplayRetry {
    int left = 0;
    int right = -1;
    bool repairing = false;
    bool failed_this_frame = false;

    bool failed(int first, int last)
    {
        const bool empty = right < left;
        if (empty || first < left) left = first;
        if (empty || last > right) right = last;
        failed_this_frame = true;
        return empty && !repairing;
    }

    bool take(int &first, int &last)
    {
        if (right < left || repairing) return false;
        first = left;
        last = right;
        right = -1;
        repairing = true;
        failed_this_frame = false;
        return true;
    }

    void finish()
    {
        repairing = false;
        failed_this_frame = false;
    }
};
