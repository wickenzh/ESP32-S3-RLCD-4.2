# WeatherClock Detailed User Guide

[Quick guide](User.md) · [Simplified Chinese](User_Detailed_zh.md) · [Traditional Chinese](User_Detailed_zh_TW.md) · [Japanese](User_Detailed_ja.md)

This guide covers the current eight-page firmware. The device UI is primarily in Simplified Chinese; translated documentation does not add a firmware language selector. Read the release-specific upgrade notes before updating.

## 1. First-time setup

1. Power on and wait for startup. A new or factory-reset device enters setup mode.
2. Connect your phone or computer to the WeatherClock hotspot shown on the screen. Use the password displayed by the device.
3. Open the captive portal, or enter `http://192.168.4.1/` manually. Keep the connection even if your phone reports no internet; temporarily disable automatic switching to mobile data.
4. For online use, enter the primary Wi-Fi network and password, your QWeather API Key, and your account-specific API Host. A backup network and weather city are optional.
5. Submit and wait for validation. On success, the device closes setup and opens its home page. On failure, correct the indicated field rather than repeatedly resetting the device.

API Host is the domain assigned in your QWeather console. Enter the domain, not an API path, key, or retired shared hostname. If weather validation fails, check the Host, Key, service permissions, and connection together.

Saved Wi-Fi credentials alone are not a complete weather configuration. Use your own weather account and do not rely on publicly shared keys.

## 2. Buttons and status bar

| Button | Work page | Settings |
| --- | --- | --- |
| Short BOOT press | Next enabled page | Confirm or change the selected item |
| Short KEY press | Open settings | Move selection |
| Hold KEY | Follow the current screen prompt | Back one level, then back to the work page |

Settings close after about 30 seconds of inactivity. Sorting actions restart this timer. During an alarm or focus-completion sound, either button stops the sound and consumes that press.

The battery icon is an estimate. Blinking indicates inferred charging, not USB presence. The Wi-Fi icon means the radio is on, not necessarily that internet access works. The speaker and alarm icons indicate enabled reminders and a one-shot alarm.

A small header clock appears only where the main content does not already show time, including when the AI clock is occupied by a focus timer. The day-progress strip tracks the day. Small changes normally use partial redraws; page switches and large changes may require a full redraw.

### Monochrome touch controls (v1.7.0 and later)

The ESP32-S3-Touch-RLCD-4.2B shares its firmware with the original and non-touch 4.2B boards. The clock detects the CST836U at startup. No setting is required. **Do not install this firmware on the three-color Touch 4.2C.**

| Screen | Action |
| --- | --- |
| Work pages | Swipe left with one finger to advance in your saved order. Disabled pages are skipped, and the last page wraps to the first. Swipe right to open Settings. |
| Settings | Tap Network, Sound, Display, or System on the left, then tap an item on the right. The action takes effect when you lift your finger. |
| Display: page visibility | Tap a page name to toggle it. Keep at least one non-AI page enabled. |
| Display: page order | Only enabled pages appear. Tap a page to swap it with the next one and save the order. No dragging is needed. |
| Back | Tap the Settings title to exit. In either page management view, it takes you back to Display first. In System Info and Network Diagnostics, tap the title or the return area at the bottom. |
| System | Tap Check for updates to start. Tap the separate install prompt below to confirm, or the title to cancel. Repeating the first tap never installs an update. On v1.7.0 use BOOT. Tapping Factory reset opens a prompt; only BOOT confirms the reset. |

Swipes have a short horizontal transition. Button presses switch pages immediately. Tap targets extend beyond the outlines but exclude the center divider. Lift your finger between gestures. Wait for sync or updates to finish. Touch is suspended during setup and in low-battery mode. Buttons take priority and remain available if repeated read errors disable touch. Restart to detect the controller again.

## 3. Work pages

| Page | Main content | Refresh behavior |
| --- | --- | --- |
| Weather Clock | Large clock, weather, warnings, GIF, local readings | Seconds for time; weather synchronized as needed at hour boundaries |
| Picture Clock | Image, minute clock, daily text | Minute clock; configured image rotation |
| Weather Board | Current weather, forecast, air quality, wind, sunrise/sunset, advice | Shared weather cache; minute countdown to sunrise/sunset |
| Temperature & Humidity Clock | Hours/minutes/seconds, readings, trends, date | Second clock; scheduled sensor samples |
| Calendar | Month, lunar dates, holidays, today | On entry or date changes |
| Temperature & Humidity History | Last 24 hours of local readings | Hourly samples recorded in the background |
| Xiaozhi AI | Wake word, conversation, subtitles, tools | Session and timer events |
| Aggregate Clock | Second clock, today's weather, dates, local readings | Reuses the same time, weather, and sensor services |

The Aggregate Clock background follows the weather data. Fog appears as layered horizontal bands; the background is not animated, while the clock continues to update every second.

The history graph uses smooth lines through the original hourly readings and keeps the minimum/maximum markers. Missing readings leave gaps; smoothing neither changes recorded values nor fills missing samples.

Weather-service temperature and the onboard sensor describe different locations. Trend arrows compare rolling averages of valid samples from the last four hours; samples accumulate again after reboot.

Built-in images match the weekday and change at midnight. Uploaded galleries take priority and can rotate every 30 minutes, 1, 6, 12, or 24 hours, aligned to midnight. Daily text has its own cache.

The Picture Clock bottom line can also use custom text. In WeatherClock Studio, open the Create assets page and fill in Image clock caption. The limit is 22 characters (Chinese, English, and punctuation each count as 1). The text is written with the custom asset pack and takes effect after a reboot. Custom text stays fixed and does not refresh every 24 hours. While it is active, the device no longer fetches daily text, and Settings → Network shows "自定义文字已生效".

Weather Board advice is based on today's forecast, so an umbrella recommendation can be valid even when current conditions are clear. Old cached data can remain after a failed request. The bottom advice is built-in local wording, not a sentence returned by the weather API. It is computed from that day's forecast (it does not keep a stale API advice field). The same condition may have a few variants that rotate by date; the wording stays the same when you refresh on the same day.

## 4. Networks, city, and offline use

Two Wi-Fi profiles are supported. After repeated failure of the preferred profile, the device tries the other; a successful backup becomes preferred. If both fail, retries are delayed. Enter setup to change credentials.

An empty city field uses automatic IP-based location, which may be inaccurate. Set a city through setup, WeatherClock Studio, or the AI weather-city tool. Use a real, unambiguous place name and check the resolved city, especially for duplicate names.

Automatic IP location is kept in memory for up to six hours on the same Wi-Fi slot, SSID, and local address. A profile/slot change or a changed local address triggers a fresh lookup. If the result is still inaccurate, set a manual city.

The weather-city item in Network settings can clear the manual city after confirmation and return to automatic location. Weather refresh is then requested; it can be deferred while voice or other resource-heavy work is active.

For offline setup, leave Wi-Fi blank and supply a valid local date and time. No weather Key or Host is needed. When using Wi-Fi, the offline date/time fields may remain empty.

Offline mode stops ordinary networking and prevents enabling Weather Clock, Picture Clock, Weather Board, Xiaozhi AI, and Aggregate Clock. The local clock, calendar, and history pages remain available. Leaving offline mode works directly with complete saved online configuration; otherwise the device asks for confirmation before returning to setup. Offline mode does not mean all caches are erased.

## 5. Settings

- Network: setup, time sync, weather sync, daily-text refresh, and manual-city status/reset. All weather pages share the result.
- Sound: select an available sound, volume, hourly reminders, and all-day reminders.
- Display: page toggles, page order, AI power saving, alarm status, alert flash, and uploaded-image rotation.
- System: offline mode, network diagnostics, factory reset, device information, and update checks.

Only enabled pages appear in page order. Select with KEY and use BOOT to exchange positions as prompted. The first entry is home. At least one non-AI work page must remain enabled, and AI cannot be first. The history page has no special fixed five-minute return restriction.

AI power saving is enabled by default. After five idle minutes on the AI page it returns home; an active focus timer suspends that return. Alert flash is enabled by default: on Weather Clock and Aggregate Clock, the top status bar flashes weather alerts when any are active (one alert flashes, multiple alerts rotate). When the switch is off, those two status bars no longer show the alert and return to normal icons such as the hourly chime and Wi-Fi; alert content on other pages is unchanged. Built-in images stay on a fixed 24-hour rotation.

## 6. Voice, alarms, and focus timers

First use may require account activation; follow the device prompts. AI requires internet and uses substantially more power than clock pages, even while waiting for its wake word. Board heating can affect the local sensor.

Example intentions include setting a wake-up alarm, starting a 25-minute focus timer, asking for remaining focus time, cancelling focus, changing the weather city, and restoring automatic weather location. Supported spoken language depends on your Xiaozhi service configuration. Check the on-screen result rather than assuming a spoken acknowledgement proves that a tool succeeded.

Only one one-shot alarm is stored. Replacing a different existing alarm requires confirmation. It runs in the background and disables itself after firing. The sound repeats with roughly five-second gaps for up to a minute; either button stops it. Alarm and focus-completion reminders cannot target the same minute.

The focus timer defaults to 25 minutes and accepts 1 second through 99 minutes 59 seconds. Starting again replaces its duration; there is no pause. It continues across page changes but is cancelled by reboot. Below one minute it still shows minutes and seconds, not hundredths. Completion or cancellation returns the area to the normal clock after the completion indication.

A plain request to close or leave AI is not the same as cancelling an alarm or focus timer. Name the task explicitly when cancelling it. Normal AI exit may wait for the farewell to finish.

## 7. OTA and serial flashing

In System, tap Check for updates or press BOOT. If a newer version is available, tap the install prompt below or press BOOT again within 60 seconds. Download progress includes percentage, speed, and a bar. A verified update reboots automatically. Offline mode, low battery, setup, or an existing update blocks OTA.

GitHub OTA is the default primary source and Gitee OTA is the backup. Custom-server priority remains supported. A newly announced version may not be visible until building and mirror synchronization finish. Identical filenames do not imply identical hashes.

- App bin contains only the application. Never flash it at `0x0`; use the correct application partition and boot selection.
- Merged bin is a complete flash image written at `0x0`. It can overwrite settings and resources; back them up first.
- OTA cannot replace the partition table. Older v1.4.x layouts require the release-prescribed full serial upgrade to the newer layout.
- With the correct layout already installed, use a clearly documented data-preserving procedure and do not erase the whole flash.

Do not disconnect power during flashing or resource writes. Record errors before retrying instead of repeatedly erasing NVS.

## 8. WeatherClock Studio and custom assets

The selector between Web Serial status and the source shortcut offers English, Japanese, Simplified Chinese and Traditional Chinese (Taiwan); Simplified Chinese is the default. Changes apply immediately without clearing files, converted assets, configuration fields or connections. Only the language preference is stored; switching still works for the session if storage is blocked. All four languages work offline after the site is successfully cached.

Translation covers web-tool buttons, descriptions and application status. Firmware simulator screens, the Wi-Fi setup demo interior, raw serial output, third-party logs and original Release notes remain unchanged. Browser-native file and date controls may follow the system language. Website language selection does not add multilingual firmware support.

[Open WeatherClock Studio](https://wickenzh.github.io/ESP32-S3-RLCD-4.2/). Desktop Chrome or Edge is recommended for serial operations. Grant serial access and close other programs using the same port.

The browser tool prepares GIFs and image galleries, previews pages, checks and flashes firmware, and reads logs. Asset conversion and configuration generation run locally; loading the site and downloading firmware still use the network. The preview is not a full hardware simulator. The web UI supports narrow-screen viewing and stacks the simulator vertically; asset writing, firmware flashing and serial operations still require desktop Chrome/Edge with Web Serial.

The Firmware page defaults to Online full installation using the latest stable merged firmware. For a first install or partition migration, connect the device and verify an ESP32-S3 chip and known Flash capacity before confirming the overwrite of firmware, partitions and assets; a blank or invalid partition table does not block a full install. To preserve settings or custom assets, cancel full installation and use on-device OTA if the partition layout is compatible. Studio has no App-only installer. If the write succeeds but automatic reset fails, briefly press RST instead of flashing again. Verification failures never write, and completion does not navigate automatically. Phones can browse but cannot perform serial installation.

Quick configuration generates a link to the device's save endpoint. Connect to the device hotspot first. Opening the link submits settings rather than merely prefilling a form. It contains plaintext credentials and must be treated like a password.

The Picture Clock caption can also be set or restored on the Create assets page. To return to daily API text, click Restore API text (the button is available as soon as the page opens; you do not need to enter text first), then generate a pack and write it over the serial port using the same flow as any other asset pack. The restore pack omits that caption entry (WCA1 type 5); after the write and a reboot, the device returns to API mode. Do not rely on generating a normal pack that simply leaves the caption out to clear text already written on the device: serial writes now merge with the on-device pack by type, and types not present in the new pack are kept.

Missing or invalid resources normally fall back to built-in assets. Use tools and addresses matching the current partition layout, and keep original resource files before replacing them.

## 9. Battery and reset behavior

Normal battery and sensor sampling is about once per minute by day and every two minutes at night. Battery sampling uses the median of multiple ADC readings. A possible charging rise enters a short one-second confirmation cadence; only a stable rise changes the charging indicator.

The board does not provide an independent charging-status signal to this logic. Continuous USB connection does not prove continuous battery charging. Charge level, blinking, and full-charge time are estimates. Full-charge history requires a confirmed session that started below the full threshold, lasted at least 60 seconds, and reached that threshold. Merely stopping the animation on a plateau does not record a full charge.

Low battery activates a minimal page and pauses nonessential networking and audio. Recovery returns to the previous work page, or home if that page is unavailable.

Factory reset requires confirmation and clears Wi-Fi, weather Key/Host, manual city, offline mode, sound/page settings, and the one-shot alarm. It preserves AI binding, sensor history, and custom assets. Factory reset and whole-flash erase are different operations.

## 10. Troubleshooting and limitations

| Symptom | Check |
| --- | --- |
| Hotspot connected but no portal | Stay connected and open the local address manually |
| Weather waiting for data | Key, Host, permissions, city, network; allow delayed retries |
| NVS warning on startup | Restart once. If it persists, back up NVS and check firmware compatibility before recovery. Avoid a full install or erase. |
| Weather appears old | Cached data may remain after a failed update |
| AI unavailable or slow to prepare | Network, binding, and resource release; avoid rapid repeated entry |
| Incorrect image or temperature unit | Firmware/resource versions; capture the affected page |
| No OTA update found | Wait for source build and OTA mirrors to finish |
| Frozen display | Record time, page, and last action; USB connection may reset the device and lose evidence |
| A faint image persists after power-off | Panel image retention is possible, not proof of a missed software redraw |

Charging, AI use, and nearby heat sources may bias the onboard sensor. Keep the device ventilated and dry. Do not use its alarms or measurements as the sole basis for safety-critical decisions.

Remove credentials, tokens, location, and private addresses before sharing logs. Repository license, third-party notices, contribution guide, and security policy remain authoritative.
Time and day/night sampling use the firmware's fixed UTC+8 timezone; there is no timezone selector. Night sampling runs from 22:00 through 05:59. Lunar dates and holiday labels use the built-in Chinese calendar data, not a region-specific holiday service.

## Optional weather provider

QWeather Key/Host fields stay visible but disabled while Open-Meteo is selected; turn the switch off to edit them again. Network diagnostics use the selected provider. About shows its last successful weather sync; after switching providers, wait for the first successful sync.

Setup and WeatherClock Studio quick configuration now offer a Use Open-Meteo switch, off by default. Off selects QWeather and its existing Key/Host requirements. On uses Open-Meteo without those credentials; saved QWeather credentials are retained, and no automatic provider fallback occurs. Switching back requires valid QWeather credentials.

Open-Meteo provides model-based weather and explicitly labelled US AQI, not China's AQI. This integration does not provide weather alerts and says so on screen. The public API is for non-commercial use and still depends on network availability. Quick-configuration links require firmware supporting both providers; older firmware may ignore the choice. Offline setup still needs only a valid date and time.

Data: [Open-Meteo](https://open-meteo.com/) and [CAMS](https://atmosphere.copernicus.eu/). Location lookup: [GeoNames](https://www.geonames.org/).
