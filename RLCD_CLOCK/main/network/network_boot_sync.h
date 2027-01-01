// 声明启动联网预算、同步流程和任务入口。
#pragma once

inline constexpr int kBootWifiConnectTimeoutMs = 5000;
inline constexpr int kBootNtpRetries = 2;
inline constexpr int kBootStartupBudgetMs = 6000;

constexpr int boot_wifi_wait_ms(int remaining_ms)
{
    if (remaining_ms <= 0) return 0;
    return remaining_ms < kBootWifiConnectTimeoutMs ? remaining_ms : kBootWifiConnectTimeoutMs;
}

int boot_sync_remaining_ms();
void run_boot_connectivity_sync();
void boot_connectivity_task(void *);
