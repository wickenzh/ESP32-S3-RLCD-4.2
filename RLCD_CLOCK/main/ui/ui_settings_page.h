// 声明设置页面的构建、刷新和对象引用清理接口。
#pragma once

struct SettingsNavigationSnapshot;
struct SettingsHit {
    enum Kind { None, Back, Primary, Secondary, Install } kind = None;
    int index = -1;
};

// UI task only: use the visible labels of the last rendered menu.
SettingsHit settings_hit_test(int x, int y, const SettingsNavigationSnapshot &navigation);
void build_settings_page();
bool update_settings_page();
void clear_settings_page_object_refs();
