# QKeyMapper SDL3 手柄输入子系统迁移与性能优化计划

文档修订：R1，2026-12-14（Asia/Shanghai）。
本文是 QKeyMapper v1 手柄输入子系统从 `QJoysticks + SDL2 (2.32.10)` 迁移至官方最新稳定版 `SDL 3.4.22 + 第一方 QKeyMapper/gamepad/` 模块的**唯一规范主计划、决策记录、验证证据与双 PC 交接来源**，随 `feat/sdl3-gamepad` 分支同步；目录规则见 [handoff/README.md](../README.md)。历史方案草稿仅保留于本机忽略目录 `plan/sdl_controller_update/`，不维护第二份进度。

---

## 0. 最新交接卡片与本轮停止点

| 项目 | 当前记录 |
|---|---|
| 任务与分支 | `feat/sdl3-gamepad`（基于 `master @ 5903ebfcd7d9c3140c59cd3de4dc6b5705479372` 切出） |
| 当前阶段与切片 | **阶段 A（基础迁移 + 两项 P1 安全修复 + 可复用 ViGEm E2E + SDL3 升级工具/技能）** |
| 状态 | **待验证**（PC-W11 自动化构建、静态分析、ASan、真实 ViGEmBus 端到端全绿；待 PC-W10 实体手柄实机验收与阶段 B 实施） |
| 执行机器 | PC-W11（Windows 11 x64，无物理手柄，已安装 `Nefarius Virtual Gamepad Emulation Bus`） |
| 已提交范围 | `475294e4`（阶段 A 核心迁移）、`9c35051d`（单测与可复用 ViGEm 端到端夹具）、`6cb9a4ac`（`scripts/update_sdl3.ps1` 与 `qkeymapper-sdl3-upgrade` 技能）；随后补充本交接文档提交 |
| 已完成内容 | ① 锁定官方 SDL `3.4.22` VC SDK 至 `QKeyMapper/SDL3/` 并移除 `QJoysticks/`；② 第一方 `QKeyMapper/gamepad/`（主线程 SDL 生命周期、Worker 常驻 `PreciseTimer` `50/10/2ms` 轮询、`SDL_UpdateJoysticks` + `SDL_PeepEvents`、双向状态机与低频设备核对、诊断统计）；③ 阶段 A 两项 P1 修复（`playerIndex == -1` Raw Joystick POV 防卡键与多设备持有者释放；传感器纳秒转秒、异常时间戳保护与按 `instanceId` 隔离的 `std::unique_ptr<GamepadMotionRuntimeState>`）；④ 消除 Worker 跨线程读 GUI、`F2` 按 `instanceId` 精确切换、MCP `quint32` 实例 ID 与 Demo 隔离；⑤ 可复用 `vigem_feeder.exe` + `--vigem-e2e` 真实驱动套件；⑥ `scripts/update_sdl3.ps1` 与 `qkeymapper-sdl3-upgrade` 技能 |
| 当前验证（PC-W11） | 全部非提权执行并绿灯：Qt6 普通 Release（0 警告）、Qt6 诊断 Release（0 警告）、Qt 5.15.2 x64 Release（仅既定 `qtmain.lib LNK4099`）、`QKeyMapperGamepadTest` Qt6 Release + Qt6 ASan、真实 ViGEmBus 端到端（`RAWINPUT=0` 与 `RAWINPUT=1` 均通过，且 Qt6 ASan 端到端通过，含 DS4 v2 `sensorEvents=11~12` & `touchpadEvents=3`）、`mcp_control` 设备观测（含 `3000000000U`）、`ibinput/validation_test` 与 `product_check`/`sendinput_lifecycle` 编译检查、受影响文件 Clang-Tidy + Clazy（0 新增诊断）、`scripts/update_sdl3.ps1 -DryRun`、UTF-8 无 BOM + LF 卫生检查 |
| 未验证项（待 PC-W10） | ① 正式 `QKeyMapper.exe` GUI 启动、下拉列表刷新、映射启停与正常退出；② **飞智冰原狼 2**（Xbox 布局，同步核查历史 `gamecontrollerdb.txt` GUID `03000000b50400001324000000000000` 兼容表现与 DirectInput/XInput 识别）；③ **DS4 实体手柄**（有线 + 蓝牙、蓝牙冷连关闭陀螺仪/震动仅开 Touchpad2Mouse、Gyro2Mouse 基本响应、F2 按设备禁用/启用、电池电量档位、与其他 DirectInput 游戏共存）；④ 拖动主窗口阻塞 GUI 期间已连接手柄采样与热插拔表现、系统休眠恢复；⑤ **阶段 B**（GYRO/ACCEL 同 `sensor_timestamp` 配对、小数像素余量 `remX/remY` 与 DS4 实机手感对照）；⑥ 正式发版前 **Qt5 x86 构建** 与发布包核验 |
| 明确豁免项 | ① **Nintendo Switch Pro / Joy-Con 真机验收**：用户 2026-12-14 明确授权批准跳过（无实体设备；发布说明仍须提示 `U1=B` 物理方位变化）；② **Windows 7 真机验收**：用户 2026-12-14 明确授权放弃（仅保留 PC-W11 已核实的 x64/x86 PE `OS/Subsystem 6.0` 及 11 项基础系统 DLL 静态理论核查） |
| 权限与同步边界 | PC-W11 全程普通非提权（未动用 gsudo 启动正式 `QKeyMapper.exe`）；尚未 `git push`（由用户手工推送 `feat/sdl3-gamepad`）；本机日志仅留存在 PC-W11 忽略目录 `out/logs_sdl3/` 与 `out/static-analysis-sdl3-*/`，不随 Git 同步 |
| 下一步与完成标准 | 可先在 PC-W11 执行可选 `/qkeymapper-codex-review` 静态复审 `5903ebfc..HEAD`；用户手工推送 `feat/sdl3-gamepad` 后，由 **PC-W10** 拉取分支、在本机重新构建 Qt6 普通/诊断 Release、先用 **飞智冰原狼 2 + DS4** 完成阶段 A 实机基线验收，再实施并验收 **阶段 B**，随后依据诊断统计决定是否开展阶段 C/D |

---

## 1. 目标与已锁定架构决策（用户 + Codex 两轮评审通过）

| 决策项 | 已确认内容 |
|---|---|
| **D1 升级路线** | 直接升级官方稳定版 **SDL `3.4.22`**（`release-3.4.22`）+ 第一方 [QKeyMapper/gamepad/](../../QKeyMapper/gamepad/)，彻底移除 `QJoysticks` 与 `SDL2`，不做 SDL2 过渡版 |
| **U1 = B 物理方位语义** | 统一采用 SDL3 标准物理位置语义（`SOUTH/EAST/WEST/NORTH` → `Joy-Key1(A/×)` / `Joy-Key2(B/○)` / `Joy-Key3(X/□)` / `Joy-Key4(Y/△)`），保持现有按键字符串与 INI 配置格式不变；不引入任天堂专用兼容补丁或自动迁移开关，更新说明明确提示 Switch Pro / Joy-Con 老配置变化 |
| **U2 = A 分阶段交付** | **阶段 A**（基础迁移 + 两项 P1 修复 + 诊断统计，独立检查点）→ **阶段 B**（GYRO/ACCEL 同 `sensor_timestamp` 配对 + 小数像素余量 `remX/remY`，正式发布前完成）→ **阶段 C**（按阶段 A/B 诊断基线决定是否实施 ViGEm 有序合并提交）→ **阶段 D**（可选 `1ms` 对照、RAWINPUT 最终策略、按需独立采集线程） |
| **D2 事件模型与热插拔** | 主线程 `SDL_Init(SDL_INIT_GAMEPAD)` / `SDL_Quit()`（跳过 `configurationOnlyDemo()`）；Worker 线程仅执行 `SDL_UpdateJoysticks()` + `SDL_PeepEvents(64)`（严禁 `SDL_PumpEvents`/`SDL_PollEvent`/`SDL_WaitEvent`，显式设置 `SDL_HINT_AUTO_UPDATE_JOYSTICKS=0`），并保留 500ms + 异常/休眠跳变的 `SDL_GetJoysticks()` 低频设备核对（`NULL` 不误清空、`SDL_free` 释放） |
| **D3 自适应轮询** | Worker 线程常驻 `QTimer(Qt::PreciseTimer)`：`50ms`（无有效设备）/ `10ms`（有设备未映射）/ `2ms`（映射已激活），仅目标周期变化时 `setInterval`；单轮处理上限 `512` 事件 / `4000us`，积压时异步续排空 |
| **D4 传感器与 ViGEm** | 阶段 A 保持现有 ViGEm 逐事件提交并记录诊断基线；阶段 A 提前落地传感器纳秒转秒、异常时间戳保护与按 `instanceId` 隔离 `GamepadMotion`（堆分配禁止拷贝/移动）；Touchpad 统一 `ns → ms` |
| **D5 映射库策略** | 默认使用 SDL3 内置映射，取消 `GenericMappings/Windows.txt` 伪 Gamepad 拼接，未知设备直接走原生 SDL3 raw joystick；确有实机验证需要的设备（如飞智冰原狼 2 若有需要）再定向补充映射 |
| **D6 ID、电量与升级** | `SDL_JoystickID` 统一 `quint32`（`0` 无效），`playerIndex` 保留有符号 `int`（`-1` 无效）；电量适配 SDL3 XInput/RAWINPUT `10/40/70/100%` 档位；后续 SDL3 升级通过 [scripts/update_sdl3.ps1](../../scripts/update_sdl3.ps1) 与 [qkeymapper-sdl3-upgrade](../../.agents/skills/qkeymapper-sdl3-upgrade/SKILL.md) 标准化执行 |
| **验证范围收敛** | 2026-12-14 用户明确批准：① 跳过 Switch Pro / Joy-Con 真机验证；② 放弃 Win7 真机验证；③ PC-W11 完成非提权自动化 + 真实 ViGEmBus 端到端验证，真实物理手柄验收在 PC-W10 上使用 **飞智冰原狼 2** 与 **DS4** 完成 |

---

## 2. 阶段路线图与状态

| 阶段 | 核心内容 | 状态 | 备注 |
|---|---|---|---|
| **阶段 A** | SDL `3.4.22` 落库、移除 `QJoysticks`、第一方 `gamepad/`、两项 P1 修复、可复用 ViGEm E2E、SDL3 升级脚本/技能、PC-W11 自动化全量验证 + PC-W10 实体基线验证 | **待验证** | PC-W11 编码与非提权验证已全绿，待 PC-W10 实体手柄基线核验 |
| **阶段 B** | GYRO/ACCEL 同 `sensor_timestamp` 配对（有界兜底防首帧/逆序错配）、每设备小数鼠标位移余量 `remX/remY`、DS4 实机慢速移动与高频手感对照 | **未开始** | 阶段 A 实机基线确认后在 PC-W10 实施 |
| **阶段 C** | 依据阶段 A/B 诊断日志 `[GamepadStats]` / `[ViGEmStats]` 评估并实施受锁保护的有序 ViGEm Report 合并提交 | **未开始** | 可选独立优化阶段 |
| **阶段 D** | 可选 `1ms` 轮询对照、根据 DirectInput 50ms 打开停顿实测决定是否拆独立采集线程、确定 `RAWINPUT` 最终默认策略 | **未开始** | 视 PC-W10 实测数据决定 |

---

## 3. 阶段 A 实施记录与额外修复披露（PC-W11）

### 3.1 提交清单（分支 `feat/sdl3-gamepad`）
1. `475294e4` — `feat(gamepad): migrate gamepad subsystem from QJoysticks/SDL2 to SDL 3.4.22`
   - 裁剪落库官方 SDL `3.4.22`（`SHA-256 = 8e2abf2c6a0d91593b1cc9af6da5368f916da7fc8defae1bb1921247ba30954b`）至 [QKeyMapper/SDL3/](../../QKeyMapper/SDL3/)，完整移除 `QKeyMapper/QJoysticks/`。
   - 新增 [QKeyMapper/gamepad/](../../QKeyMapper/gamepad/)，集成 `main.cpp`、`qkeymapper.*`、`qkeymapper_worker.*`、`qmappingadvanceddialog.*`、`automation/qkm_device_observation.*`，同步更新 `build_release.ps1` 与既有测试/脚本。
2. `9c35051d` — `test(gamepad): add SDL3 gamepad test suite and reusable ViGEm E2E harness`
   - 新增 [QKeyMapper/tests/gamepad/](../../QKeyMapper/tests/gamepad/)（`gamepad_test.pro`、`test_gamepad.cpp`、`vigem_feeder.pro`、`vigem_feeder.cpp`、`README.md`），并同步更新 `scripts/run_static_analysis.ps1` 与 `scripts/test_static_analysis.ps1`。
3. `6cb9a4ac` — `chore(sdl3): add update_sdl3.ps1 script and qkeymapper-sdl3-upgrade skill`
   - 新增 [scripts/update_sdl3.ps1](../../scripts/update_sdl3.ps1)（SHA-256 校验 + 纯 PowerShell PE32/PE32+ 架构/子系统/导入表守卫 + `-DryRun` 预检）与 [.agents/skills/qkeymapper-sdl3-upgrade/SKILL.md](../../.agents/skills/qkeymapper-sdl3-upgrade/SKILL.md)，登记至 [AGENTS.md](../../AGENTS.md)。

### 3.2 验证期发现并修复的隐蔽问题（透明披露）
- **Qt6 ASan 捕获 `GamepadMotion` 自引用悬垂指针（已修复并纳入 `475294e4`）**：`GamepadMotion` 构造函数将 `&GyroCalibration`、`&Settings` 存入内部裸指针且未定义拷贝/移动构造函数；按值放入 `QHash` 会在拷贝/rehash 时触发 `stack-buffer-overflow`（`GamepadMotion.hpp:822`）。已重构为 `std::unordered_map<quint32, std::unique_ptr<GamepadMotionRuntimeState>>` 并显式 `delete` 拷贝/移动构造函数，扩展 2.6 秒多设备自校准 + 强制 rehash 压测后 ASan 零报错通过。
- **主线既有诊断宏拼写错误（1 行修复，纳入 `475294e4`）**：`QKeyMapper/qkeymapper.cpp:36353` 在 `#ifdef DEBUG_LOGOUT_ON` 内原误写为 `hasBlankOption`（实际变量为 36344 行 `hasBlank`），已修正为 `hasBlank`。
- **Worker 空指针守卫（纳入 `475294e4`）**：`QKeyMapper_Worker::sessionLockStateChanged()` 补齐 `QKeyMapper::getInstance() != Q_NULLPTR` 判定。

---

## 4. PC-W11 自动化与 ViGEm 真实驱动验证证据

> 所有 PC-W11 验证均在**普通非提权**权限下完成，未注入任何系统键鼠事件，未启动管理员 `QKeyMapper.exe`。以下 `out/` 日志位于 **PC-W11 本机**，不随 Git 同步；PC-W10 接手时按需在本机重编/复跑。

| 验证项目 | 配置 / 源码 | 机器 | 结果与关键事实 | 本机证据位置（PC-W11） |
|---|---|---|---|---|
| Qt6 普通 Release | `scripts/build_qt6.ps1`（`475294e4`） | PC-W11 | **通过，0 警告**；PE 核验 `SDL3.dll=True, SDL2.dll=False` | `out/logs_sdl3/build_qt6_release_final.log` |
| Qt6 诊断 Release | `scripts/build_qt6.ps1 -Diagnostic`（`475294e4`） | PC-W11 | **通过，0 警告**；PE 核验 `SDL3.dll=True, SDL2.dll=False` | `out/logs_sdl3/build_qt6_diagnostic_final.log` |
| Qt 5.15.2 x64 Release | `scripts/build_qt5.ps1`（`475294e4`） | PC-W11 | **通过**；仅 1 条既定豁免 `qtmain.lib(qtmain_win.obj) LNK4099`；PE 核验 `SDL3.dll=True, SDL2.dll=False` | `out/logs_sdl3/build_qt5_5152_final.log` |
| 无驱动单测（Release） | `QKeyMapperGamepadTest.exe`（`9c35051d`） | PC-W11 | **通过，0 编译警告**；覆盖 U1=B、电量档位、P1 #1 全 5 反例、P1 #2 纳秒/异常/双设备、SDL3 虚拟手柄 Down→Up、轴/扳机 0→Max→0、Touchpad `ns→ms`、600 事件积压、F2、30 轮插拔及 `SDL_Quit` | `out/logs_sdl3/run_gamepad_unit_post_vigem.log` |
| 无驱动单测（**Qt6 ASan**） | `QKeyMapperGamepadTest.exe`（`CONFIG+=asan`，确认导入 `clang_rt.asan_dynamic-x86_64.dll`） | PC-W11 | **通过，0 ASan 违例**；含 650 帧（2.6s）双设备静止自校准 + 20 设备强制 rehash + 30 轮插拔 | `out/logs_sdl3/run_asan_unit_final.log` |
| 真实 ViGEmBus E2E（**`RAWINPUT=0`**，SDL3 默认） | `QKeyMapperGamepadTest.exe --vigem-e2e QKeyMapperViGEmFeeder.exe --rawinput 0`（`9c35051d`） | PC-W11 | **通过**；实测：① X360 QKM-PID（`0x045E/0xABCD`）报 `XInput Controller #2`、`blacklisted=1` 拦截成功；② X360 标准（`0x045E/0x028E`）按键/D-Pad 斜向回中/左摇杆/LT+RT/按住拔出防卡键全过；③ DS4 v1（`0x054C/0x05C4`, `serial='c0-13-37-10-aa-63'`）`blacklisted=1` 拦截成功，放行后全键+拔出释放全过；④ DS4 v2（`0x054C/0x09CC`）真实 HIDAPI 实测 **`sensorEvents=12, touchpadEvents=3`**；⑤ X360+DS4 双机共存与独立拔出释放全过 | `out/logs_sdl3/run_vigem_e2e_raw0.log` |
| 真实 ViGEmBus E2E（**`RAWINPUT=1`**，对照组） | `QKeyMapperGamepadTest.exe --vigem-e2e QKeyMapperViGEmFeeder.exe --rawinput 1`（`9c35051d`） | PC-W11 | **通过**；X360 QKM-PID 报 `Controller (XBOX 360 For Windows)`、`vid=0x045E pid=0xABCD`、`blacklisted=1` 同样拦截成功；DS4 v2 实测 `sensorEvents=12, touchpadEvents=3`；5 个场景全部通过 | `out/logs_sdl3/run_vigem_e2e_raw1.log` |
| 真实 ViGEmBus E2E（**Qt6 ASan**） | ASan 版 `QKeyMapperGamepadTest.exe --vigem-e2e ... --rawinput 0`（`9c35051d`） | PC-W11 | **通过，0 ASan 违例**；实时 `QThread` + 2ms `PreciseTimer` + DS4 v2（`sensorEvents=11, touchpadEvents=3`）+ 多设备热插拔无内存错误 | `out/logs_sdl3/run_asan_vigem_e2e.log` |
| MCP 设备观测回归 | `QKeyMapperMcpControlTest.exe deviceObservationContract deviceObservationRedactionAndDemo`（`offscreen`） | PC-W11 | **通过（4/4 passed）**，含 `instanceId = 3000000000U > INT_MAX` JSON 往返与 Demo 隔离 | `out/logs_sdl3/run_mcp_device_obs_qt6.txt` |
| `ibinput` / `sendinput_lifecycle` | `validation_test.pro` 运行 + `product_check.obj` / `qkm_sendinput_lifecycle_test.obj` 编译 | PC-W11 | **全部通过，0 编译警告** | `out/logs_sdl3/run_ibinput_validation_qt6.log`、`compile_check_*.log` |
| Clang-Tidy + Clazy 静态分析 | `scripts/run_static_analysis.ps1` | PC-W11 | `qkm_gamepad_manager.cpp`、`test_gamepad.cpp`、`vigem_feeder.cpp`、`main.cpp`、`qkm_device_observation.cpp`、`qkeymapper_worker.cpp` 全量 **0 诊断**；`qkeymapper.cpp` / `qmappingadvanceddialog.cpp` 本次修改行 **0 新增诊断** | `out/static-analysis-sdl3-{new,worker,core,main,vigem}/summary.txt` |
| `scripts/update_sdl3.ps1 -DryRun` | 针对缓存的官方 `SDL3-devel-3.4.22-VC.zip`（`6cb9a4ac`） | PC-W11 | **通过**；SHA-256 一致、x64/x86 PE `OS=6.0 / Subsystem=6.0`、11 项基线导入表无 CRT 依赖、86 头文件差异为 0 | 命令行直接核验 |
| 编码与 Diff 卫生 | `git diff --check` + 34 个新增/修改一方文件扫描 | PC-W11 | **通过**（100% UTF-8 无 BOM + LF） | 命令行直接核验 |

> **说明**：`scripts/test_static_analysis.ps1` 全仓无 `-Files` 自检会因 `master` 既有未登记测试文件（`tests/forza_auto_state`、`tests/ibinput`、`tests/key_matching`、`tests/mcp_control/ibinput_product_gui.cpp`）报错；本次新增的 `gamepad-test` 与 `vigem-feeder` 均已正常匹配，未出现在缺失列表中。

---

## 5. PC-W10 接手验收清单（阶段 A 实机基线 → 阶段 B）

PC-W10 同步 `feat/sdl3-gamepad` 分支后，按以下顺序推进（不要复用 PC-W11 构建目录，在 PC-W10 本地重新编译并部署 `QKeyMapper/SDL3/lib/x64/SDL3.dll`）：

### 5.1 阶段 A 实体手柄基线验收（PC-W10，正式 `QKeyMapper.exe` Qt6 普通 Release + 诊断 Release）
1. **正式 GUI 生命周期与列表**：启动正式 `QKeyMapper.exe`，确认主窗口、手柄下拉列表显示、映射启停切换与正常退出无卡死或崩溃。
2. **飞智冰原狼 2（Xbox 布局，有线 / 无线接收器 / 蓝牙）**：
   - 检查 SDL3 是否原生识别为标准 Gamepad（还是回退 raw joystick），核对实际报告的 `VID / PID / GUID / Name`（重点核查历史 `gamecontrollerdb.txt` 条目 `03000000b50400001324000000000000` 是否仍需定向补充映射）。
   - 验证面键（A/B/X/Y）、肩键（LB/RB）、LT/RT 独立扳机、D-Pad 斜向切换与回中、双摇杆、按住按键/摇杆期间拔出或断连防卡键、电池电量档位显示。
   - 如其提供 DirectInput / D-Input 模式，顺带验证 `playerIndex == -1` 时的 raw joystick 方向键防卡键及热插拔期间其他映射是否出现约 50ms 停顿（记录诊断日志 `openMaxUs` 与 `pollGap` P95/P99/Max）。
3. **DS4 实体手柄（有线 & 蓝牙）**：
   - **有线与蓝牙常规映射**：面键（×/○/□/△）、肩键、L2/R2、D-Pad、双摇杆、按住拔出/断连防卡键、电池电量档位（有线 / 充电 / 蓝牙四档）。
   - **蓝牙冷连触控板专项（必测）**：DS4 蓝牙冷连接，**关闭陀螺仪与震动、仅启用 Touchpad2Mouse**，确认 `SDL_HINT_JOYSTICK_ENHANCED_REPORTS="auto"` 下触控板移动、轻点、双指手势均正常工作，且不破坏其他 DirectInput 游戏。
   - **Gyro2Mouse 阶段 A 基线**：验证纳秒时间转换无 1000 倍缩放异常、F2 快捷键按实际设备 `instanceId` 禁用/启用陀螺仪、休眠唤醒或重连后恢复正常。
4. **双机共存、ViGEm 防回灌与 GUI 阻塞观测**：
   - 同时连接飞智冰原狼 2 + DS4 并开启 QKeyMapper 虚拟手柄输出（ViGEm），确认无虚拟回灌，记录诊断版 `[GamepadStats]` 与 `[ViGEmStats]` 基线数据。
   - 持续拖动主窗口标题栏（阻塞 GUI 消息泵）期间，观察已连接手柄映射采样连续性及期间插拔另一台手柄的发现延迟。

### 5.2 阶段 B 实施与实机回归（PC-W10）
完成 5.1 阶段 A 实机基线并记录结果到本文后，推进阶段 B：
1. 在 `QkmGamepadManager` 中为每台设备维护待配对的 GYRO / ACCEL 缓存，优先按相同 `sensor_timestamp` 配对（兼容 SDL3 HIDAPI 先 GYRO 后 ACCEL 的发包顺序，保留有界兜底防无 ACCEL 卡死）。
2. 在 `QKeyMapper_Worker::gyro2MouseMoveProc` 中按设备维护小数像素位移余量 `remX / remY`（启停/重启/断连/F2 时清零），避免高频采样下低速移动被 `int` 截断。
3. 补齐阶段 B 自动化反例测试（先 GYRO 后 ACCEL 同时间戳配对、重复/倒退时间戳、微速累计位移不丢像素），并在 PC-W10 上用实体 DS4 对照慢速微调与高频移动手感。
4. 正式合并/发布前，在具备 Qt5 x86 环境的机器上补齐 **Qt5 x86 构建**与 `scripts/release/build_release.ps1` 打包核验。

---

## 6. 风险与升级维护入口

- **SDL3 后续版本升级**：随时触发技能 [qkeymapper-sdl3-upgrade](../../.agents/skills/qkeymapper-sdl3-upgrade/SKILL.md)，搭配 [scripts/update_sdl3.ps1](../../scripts/update_sdl3.ps1) 进行官方版本研判、SHA-256 与 PE 依赖守卫及分层回归。
- **发布说明提醒（待合入发版时）**：须在 `README.md` / `README_en.md` 中明确提示 SDL3 升级及 `U1=B` 物理方位统一可能影响 Nintendo Switch Pro / Joy-Con 旧配置的 A/B、X/Y 映射。
