// 验证正常局部刷新保持静默，仅异常全屏刷新输出诊断。
#include "ui_display_diag_policy.h"
#include "ui_display_retry.h"
#include "ui_page_reveal.h"

#include <assert.h>

int main()
{
    DisplayRetry retry;
    int left, right;
    assert(!retry.take(left, right));
    assert(retry.failed(14, 18));
    assert(!retry.failed(40, 60));
    retry.finish();
    assert(retry.take(left, right) && left == 14 && right == 60);
    assert(!retry.failed(14, 60));
    retry.finish();
    assert(retry.take(left, right));
    retry.finish();
    assert(!retry.take(left, right));
    assert(retry.failed(0, 399));
    UiPageReveal reveal;
    assert(!reveal.advance(0, left, right));
    const uint32_t start = UINT32_MAX - 45;
    reveal.start(start);
    int frontier = kDisplayWidth;
    int bands = 0;
    for (unsigned ms = 0; ms < 200; ++ms) {
        if (!reveal.advance(start + ms, left, right)) continue;
        assert(left >= 0 && right >= left && right + 1 == frontier);
        assert(left % 2 == 0 && right % 2 == 1);
        assert(right - left + 1 < kDisplayPartialMaxWidth);
        frontier = left;
        ++bands;
        assert(!reveal.advance(start + ms, left, right));
    }
    assert(bands == 8 && frontier == 0 && !reveal.active());
    reveal.start(10);
    assert(reveal.advance(10, left, right));
    const int first = left;
    assert(reveal.advance(89, left, right) && right == first - 1);
    assert(reveal.wait_ms(89) == 1);
    const int remaining = left;
    assert(reveal.advance(300, left, right) && right == remaining - 1 && left == 0);
    assert(!reveal.active());
    reveal.start(20);
    reveal.cancel();
    assert(!reveal.advance(21, left, right));

    DisplayFlushDiagDecision decision = display_flush_diag_decision(
        true, false, false, 0, false, false);
    assert(decision.close_window);
    assert(!decision.emit_log);

    decision = display_flush_diag_decision(false, true, false, 0, false, false);
    assert(decision.close_window);
    assert(!decision.emit_log);

    decision = display_flush_diag_decision(false, false, true, 0, false, false);
    assert(decision.close_window);
    assert(!decision.emit_log);

    decision = display_flush_diag_decision(false, true, false, 2, false, false);
    assert(decision.close_window);
    assert(decision.emit_log);

    decision = display_flush_diag_decision(false, false, false, 2, false, false);
    assert(!decision.close_window);
    assert(!decision.emit_log);

    decision = display_flush_diag_decision(false, true, false, 2, true, false);
    assert(decision.close_window);
    assert(!decision.emit_log);

    decision = display_flush_diag_decision(false, true, false, 2, false, true);
    assert(decision.close_window);
    assert(!decision.emit_log);
    return 0;
}
