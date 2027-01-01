// 验证设置页共享布局坐标、容量和越界保护保持稳定。
#include "ui_settings_layout.h"

#include <assert.h>

int main()
{
    using namespace ui_settings_layout;

    static_assert(kSettingsListRowCount == 8,
                  "settings list must cover every secondary slot");
    static_assert(kSettingsGridCapacity == 8,
                  "settings compact grid must remain four rows by two columns");

    assert(kSettingsPrimaryX == 12);
    assert(kSettingsPrimaryW == 112);
    assert(kSettingsSecondaryX == 150);
    assert(kSettingsSecondaryW == 228);
    assert(kSettingsSecondaryH == 30);
    assert(!ota_install_hit(260, 160, true));
    assert(!ota_install_hit(260, 228, false));
    assert(!ota_install_hit(110, 228, true));
    assert(ota_install_hit(260, 228, true));
    assert(kSettingsGridSwitchLabelRightPadding >=
           kSettingsGridColW - kSettingsGridSwitchDotXOffset +
               kSettingsGridSwitchLabelDotGap);

    const GridCell first = settings_grid_cell(0);
    const GridCell second = settings_grid_cell(1);
    const GridCell final = settings_grid_cell(7);
    assert(first.x == 150 && first.y == 66);
    assert(second.x == 267 && second.y == 66);
    assert(final.x == 267 && final.y == 183);

    assert(!settings_grid_index_valid(-1));
    assert(!settings_grid_index_valid(kSettingsGridCapacity));
    const GridCell invalid = settings_grid_cell(kSettingsGridCapacity);
    assert(invalid.x == -1 && invalid.y == -1);

    auto hit = [](int x, int y, int left, int top, int width, bool ota = false) {
        return settings_touch_contains(x, y, left, top, left + width - 1,
                                       top + kSettingsSecondaryH - 1, ota);
    };
    assert(hit(2, 62, 12, 66, 112));
    assert(hit(133, 217, 12, 183, 112));
    assert(!hit(134, 80, 12, 66, 112));
    assert(!hit(139, 80, 150, 66, 228));
    assert(hit(140, 100, 150, 66, 228));
    assert(hit(387, 101, 150, 105, 228));
    assert(hit(263, 80, 150, 66, 111));
    assert(hit(264, 80, 267, 66, 111));
    assert(hit(300, 175, 150, 144, 228, true));
    assert(!hit(300, 176, 150, 144, 228, true));
    for (int y = 0; y < 300; ++y) {
        for (int x = 0; x < 400; ++x) {
            int hits = 0;
            for (int row = 0; row < 4; ++row) {
                hits += hit(x, y, kSettingsPrimaryX, kSettingsListRowY[row], kSettingsPrimaryW);
                hits += hit(x, y, kSettingsGridLeftX, kSettingsGridRowY[row], kSettingsGridColW);
                hits += hit(x, y, kSettingsGridRightX, kSettingsGridRowY[row], kSettingsGridColW);
            }
            const bool inside = ((x >= 2 && x <= 133) || (x >= 140 && x <= 387)) &&
                                y >= 62 && y <= 217;
            assert(hits == (inside ? 1 : 0));
        }
    }
    return 0;
}
