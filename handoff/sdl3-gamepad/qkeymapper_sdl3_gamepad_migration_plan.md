# QKeyMapper SDL3 手柄输入子系统迁移与性能优化计划

文档修订：R3，2026-12-14（Asia/Shanghai）。
本文是 QKeyMapper v1 手柄输入子系统从 `QJoysticks + SDL2 (2.32.10)` 迁移至官方最新稳定版 `SDL 3.4.22 + 第一方 QKeyMapper/gamepad/` 模块的**唯一规范主计划、决策记录、验证证据与双 PC 交接来源**，随 `feat/sdl3-gamepad` 分支同步；目录规则见 [handoff/README.md](../README.md)。历史方案草稿仅保留于本机忽略目录 `plan/sdl_controller_update/`，不维护第二份进度。

---

## 0. 最新交接卡片与本轮停止点

| 项目 | 当前记录 |
|---|---|
| 任务与分支 | `feat/sdl3-gamepad`（基于 `master @ 5903ebfcd7d9c3140c59cd3de4dc6b5705479372` 切出） |
| 当前阶段与切片 | **阶段 A（基础迁移 + 两项 P1 安全修复 + 可复用 ViGEm E2E + SDL3 升级工具/技能）** |
| 状态 | **待实机验证（PC-W11 复审已收口）**（Codex 复审已对 `5903ebfc..7c9813f6` 输出 **`PASS_WITH_P2_P3`**，A1–A6 全部闭环、**Core 零阻断**；延后非阻断项 A7/A8 归入阶段 B 顺手处理，A9 暂留观察；待用户推送至 PC-W10 执行阶段 A 实体手柄实机验收与阶段 B 实施） |
| 执行机器 | PC-W11（Windows 11 x64，无物理手柄，已安装 `Nefarius Virtual Gamepad Emulation Bus`） |
| 已提交范围 | 首轮送审 `5903ebfc..05b7c14d`（代码终点 `6cb9a4ac`：`475294e4` 阶段 A 核心迁移、`9c35051d` 单测与可复用 ViGEm 端到端夹具、`6cb9a4ac` `scripts/update_sdl3.ps1` 与 `qkeymapper-sdl3-upgrade` 技能；文档终点 `05b7c14d` 初始交接卡）；R1 修复与复审收口 `05b7c14d..7c9813f6`（代码终点 `68e2f254` A1–A6 修复，文档终点 `7c9813f6` 证据校准，Codex `04_codex_recheck_r1.md` 结论 `PASS_WITH_P2_P3`）；随后补充本收口状态与 A7–A9 归属的纯文档交接提交 |
| 已完成内容 | ① 锁定官方 SDL `3.4.22` VC SDK 至 `QKeyMapper/SDL3/` 并移除 `QJoysticks/`；② 第一方 `QKeyMapper/gamepad/`（主线程 SDL 生命周期、Worker 常驻 `PreciseTimer` `50/10/2ms` 轮询、`SDL_UpdateJoysticks` + `SDL_PeepEvents`、积压延后破坏性核对、双向状态机与低频设备核对、诊断统计）；③ 阶段 A 安全与稳定性修复（按 `(instanceId, sourceKind, subIndex)` 源粒度追踪按住与共享持有者、多设备独立轴状态、`pressedRealKeysListRemoveMultiInput` 剩余持有检查、禁用 `acceptVirtualGamepadInput` 时在 Worker 线程序即时释放黑名单虚拟设备输入、传感器纳秒转秒/异常时间戳保护与按 `instanceId` 隔离的 `std::unique_ptr<GamepadMotionRuntimeState>`）；④ 消除 Worker 跨线程读 GUI（含 Joy2Mouse/Key2Mouse 速度与轮询间隔纳入 `GamepadRuntimeConfig` 快照）、`F2` 按 `instanceId` 精确切换、MCP `quint32` 实例 ID 与 Demo 隔离；⑤ 可复用 `vigem_feeder.exe` + `--vigem-e2e` 真实驱动套件；⑥ `scripts/update_sdl3.ps1`（锁定目标白名单 + 防重解析点/junction + 同卷暂存 `[IO.Directory]::Move` 原子切换与回滚）与 `qkeymapper-sdl3-upgrade` 技能 |
| 当前验证（PC-W11） | 全部非提权执行并绿灯（R1 修复后已按最终二进制重新绑定日志于 `out/logs_sdl3/r1_fix/`）：Qt6 普通 Release（0 警告，`edc86ea9`）、Qt6 诊断 Release（0 警告，`36847383`）、Qt 5.15.2 x64 Release（仅既定 `qtmain.lib LNK4099`，`776ade18`）、`QKeyMapperGamepadTest` Qt6 Release（`cec75521`）与 Qt6 ASan（`a53515ed`，PE 确认导入 `clang_rt.asan_dynamic-x86_64.dll`）无驱动单测（含 A1/A2/A3/A5 回归与 A6 实测桶扩容 `8 -> 512` + 2.6s 自校准）、真实 ViGEmBus 端到端（`RAWINPUT=0`、`RAWINPUT=1`、ASan `RAWINPUT=0` 全过，含 DS4 v1 运行中禁用即时释放与 DS4 v2 `sensorEvents=11~19` & `touchpadEvents=3`）、`scripts/update_sdl3.ps1` 9 项隔离安全/锁文件/事务回滚测试、受影响文件 Clang-Tidy + Clazy（本次改动 0 诊断）、第一方 Diff 空白/UTF-8 无 BOM/LF 卫生检查；复用未改动子系统的 `mcp_control`（4/4）与 `ibinput` / `sendinput_lifecycle` 检查 |
| 未验证项（待 PC-W10） | ① 正式 `QKeyMapper.exe` GUI 启动、下拉列表刷新、映射启停与正常退出；② **飞智冰原狼 2**（Xbox 布局，同步核查历史 `gamecontrollerdb.txt` GUID `03000000b50400001324000000000000` 兼容表现与 DirectInput/XInput 识别）；③ **DS4 实体手柄**（有线 + 蓝牙、蓝牙冷连关闭陀螺仪/震动仅开 Touchpad2Mouse、Gyro2Mouse 基本响应、F2 按设备禁用/启用、电池电量档位、与其他 DirectInput 游戏共存）；④ 拖动主窗口阻塞 GUI 期间已连接手柄采样与热插拔表现、系统休眠恢复；⑤ **阶段 B**（GYRO/ACCEL 同 `sensor_timestamp` 配对、小数像素余量 `remX/remY` 与 DS4 实机手感对照）；⑥ 正式发版前 **Qt5 x86 构建** 与发布包核验；⑦ Codex 首审延后非阻断项处置：已校正 **A7** 原义为 `QKeyMapper/tests/gamepad/test_gamepad.cpp` 场景 1 的 X360 防回灌测试以 `if (qkmX360.blacklisted)` 包裹关键检查（黑名单失效时可能跳过断言），与 **A8**（低频核对先发布完整设备快照再发 `deviceUpdated` 信号，以及 `REMAPPED`/玩家编号变化时按旧设备信息结算残留按住键）一并**归入阶段 B 顺手处理**；**A9**（`scripts/update_sdl3.ps1` OS/Subsystem 版本上调自动/人工门禁口径区分，P3）**暂留观察**，留待后续 SDL3 升级或维护技能文档时顺带理清 |
| 明确豁免项 | ① **Nintendo Switch Pro / Joy-Con 真机验收**：用户 2026-12-14 明确授权批准跳过（无实体设备；发布说明仍须提示 `U1=B` 物理方位变化）；② **Windows 7 真机验收**：用户 2026-12-14 明确授权放弃（仅保留 PC-W11 已核实的 x64/x86 PE `OS/Subsystem 6.0` 及 11 项基础系统 DLL 静态理论核查） |
| 权限与同步边界 | PC-W11 全程普通非提权（未动用 gsudo 启动正式 `QKeyMapper.exe`）；尚未 `git push`（由用户手工推送 `feat/sdl3-gamepad`）；本机日志仅留存在 PC-W11 忽略目录 `out/logs_sdl3/` 与 `out/static-analysis-sdl3-*/`，不随 Git 同步（原批日志、旧失败转储及临时夹具如需原件，应向 PC-W11 索取并确认留存情况） |
| 下一步与完成标准 | Codex 复审（`5903ebfc..7c9813f6`）已以 **`PASS_WITH_P2_P3`** 收口且 Core 零阻断；当前暂停等待用户手动推送 `feat/sdl3-gamepad`。随后由 **PC-W10** 拉取分支、在本机重新构建 Qt6 普通/诊断 Release 并先复跑 `--vigem-e2e`，使用 **飞智冰原狼 2 + DS4** 完成阶段 A 实机基线验收，再推进并验收 **阶段 B**（含顺手闭环 A7/A8），最后依据诊断统计决定是否开展阶段 C/D |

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
| **D5 映射库策略** | 采用三层加载策略：① **SDL3 官方内置表**（最高可信基线）；② **内置社区补缺库**（同步 `mdqinc/SDL_GameControllerDB` Windows 段至 `QKeyMapper/gamepad/gamecontrollerdb_windows.txt` 并编入 `gamepad_db.qrc`，同步期与运行期双重差集去重、**只补缺不覆盖 SDL3 内置 GUID**，跳过 `xinput` 等驱动级通配条目）；③ **外部用户扩展文件**（`<程序目录>/gamepad/gamecontrollerdb.txt`，最高优先级，可新增也可覆盖，Release 包默认附带 `#` 注释示例模板并写明于中文离线使用手册）；仍取消 `GenericMappings/Windows.txt` 伪 Gamepad 拼接，未知设备走原生 SDL3 raw joystick；后续通过 [scripts/update_sdl3_gamecontrollerdb.ps1](../../scripts/update_sdl3_gamecontrollerdb.ps1) 与 [qkeymapper-sdl3-dbupdate](../../.agents/skills/qkeymapper-sdl3-dbupdate/SKILL.md) 独立同步，且 [qkeymapper-sdl3-upgrade](../../.agents/skills/qkeymapper-sdl3-upgrade/SKILL.md) 升级完成后强制提示是否联动同步 |
| **D6 ID、电量与升级** | `SDL_JoystickID` 统一 `quint32`（`0` 无效），`playerIndex` 保留有符号 `int`（`-1` 无效）；电量适配 SDL3 XInput/RAWINPUT `10/40/70/100%` 档位；后续 SDL3 升级通过 [scripts/update_sdl3.ps1](../../scripts/update_sdl3.ps1) 与 [qkeymapper-sdl3-upgrade](../../.agents/skills/qkeymapper-sdl3-upgrade/SKILL.md) 标准化执行 |
| **验证范围收敛** | 2026-12-14 用户明确批准：① 跳过 Switch Pro / Joy-Con 真机验证；② 放弃 Win7 真机验证；③ PC-W11 完成非提权自动化 + 真实 ViGEmBus 端到端验证，真实物理手柄验收在 PC-W10 上使用 **飞智冰原狼 2** 与 **DS4** 完成 |

---

## 2. 阶段路线图与状态

| 阶段 | 核心内容 | 状态 | 备注 |
|---|---|---|---|
| **阶段 A** | SDL `3.4.22` 落库、移除 `QJoysticks`、第一方 `gamepad/`、两项 P1 修复、可复用 ViGEm E2E、SDL3 升级脚本/技能、PC-W11 自动化全量验证 + PC-W10 实体基线验证 | **待验证** | PC-W11 编码与非提权验证已全绿，待 PC-W10 实体手柄基线核验 |
| **阶段 B** | GYRO/ACCEL 同 `sensor_timestamp` 配对（有界兜底防首帧/逆序错配）、每设备小数鼠标位移余量 `remX/remY`、DS4 实机慢速移动与高频手感对照 | **未开始** | 阶段 A 实机基线确认后在 PC-W10 实施 |
| **阶段 C** | 依据阶段 A/B 诊断日志 `[QkmGamepadManager][Diag:` 与 `[ViGEmClient][Diag:` 评估并实施受锁保护的有序 ViGEm Report 合并提交 | **未开始** | 可选独立优化阶段 |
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
4. `05b7c14d` — `docs(handoff): add SDL3 gamepad migration plan and PC-W11 handoff card`
   - 写入本规范主计划与 `handoff/README.md` 导航项，形成 Codex R1 送审冻结范围 `5903ebfc..05b7c14d`。
5. `68e2f254` — `fix(gamepad): resolve Codex R1 findings A1-A6 for SDL3 Stage A`（Codex R1 修复切片，基于 `05b7c14d`）：
   - **A1**：`QKeyMapper_Worker` 新增 Worker 线程持有的 `m_workerAcceptVirtualGamepadInput` 与 `applyAcceptVirtualGamepadInputTransition()`；关闭 `acceptVirtualGamepadInput` 时在 Worker 线程序即时释放所有 `blacklisted` 设备持有的按键、POV、摇杆/扳机轴与触控/陀螺状态，保留其他设备共享持有；重新开启后按干净中性基线恢复。
   - **A2**：将持有追踪细化至 `(instanceId, sourceKind, subIndex)` 源粒度并忽略无主 `KEY_UP`；新增按 `instanceId` 隔离的 `m_deviceAxisStateMap` 并重构 5 个摇杆/扳机转按键过程；`updatePressedRealKeysList()` 在 `KEY_UP` 时仅当 `pressedRealKeysList` 中无其他剩余键同去后缀名时才移除 `pressedRealKeysListRemoveMultiInput`。
   - **A3**：`QkmGamepadManager::pollInternal()` 在命中 `kMaxEventsPerPoll` 积压时延后破坏性 `reconcileDevicesNow()`（带 `kMaxDeferredBacklogPolls = 8` 兜底上限），避免提前关闭设备丢弃队列尾部 `Down/Up/Removed`。
   - **A4**：`scripts/update_sdl3.ps1` 锁定 `-TargetDirectory` 仅允许固定 `QKeyMapper\SDL3` 或 `out\` 隔离测试目录，增加全路径链与目录树非跟随 BFS 防重解析点/junction 及已有内容白名单校验；改为同卷预构建目录 + Win32 原子 `[System.IO.Directory]::Move` 切换与失败回滚（修复实测发现的 PowerShell `Move-Item` 遇锁文件部分回退风险）。
   - **A5**：将 `mouseXSpeed`、`mouseYSpeed`、`mousePollingInterval` 纳入 `GamepadRuntimeConfig` 快照，消除 `qkeymapper_worker.cpp` 中 Joy2Mouse 与 Key2Mouse 全部直接读 GUI 控件路径，并在 `loadKeyMapSetting()` / `loadEmptyMapSetting()` 解除信号阻塞后主动同步。
   - **A6**：新增真实同时存活扩容测试（插入 64 台额外存活设备实测 `m_gamepadMotionStateMap` 桶数 `8 -> 512` 后执行 650 帧 / >2.5s 静止自校准，ASan 零报错）及 A1/A2/A3/A5 自动化反例，并在本计划中如实区分全范围上游 SDL3 头文件空白告警与第一方零告警。

### 3.2 验证期发现并修复的隐蔽问题（透明披露）
- **Qt6 ASan 捕获 `GamepadMotion` 自引用悬垂指针（已修复并纳入 `475294e4`，A6 补强真实扩容证明）**：`GamepadMotion` 构造函数将 `&GyroCalibration`、`&Settings` 存入内部裸指针且未定义拷贝/移动构造函数；按值放入 `QHash` 会在拷贝/rehash 时触发 `stack-buffer-overflow`（`GamepadMotion.hpp:822`）。已重构为 `std::unordered_map<quint32, std::unique_ptr<GamepadMotionRuntimeState>>` 并显式 `delete` 拷贝/移动构造函数；R1 修复补强了 64 台同时存活设备强制触发桶扩容（实测 `bucket_count: 8 -> 512`）后再执行 >2.5s（650 样本）静止自校准的 ASan 用例，零报错通过。
- **主线既有诊断宏拼写错误（1 行修复，纳入 `475294e4`）**：`QKeyMapper/qkeymapper.cpp:36353` 在 `#ifdef DEBUG_LOGOUT_ON` 内原误写为 `hasBlankOption`（实际变量为 36344 行 `hasBlank`），已修正为 `hasBlank`。
- **Worker 空指针守卫（纳入 `475294e4`）**：`QKeyMapper_Worker::sessionLockStateChanged()` 补齐 `QKeyMapper::getInstance() != Q_NULLPTR` 判定。
- **PowerShell `Move-Item` 遇锁文件非原子部分回退（A4 隔离测试捕获并已修复）**：Case 7 锁住 `lib\x64\SDL3.dll` 时实测发现 PowerShell `Move-Item` 会回退为逐文件搬迁并残损原目录，已改用 Win32 原子目录重命名 `[System.IO.Directory]::Move`，重跑 9 项隔离安全/回滚测试全部通过。
- **ViGEm E2E 测试夹具两处时序/枚举竞态（R1 补验期间捕获并已修复）**：① `RAWINPUT=1` 下若 DS4（HIDAPI）先于 X360（XInput 槽 0）完成 PnP 枚举，二者可合法同时获得 `P0`（由按 `instanceId` 追踪正确隔离），已移除过严的 `mxDev.playerIndex != mdDev.playerIndex` 断言；② Scenario 3 在 ASan 下将 `updateGamepadRuntimeConfig` 后的盲等替换为 `Qt::BlockingQueuedConnection` 队列屏障，并补入真实 ViGEm DS4 v1 运行中禁用即时释放校验。

---

## 4. PC-W11 自动化与 ViGEm 真实驱动验证证据

> 所有 PC-W11 验证均在**普通非提权**权限下完成，未注入任何系统键鼠事件，未启动管理员 `QKeyMapper.exe`。以下 `out/` 日志位于 **PC-W11 本机**，不随 Git 同步；PC-W10 可用随仓脚本与项目文件在本机重编/复跑。原批日志、旧失败转储及临时夹具如需原件，应向 PC-W11 索取并确认留存情况。

| 验证项目 | 配置 / 源码 | 机器 | 结果与关键事实 | 本机证据位置（PC-W11） |
|---|---|---|---|---|
| Qt6 普通 Release | `scripts/build_qt6.ps1`（`68e2f254`，`edc86ea9`） | PC-W11 | **通过，0 警告**；PE 核验 `SDL3.dll=True, SDL2.dll=False` | `out/logs_sdl3/r1_fix/build_qt6_release.log` |
| Qt6 诊断 Release | `scripts/build_qt6.ps1 -Diagnostic`（`68e2f254`，`36847383`） | PC-W11 | **通过，0 警告**；PE 核验 `SDL3.dll=True, SDL2.dll=False` | `out/logs_sdl3/r1_fix/build_qt6_diagnostic.log` |
| Qt 5.15.2 x64 Release | `scripts/build_qt5.ps1`（`68e2f254`，`776ade18`） | PC-W11 | **通过**；仅 1 条既定豁免 `qtmain.lib(qtmain_win.obj) LNK4099`；PE 核验 `SDL3.dll=True, SDL2.dll=False` | `out/logs_sdl3/r1_fix/build_qt5_5152.log` |
| 无驱动单测（Release） | `QKeyMapperGamepadTest.exe`（`68e2f254`，`cec75521`，0 编译警告） | PC-W11 | **通过**；新增覆盖 A1 禁用即时释放与干净重启、A2-1 同设备双 Hat/无主 Up、A2-2 去后缀汇总列表保留、A2-3 双无编号设备共享轴与 Heavy→Light 过渡、A3 520 积压延后核对与尾包顺序、A5 Joy2Mouse 快照配置、A6 实测桶扩容 `8 -> 512`（64 台额外存活设备）+ 2.6s 自校准，并保留原有全部断言 | `out/logs_sdl3/r1_fix/run_gamepad_unit_release.log` |
| 无驱动单测（**Qt6 ASan**） | `QKeyMapperGamepadTest.exe`（`68e2f254`，`a53515ed`，0 编译警告，PE 确认导入 `clang_rt.asan_dynamic-x86_64.dll`） | PC-W11 | **通过，0 ASan 违例**；实测 `m_gamepadMotionStateMap buckets: 8 -> 512 (live extra=64)` 后 650 帧（>2.5s）静止自校准 + A1/A2/A3/A5 全部回归 + 30 轮插拔 | `out/logs_sdl3/r1_fix/run_gamepad_unit_asan.log` |
| 真实 ViGEmBus E2E（**`RAWINPUT=0`**，SDL3 默认） | `QKeyMapperGamepadTest.exe`（`cec75521`）+ `QKeyMapperViGEmFeeder.exe`（`0a8225ee`）`--rawinput 0` | PC-W11 | **通过**；① X360 QKM-PID（`0x045E/0xABCD`）`blacklisted=1` 拦截；② X360 标准（`0x045E/0x028E`）全键/斜向/轴/扳机/拔出释放；③ DS4 v1（`0x054C/0x05C4`）`blacklisted=1` 拦截 + **运行中禁用 `acceptVirtualGamepadInput` 即时释放 7 键/轴** + 拔出释放；④ DS4 v2（`0x054C/0x09CC`）`sensorEvents=11, touchpadEvents=3`；⑤ X360+DS4 双机共存与独立拔出释放 | `out/logs_sdl3/r1_fix/run_vigem_e2e_raw0.log` |
| 真实 ViGEmBus E2E（**`RAWINPUT=1`**，对照组） | `QKeyMapperGamepadTest.exe`（`cec75521`）+ `QKeyMapperViGEmFeeder.exe`（`0a8225ee`）`--rawinput 1` | PC-W11 | **通过**；5 个场景全部通过（含 DS4 v1 运行中禁用即时释放，DS4 v2 `sensorEvents=11, touchpadEvents=3`，以及双机共存与独立释放） | `out/logs_sdl3/r1_fix/run_vigem_e2e_raw1.log` |
| 真实 ViGEmBus E2E（**Qt6 ASan**） | ASan `QKeyMapperGamepadTest.exe`（`a53515ed`）+ `QKeyMapperViGEmFeeder.exe`（`0a8225ee`）`--rawinput 0` | PC-W11 | **通过，0 ASan 违例**；实时 `QThread` + 2ms `PreciseTimer` + DS4 v1 运行中禁用释放 + DS4 v2（`sensorEvents=19, touchpadEvents=3`）+ 多设备热插拔 | `out/logs_sdl3/r1_fix/run_vigem_e2e_asan_raw0.log` |
| `scripts/update_sdl3.ps1` 隔离安全与回滚套件 | 针对 `out/tests/update_sdl3_r1/` 与缓存官方 `SDL3-devel-3.4.22-VC.zip`（R1 修复后） | PC-W11 | **9/9 通过**：拒绝 `QKeyMapper\ViGEm`、拒绝仓外路径、拒绝目标 NTFS junction 与深层嵌套 junction（哨兵文件完整）、拒绝 `out\` 非 SDK 目录、模拟拷贝中途失败保留原树零残留、锁住 `SDL3.dll` 时原子 `[IO.Directory]::Move` 失败且原树 100% 完整零残留、真实隔离替换成功（x64 `6cffcf8abea2` / x86 `2aee8bc9b9dc`）、固定 `QKeyMapper\SDL3` `-DryRun` 通过 | `out/logs_sdl3/r1_fix/test_update_sdl3_safety.log` |
| Clang-Tidy + Clazy 静态分析 | `scripts/run_static_analysis.ps1`（R1 修复后受影响文件） | PC-W11 | `qkm_gamepad_manager.cpp`、`qkeymapper_worker.cpp`、`test_gamepad.cpp` 全量 **0 诊断**；`qmappingadvanceddialog.cpp` 修改行 **0 诊断**（仅保留既有 L21 `range-loop-detach`） | `out/static-analysis-sdl3-r1fix/summary.txt`、`out/static-analysis-sdl3-r1fix-test/summary.txt` |
| MCP / `ibinput` / `sendinput_lifecycle`（复用 R1 基线） | 首轮 `475294e4`（本次 R1 修复未改动其接口/源码） | PC-W11 | **复用通过**：`mcp_control` 设备观测 4/4（含 `3000000000U` 与 Demo 隔离）、`ibinput/validation_test` 与 `product_check`/`sendinput_lifecycle` 编译 0 警告 | `out/logs_sdl3/run_mcp_device_obs_qt6.txt`、`out/logs_sdl3/run_ibinput_validation_qt6.log`、`out/logs_sdl3/compile_check_*.log` |
| 编码与 Diff 卫生 | 第一方 `git diff --check` + 编码扫描（R1 修复后） | PC-W11 | **第一方 0 告警**（`git diff --check -- ':!QKeyMapper/SDL3' ':!QKeyMapper/QJoysticks'` `exit=0`，100% UTF-8 无 BOM + LF）；注：全范围含第三方 `QKeyMapper/SDL3/` 存在 8 条上游原版头文件尾随空白告警（`SDL_begin_code.h`: 1、`SDL_gpu.h`: 3、`SDL_hints.h`: 3、`SDL_pen.h`: 1），保持上游原样未篡改 | 命令行直接核验 |

> **说明**：`scripts/test_static_analysis.ps1` 全仓无 `-Files` 自检会因 `master` 既有未登记测试文件（`tests/forza_auto_state`、`tests/ibinput`、`tests/key_matching`、`tests/mcp_control/ibinput_product_gui.cpp`）报错；本次新增的 `gamepad-test` 与 `vigem-feeder` 均已正常匹配，未出现在缺失列表中。

---

## 5. PC-W10 接手验收清单（阶段 A 实机基线 → 阶段 B）

PC-W10 同步 `feat/sdl3-gamepad` 分支后，按以下顺序推进（不要复用 PC-W11 构建目录，在 PC-W10 本地重新编译并部署 `QKeyMapper/SDL3/lib/x64/SDL3.dll`）：

### 5.1 阶段 A 实体手柄基线验收（PC-W10，正式 `QKeyMapper.exe` Qt6 普通 Release + 诊断 Release）
1. **正式 GUI 生命周期与列表**：启动正式 `QKeyMapper.exe`，确认主窗口、手柄下拉列表显示、映射启停切换与正常退出无卡死或崩溃。
2. **飞智冰原狼 2（Xbox 布局，有线 / 无线接收器 / 蓝牙）**：
   - 检查 SDL3 是否原生识别为标准 Gamepad（还是回退 raw joystick），核对实际报告的 `VID / PID / GUID / Name`（重点核查历史 `gamecontrollerdb.txt` 条目 `03000000b50400001324000000000000` 是否仍需定向补充映射）。
   - 验证面键（A/B/X/Y）、肩键（LB/RB）、LT/RT 独立扳机、D-Pad 斜向切换与回中、双摇杆、按住按键/摇杆期间拔出或断连防卡键、电池电量档位显示。
   - 如其提供 DirectInput / D-Input 模式，顺带验证 `playerIndex == -1` 时的 raw joystick 方向键防卡键及热插拔期间其他映射是否出现约 50ms 停顿（记录诊断日志 `[QkmGamepadManager][Diag:` 中的 `open(cnt/maxUs)` 与 `pollGapUs` P95/P99/Max）。
3. **DS4 实体手柄（有线 & 蓝牙）**：
   - **有线与蓝牙常规映射**：面键（×/○/□/△）、肩键、L2/R2、D-Pad、双摇杆、按住拔出/断连防卡键、电池电量档位（有线 / 充电 / 蓝牙四档）。
   - **蓝牙冷连触控板专项（必测）**：DS4 蓝牙冷连接，**关闭陀螺仪与震动、仅启用 Touchpad2Mouse**，确认 `SDL_HINT_JOYSTICK_ENHANCED_REPORTS="auto"` 下触控板移动、轻点、双指手势均正常工作，且不破坏其他 DirectInput 游戏。
   - **Gyro2Mouse 阶段 A 基线**：验证纳秒时间转换无 1000 倍缩放异常、F2 快捷键按实际设备 `instanceId` 禁用/启用陀螺仪、休眠唤醒或重连后恢复正常。
4. **双机共存、ViGEm 防回灌与 GUI 阻塞观测**：
   - 同时连接飞智冰原狼 2 + DS4 并开启 QKeyMapper 虚拟手柄输出（ViGEm），确认无虚拟回灌，记录诊断版 `[QkmGamepadManager][Diag:` 与 `[ViGEmClient][Diag:` 基线数据。
   - 持续拖动主窗口标题栏（阻塞 GUI 消息泵）期间，观察已连接手柄映射采样连续性及期间插拔另一台手柄的发现延迟。

### 5.2 阶段 B 实施与实机回归（PC-W10）
完成 5.1 阶段 A 实机基线并记录结果到本文后，推进阶段 B：
1. 在 `QkmGamepadManager` 中为每台设备维护待配对的 GYRO / ACCEL 缓存，优先按相同 `sensor_timestamp` 配对（兼容 SDL3 HIDAPI 先 GYRO 后 ACCEL 的发包顺序，保留有界兜底防无 ACCEL 卡死）。
2. 在 `QKeyMapper_Worker::gyro2MouseMoveProc` 中按设备维护小数像素位移余量 `remX / remY`（启停/重启/断连/F2 时清零），避免高频采样下低速移动被 `int` 截断。
3. 补齐阶段 B 自动化反例测试（先 GYRO 后 ACCEL 同时间戳配对、重复/倒退时间戳、微速累计位移不丢像素），并在 PC-W10 上用实体 DS4 对照慢速微调与高频移动手感。
4. **顺手闭环 Codex 首审延后非阻断项 A7 与 A8**（A9 暂留观察，待后续维护升级技能或下一次 SDL3 升级时处理）：
   - **A7**：在 PC-W10 实跑 `--vigem-e2e`（`RAWINPUT=0/1`）确认 Win10 下 X360 QKM-PID 同样稳定识别 `blacklisted=1` 后，将 [test_gamepad.cpp](../../QKeyMapper/tests/gamepad/test_gamepad.cpp) 场景 1 的 `if (qkmX360.blacklisted)` 收紧为强制 `CHECK(qkmX360.blacklisted)` 断言。
   - **A8**：在 [qkm_gamepad_manager.cpp](../../QKeyMapper/gamepad/qkm_gamepad_manager.cpp) 低频核对中改为先发布完整设备快照再发 `deviceUpdated` 信号（补直连观察者单测），并补齐 `REMAPPED`／玩家编号变化时按旧设备信息结算残留按住键的逻辑与虚拟手柄单测。
5. 正式合并/发布前，在具备 Qt5 x86 环境的机器上补齐 **Qt5 x86 构建**与 `scripts/release/build_release.ps1` 打包核验。

---

## 6. 风险与升级维护入口

- **SDL3 后续版本升级**：随时触发技能 [qkeymapper-sdl3-upgrade](../../.agents/skills/qkeymapper-sdl3-upgrade/SKILL.md)，搭配 [scripts/update_sdl3.ps1](../../scripts/update_sdl3.ps1) 进行官方版本研判、SHA-256 与 PE 依赖守卫及分层回归；升级完成后按提示按需联动 [qkeymapper-sdl3-dbupdate](../../.agents/skills/qkeymapper-sdl3-dbupdate/SKILL.md)。
- **社区手柄补缺映射库同步**：随时触发技能 [qkeymapper-sdl3-dbupdate](../../.agents/skills/qkeymapper-sdl3-dbupdate/SKILL.md)，搭配 [scripts/update_sdl3_gamecontrollerdb.ps1](../../scripts/update_sdl3_gamecontrollerdb.ps1) 同步上游 `mdqinc/SDL_GameControllerDB` Windows 段并基于当前 `SDL3.dll` 精准去重（只补缺不覆盖 SDL3 内置表）。
- **发布说明提醒（待合入发版时）**：须在 `README.md` / `README_en.md` 中明确提示 SDL3 升级及 `U1=B` 物理方位统一可能影响 Nintendo Switch Pro / Joy-Con 旧配置的 A/B、X/Y 映射。
