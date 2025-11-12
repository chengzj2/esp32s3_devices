## 目的
为 AI 编码助手提供立即可用的、与本仓库紧密相关的上下文和指南，使其能快速修改、调试和扩展固件（ESP-IDF + TinyUSB HID）。

## 一句话概览
这是一个基于 ESP-IDF 的示例项目，使用 TinyUSB 实现 HID（本例为鼠标模拟）。主要代码位于 `main/main.c`，USB 栈位于 `components/esp_tinyusb/` 和 `components/tinyusb/`。

## 关键位置（首看文件）
- `main/main.c`：设备描述符、HID 报告描述符、`tinyusb_driver_install()` 的配置、以及向主机发送 HID 报告的循环（`tud_hid_mouse_report()`）。
- `CMakeLists.txt`（根目录及 `main/CMakeLists.txt`）：项目构建和组件包含方式。
- `sdkconfig`：设备配置（已存在，构建时使用）。
- `components/esp_tinyusb/`、`components/tinyusb/`：TinyUSB 的 ESP 集成与实现，查找驱动细节和可复用的 API。
- `partition_table/`：如果需要修改闪存布局，在此目录查找分区定义。

## 架构与数据流（简述）
- 启动：ESP-IDF 启动后执行 `app_main()`（位于 `main/main.c`）。
- USB 初始化：通过构造 `tinyusb_config_t` 并调用 `tinyusb_driver_install(&tucfg)` 注册 TinyUSB 驱动。
- 描述符与接口：HID 报告与配置描述符都在 `main/main.c` 中静态定义（`hid_report_descriptor`、`hid_configuration_descriptor`、`hid_string_descriptor`）。
- 运行时：在 `tud_mounted()` 为 true 时，代码周期性调用 `tud_hid_mouse_report()` 发送鼠标事件。

## 常见修改点与示例模式
- 修改 HID 报告类型：编辑 `hid_report_descriptor[]`（示例：切换到键盘需替换为 `TUD_HID_REPORT_DESC_KEYBOARD(...)`）。
- 添加/修改字符串描述：在 `hid_string_descriptor[]` 中更新字符串并同步 `string_descriptor_count`。
- 改变端点或轮询间隔：修改 `TUD_HID_DESCRIPTOR(...)` 的参数（见 `hid_configuration_descriptor`）。
- 发送报告：使用 `tud_hid_mouse_report(report_id, buttons, x, y, wheel, pan)`，确保在 `tud_mounted()` 后发送并加合适的 `vTaskDelay()`。

## 构建 / 烧录 / 调试（可直接运行的步骤）
- 本项目使用 ESP-IDF CMake 流程。常用命令（在项目根目录）：
  - 构建：`idf.py build`
  - 烧录（Windows 下串口示例）：`idf.py -p COM3 flash`（将 `COM3` 换成设备端口）
  - 串口监视：`idf.py -p COM3 monitor`
 说明：仓库已有 `sdkconfig` 和 `build/` 目录（表明可直接 build）。如果你用的是 ESP32-S3/USB-OTG 芯片，请确保 sdkconfig 中启用了 USB/TINYUSB 相关选项。

## 项目约定与注意事项（基于源码可观测的行为）
- 单一文件中定义 HID 描述符与配置：`main/main.c` 同时包含描述符、回调（`tud_hid_get_report_cb`/`tud_hid_set_report_cb`）与 IRQ/驱动安装逻辑。
- 代码偏向直接在任务循环中发送 HID 报告（非事件驱动队列），修改时需注意走 CPU/RTOS 定时（`vTaskDelay`）。
- 当 `tinyusb_driver_install()` 返回错误时，当前实现会调用 `esp_restart()`；修改初始化逻辑时注意保留或处理失败路径。

## 快速搜索提示（对 AI 有帮助）
- 查找 TinyUSB API 使用：检索 `tinyusb_driver_install`、`tud_hid_mouse_report`、`tud_mounted`。
- 查找描述符定义：检索 `hid_report_descriptor`、`hid_configuration_descriptor`、`TUD_HID_DESCRIPTOR`。

## 验证与边界条件
- 构建报错：先确认已设置 ESP-IDF 环境（`idf.py` 可用），并且 `sdkconfig` 与目标芯片一致。
- USB 不枚举：核对 `tinyusb_config_t` 配置（`external_phy` 等），并检查主机侧 USB 权限/端口及物理连线。

## 合并与维护说明
- 仓库当前没有 `.github/copilot-instructions.md`（已创建本文件）。如果要与上游样板/文档合并，请保留关于 `main/main.c` 中 HID 描述符和 TinyUSB 初始化的段落。

## 如果你需要我继续做的事
- 我可以：
  1. 将项目的 `sdkconfig` 关键 USB 选项摘录到本文件中（需要读取 `sdkconfig`）。
  2. 为常见改动（如从鼠标改为键盘）生成一个小的改动补丁。
  3. 添加一个短的“开发运行”脚本说明（PowerShell 风格）以便在 Windows 上更方便地 flash & monitor。

请告诉我你想先做哪一项，或指出本文件中哪些地方需要展开或更精确的信息。
