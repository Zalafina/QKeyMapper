# Gamepad (SDL3) 测试套件与可复用 ViGEm 端到端夹具

本目录包含两套均以普通非提权（`asInvoker`）方式运行的测试目标，均不触发系统键鼠注入：

1. **`gamepad_test.pro` → `QKeyMapperGamepadTest.exe`**
   - **默认无参数模式**（无需物理手柄或 ViGEmBus 驱动，适合 CI、Qt6 Release 与 Qt6 ASan）：
     - U1=B 物理方位映射、轴/HAT/电量档位（`10/40/70/100%`）、Touchpad `ns → ms`、自适应轮询 `50/10/2ms`。
     - 阶段 A P1 #2：传感器纳秒增量与异常时间戳保护、双设备独立 `GamepadMotion`（保持 64 台附加设备同时存活验证 `unordered_map::bucket_count()` 真实扩容并在扩容后继续驱动 2.6 秒多设备静止自校准的 ASan 内存安全验证）。
     - 阶段 A P1 #1 与复审补强（A1/A2/A5）：`playerIndex == -1` Raw Joystick POV 防卡键 4 项核心反例、同设备多 HAT 共按与无主 `KEY_UP` 忽略、非连续玩家编号 `P0/P2` 隔离及无后缀聚合列表（`pressedRealKeysListRemoveMultiInput`）保持、双 raw 设备共享左摇杆/扳机轻重按状态隔离、关闭/重开 `acceptVirtualGamepadInput` 时的黑名单设备状态清理与 Joy2Mouse 配置快照同步。
     - SDL3 `SDL_AttachVirtualJoystick` 确定性队列测试：同轮 Button `Down → Up`、轴/扳机 `0 → Max → 0`、Touchpad `ns → ms`、600 事件积压有界排空、**积压 + 500ms 核对到期交叉下队尾 `Down → Up → Removed` 有序不丢失（A3）**、按设备 `F2` 传感器开关、30 轮快速插拔及 `SDL_Quit` 洁净退出。
   - **`--vigem-e2e <vigem_feeder.exe> [--rawinput 0|1]` 模式**（需本机已安装运行 `Nefarius Virtual Gamepad Emulation Bus`）：
     - 按 `main.cpp` 生产线程拓扑运行（主线程 `SDL_Init(SDL_INIT_GAMEPAD)` + 消息泵；独立 `QThread` 运行 `QKeyMapper_Worker` + 实时 2ms `QTimer(Qt::PreciseTimer)` 轮询）。
     - 通过真实 Windows ViGEmBus 内核驱动 → 真实 `SDL3.dll`（XInput / HIDAPI / 可选 RAWINPUT）→ `QkmGamepadManager` → `QKeyMapper_Worker` 验证：
       1. 默认 ViGEm X360 防回灌黑名单拦截（`acceptVirtualGamepadInput=false`）；
       2. 开启接收虚拟手柄输入后的 X360 面键/肩键/D-Pad 斜向与回中/左摇杆/扳机，以及按住拔出防卡键；
       3. ViGEm DS4 设备发现、序列号/黑名单观测、按钮/方向/摇杆/扳机、`DS4_REPORT_EX` IMU 与触控板探测、按住拔出防卡键；
       4. X360 + DS4 多手柄并存与独立断开释放；
       5. `--rawinput 0` 与 `--rawinput 1` 后端行为对照。

2. **`vigem_feeder.pro` → `QKeyMapperViGEmFeeder.exe`**
   - 独立零 Qt 依赖的纯 Win32 外部 ViGEm 虚拟手柄发包器，通过标准输入/输出行协议与任意测试驱动（C++/Python/PowerShell）同步，退出或管道关闭时自动拔出并释放全部虚拟目标，防止遗留幽灵设备。
   - 支持指令：
     - `PING`
     - `ATTACH_X360 <alias> [vid_hex pid_hex]`
     - `ATTACH_DS4 <alias> [vid_hex pid_hex]`
     - `X360_REPORT <alias> <buttons_hex> <lt> <rt> <lx> <ly> <rx> <ry>`
     - `DS4_REPORT <alias> <buttons_hex> <special_hex> <dpad> <lt> <rt> <lx> <ly> <rx> <ry> [gyroX gyroY gyroZ accelX accelY accelZ touchDown touchX touchY]`
     - `DETACH <alias>`
     - `QUIT`

## 构建与运行示例（仓库根目录，普通权限）

先确保已运行 `scripts/build_qt6.ps1` 生成 `out/build_qt6` 中的 `ui_*.h`：

```powershell
# 1) 构建 QKeyMapperGamepadTest.exe（Qt6 Release；追加 "CONFIG+=asan" 可建 ASan 版）
qmake QKeyMapper/tests/gamepad/gamepad_test.pro -spec win32-msvc "CONFIG-=debug" "CONFIG+=release" "QKM_BUILD_MCP_BRIDGE=0" "INCLUDEPATH+=<repo>/out/build_qt6"
jom -j

# 2) 构建外部 ViGEm 发包器 QKeyMapperViGEmFeeder.exe
qmake QKeyMapper/tests/gamepad/vigem_feeder.pro -spec win32-msvc
jom -j

# 3) 运行默认无驱动单测（PATH 加入 Qt6 bin 及 QKeyMapper/*/lib/x64）
out/test_gamepad_qt6/release/QKeyMapperGamepadTest.exe

# 4) 运行真实 ViGEmBus 端到端测试（默认 RAWINPUT=0 及对照 RAWINPUT=1）
out/test_gamepad_qt6/release/QKeyMapperGamepadTest.exe --vigem-e2e out/test_vigem_feeder/release/QKeyMapperViGEmFeeder.exe --rawinput 0
out/test_gamepad_qt6/release/QKeyMapperGamepadTest.exe --vigem-e2e out/test_vigem_feeder/release/QKeyMapperViGEmFeeder.exe --rawinput 1
```

> **边界说明**：ViGEm 端到端测试可覆盖真实 Windows 驱动到 Worker 的按键、方向、摇杆、扳机、热插拔、多设备与防回灌链路，但不能替代实体物理手柄的蓝牙协议栈、电池电量、物理 DirectInput 50ms 打开延迟以及飞智冰原狼 2 / DS4 实机手感验收。
