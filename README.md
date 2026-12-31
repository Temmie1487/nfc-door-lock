# NFC Smart Door Lock System

[中文](#zhongwen) | [English](#english)

<details>
<summary><h2 id="zhongwen">📖 中文文档 (点击展开)</h2></summary>

基于ESP32的智能门禁系统，使用PN532 NFC模块（HSU模式）、继电器控制电磁锁，并配备门磁传感器实现自动上锁功能。

## 快速开始

### 环境要求

- VS Code + PlatformIO IDE 插件
- ESP32开发板（ESP32 DevKit）
- PN532 NFC模块（配置为HSU/UART模式）

### 安装与烧录

1. 克隆本项目：
```bash
git clone https://github.com/Temmie1487/nfc-door-lock.git
cd nfc-door-lock
```

2. 配置授权卡片UID（`src/config.cpp`）：
```cpp
const NFCCard authorizedCards[] = {
    {{0x04, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00}, 4},  // 替换为你的卡片UID
};
```

3. 编译并烧录：
```bash
platformio run
platformio run --target upload
```

4. 查看串口日志（波特率：115200）

## 功能特性

- ✅ NFC卡片识别与授权验证
- ✅ 物理按钮开门
- ✅ 门磁传感器检测
- ✅ 自动上锁（门关闭后2秒确认）
- ✅ 安全超时（10秒未操作自动上锁）
- ✅ 开门硬上限（门持续打开超过60秒强制落锁）
- ✅ 非阻塞读卡（轮询不阻塞主循环，按钮随时响应）
- ✅ PN532模块掉线后每5秒自动重试初始化
- ✅ 信号消抖处理

## 硬件接线

| 模块 | ESP32引脚 | 说明 |
| --- | --- | --- |
| 继电器 | GPIO13 | HIGH=开锁，LOW=上锁 |
| 按钮 | GPIO4 | 按下为LOW |
| 门磁传感器 | GPIO27 | 关门HIGH，开门LOW |
| PN532 RX | GPIO18 | ESP32 RX |
| PN532 TX | GPIO19 | ESP32 TX |

> ⚠️ PN532需设置为HSU/UART模式，TX/RX需交叉连接

详细接线说明请查看 [硬件接线指南](docs/硬件接线指南.md)

## 项目结构

```
nfc-door-lock/
├── docs/                      # 文档
│   ├── 硬件接线指南.md
│   ├── 项目介绍.md
│   └── PlatformIO烧录指南.md
├── lib/                       # 项目本地库（LDF 自动编译）
│   └── PN532/                 # PN532 NFC 驱动（HSU 模式）
├── src/
│   ├── main.cpp              # 主程序入口（仅做硬件调度）
│   ├── config.h / config.cpp # 配置（纯 C++ 常量 + 授权卡表）
│   ├── hardware/             # 硬件抽象层（依赖 Arduino）
│   │   ├── nfc.cpp/h         # NFC读取模块
│   │   ├── relay.cpp/h       # 继电器控制
│   │   ├── button.cpp/h      # 按钮检测
│   │   ├── door_sensor.cpp/h # 门磁传感器
│   │   └── logger.cpp/h      # 日志输出
│   └── logic/                # 业务逻辑层（纯 C++，可在电脑上测试）
│       ├── door_lock_state.cpp/h  # 门锁状态机（时间与阈值由外部注入）
│       ├── nfc_poll_logic.cpp/h   # 非阻塞轮询的相位机（纯逻辑）
│       └── access_control.cpp/h   # 授权控制（卡表由外部注入）
├── test/
│   └── desktop/              # 逻辑层单元测试（本机 g++ 运行，无需硬件）
│       ├── test_logic.cpp
│       └── run_tests.sh
├── platformio.ini            # PlatformIO配置
├── README.md
└── LICENSE                   # Apache 2.0
```

### 分层约定

- `logic/` 不包含 `Arduino.h`，时间与阈值均由调用方传入，因此能脱离硬件编译和测试。
- `hardware/` 负责所有 GPIO、串口和 Arduino API 调用。
- `main.cpp` 只做调度：读取输入 → 交给逻辑层判断 → 驱动继电器。

## 系统工作流程

```
1. 系统启动 → 初始化各模块
2. 检测输入：
   - NFC刷卡 → 验证UID → 授权成功则开锁
   - 按钮按下 → 直接开锁
3. 解锁后状态监测（状态机）：
   - Unlocked → 门被打开 → DoorOpened → 等待关门
   - DoorOpened → 门关闭 → DoorClosedConfirm（保持2秒确认）
   - DoorClosedConfirm → 确认关门 → Locking → 继电器断电上锁
   - 解锁后10秒内门始终未打开 → 安全超时 → 自动上锁
   - 门持续打开超过60秒 → 强制落锁并打印警告日志
   - 关门确认期间门再次弹开 → 回到 DoorOpened 重新等待
```

读卡全程非阻塞：每 200ms 发起一次轮询请求，120ms 内未收到响应即放弃本次事务并清空串口残留，成功读到卡后进入 2 秒冷却。PN532 未就绪时每 5 秒重试一次初始化，模块插回后自动恢复。

## 配置说明

引脚与时间参数定义在 `src/config.h`（`config` 命名空间下的 `constexpr` 常量，不含 Arduino 依赖），授权卡片列表定义在 `src/config.cpp`：

```cpp
namespace config {

// 引脚定义
constexpr uint8_t RELAY_PIN = 13;
constexpr uint8_t BUTTON_PIN = 4;
constexpr uint8_t MAGNET_PIN = 27;
constexpr uint8_t PN532_RX_PIN = 18;
constexpr uint8_t PN532_TX_PIN = 19;

// 时间参数（毫秒）
constexpr uint32_t DOOR_CLOSE_CONFIRM_MS = 2000;   // 关门确认时间
constexpr uint32_t SAFE_TIMEOUT_MS = 10000;        // 安全超时
constexpr uint32_t MAX_DOOR_OPEN_MS = 60000;       // 开门硬上限（超时强制落锁）
constexpr uint32_t BUTTON_DEBOUNCE_MS = 50;        // 按钮消抖
constexpr uint32_t DOOR_DEBOUNCE_MS = 100;         // 门磁消抖
constexpr uint32_t NFC_COOLDOWN_MS = 2000;         // 读卡成功后的冷却时间
constexpr uint32_t NFC_RETRY_MS = 200;             // 无卡时的轮询间隔
constexpr uint32_t NFC_READ_TIMEOUT_MS = 100;      // 阻塞读卡接口的超时（退路接口）
constexpr uint32_t NFC_INIT_RETRY_MS = 5000;       // PN532 未就绪时的重试间隔
constexpr uint32_t NFC_RESPONSE_BUDGET_MS = 120;   // 单次轮询等待响应的预算

}  // namespace config
```

授权卡表支持 4 / 7 / 10 字节 UID（`MAX_UID_LENGTH = 10`）：

```cpp
const NFCCard authorizedCards[] = {
    {{0x71, 0xA1, 0x2A, 0x6D}, 4},                          // 4 字节卡
    {{0x04, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66}, 7},        // 7 字节卡
};
```

## 单元测试

逻辑层（状态机 + 授权判定）不依赖 Arduino，可以在电脑上直接编译运行测试，无需硬件、无需联网：

```bash
bash test/desktop/run_tests.sh
```

只需要本机有 `g++`（或设置 `CXX` 指向其他编译器）。测试以 `-Wall -Wextra -Werror` 编译，覆盖：

- 完整开锁流程：开锁 → 开门 → 关门 → 确认 2 秒 → 自动上锁
- 门在确认期间反复弹开时，计时重新开始
- 门始终未打开时的 10 秒安全超时（含边界值）
- 门开着时不受 10 秒超时影响，但超过 60 秒会被强制落锁（含边界值与回绕场景）
- 重复刷卡/按键重置安全超时
- 非阻塞轮询相位推进：重试间隔、120ms 响应预算、冷却、发送失败重试
- 32 位 `millis()` 回绕（约 49.7 天）后计时依然正确
- 4 / 7 / 10 字节 UID 授权，以及空指针、长度不符、空卡表等异常输入

## 常见问题

### NFC无法识别
- 检查PN532是否设置为HSU模式
- 确认TX/RX交叉连接
- 查看串口日志是否有PN532固件版本信息

### 授权失败
- 通过串口日志获取卡片UID
- 更新`config.cpp`中的授权卡片列表

### 继电器动作异常
- 检查继电器模块极性
- 确认GPIO13输出电平

### 烧录失败（Failed to connect to ESP32）
- **原因1：** PN532 连接在 GPIO16/17（UART0）会与烧录通信冲突
- **原因2：** PN532 的 TX/RX 接反了（正确接法：PN532 TXD→ESP32 RXD，PN532 RXD→ESP32 TXD）
- **解决方案：** 检查 TX/RX 是否交叉连接，或换到 UART2 引脚（GPIO18/19），烧录前也可拔掉 TX/RX 线

## 文档

- [硬件接线指南](docs/硬件接线指南.md) - 详细接线说明
- [项目介绍](docs/项目介绍.md) - 系统设计与技术细节
- [PlatformIO烧录指南](docs/PlatformIO烧录指南.md) - 编译烧录步骤

## 许可证

本项目采用 [Apache License 2.0](LICENSE) 开源协议。

</details>

---

<details>
<summary><h2 id="english">📖 English Documentation (Click to expand)</h2></summary>

### Overview

An ESP32-based smart door lock system using PN532 NFC module (HSU mode), relay-controlled electromagnetic lock, and door sensor for automatic lock functionality.

### Requirements

- VS Code + PlatformIO IDE extension
- ESP32 DevKit board
- PN532 NFC module (configured for HSU/UART mode)

### Quick Start

1. Clone the project:
```bash
git clone https://github.com/Temmie1487/nfc-door-lock.git
cd nfc-door-lock
```

2. Configure authorized card UIDs (`src/config.cpp`):
```cpp
const NFCCard authorizedCards[] = {
    {{0x04, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00}, 4},  // Replace with your card UID
};
```

3. Build and upload:
```bash
platformio run
platformio run --target upload
```

4. Monitor serial output (baud rate: 115200)

### Features

- ✅ NFC card reading and authorization verification
- ✅ Physical button unlock
- ✅ Door sensor monitoring
- ✅ Auto-lock after door close (2-second confirmation)
- ✅ Safety timeout (10-second auto-lock)
- ✅ Hard cap on open-door time (forced lock after 60 seconds)
- ✅ Non-blocking card polling (button stays responsive)
- ✅ Automatic PN532 re-initialization every 5 seconds after a disconnect
- ✅ Signal debouncing

### Hardware Wiring

| Module | ESP32 Pin | Description |
| --- | --- | --- |
| Relay | GPIO13 | HIGH=unlock, LOW=lock |
| Button | GPIO4 | LOW when pressed |
| Door Sensor | GPIO27 | HIGH=closed, LOW=open |
| PN532 RX | GPIO18 | ESP32 RX |
| PN532 TX | GPIO19 | ESP32 TX |

> ⚠️ PN532 must be configured for HSU/UART mode; TX/RX must be cross-connected

For detailed wiring instructions, see [Hardware Wiring Guide](docs/硬件接线指南.md)

### Project Structure

```
nfc-door-lock/
├── docs/                      # Documentation
│   ├── 硬件接线指南.md
│   ├── 项目介绍.md
│   └── PlatformIO烧录指南.md
├── lib/                       # Project-local library (auto-built by LDF)
│   └── PN532/                 # PN532 NFC driver (HSU mode)
├── src/
│   ├── main.cpp              # Entry point (hardware orchestration only)
│   ├── config.h / config.cpp # Config (plain C++ constants + card table)
│   ├── hardware/             # Hardware abstraction layer (Arduino-dependent)
│   │   ├── nfc.cpp/h         # NFC reader module
│   │   ├── relay.cpp/h       # Relay control
│   │   ├── button.cpp/h      # Button detection
│   │   ├── door_sensor.cpp/h # Door sensor
│   │   └── logger.cpp/h      # Serial logging
│   └── logic/                # Business logic (pure C++, desktop-testable)
│       ├── door_lock_state.cpp/h  # State machine (time/thresholds injected)
│       ├── nfc_poll_logic.cpp/h   # Non-blocking poll phase machine (pure logic)
│       └── access_control.cpp/h   # Access control (card table injected)
├── test/
│   └── desktop/              # Logic unit tests (host g++, no hardware needed)
│       ├── test_logic.cpp
│       └── run_tests.sh
├── platformio.ini            # PlatformIO config
├── README.md
└── LICENSE                   # Apache 2.0
```

### Layering rules

- `logic/` never includes `Arduino.h`; timestamps and thresholds come from the
  caller, so it compiles and runs on a desktop compiler.
- `hardware/` owns every GPIO, serial and Arduino API call.
- `main.cpp` only orchestrates: read inputs → ask the logic layer → drive the relay.

### System Workflow

```
1. System startup → Initialize all modules
2. Input detection:
   - NFC card swipe → Verify UID → Unlock if authorized
   - Button press → Direct unlock
3. Post-unlock monitoring (state machine):
   - Unlocked → door opened → DoorOpened → wait for close
   - DoorOpened → door closed → DoorClosedConfirm (2s confirmation)
   - DoorClosedConfirm → close confirmed → Locking → relay de-energized, locked
   - Door never opened within 10s → safety timeout → auto-lock
   - Door stays open beyond 60s → forced lock with a warning in the log
   - Door reopens during confirmation → back to DoorOpened
```

Card polling never blocks the loop: a poll is issued every 200ms, abandoned
after a 120ms response budget (stale serial bytes are drained), and followed by
a 2-second cooldown after a successful read. If the PN532 is not ready, the init
sequence is retried every 5 seconds so the module recovers without a reset.

### Configuration

Pin and timing values live in `src/config.h` as `constexpr` constants inside the
`config` namespace (no Arduino dependency); the authorized card list lives in `src/config.cpp`:

```cpp
namespace config {

// Pin definitions
constexpr uint8_t RELAY_PIN = 13;
constexpr uint8_t BUTTON_PIN = 4;
constexpr uint8_t MAGNET_PIN = 27;
constexpr uint8_t PN532_RX_PIN = 18;
constexpr uint8_t PN532_TX_PIN = 19;

// Timing parameters (milliseconds)
constexpr uint32_t DOOR_CLOSE_CONFIRM_MS = 2000;   // Door close confirmation time
constexpr uint32_t SAFE_TIMEOUT_MS = 10000;        // Safety timeout
constexpr uint32_t MAX_DOOR_OPEN_MS = 60000;       // Hard cap while the door stays open
constexpr uint32_t BUTTON_DEBOUNCE_MS = 50;        // Button debounce
constexpr uint32_t DOOR_DEBOUNCE_MS = 100;         // Door sensor debounce
constexpr uint32_t NFC_COOLDOWN_MS = 2000;         // Cooldown after a successful read
constexpr uint32_t NFC_RETRY_MS = 200;             // Poll interval while no card present
constexpr uint32_t NFC_READ_TIMEOUT_MS = 100;      // Timeout for the blocking fallback read
constexpr uint32_t NFC_INIT_RETRY_MS = 5000;       // Re-init interval when PN532 is absent
constexpr uint32_t NFC_RESPONSE_BUDGET_MS = 120;   // Max wait for one poll response

}  // namespace config
```

The card table accepts 4 / 7 / 10-byte UIDs (`MAX_UID_LENGTH = 10`):

```cpp
const NFCCard authorizedCards[] = {
    {{0x71, 0xA1, 0x2A, 0x6D}, 4},                          // 4-byte card
    {{0x04, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66}, 7},        // 7-byte card
};
```

### Unit Tests

The logic layer (state machine + access control) has no Arduino dependency, so it
can be compiled and tested on a desktop — no hardware, no network required:

```bash
bash test/desktop/run_tests.sh
```

Only a host `g++` is needed (or point `CXX` at another compiler). Tests build with
`-Wall -Wextra -Werror` and cover:

- Full cycle: unlock → door opens → door closes → 2s confirmation → auto-lock
- Close-confirmation timer restarting when the door bounces open again
- 10s safety timeout when the door is never opened (including boundary values)
- No spurious lock while the door is standing open, but a forced lock at the 60s cap (boundaries and wraparound included)
- Re-swiping / re-pressing resets the safety timeout
- Non-blocking poll phases: retry interval, 120ms response budget, cooldown, failed sends
- Correct timing across the 32-bit `millis()` wraparound (~49.7 days)
- 4 / 7 / 10-byte UID authorization plus null pointers, length mismatches and empty tables

### Troubleshooting

#### NFC not recognized
- Check if PN532 is configured for HSU mode
- Confirm TX/RX are cross-connected
- Check serial logs for PN532 firmware version info

#### Authorization failed
- Get card UID from serial logs
- Update authorized card list in `config.cpp`

#### Relay malfunction
- Check relay module polarity
- Verify GPIO13 output level

#### Upload Failed (Failed to connect to ESP32)
- **Cause 1:** PN532 connected to GPIO16/17 (UART0) conflicts with upload communication
- **Cause 2:** PN532 TX/RX are connected backwards (correct: PN532 TXD→ESP32 RXD, PN532 RXD→ESP32 TXD)
- **Solution:** This project now uses GPIO18/19 (UART2) by default. If still failing, check if TX/RX are cross-connected

### Documentation

- [Hardware Wiring Guide](docs/硬件接线指南.md) - Detailed wiring instructions
- [Project Introduction](docs/项目介绍.md) - System design and technical details
- [PlatformIO Upload Guide](docs/PlatformIO烧录指南.md) - Build and upload steps

### License

This project is licensed under the [Apache License 2.0](LICENSE).

</details>
