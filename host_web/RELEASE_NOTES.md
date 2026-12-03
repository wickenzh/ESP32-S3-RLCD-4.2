# WeatherClock Studio v1.0.12 · 2026-10-04

### Fog Scene in the Interactive Simulator

- Added a selectable fog scene to the aggregate clock preview, using the same static fog rendering as the firmware. Weather remains simulated data.

### 后续已发布的网页更新（功能版本仍为 v1.0.12，缓存现为 v89）

2026-12-01 起已发布到公开仓库和 GitHub Pages，未另开固件 GitHub Release，也未提升网页功能版本。

- 「资源制作」页增加图片时钟底部文字卡片，可写入 WCA1 type 5 自定义文案（最多 22 个字符）。输入框保持单行，不因长文本换行，打开页面时也不会把版面顶跳。「恢复 API 获取」按钮始终可点。
- 点击「恢复 API 获取」后清空文案，再按与普通资源包相同的流程生成并串口写入；恢复包不含 type 5，写入并重启后恢复每日 API 文字。
- 串口写入改为按类型与设备上已有资源包合并：新包中的类型覆盖同类型，未出现的类型保留。设备包无法读取时取消写入。「清空资源分区」仍是整区擦除。下载的 BIN 保持未合并的生成包。

# WeatherClock Studio v1.0.11 · 2026-09-29

### Online Firmware Installation Fix

- Fixed a state-refresh exception during device identification. After ESP32-S3 and Flash detection, the page now continues partition-table inspection and correctly restores the Connect and Install buttons.

# WeatherClock Studio v1.0.6 · 2026-09-25

### 在线安装与设备识别修复

- 修正 ESP32 Flash 容量单位换算，避免把 KiB 当成字节导致正常设备被误判为容量不足。
- 在线安装复用已建立的串口会话，减少识别成功后重复进入下载模式的失败点；安装结束、取消或异常时统一复位并释放串口。
- 精简烧录页高级入口，安装错误保留底层提示，方便用户定位设备写入失败。

## WeatherClock Studio · 2026-09-12 更新

网页版上位机现统一命名为 **WeatherClock Studio**。以下更新已通过 GitHub Pages 上线，无需为这些网页功能重新刷写固件。

### 交互模拟与界面预览

- 新增基于 **LVGL + SDL2 / WebAssembly（Emscripten）** 的交互模拟器，支持八个工作页面、设置及附加提示场景；时钟使用电脑当前时间，天气、传感器、对话和更新过程使用模拟数据。
- 设备画面与场景控制采用左右布局；顶部左侧 KEY、右侧 BOOT，中间显示操作说明。按住 KEY 约 1.2 秒即可返回，松开不会再次触发短按。
- 新增独立“配网模拟”入口，默认显示设备模拟；切换保留双方状态，虚拟配网不连接真实网络、不修改设备配置。
- 显示模拟器实际固件版本、源码提交和构建时间，并提供 GitHub 源码入口。静态八页 SDL 图片保留为对照，预览源更新后随 Pages 部署同步；共享渲染代码更新后重新构建模拟器，新增硬件交互仍需适配。
- 支持 [界面预览直达](https://wickenzh.github.io/ESP32-S3-RLCD-4.2/#screens)、页签地址导航及浏览器前进/后退；首次成功缓存后支持离线重新打开模拟器和虚拟配网。

### 快捷配置

- 原“设置”页改为 [快捷配置](https://wickenzh.github.io/ESP32-S3-RLCD-4.2/#settings)，支持在浏览器本地生成、复制和清空配置链接，复用当前固件的 `/save` 接口，无需修改固件。
- 支持主/备用 Wi-Fi、和风天气 API Key / API Host、选填天气城市及离线固定时间。API Key 与 Host 在联网配置中必须同时填写或同时留空；同时留空仅适用于设备已保存天气服务配置。
- 主/备用 Wi-Fi 密码默认显示，可通过眼睛按钮独立隐藏；API Key 默认隐藏。修改字段会使旧链接失效，避免复制过期配置。
- 增加字段格式、UTF-8 长度、编码字段及请求地址长度检查，拒绝生成会被当前固件截断或超限的链接。原天气城市和 OTA 清单的资源包兜底设置保留在独立折叠区域。

### 界面优化

- 统一标题层级、按钮尺寸、控件间距与桌面左右布局；快捷配置两列四个输入框逐行对齐。
- “使用条件、数据隐私、安全保管”采用醒目浅白标题与暖黄色正文分列显示，正文换行保持对齐。

### 使用注意

- 使用配置链接前，必须让设备进入配网模式，并连接设备的 Wi-Fi 热点。在浏览器打开链接会立即保存配置并启动连接；生成或复制链接本身不会向设备发送配置。
- 链接包含明文 Wi-Fi 密码及 API Key，URL 编码不是加密。配置信息仅在本地处理，不上传服务器、不由应用持久化；浏览器历史、剪贴板或分享记录可能留存，请妥善保管，勿公开分享。
- 天气城市可用于纠正自动定位，留空会恢复 IP 自动定位；备用 Wi-Fi 名称留空会取消备用网络。离线链接使用的是生成时填写的固定时间，不会随访问时间自动更新。
- 本次仅补充已上线的网页更新说明，未更换 v1.6.4 固件附件，也未改变固件分区、资源包格式或设备按键逻辑。
