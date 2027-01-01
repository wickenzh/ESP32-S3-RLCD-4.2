// 统一定义固件设置页与 SDL 预览共用的固定布局坐标。
#pragma once

#include <stddef.h>

namespace ui_settings_layout {

struct GridCell {
    int x;
    int y;
};

inline constexpr int kSettingsPrimaryX = 12;
inline constexpr int kSettingsPrimaryW = 112;
inline constexpr int kSettingsSecondaryX = 150;
inline constexpr int kSettingsSecondaryW = 228;
inline constexpr int kSettingsSecondaryH = 30;
inline constexpr int kSettingsSwitchDotX = 362;
inline constexpr int kSettingsSwitchDotYOffset = 8;
inline constexpr int kSettingsSwitchDotSize = 12;
inline constexpr int kSettingsListRowY[] = {66, 105, 144, 183, 222, 222, 222, 222};
inline constexpr int kSettingsGridRowY[] = {66, 105, 144, 183};
inline constexpr size_t kSettingsListRowCount =
    sizeof(kSettingsListRowY) / sizeof(kSettingsListRowY[0]);
inline constexpr size_t kSettingsGridRowCount =
    sizeof(kSettingsGridRowY) / sizeof(kSettingsGridRowY[0]);
inline constexpr int kSettingsGridColumns = 2;
inline constexpr int kSettingsGridLeftX = 150;
inline constexpr int kSettingsGridRightX = 267;
inline constexpr int kSettingsGridColW = 111;
inline constexpr int kSettingsGridSwitchTextXOffset = 83;
inline constexpr int kSettingsGridSwitchTextYOffset = 7;
inline constexpr int kSettingsGridSwitchDotXOffset = 93;
inline constexpr int kSettingsGridSwitchDotYOffset = 9;
inline constexpr int kSettingsGridLabelPadding = 4;
inline constexpr int kSettingsGridSwitchLabelLeftPadding = 0;
inline constexpr int kSettingsGridSwitchLabelRightPadding = 22;
inline constexpr int kSettingsGridSwitchLabelDotGap = 4;
inline constexpr int kSettingsSystemLongItemY = 144;
inline constexpr int kOtaInstallHintY = 218;
constexpr bool ota_install_hit(int x, int y, bool visible)
{
    return visible && x >= kSettingsSecondaryX && x < kSettingsSecondaryX + kSettingsSecondaryW &&
           y >= kOtaInstallHintY - 8 && y < kOtaInstallHintY + 28;
}
static_assert(kOtaInstallHintY - 8 > kSettingsSystemLongItemY + kSettingsSecondaryH + 2);
inline constexpr int kSettingsDisplayLongItemY = 183;

// Inclusive LVGL label bounds. Split each gap exactly once; keep the central
// divider and the OTA status line outside the adjacent touch targets.
constexpr bool settings_touch_contains(int x, int y, int left, int top, int right, int bottom,
                                       bool ota_row)
{
    constexpr int side = 10;
    constexpr int row_gap = kSettingsListRowY[1] - kSettingsListRowY[0] - kSettingsSecondaryH;
    constexpr int grid_gap = kSettingsGridRightX - kSettingsGridLeftX - kSettingsGridColW;
    static_assert(kSettingsPrimaryX + kSettingsPrimaryW + 2 * side < kSettingsSecondaryX);
    const bool grid = right - left + 1 == kSettingsGridColW;
    const int before = grid && left == kSettingsGridRightX ? grid_gap / 2 : side;
    const int after = grid && left == kSettingsGridLeftX ? grid_gap - grid_gap / 2 : side;
    return x >= left - before && x <= right + after &&
           y >= top - row_gap / 2 && y <= bottom + (ota_row ? 2 : row_gap - row_gap / 2);
}

static_assert(kSettingsGridSwitchLabelRightPadding >=
                  kSettingsGridColW - kSettingsGridSwitchDotXOffset +
                      kSettingsGridSwitchLabelDotGap,
              "switch labels must reserve a separate region for the status dot");

inline constexpr int kSettingsGridCapacity =
    static_cast<int>(kSettingsGridRowCount) * kSettingsGridColumns;

constexpr bool settings_grid_index_valid(int index)
{
    return index >= 0 && index < kSettingsGridCapacity;
}

constexpr GridCell settings_grid_cell(int index)
{
    if (!settings_grid_index_valid(index)) {
        return {-1, -1};
    }
    const int column = index % kSettingsGridColumns;
    const int row = index / kSettingsGridColumns;
    return {
        column == 0 ? kSettingsGridLeftX : kSettingsGridRightX,
        kSettingsGridRowY[row],
    };
}

} // namespace ui_settings_layout
