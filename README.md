# NFC Smart Door Lock System

[中文](#zhongwen) | [English](#english)

<details>
<summary><h2 id="zhongwen">中文文档（点击展开）</h2></summary>

基于 ESP32 的智能门禁系统：PN532 NFC 模块（HSU/UART 模式）读卡，继电器驱动电磁锁，门磁传感器检测门状态并自动上锁。逻辑层纯 C++、可脱离硬件做单元测试；固件带硬件看门狗和 PN532 掉线自恢复。

## 快速开始

### 环境要求

- VS Code + PlatformIO IDE 插件
- ESP32 开发板（ESP32 DevKit）
- PN532 NFC 模块（配置为 HSU/UART 模式）

### 安装与烧录

1. 克隆本项目：
   ```bash
   git clone https://github.com/Temmie1487/nfc-door-lock.git
   cd nfc-door-lock
   ```

2. 配置授权卡片 UID（`src/config.cpp`）：
   ```cpp
   const NFCCard authorizedCards[] = {
       {{0x71, 0xA1, 0x2A, 0x6D}, 4},   // 替换为你的卡片 UID，长度支持 4 / 7 / 10 字节
   };
   ```

3. 编译并烧录：
   ```bash
   platformio run
   platformio run --target upload
   ```

4. 查看串口日志（波特率：115200）

## 功能特性

- NFC 卡片识别与授权验证（支持 4 / 7 / 10 字节 UID 混编）
- 物理按钮开门
- 门磁传感器检测，门关闭后 2 秒确认自动上锁
- 安全超时：解锁后 10 秒门始终未打开，自动落锁
- 开门硬上限：门持续打开超过 60 秒，强制落锁并打印 `[WARN]` 日志
- 非阻塞读卡：轮询不阻塞主循环，无卡时按钮依旧即时响应
- PN532 未就绪 / 运行中掉线：每 5 秒自动重试初始化，插回模块即可恢复
- 硬件看门狗：主循环卡死超过 5 秒，芯片自动复位并回到上锁状态
- 按钮与门磁均带软件消抖；按钮需按住 150ms 才开锁，防止手擦过或线松动误触发
- 上电默认上锁（继电器 LOW），任何复位后都不会停在开锁状态

## 硬件接线

| 模块 | ESP32 引脚 | 说明 |
| --- | --- | --- |
| 继电器 | GPIO13 | HIGH = 开锁，LOW = 上锁 |
| 按钮 | GPIO4 | 按下为 LOW（内部上拉） |
| 门磁传感器 | GPIO27 | 关门 HIGH，开门 LOW（内部上拉） |
| PN532 RX | GPIO18 | ESP32 RX ← PN532 TXD（UART2） |
| PN532 TX | GPIO19 | ESP32 TX → PN532 RXD（UART2） |

> 注意：PN532 需设置为 HSU/UART 模式，TX/RX 需交叉连接。
>
> 注意：建议在 GPIO13 与 GND 之间加一颗 10kΩ 下拉电阻。ESP32 复位/烧录期间引脚处于高阻态，外部下拉可防止继电器模块被误触发开锁。

详细接线说明请查看 [硬件接线指南](docs/硬件接线指南.md)

## 项目结构

```text
nfc-door-lock/
├── docs/                          # 文档
│   ├── 硬件接线指南.md            # 接线与供电
│   ├── 项目介绍.md                # 系统设计、技术细节、长期任务
│   ├── PlatformIO烧录指南.md      # 编译与烧录
│   └── 文档写作规范.md            # 文档写法约定
├── lib/                           # 项目本地库（LDF 自动编译）
│   └── PN532/                     # PN532 NFC 驱动（HSU 模式，协议层 + 串口传输层）
├── src/
│   ├── main.cpp                   # 主程序入口（仅做硬件调度）
│   ├── config.h / config.cpp      # 配置（纯 C++ 常量 + 授权卡表）
│   ├── hardware/                  # 硬件抽象层（依赖 Arduino）
│   │   ├── nfc.cpp/h              # NFC 读取模块（非阻塞轮询 + 掉线自恢复）
│   │   ├── relay.cpp/h            # 继电器控制
│   │   ├── button.cpp/h           # 按钮检测
│   │   ├── door_sensor.cpp/h      # 门磁传感器
│   │   └── logger.cpp/h           # 日志输出
│   └── logic/                     # 业务逻辑层（纯 C++，可在电脑上测试）
│       ├── door_lock_state.cpp/h  # 门锁状态机（时间与阈值由外部注入）
│       ├── nfc_poll_logic.cpp/h   # 非阻塞轮询的相位机（含发送失败计数）
│       ├── button_press_logic.cpp/h # 按钮按住判定（按满阈值才触发一次）
│       └── access_control.cpp/h   # 授权控制（卡表由外部注入）
├── test/
│   ├── desktop/                   # 逻辑层单元测试（本机 g++ 运行，无需硬件）
│   │   ├── test_logic.cpp
│   │   └── run_tests.sh
│   └── README.md                  # 测试说明
├── platformio.ini                 # PlatformIO 配置
├── README.md
└── LICENSE                        # Apache 2.0
```

### 分层约定

- `logic/` 不包含 `Arduino.h`，时间与阈值均由调用方传入，因此能脱离硬件编译和测试。
- `hardware/` 负责所有 GPIO、串口和 Arduino API 调用。
- `main.cpp` 只做调度：读取输入 → 交给逻辑层判断 → 驱动继电器。

## 系统工作流程

```text
1. 系统启动 → 初始化各模块 → 启用循环看门狗 → 打印状态摘要
2. 每轮主循环（约 10ms 一次）：
   - nfc.service()     推进读卡轮询 / 模块重试
   - handleButton()    按钮按下并按住满 150ms → 开锁
   - handleNfc()       取到 UID → 校验 → 授权则开锁，否则拒绝并打日志
   - handleLockState() 每轮采样门磁 → 推进门锁状态机 → 需要时落锁
3. 解锁后状态机：
   - Unlocked → 门被打开 → DoorOpened → 等待关门
   - DoorOpened → 门关闭 → DoorClosedConfirm（保持 2 秒确认）
   - DoorClosedConfirm → 确认关门 → Locking → 继电器断电上锁
   - 解锁后 10 秒内门始终未打开 → 安全超时 → 自动上锁
   - 门持续打开超过 60 秒 → 强制落锁并打印警告日志
   - 关门确认期间门再次弹开 → 回到 DoorOpened 重新计时
```

读卡全程非阻塞：每 200ms 发起一次轮询请求，120ms 内未收到响应即放弃本次事务并清空串口残留，成功读到卡后进入 2 秒冷却。PN532 未就绪时每 5 秒重试一次初始化；运行中连续 5 次（约 1 秒）拿不到 ACK 也会判定掉线并转入同一重试路径，模块插回后自动恢复。主循环卡死超过 5 秒，硬件看门狗会复位芯片，重启后继电器先输出 LOW 回到上锁状态。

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
constexpr uint32_t BUTTON_HOLD_MS = 150;           // 按住多久才算一次有效按键
constexpr uint32_t DOOR_DEBOUNCE_MS = 100;         // 门磁消抖
constexpr uint32_t NFC_COOLDOWN_MS = 2000;         // 读卡成功后的冷却时间
constexpr uint32_t NFC_RETRY_MS = 200;             // 无卡时的轮询间隔
constexpr uint32_t NFC_READ_TIMEOUT_MS = 100;      // 阻塞读卡接口的超时（退路接口）
constexpr uint32_t NFC_INIT_RETRY_MS = 5000;       // PN532 未就绪时的重试间隔
constexpr uint32_t NFC_RESPONSE_BUDGET_MS = 120;   // 单次轮询等待响应的预算
constexpr uint16_t NFC_LOST_THRESHOLD = 5;         // 连续未应答多少次判定掉线（约 1 秒）

// 串口日志与主循环节奏
constexpr uint32_t SERIAL_BAUD_RATE = 115200;
constexpr uint32_t LOOP_IDLE_DELAY_MS = 10;

}  // namespace config
```

授权卡表支持 4 / 7 / 10 字节 UID（`MAX_UID_LENGTH = 10`）：

```cpp
const NFCCard authorizedCards[] = {
    {{0x71, 0xA1, 0x2A, 0x6D}, 4},                          // 4 字节卡
    {{0x04, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66}, 7},        // 7 字节卡
};
```

## 技术细节

### 门锁状态机（`logic/door_lock_state`）

`Idle → (triggerUnlock) → Unlocked → (door opens) → DoorOpened → (door closed) → DoorClosedConfirm → (2s) → Locking → (reset) → Idle`

- `Unlocked` 超过 `SAFE_TIMEOUT_MS`（10 秒）门还没开 → 落锁（防误触后长时间开着）。
- `DoorOpened` 超过 `MAX_DOOR_OPEN_MS`（60 秒）才算超时 → 强制落锁并置 `openTimedOut()` 标志，日志打印 `[WARN] Door open over 60s, forced lock.`。
- 时间判断全部写成 `(now - start) >= threshold` 的无符号差值形式，32 位 `millis()` 约 49.7 天回绕一次也不会算错。

### 非阻塞读卡（`logic/nfc_poll_logic` + `hardware/nfc`）

- `NfcPollLogic` 是纯逻辑的相位机：`Idle`（等下一次轮询）→ `WaitResponse`（已发命令，等数据帧，预算 120ms）→ `Cooldown`（读到卡后 2 秒冷却）。
- 发起命令只等 ACK（≤ 10ms），数据帧靠 `available()` 门控后读取，不再阻塞主循环；超过 120ms 无响应就 `drain()` 清掉残留字节再回 `Idle`，避免延迟帧串到下一次读卡。
- 发送命令连续拿不到 ACK 会累计 `consecutiveSendFailures()`，达到 `NFC_LOST_THRESHOLD`（5 次，约 1 秒）时 `sendFailed()` 返回 true，读卡器判为掉线。

### 按钮按住判定（`logic/button_press_logic` + `hardware/button`）

- `Button::update()` 每轮采样引脚并做 50ms 消抖，`isPressed()` 给出消抖后的电平。
- `ButtonPressLogic` 再要求电平连续保持 `BUTTON_HOLD_MS`（150ms）才触发一次开锁：短于阈值不触发，一次按住只触发一次，松开后才允许下一次。
- 判定只发生在逻辑层，时间戳由调用方注入，所以短按、长按、抖动、跨 `millis()` 回绕都能在电脑上测。

### 掉线检测与重试（`hardware/nfc`）

- 判定掉线后：打印 `[ERROR] PN532 lost (no ACK). Retrying every 5s; button unlock still works.`，清空串口缓冲，把 `_available` 置 false，转入每 5 秒一次的重试初始化（`tryInit()`）；成功则打印 `[INIT] PN532 recovered. Card reading resumed.` 并重置相位机。
- 按钮开门全程不依赖 NFC，模块掉线期间门锁其它功能正常。

### 看门狗（`main.cpp`）

- `setup()` 末尾调用 `enableLoopWDT()`。ESP32 Arduino 框架的 `loopTask` 每轮循环调用一次 `esp_task_wdt_reset()`，只有该标志开启时才会真正喂狗（框架默认关闭，所以必须显式启用）。
- SDK 默认配置：`CONFIG_ESP_TASK_WDT_TIMEOUT_S=5`、`CONFIG_ESP_TASK_WDT_PANIC=y`（超时直接复位）。
- 单轮主循环最坏耗时约 1 秒（PN532 固件探测 `readResponse(..., 1000)` 的退路超时），距离 5 秒阈值留有充足余量。
- 复位后重新执行 `setup()`，`Relay::begin()` 固定把 GPIO13 拉低，等于上锁失败安全（fail-safe）。

### 失败安全（fail-safe）

- 上电/复位默认上锁：`Relay::begin()` 先 `digitalWrite(LOW)` 再设输出方向。
- 所有等待都是“有限时间放弃”：轮询预算 120ms、ACK 10ms、固件探测 1s，最坏情况也不会无限占用主循环。
- 门磁/按钮失效时：门磁一直报“开”→ 最多 60 秒强制落锁；门磁一直报“关”→ 10 秒安全超时落锁。

更完整的架构说明、设计取舍、已知限制与长期任务清单见 [项目介绍](docs/项目介绍.md)。

## 单元测试

逻辑层（状态机 + 轮询相位机 + 授权判定）不依赖 Arduino，可以在电脑上直接编译运行测试，无需硬件、无需联网：

```bash
bash test/desktop/run_tests.sh
```

只需要本机有 `g++`（或设置 `CXX` 指向其他编译器）。当前 36 个用例、230 项断言，以 `-Wall -Wextra -Werror` 编译，覆盖：

- 完整开锁流程：开锁 → 开门 → 关门 → 确认 2 秒 → 自动上锁
- 门在确认期间反复弹开时，计时重新开始
- 门始终未打开时的 10 秒安全超时（含边界值）
- 门开着时不受 10 秒超时影响，但超过 60 秒会被强制落锁（含边界值与回绕场景）
- 重复刷卡 / 按键重置安全超时
- 非阻塞轮询相位推进：重试间隔、120ms 响应预算、冷却、发送失败重试
- 掉线检测：连续 5 次未应答判掉线、一次成功即清零计数、重新初始化清零、阈值设为 0 时不误判
- 32 位 `millis()` 回绕（约 49.7 天）后计时依然正确
- 4 / 7 / 10 字节 UID 授权，以及空指针、长度不符、空卡表等异常输入
- 卡表自检：仅 4/7/10 长度合法，非法条目计数并忽略，空表/空指针不崩溃
- 按钮按住判定：短于阈值不触发、达到阈值只触发一次、松开后可再次触发、抖动不触发、跨 `millis()` 回绕

## 常见问题

### NFC 无法识别

- 检查 PN532 是否设置为 HSU 模式
- 确认 TX/RX 交叉连接
- 查看串口日志是否有 `[INIT] PN532 OK` 的固件版本信息
- 若日志出现 `[ERROR] PN532 lost (no ACK)`，说明运行中模块失联，检查供电和杜邦线是否松动，插回后 5 秒内会自动恢复

### 设备莫名重启

- 看门狗超时（5 秒卡死）会触发复位，属保护行为；串口会看到启动横幅与 `[INIT] Loop watchdog enabled (5s).`

### 授权失败

- 通过串口日志获取卡片 UID
- 更新 `src/config.cpp` 中的授权卡片列表

### 继电器动作异常

- 检查继电器模块极性
- 确认 GPIO13 输出电平；建议加 10kΩ 下拉电阻（见“硬件接线”）

### 烧录失败（Failed to connect to ESP32）

- **原因 1：** PN532 连接在 GPIO16/17（UART0）会与烧录通信冲突
- **原因 2：** PN532 的 TX/RX 接反了（正确接法：PN532 TXD→ESP32 RXD，PN532 RXD→ESP32 TXD）
- **解决方案：** 检查 TX/RX 是否交叉连接；本项目默认已用 GPIO18/19（UART2），烧录前也可临时拔掉 TX/RX 线

## 长期任务与扩展方向

详见 [项目介绍 · 长期任务](docs/项目介绍.md#九长期任务与路线图)：

- **运行中掉线检测** —— 已完成
- **ESP32 循环看门狗** —— 已完成
- **上电自检加强（卡表长度校验、空表显式告警）** —— 已完成
- **按钮防误触（按住 150ms 才开锁）** —— 已完成
- 刷卡失败节流（防穷举试探）—— 排在最后做，真机复现一次要等满 30 秒
- GPIO13 外部下拉电阻（硬件，文档已注明）
- WiFi 远程开锁、OLED 显示、密码开门、开锁记录存 SD 卡、手机 APP 管理

## 文档

- [硬件接线指南](docs/硬件接线指南.md) - 详细接线说明
- [项目介绍](docs/项目介绍.md) - 系统设计、技术细节与长期任务
- [PlatformIO 烧录指南](docs/PlatformIO烧录指南.md) - 编译烧录步骤
- [测试说明](test/README.md) - 桌面单元测试
- [文档写作规范](docs/文档写作规范.md) - 文档写法约定与更新清单

## 许可证

本项目采用 [Apache License 2.0](LICENSE) 开源协议。

</details>

---

<details>
<summary><h2 id="english">English Documentation (Click to expand)</h2></summary>

## Overview

An ESP32-based smart door lock: a PN532 NFC module (HSU/UART mode) reads cards, a relay drives the electromagnetic lock, and a door sensor triggers automatic locking. The logic layer is pure C++ and unit-tested on a desktop; the firmware enables the hardware watchdog and auto-recovers from PN532 link loss.

## Requirements

- VS Code + PlatformIO IDE extension
- ESP32 DevKit board
- PN532 NFC module (configured for HSU/UART mode)

## Quick Start

1. Clone the project:
   ```bash
   git clone https://github.com/Temmie1487/nfc-door-lock.git
   cd nfc-door-lock
   ```

2. Configure authorized card UIDs (`src/config.cpp`):
   ```cpp
   const NFCCard authorizedCards[] = {
       {{0x71, 0xA1, 0x2A, 0x6D}, 4},   // Replace with your card UID (4 / 7 / 10 bytes)
   };
   ```

3. Build and upload:
   ```bash
   platformio run
   platformio run --target upload
   ```

4. Monitor serial output (baud rate: 115200)

## Features

- NFC card reading and authorization (4 / 7 / 10-byte UIDs may be mixed)
- Physical button unlock
- Door sensor monitoring with auto-lock after a 2-second close confirmation
- Safety timeout: auto-lock if the door never opens within 10 seconds after unlock
- Hard cap: forced lock with a `[WARN]` log if the door stays open beyond 60 seconds
- Non-blocking card polling (button stays responsive while no card is present)
- PN532 absent or lost at runtime: re-init retried every 5 seconds, recovers once reconnected
- Hardware watchdog: a hung main loop (>5s) resets the chip and returns to the locked state
- Debounced button and door sensor inputs; the button must be held 150ms to unlock, so a brush past or loose wire cannot trigger it
- Locked by default on every boot/reset (relay LOW)

## Hardware Wiring

| Module | ESP32 Pin | Description |
| --- | --- | --- |
| Relay | GPIO13 | HIGH = unlock, LOW = lock |
| Button | GPIO4 | LOW when pressed (internal pull-up) |
| Door Sensor | GPIO27 | HIGH = closed, LOW = open (internal pull-up) |
| PN532 RX | GPIO18 | ESP32 RX ← PN532 TXD (UART2) |
| PN532 TX | GPIO19 | ESP32 TX → PN532 RXD (UART2) |

> Note: PN532 must be configured for HSU/UART mode; TX/RX must be cross-connected.
>
> Note: A 10kΩ pull-down resistor from GPIO13 to GND is recommended. During reset/flashing the pin is high-impedance and the relay module could otherwise be triggered into unlocking.

For detailed wiring instructions, see [Hardware Wiring Guide](docs/硬件接线指南.md)

## Project Structure

```text
nfc-door-lock/
├── docs/                          # Documentation
│   ├── 硬件接线指南.md            # Wiring and power
│   ├── 项目介绍.md                # System design, tech details, roadmap
│   ├── PlatformIO烧录指南.md      # Build and upload
│   └── 文档写作规范.md            # Documentation conventions
├── lib/                           # Project-local library (auto-built by LDF)
│   └── PN532/                     # PN532 NFC driver (HSU mode: protocol + UART transport)
├── src/
│   ├── main.cpp                   # Entry point (hardware orchestration only)
│   ├── config.h / config.cpp      # Config (plain C++ constants + card table)
│   ├── hardware/                  # Hardware abstraction layer (Arduino-dependent)
│   │   ├── nfc.cpp/h              # NFC reader (non-blocking polling + link-loss recovery)
│   │   ├── relay.cpp/h            # Relay control
│   │   ├── button.cpp/h           # Button detection
│   │   ├── door_sensor.cpp/h      # Door sensor
│   │   └── logger.cpp/h           # Serial logging
│   └── logic/                     # Business logic (pure C++, desktop-testable)
│       ├── door_lock_state.cpp/h  # State machine (time/thresholds injected)
│       ├── nfc_poll_logic.cpp/h   # Non-blocking poll phase machine (with failure streaks)
│       ├── button_press_logic.cpp/h # Button hold qualification (fires once per press)
│       └── access_control.cpp/h   # Access control (card table injected)
├── test/
│   ├── desktop/                   # Logic unit tests (host g++, no hardware needed)
│   │   ├── test_logic.cpp
│   │   └── run_tests.sh
│   └── README.md                  # Test notes
├── platformio.ini                 # PlatformIO config
├── README.md
└── LICENSE                        # Apache 2.0
```

### Layering rules

- `logic/` never includes `Arduino.h`; timestamps and thresholds come from the caller, so it compiles and runs on a desktop compiler.
- `hardware/` owns every GPIO, serial and Arduino API call.
- `main.cpp` only orchestrates: read inputs → ask the logic layer → drive the relay.

## System Workflow

```text
1. Boot → initialise modules → enable loop watchdog → print a status summary
2. Every loop iteration (~10ms):
   - nfc.service()     advance card polling / module re-init
   - handleButton()    press held 150ms → unlock
   - handleNfc()       consume UID → check whitelist → unlock or log a denial
   - handleLockState() sample the door sensor → step the lock state machine → lock if due
3. Post-unlock state machine:
   - Unlocked → door opened → DoorOpened → wait for close
   - DoorOpened → door closed → DoorClosedConfirm (2s confirmation)
   - DoorClosedConfirm → close confirmed → Locking → relay de-energized, locked
   - Door never opened within 10s → safety timeout → auto-lock
   - Door stays open beyond 60s → forced lock with a warning in the log
   - Door reopens during confirmation → back to DoorOpened, timer restarts
```

Card polling never blocks the loop: a poll is issued every 200ms, abandoned after a 120ms response budget (stale serial bytes are drained), followed by a 2-second cooldown after a successful read. If the PN532 is not ready, the init sequence is retried every 5 seconds; 5 consecutive un-ACKed polls (~1s) at runtime also declare the module lost and enter the same retry path, so it recovers once reconnected. A hung main loop (>5s) trips the hardware watchdog; the chip resets and the relay is driven LOW again, returning to the locked state.

## Configuration

Pin and timing values live in `src/config.h` as `constexpr` constants inside the `config` namespace (no Arduino dependency); the authorized card list lives in `src/config.cpp`:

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
constexpr uint32_t BUTTON_HOLD_MS = 150;           // How long the button must stay down to count
constexpr uint32_t DOOR_DEBOUNCE_MS = 100;         // Door sensor debounce
constexpr uint32_t NFC_COOLDOWN_MS = 2000;         // Cooldown after a successful read
constexpr uint32_t NFC_RETRY_MS = 200;             // Poll interval while no card present
constexpr uint32_t NFC_READ_TIMEOUT_MS = 100;      // Timeout for the blocking fallback read
constexpr uint32_t NFC_INIT_RETRY_MS = 5000;       // Re-init interval when PN532 is absent
constexpr uint32_t NFC_RESPONSE_BUDGET_MS = 120;   // Max wait for one poll response
constexpr uint16_t NFC_LOST_THRESHOLD = 5;         // Un-ACKed polls in a row before "lost" (~1s)

// Serial logging and loop pacing
constexpr uint32_t SERIAL_BAUD_RATE = 115200;
constexpr uint32_t LOOP_IDLE_DELAY_MS = 10;

}  // namespace config
```

The card table accepts 4 / 7 / 10-byte UIDs (`MAX_UID_LENGTH = 10`):

```cpp
const NFCCard authorizedCards[] = {
    {{0x71, 0xA1, 0x2A, 0x6D}, 4},                          // 4-byte card
    {{0x04, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66}, 7},        // 7-byte card
};
```

## Technical Details

### Lock state machine (`logic/door_lock_state`)

`Idle → (triggerUnlock) → Unlocked → (door opens) → DoorOpened → (door closed) → DoorClosedConfirm → (2s) → Locking → (reset) → Idle`

- `Unlocked` for more than `SAFE_TIMEOUT_MS` (10s) with the door still closed → lock.
- `DoorOpened` for more than `MAX_DOOR_OPEN_MS` (60s) → forced lock, `openTimedOut()` set, log line `[WARN] Door open over 60s, forced lock.`.
- All time checks use unsigned `(now - start) >= threshold`, so the 32-bit `millis()` wrap (~49.7 days) cannot break them.

### Non-blocking polling (`logic/nfc_poll_logic` + `hardware/nfc`)

- `NfcPollLogic` is a pure phase machine: `Idle` (wait for the next poll) → `WaitResponse` (command sent, 120ms budget) → `Cooldown` (2s after a successful read).
- Issuing a command only waits for the ACK (≤10ms); the data frame is read after an `available()` gate, so the loop never blocks. If no response arrives within 120ms the caller drains stale bytes and returns to `Idle`.
- Each un-ACKed send bumps `consecutiveSendFailures()`; at `NFC_LOST_THRESHOLD` (5, ~1s) `sendFailed()` returns true and the reader declares the link lost.

### Button hold qualification (`logic/button_press_logic` + `hardware/button`)

- `Button::update()` samples the pin every loop and debounces it for 50ms; `isPressed()` reports the debounced level.
- `ButtonPressLogic` then requires that level to stay down for `BUTTON_HOLD_MS` (150ms) before it fires once: a shorter press never fires, one hold fires exactly once, and the button must be released before the next press.
- The decision lives in the logic layer with an injected clock, so short presses, long holds, chatter and the `millis()` wraparound are all covered by desktop tests.

### Link loss and recovery (`hardware/nfc`)

- On link loss: logs `[ERROR] PN532 lost (no ACK). Retrying every 5s; button unlock still works.`, drains the UART, sets `_available` false and enters the 5-second `tryInit()` retry path; on success it logs `[INIT] PN532 recovered. Card reading resumed.` and resets the phase machine.
- Button unlock never depends on NFC, so the rest of the lock keeps working while the module is offline.

### Watchdog (`main.cpp`)

- `setup()` calls `enableLoopWDT()`. The ESP32 Arduino core's `loopTask` calls `esp_task_wdt_reset()` once per iteration only when that flag is set — it is off by default in the core, hence the explicit call.
- SDK defaults: `CONFIG_ESP_TASK_WDT_TIMEOUT_S=5`, `CONFIG_ESP_TASK_WDT_PANIC=y` (reset on timeout).
- Worst-case single iteration is ~1s (the PN532 firmware probe's `readResponse(..., 1000)` fallback timeout), comfortably inside 5s.
- After a reset, `setup()` runs again and `Relay::begin()` drives GPIO13 LOW — fail-safe to locked.

### Fail-safe

- Locked by default on boot/reset: `Relay::begin()` writes LOW before switching the pin to output.
- Every wait is bounded: 120ms response budget, 10ms ACK window, 1s firmware probe — the loop can never hang indefinitely.
- Broken sensors: a stuck "open" door sensor is capped by the 60s forced lock; a stuck "closed" sensor by the 10s safety timeout.

See [Project Introduction](docs/项目介绍.md) (Chinese) for the full architecture, design trade-offs, known limitations and roadmap.

## Unit Tests

The logic layer (state machine + poll phase machine + access control) has no Arduino dependency, so it can be compiled and tested on a desktop — no hardware, no network required:

```bash
bash test/desktop/run_tests.sh
```

Only a host `g++` is needed (or point `CXX` at another compiler). Currently 36 cases / 230 assertions, built with `-Wall -Wextra -Werror`, covering:

- Full cycle: unlock → door opens → door closes → 2s confirmation → auto-lock
- Close-confirmation timer restarting when the door bounces open again
- 10s safety timeout when the door is never opened (including boundary values)
- No spurious lock while the door is open, but a forced lock at the 60s cap (boundaries and wraparound included)
- Re-swiping / re-pressing resets the safety timeout
- Non-blocking poll phases: retry interval, 120ms response budget, cooldown, failed sends
- Link-loss detection: 5 consecutive un-ACKed polls report loss, one success clears the streak, `begin()` clears it, a zero threshold disables it
- Correct timing across the 32-bit `millis()` wraparound (~49.7 days)
- 4 / 7 / 10-byte UID authorization plus null pointers, length mismatches, empty and malformed tables
- Card-table self-check: only 4/7/10 are legal, malformed entries are counted and ignored, empty/null tables are safe
- Button hold qualification: a press shorter than the threshold never fires, a held press fires exactly once, releasing re-arms it, chatter never fires, and the timer survives the `millis()` wraparound

## Troubleshooting

### NFC not recognized

- Check that PN532 is in HSU mode
- Confirm TX/RX are cross-connected
- Look for `[INIT] PN532 OK` with a firmware version in the serial log
- If `[ERROR] PN532 lost (no ACK)` appears, the module dropped out at runtime: check its power and jumper wires; it recovers within 5 seconds of being reconnected

### Unexpected reboots

- A 5-second hang trips the watchdog on purpose; the boot banner and `[INIT] Loop watchdog enabled (5s).` follow in the serial log

### Authorization failed

- Read the card UID from the serial log
- Add it to `src/config.cpp`

### Relay malfunction

- Check relay module polarity
- Verify GPIO13 output level; a 10kΩ pull-down resistor is recommended (see "Hardware Wiring")

### Upload Failed (Failed to connect to ESP32)

- **Cause 1:** PN532 wired to GPIO16/17 (UART0) conflicts with the uploader
- **Cause 2:** PN532 TX/RX swapped (correct: PN532 TXD→ESP32 RXD, PN532 RXD→ESP32 TXD)
- **Fix:** cross-connect TX/RX; this project defaults to GPIO18/19 (UART2). Pull the TX/RX wires while flashing if needed

## Roadmap

See [Project Introduction · Roadmap](docs/项目介绍.md#九长期任务与路线图) (Chinese):

- **Runtime link-loss detection** — done
- **ESP32 loop watchdog** — done
- **Stronger boot self-check (card-table length validation, explicit empty-table warning)** — done
- **Button anti-mistouch (must hold 150ms to unlock)** — done
- Swipe failure throttling (anti brute-force probing) — last on the list; reproducing it on hardware takes a full 30s wait
- External pull-down resistor on GPIO13 (hardware; documented)
- WiFi remote unlock, OLED status display, PIN entry, SD-card audit log, mobile app

## Documentation

- [Hardware Wiring Guide](docs/硬件接线指南.md) - Detailed wiring instructions
- [Project Introduction](docs/项目介绍.md) - System design, tech details and roadmap
- [PlatformIO Upload Guide](docs/PlatformIO烧录指南.md) - Build and upload steps
- [Test Notes](test/README.md) - Desktop unit tests
- [Documentation Style Guide](docs/文档写作规范.md) - Writing conventions and update checklist (Chinese)

## License

This project is licensed under the [Apache License 2.0](LICENSE).

</details>
