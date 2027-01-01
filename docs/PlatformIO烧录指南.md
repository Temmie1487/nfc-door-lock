# PlatformIO 烧录指南

## 1. 环境准备

在开始前，请确认你已安装以下内容：

- VS Code
- PlatformIO IDE 插件
- Espressif 32 平台与 Arduino 框架（`platform = espressif32`，`board = esp32dev`）

## 2. 打开项目

1. 使用 VS Code 打开本项目目录。
2. 确认工程根目录中包含以下关键文件：
   - `platformio.ini`
   - `src/main.cpp`
   - `src/config.h` / `src/config.cpp`
   - `src/hardware/`
   - `src/logic/`
   - `lib/PN532/`（PN532 NFC 驱动，由 PlatformIO LDF 自动编译）

## 3. 配置说明

当前项目的 PlatformIO 配置已包含：

- `platform = espressif32`（6.9.0）
- `board = esp32dev`
- `framework = arduino`
- `upload_speed = 921600`
- `monitor_speed = 115200`
- `build_flags = -DCORE_DEBUG_LEVEL=3`
- 本地 PN532 库位于 `lib/PN532/`，由库依赖查找器（LDF）自动发现并编译，无需手动配置头文件路径

## 4. 编译与上传

在项目根目录执行以下命令：

```bash
platformio run
platformio run --target upload
```

如果上传失败，可尝试按住 ESP32 的 BOOT 按钮后再重试上传。

指定串口（多串口环境推荐）：

```bash
platformio run --target upload --upload-port COM5
```

## 5. 串口调试

- 串口波特率建议使用 115200（与 `config::SERIAL_BAUD_RATE` 一致）。
- 通过串口监视器可以观察 NFC 识别、鉴权结果、门锁动作、门磁变化，以及 2 秒确认窗口的自动上锁流程。
- 如果你需要更改授权卡片，请修改 [src/config.cpp](../src/config.cpp) 中的授权 UID 配置。

### 5.1 正常启动日志（基线）

烧录/复位后应看到：

```text
========================================
  NFC Smart Door Lock System (HSU Mode)
========================================
[INIT] PN532 OK. Firmware: 0x32010607
[INIT] GPIO configured.
[INIT] Door sensor: CLOSED
[INIT] Authorized cards: 1 (valid 1, ignored 0)
[INIT] Loop watchdog enabled (5s).
[INIT] System ready.
```

- 若出现 `[ERROR] PN532 not detected! Check HSU wiring and mode switch.` 和随后一行
  `[INFO] Will retry every 5s; button unlock still works.`，说明启动时读卡器未就绪，固件会每 5 秒重试一次，修好接线即可自动恢复（无需复位）。
- 若出现 `[INIT] Loop watchdog enabled (5s).`，说明看门狗已启用。
- 卡表自检：`ignored` 若不是 0，紧跟其后会有 `[WARN] Card #i has invalid UID length L (must be 4, 7 or 10). Entry ignored.`；卡表为空会打印 `[WARN] Card whitelist is EMPTY. No card will unlock the door.`。这两种情况固件仍会正常启动，按钮开门照常可用。

### 5.2 运行中掉线检测验证

拔掉 PN532 的 TX/RX 线（或断开供电）约 1 秒后，日志应打印：

```text
[ERROR] PN532 lost (no ACK). Retrying every 5s; button unlock still works.
```

把线插回（或恢复供电），5 秒内应看到：

```text
[INIT] PN532 OK. Firmware: 0x32010607
[INIT] PN532 recovered. Card reading resumed.
```

随后刷授权卡应立即恢复开门。

### 5.3 看门狗验证

正常运行时看门狗不会触发（每轮 `loop()` 都会喂狗，单轮最坏耗时约 1 秒，远小于 5 秒阈值）。如果设备在上电后莫名重启，串口会重新打印启动横幅——那是看门狗超时复位（主循环卡死超过 5 秒）。复位后继电器会先回上锁状态。

### 5.4 其它常用事件日志

| 日志 | 含义 |
| --- | --- |
| `[INPUT] Button pressed.` | 按钮按下 |
| `[INPUT] NFC card detected. Length=4, UID=71:A1:2A:6D` | 读到卡片 |
| `[AUTH] >>> ACCESS GRANTED <<<` | 鉴权通过 |
| `[AUTH] Access DENIED. Unknown card.` | 鉴权拒绝 |
| `[ACTION] === UNLOCK === Relay ON (HIGH), reason: ...` | 开锁 |
| `[ACTION] === LOCK === Relay OFF (LOW)` | 上锁 |
| `[WARN] Door open over 60s, forced lock.` | 门开超过 60 秒强制落锁 |
| `[WARN] Card #0 has invalid UID length 5 (must be 4, 7 or 10). Entry ignored.` | 卡表条目长度写错，已忽略 |
| `[WARN] Card whitelist is EMPTY. No card will unlock the door.` | 授权卡表为空 |

## 6. 桌面单元测试

逻辑层测试不依赖硬件与 PlatformIO 平台下载，只需本机有 `g++`：

```bash
bash test/desktop/run_tests.sh
```

当前覆盖 29 个用例 / 201 项断言，包括状态机全流程、超时边界、门反复弹开、轮询相位推进、掉线判定、卡表自检与 millis() 回绕。详细说明见 [test/README](../test/README.md)。

## 7. 常见问题

- **PN532 无法识别**：优先检查 TX/RX 交叉接线与 HSU 模式配置，再看串口日志中的 `[INIT]`/`[ERROR]` 行。
- **授权失败**：确认 `src/config.cpp` 中的 UID 已替换为真实卡片 UID，日志可读到卡片 UID（格式 `71:A1:2A:6D`）。
- **继电器动作异常**：检查继电器模块极性和控制逻辑是否与当前固件一致（HIGH = 开锁）。
- **串口口找不到**：Windows 下查看设备管理器中的 CH340（VID:PID `1A86:7523`）端口号，确认后被 `--upload-port` 指定。
- **烧录时提示无法连接**：确认 PN532 没用 GPIO16/17（UART0），TX/RX 未接反。
