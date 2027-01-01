// 处理 BOOT 和 KEY 按键输入、页面切换和设置页操作请求。
#include "input_tasks.h"
#include "app_hardware.h"
#include "driver/i2c_master.h"
#include "touch_swipe.h"
#include "esp_timer.h"

#include "active_work_page_state_internal.h"
#include "alarm_services.h"
#include "app_metadata.h"
#include "app_task_readiness.h"
#include "battery_runtime_state.h"
#include "input_button_config.h"
#include "input_button_wait_policy.h"
#include "network_diagnostics_state.h"
#include "network_sync_requests.h"
#include "ota_services.h"
#include "ota_runtime_state.h"
#include "pomodoro_services.h"
#include "runtime_health.h"
#include "task_notification_target.h"
#include "ui_info_page_state.h"
#include "ui_settings_activity_state.h"
#include "ui_settings_feedback.h"
#include "ui_settings_navigation.h"
#include "ui_runtime_schedule.h"
#include "ui_task_notify.h"
#include "ui_work_page_catalog.h"
#include "wifi_portal_state.h"

#include "esp_sleep.h"
#include "esp_log.h"
#include "freertos/task.h"
#include <atomic>

#define BUTTON_GPIO_CONFIG_FAILED_LOG_FORMAT "button gpio config failed: %s"
#define BUTTON_GPIO_CONFIG_RETRY_LOG_FORMAT \
    "button gpio config failed: %s; retrying attempt=%u/%u"
#define BUTTON_ISR_SERVICE_FAILED_LOG_FORMAT "button gpio isr service failed: %s; using polling fallback"
#define BUTTON_ISR_HANDLER_FAILED_LOG_FORMAT "button gpio %d isr handler failed: %s; using polling fallback"
#define BUTTON_WAKEUP_FAILED_LOG_FORMAT "button light sleep wakeup failed: %s; using polling fallback"
#define BUTTON_EDGE_WAKEUP_READY_LOG_FORMAT "button edge wakeup ready"
#define BUTTON_SWITCH_WORK_PAGE_LOG_FORMAT "switch work page: %d"
#define BUTTON_SHOW_SETTINGS_LOG_FORMAT "key button clicked, showing settings page"

namespace {
constexpr int kButtonDebounceMs = 18;
constexpr int kButtonLongPressMs = 1200;
constexpr int kButtonBusyFeedbackMs = 2000;
constexpr uint64_t kBootButtonPinMask = 1ULL << kBootButtonGpio;
constexpr uint64_t kKeyButtonPinMask = 1ULL << kKeyButtonGpio;
constexpr uint64_t kButtonInputPinMask = kBootButtonPinMask | kKeyButtonPinMask;
constexpr TickType_t kButtonDebounceTicks = pdMS_TO_TICKS(kButtonDebounceMs);
constexpr TickType_t kButtonLongPressTicks = pdMS_TO_TICKS(kButtonLongPressMs);
constexpr const char *kSettingsBusyFeedbackText = "请等待操作完成";
TaskNotificationTarget s_button_task_target;

static_assert(kButtonLongPressMs > kButtonDebounceMs,
              "button long-press duration must be longer than debounce duration");
static_assert(kBootButtonPinMask != 0, "BOOT button pin mask must not be empty");
static_assert(kKeyButtonPinMask != 0, "KEY button pin mask must not be empty");
static_assert(kButtonInputPinMask == (kBootButtonPinMask | kKeyButtonPinMask),
              "button input pin mask must include BOOT and KEY");
static_assert(kButtonLongPressTicks > kButtonDebounceTicks,
              "button long-press tick duration must be longer than debounce duration");
static_assert(kButtonGpioConfigMaxAttempts > 1,
              "button GPIO configuration must retain a retry opportunity");
static_assert(kButtonGpioConfigRetryDelayMs > 0,
              "button GPIO configuration retry delay must be positive");
static_assert(kButtonIdlePollMs <= kButtonLowRefreshIdlePollMs,
              "low-refresh fallback polling must not wake more often than idle polling");
static_assert(kButtonActivePollMs <= kButtonIdlePollMs,
              "active button polling must stay at least as responsive as idle polling");
static_assert(kButtonPressedPollMs <= kButtonActivePollMs,
              "pressed button polling must stay at least as responsive as active polling");

bool button_press_is_short(TickType_t held)
{
    return held >= kButtonDebounceTicks &&
           held < kButtonLongPressTicks;
}

bool button_press_is_long(TickType_t held)
{
    return held >= kButtonLongPressTicks;
}

void return_to_system_settings_item(int selection, TickType_t now)
{
    settings_page_request();
    enter_settings_system_item_navigation(selection);
    settings_activity_record(now);
}

void enter_settings_primary_menu(TickType_t now)
{
    info_page_clear();
    settings_page_request();
    enter_settings_primary_navigation();
    settings_activity_record(now);
}

void handle_settings_key_long_or_busy()
{
    if (!is_settings_sync_busy() && !ota_flow_active()) {
        handle_settings_key_long();
        return;
    }
    set_settings_feedback(kSettingsBusyFeedbackText, kButtonBusyFeedbackMs);
}

void IRAM_ATTR notify_button_edge(void *)
{
    BaseType_t higher_priority_task_woken = pdFALSE;
    if (!s_button_task_target.notify_from_isr(&higher_priority_task_woken)) {
        return;
    }
    if (higher_priority_task_woken == pdTRUE) {
        portYIELD_FROM_ISR();
    }
}

constexpr uint8_t kTouchAddress = 0x15;
constexpr int kTouchTransferTimeoutMs = 8;
constexpr unsigned kTouchFailureLimit = 4;
constexpr unsigned kTouchRetryMs = 250;
std::atomic<TouchSurface> s_touch_surface{TouchSurface::Disabled};
// One outstanding release at most. Physical keys and page transitions invalidate it.
std::atomic<uint32_t> s_settings_tap{0};
std::atomic<int> s_swipe_route{-1};
std::atomic<bool> s_touch_enabled{false};
i2c_master_dev_handle_t s_touch_device = nullptr;
TouchSwipe s_swipe;

bool read_touch_block(uint8_t offset, TouchReport &report)
{
    // Keep the STOP between register selection and the five-byte read.
    return i2c_master_transmit(s_touch_device, &offset, 1, kTouchTransferTimeoutMs) == ESP_OK &&
           i2c_master_receive(s_touch_device, report.data + offset, 5, kTouchTransferTimeoutMs) == ESP_OK;
}

bool read_touch(TouchReport &report)
{
    return read_touch_block(0, report) &&
           (!report.needs_coordinates() || read_touch_block(5, report)) &&
           report.valid();
}

void disable_touch()
{
    s_touch_enabled.store(false);
    if (i2c_master_bus_rm_device(s_touch_device) == ESP_OK) {
        s_touch_device = nullptr;
    } else {
        ESP_LOGW(TAG, "Touch handle retained until reboot");
    }
}

void start_touch()
{
    auto bus = app_i2c().Get_I2cBusHandle();
    if (!bus || i2c_master_probe(bus, kTouchAddress, 30) != ESP_OK) {
        ESP_LOGI(TAG, "Touch absent: buttons only");
        return;
    }
    i2c_device_config_t dev = {};
    dev.dev_addr_length = I2C_ADDR_BIT_LEN_7;
    dev.device_address = kTouchAddress;
    dev.scl_speed_hz = 400000;
    if (i2c_master_bus_add_device(bus, &dev, &s_touch_device) != ESP_OK) {
        ESP_LOGW(TAG, "Touch registration failed: buttons only");
        return;
    }
    TouchReport report;
    if (read_touch(report)) {
        if (!report.released()) s_swipe.cancel();
        s_touch_enabled.store(true);
        ESP_LOGI(TAG, "Touch enabled: CST836U test");
        return;
    }
    disable_touch();
    ESP_LOGW(TAG, "Touch setup failed: buttons only");
}

bool touch_available(TouchSurface surface)
{
    if (surface != s_touch_surface.load() || battery_low_mode_load()) return false;
    const auto pages = ui_runtime_surface_snapshot_load();
    if (pages.setup_portal_active) return false;
    if (surface == TouchSurface::OtaConfirm) {
        return pages.settings_requested && !pages.info_requested &&
               !pages.network_diag_requested && !is_settings_sync_busy() &&
               ota_runtime_state_load() == kOtaAvailable && ota_flow_active();
    }
    if (ota_flow_active()) return false;
    switch (surface) {
    case TouchSurface::Work:
        return !pages.auxiliary_page_requested();
    case TouchSurface::Settings:
        return pages.settings_requested && !pages.info_requested &&
               !pages.network_diag_requested && !is_settings_sync_busy();
    case TouchSurface::Info:
        return pages.info_requested && !pages.settings_requested;
    case TouchSurface::Diagnostics:
        return pages.network_diag_requested && !pages.settings_requested;
    default:
        return false;
    }
}

void dispatch_menu_tap(TouchSurface surface, const SettingsTap &tap)
{
    if (surface == TouchSurface::Settings || surface == TouchSurface::OtaConfirm) {
        const uint32_t packed = (static_cast<uint32_t>(tap.x + 1) << 16) |
                                static_cast<uint32_t>(tap.y) |
                                (surface == TouchSurface::OtaConfirm ? 0x8000u : 0u);
        uint32_t empty = 0;
        if (!s_settings_tap.compare_exchange_strong(empty, packed)) return;
    } else {
        // Auxiliary pages only accept the title or the existing return hint.
        if (tap.y >= 52 && tap.y < (surface == TouchSurface::Info ? 244 : 268)) return;
        if (surface == TouchSurface::Info) {
            info_page_clear();
            return_to_system_settings_item(kSystemSettingsInfoItem, xTaskGetTickCount());
        } else if (surface == TouchSurface::Diagnostics) {
            cancel_network_diagnostics_sync();
            network_diag_page_clear();
            return_to_system_settings_item(kSystemSettingsNetworkDiagItem, xTaskGetTickCount());
        }
    }
    notify_ui_task();
}

TickType_t touch_wait_ticks(bool button_transition)
{
    if (!s_touch_enabled.load()) return portMAX_DELAY;
    const TouchSurface surface = s_touch_surface.load();
    if (surface == TouchSurface::Disabled) {
        s_swipe.cancel();
        return portMAX_DELAY;
    }
    if (button_transition || !touch_available(surface)) {
        s_swipe.cancel();
        return pdMS_TO_TICKS(button_transition ? 16 : kTouchRetryMs);
    }
    static unsigned failures = 0;
    TouchReport report;
    if (!read_touch(report)) {
        s_swipe.cancel();
        if (++failures >= kTouchFailureLimit) {
            disable_touch();
            ESP_LOGW(TAG, "Touch disabled: read fault");
            return portMAX_DELAY;
        }
        return pdMS_TO_TICKS(kTouchRetryMs);
    }
    failures = 0;
    const uint32_t ms = static_cast<uint32_t>(esp_timer_get_time() / 1000);
    const int page = active_work_page_load();
    SettingsTap tap = {};
    const auto action = s_swipe.update(report, ms, page, surface, &tap);
    const TickType_t wait = pdMS_TO_TICKS(s_swipe.wait_ms(ms, surface != TouchSurface::Work));
    if (action == TouchSwipe::None) return wait;
    // A button edge or a surface change can arrive while the bus is occupied.
    if (!gpio_get_level(kBootButtonGpio) || !gpio_get_level(kKeyButtonGpio) ||
        !touch_available(surface) || alarm_stop_ringing_from_button() ||
        pomodoro_stop_alert_from_button()) return wait;
    if (action == TouchSwipe::Tap) {
        dispatch_menu_tap(surface, tap);
        return wait;
    }
    if (action == TouchSwipe::Next) {
        const int next = next_enabled_work_page(page);
        if (next == page) return wait;
        s_swipe_route.store(page * kWorkPageCount + next);
        active_work_page_store(next);
    } else {
        enter_settings_primary_menu(xTaskGetTickCount());
    }
    notify_ui_task();
    return wait;
}

void disable_button_interrupts()
{
    (void)gpio_set_intr_type(kBootButtonGpio, GPIO_INTR_DISABLE);
    (void)gpio_set_intr_type(kKeyButtonGpio, GPIO_INTR_DISABLE);
}

void remove_button_isr_handlers(bool boot_registered, bool key_registered)
{
    if (boot_registered) {
        (void)gpio_isr_handler_remove(kBootButtonGpio);
    }
    if (key_registered) {
        (void)gpio_isr_handler_remove(kKeyButtonGpio);
    }
    disable_button_interrupts();
}

bool configure_button_gpio_with_retry(const gpio_config_t &config)
{
    for (unsigned attempt = 1;
         attempt <= kButtonGpioConfigMaxAttempts;
         ++attempt) {
        const esp_err_t err = gpio_config(&config);
        if (err == ESP_OK) {
            return true;
        }
        if (!button_gpio_config_retry_due(attempt, err == ESP_OK)) {
            ESP_LOGE(TAG,
                     BUTTON_GPIO_CONFIG_FAILED_LOG_FORMAT,
                     esp_err_to_name(err));
            return false;
        }
        ESP_LOGW(TAG,
                 BUTTON_GPIO_CONFIG_RETRY_LOG_FORMAT,
                 esp_err_to_name(err),
                 static_cast<unsigned>(attempt + 1U),
                 kButtonGpioConfigMaxAttempts);
        vTaskDelay(pdMS_TO_TICKS(kButtonGpioConfigRetryDelayMs));
    }
    return false;
}

bool setup_button_edge_wakeup()
{
    esp_err_t err = gpio_install_isr_service(0);
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) {
        ESP_LOGW(TAG, BUTTON_ISR_SERVICE_FAILED_LOG_FORMAT, esp_err_to_name(err));
        disable_button_interrupts();
        return false;
    }

    bool boot_registered = false;
    bool key_registered = false;
    err = gpio_isr_handler_add(kBootButtonGpio, notify_button_edge, nullptr);
    if (err == ESP_OK) {
        boot_registered = true;
    } else {
        ESP_LOGW(TAG,
                 BUTTON_ISR_HANDLER_FAILED_LOG_FORMAT,
                 static_cast<int>(kBootButtonGpio),
                 esp_err_to_name(err));
        remove_button_isr_handlers(boot_registered, key_registered);
        return false;
    }

    err = gpio_isr_handler_add(kKeyButtonGpio, notify_button_edge, nullptr);
    if (err == ESP_OK) {
        key_registered = true;
    } else {
        ESP_LOGW(TAG,
                 BUTTON_ISR_HANDLER_FAILED_LOG_FORMAT,
                 static_cast<int>(kKeyButtonGpio),
                 esp_err_to_name(err));
        remove_button_isr_handlers(boot_registered, key_registered);
        return false;
    }

    err = esp_sleep_enable_ext1_wakeup_io(kButtonInputPinMask, ESP_EXT1_WAKEUP_ANY_LOW);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, BUTTON_WAKEUP_FAILED_LOG_FORMAT, esp_err_to_name(err));
        remove_button_isr_handlers(boot_registered, key_registered);
        return false;
    }

    ESP_LOGI(TAG, BUTTON_EDGE_WAKEUP_READY_LOG_FORMAT);
    return true;
}
} // namespace

bool input_touch_enabled()
{
    return s_touch_enabled.load();
}

void input_set_touch_surface(TouchSurface surface)
{
    if (s_touch_surface.load() == surface) return;
    s_settings_tap.store(0);
    s_swipe_route.store(-1);
    s_touch_surface.store(surface);
    if (s_touch_enabled.load()) {
        (void)s_button_task_target.notify();
    }
}

bool input_take_page_swipe(int from, int to)
{
    return s_swipe_route.exchange(-1) == from * kWorkPageCount + to;
}

bool input_take_settings_tap(SettingsTap &tap)
{
    const uint32_t packed = s_settings_tap.exchange(0);
    const auto surface = (packed & 0x8000u) ? TouchSurface::OtaConfirm : TouchSurface::Settings;
    if (!packed || s_touch_surface.load() != surface ||
        !s_touch_enabled.load() || !gpio_get_level(kBootButtonGpio) ||
        !gpio_get_level(kKeyButtonGpio) || !touch_available(surface)) {
        return false;
    }
    tap = {static_cast<int>(packed >> 16) - 1, static_cast<int>(packed & 0x7fff)};
    return true;
}

void button_task(void *)
{
    gpio_config_t button = {};
    button.intr_type = GPIO_INTR_ANYEDGE;
    button.mode = GPIO_MODE_INPUT;
    button.pin_bit_mask = kButtonInputPinMask;
    button.pull_down_en = GPIO_PULLDOWN_DISABLE;
    button.pull_up_en = GPIO_PULLUP_ENABLE;
    if (!configure_button_gpio_with_retry(button)) {
        vTaskDelete(nullptr);
        return;
    }

    s_button_task_target.publish(xTaskGetCurrentTaskHandle());
    const bool edge_wakeup_ready = setup_button_edge_wakeup();
    regular_app_task_mark_ready(RegularAppTaskId::kButton);
    if (edge_wakeup_ready) start_touch();

    TickType_t boot_pressed_since = 0;
    TickType_t key_pressed_since = 0;
    bool key_press_opened_settings = false;
    bool key_long_handled = false;
    bool boot_press_stopped_alert = false;
    bool key_press_stopped_alert = false;

    for (;;) {
        runtime_health_record_current_task_stack(RegularAppTaskId::kButton);
        TickType_t now = xTaskGetTickCount();
        bool boot_pressed = gpio_get_level(kBootButtonGpio) == 0;
        bool key_pressed = gpio_get_level(kKeyButtonGpio) == 0;
        const bool button_was_down = boot_pressed_since != 0 || key_pressed_since != 0;
        if (boot_pressed || key_pressed) {
            s_settings_tap.store(0);
            s_swipe_route.store(-1);
        }

        if (boot_pressed) {
            if (boot_pressed_since == 0) {
                boot_pressed_since = now;
                boot_press_stopped_alert = alarm_stop_ringing_from_button() ||
                                           pomodoro_stop_alert_from_button();
                if (settings_page_requested()) {
                    settings_activity_record(now);
                }
            }
        } else {
            if (boot_pressed_since != 0 && boot_press_stopped_alert) {
                // 提醒音播放期间任意按键只负责停止音频，不继续执行原按键动作。
            } else if (boot_pressed_since != 0 && settings_page_requested()) {
                TickType_t held = now - boot_pressed_since;
                if (button_press_is_short(held)) {
                    settings_activity_record_action(now);
                    notify_ui_task();
                } else {
                    settings_activity_record(now);
                }
            } else if (boot_pressed_since != 0 &&
                       !info_page_requested() &&
                       !network_diag_page_requested() &&
                       !setup_portal_active_load() &&
                       !battery_low_mode_load()) {
                TickType_t held = now - boot_pressed_since;
                if (button_press_is_short(held)) {
                    int next_page = next_enabled_work_page(active_work_page_load());
                    active_work_page_store(next_page);
                    ESP_LOGI(TAG, BUTTON_SWITCH_WORK_PAGE_LOG_FORMAT, next_page + 1);
                    notify_ui_task();
                }
            }
            boot_pressed_since = 0;
            boot_press_stopped_alert = false;
        }

        if (key_pressed) {
            if (key_pressed_since == 0) {
                key_pressed_since = now;
                key_press_opened_settings = false;
                key_long_handled = false;
                key_press_stopped_alert = alarm_stop_ringing_from_button() ||
                                          pomodoro_stop_alert_from_button();
                if (settings_page_requested()) {
                    settings_activity_record(now);
                }
                if (!key_press_stopped_alert &&
                    !settings_page_requested() && !info_page_requested() && !network_diag_page_requested()) {
                    ESP_LOGI(TAG, BUTTON_SHOW_SETTINGS_LOG_FORMAT);
                    enter_settings_primary_menu(now);
                    key_press_opened_settings = true;
                    notify_ui_task();
                }
            } else if (!key_press_stopped_alert &&
                       !key_press_opened_settings &&
                       !key_long_handled &&
                       settings_page_requested() &&
                       button_press_is_long(now - key_pressed_since)) {
                settings_activity_record(now);
                handle_settings_key_long_or_busy();
                key_long_handled = true;
                notify_ui_task();
            } else if (!key_long_handled &&
                       info_page_requested() &&
                       !settings_page_requested() &&
                       button_press_is_long(now - key_pressed_since)) {
                info_page_clear();
                return_to_system_settings_item(kSystemSettingsInfoItem, now);
                key_long_handled = true;
                notify_ui_task();
            } else if (!key_long_handled &&
                       network_diag_page_requested() &&
                       !settings_page_requested() &&
                       button_press_is_long(now - key_pressed_since)) {
                cancel_network_diagnostics_sync();
                network_diag_page_clear();
                return_to_system_settings_item(kSystemSettingsNetworkDiagItem, now);
                key_long_handled = true;
                notify_ui_task();
            }
        } else {
            if (key_pressed_since != 0 &&
                !key_press_stopped_alert &&
                !key_press_opened_settings && !key_long_handled && settings_page_requested()) {
                TickType_t held = now - key_pressed_since;
                if (button_press_is_long(held)) {
                    settings_activity_record(now);
                    handle_settings_key_long_or_busy();
                    notify_ui_task();
                } else if (button_press_is_short(held)) {
                    settings_activity_record(now);
                    if (!is_settings_sync_busy() && !ota_flow_active()) {
                        handle_settings_key_short();
                    } else {
                        set_settings_feedback(kSettingsBusyFeedbackText, kButtonBusyFeedbackMs);
                        notify_ui_task();
                    }
                }
            }
            if (key_pressed_since != 0 && settings_page_requested()) {
                settings_activity_record(now);
            }
            key_pressed_since = 0;
            key_press_opened_settings = false;
            key_long_handled = false;
            key_press_stopped_alert = false;
        }
        const bool press_tracking_active =
            boot_pressed_since != 0 || key_pressed_since != 0;
        if (button_task_can_wait_for_edge(edge_wakeup_ready,
                                          boot_pressed,
                                          key_pressed,
                                          press_tracking_active)) {
            const TickType_t wait = touch_wait_ticks(button_was_down);
            if (wait != portMAX_DELAY) {
                (void)ulTaskNotifyTake(pdTRUE, wait);
            } else {
                (void)ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
            }
            continue;
        }

        const bool any_button_pressed = boot_pressed || key_pressed;
        bool interactive_surface = false;
        bool low_refresh_surface = false;
        if (!any_button_pressed) {
            const int active_page = active_work_page_load();
            const bool low_battery_mode = battery_low_mode_load();
            const UiRuntimeSurfaceSnapshot interactive_surfaces =
                ui_runtime_surface_snapshot_load();
            interactive_surface =
                interactive_surfaces.interactive_surface_requested();
            low_refresh_surface =
                low_battery_mode ||
                (is_work_page_enabled(active_page) &&
                 work_page_uses_low_refresh_idle(active_page));
        }
        const int delay_ms = button_task_poll_delay_ms(any_button_pressed,
                                                       interactive_surface,
                                                       low_refresh_surface);
        vTaskDelay(pdMS_TO_TICKS(delay_ms));
    }
}
