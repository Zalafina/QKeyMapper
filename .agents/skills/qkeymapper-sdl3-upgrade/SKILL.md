---
name: qkeymapper-sdl3-upgrade
description: 为 QKeyMapper 检查、评估并安全升级仓库锁定的 SDL3 VC SDK（QKeyMapper/SDL3/）。支持检索 libsdl-org/SDL 官方最新稳定版本与变更日志、评估手柄/HIDAPI/RAWINPUT/API 兼容性与升级收益、先汇报建议待用户批准，再搭配 scripts/update_sdl3.ps1 完成 SHA-256 校验、PE 依赖守卫、裁剪替换及分层构建与回归验收。
---

# QKeyMapper SDL3 版本升级工作流

用于维护 QKeyMapper 仓库内锁定的 [QKeyMapper/SDL3/](../../../QKeyMapper/SDL3/)（官方 MSVC VC 发布包，含 `include/SDL3/`、`lib/x64/SDL3.{lib,dll}`、`lib/x86/SDL3.{lib,dll}`、`LICENSE.txt`、`VERSION.txt`），搭配 [scripts/update_sdl3.ps1](../../../scripts/update_sdl3.ps1) 执行可审计、可回溯的标准化升级。

## 核心原则

1. **先调研评估、经用户批准后再实施**：首次调用默认只读检查当前版本与上游可用稳定版本，输出升级评估与推荐方案；**未获用户明确批准前，不下载写库、不改代码、不提交**。
2. **仅选正式稳定版**：从 `https://github.com/libsdl-org/SDL/releases` 检索正式稳定 release（排除 `prerelease`、`RC`、`preview`），使用官方 `SDL3-devel-<ver>-VC.zip`。
3. **非提权边界**：下载校验、脚本替换、Qt6/Qt5 编译、静态分析、`QKeyMapperGamepadTest`（含 ASan 与 `--vigem-e2e`）均在普通非提权环境执行。
4. **严格依赖守卫**：禁止引入 `VCRUNTIME140*.dll` / `MSVCP140*.dll` / `UCRTBASE.dll` 静态依赖；若新版引入基线 11 个系统 DLL 以外的新静态导入，或 OS/Subsystem 版本上调，必须明确汇报并经用户授权后再使用 `-AllowNewSystemImports`。

---

## 阶段 1：只读盘点与版本研判（批准门禁）

1. 读取当前仓库锁定信息：
   - `QKeyMapper/SDL3/VERSION.txt`
   - `QKeyMapper/SDL3/include/SDL3/SDL_version.h`（核实 `SDL_MAJOR/MINOR/MICRO_VERSION`）
   - 检查 `git status --short`，确保工作区干净或明确已有改动边界。
2. 查询 `libsdl-org/SDL` 官方 GitHub Releases 与当前版本到最新稳定版之间的 Release Notes / Changelog：
   - 列出当前版本与最新可用稳定版本（若有多个候选次版本如 `3.4.x` vs `3.6.x`，分别对比稳定性与改动幅度）。
   - 重点梳理以下 QKeyMapper 强相关变更：
     - **手柄与设备支持**：新增手柄型号、HIDAPI（PS4/PS5/Switch/第三方手柄）、XInput、RAWINPUT、DirectInput 修复。
     - **Hint 默认值与行为变化**：`SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS`、`SDL_HINT_JOYSTICK_THREAD`、`SDL_HINT_AUTO_UPDATE_JOYSTICKS`、`SDL_HINT_JOYSTICK_ENHANCED_REPORTS`、`SDL_HINT_JOYSTICK_RAWINPUT`。
     - **传感器与触控板**：`SDL_EVENT_GAMEPAD_SENSOR_UPDATE` 时间戳/配对顺序、`SDL_EVENT_GAMEPAD_TOUCHPAD_*` 行为变化。
     - **API / 枚举 / 废弃项**：`SDL_GamepadButton`、`SDL_GamepadAxis`、`SDL_PowerState`、`SDL_JoystickConnectionState` 是否新增或废弃。
     - **构建与发布产物**：确认官方 Release 资产存在 `SDL3-devel-<ver>-VC.zip` 及其校验和（或发布页直链）。
3. 向用户输出**中文升级评估摘要**并暂停等待批准：
   - 当前版本 → 推荐目标版本（或明确建议“暂不升级”及理由）；
   - 主要手柄兼容收益与已知风险；
   - 是否需要同步调整 `QKeyMapper/gamepad/`；
   - 计划执行的验证档位（精简／推荐／扩展）。

---

## 阶段 2：下载校验与 `-DryRun` 预检

用户批准目标版本后：

1. 将官方 `SDL3-devel-<ver>-VC.zip` 下载到仓库忽略目录（例如 `out/sdl3_upgrade/SDL3-devel-<ver>-VC.zip`，绝不放进受跟踪目录）。
2. 计算实际 SHA-256，并与官方发布页或校验文件核对一致（若官方未提供单独 `.sha256` 文件，记录下载源 URL 与实际计算哈希并在交付报告中注明）。
3. 先执行预检（不修改仓库文件）：
   ```powershell
   pwsh -NoProfile -File .\scripts\update_sdl3.ps1 `
     -ZipPath .\out\sdl3_upgrade\SDL3-devel-<ver>-VC.zip `
     -ExpectedSha256 <sha256> `
     -DryRun
   ```
4. 审查 `-DryRun` 输出：
   - x64（`0x8664`）与 x86（`0x014C`）PE 架构、OS/Subsystem 版本；
   - 静态导入表（确认零 CRT 依赖；如有新增系统 DLL，暂停汇报并请用户决定是否批准 `-AllowNewSystemImports`）；
   - 头文件增删列表（判断是否有影响 `QKeyMapper/gamepad/` 的头文件变化）。

---

## 阶段 3：落库更新与必要适配

1. 正式执行升级脚本原子替换 `QKeyMapper/SDL3/`：
   ```powershell
   pwsh -NoProfile -File .\scripts\update_sdl3.ps1 `
     -ZipPath .\out\sdl3_upgrade\SDL3-devel-<ver>-VC.zip `
     -ExpectedSha256 <sha256>
   ```
2. 审查 `git status --short` 与 `QKeyMapper/SDL3/VERSION.txt` 变更，确保仅更新预期文件，未混入 PDB、示例或多余架构文件。
3. 如有新版枚举、Hint 或编译警告需要适配，仅在 [QKeyMapper/gamepad/](../../../QKeyMapper/gamepad/) 内做最小局部修改，保持业务层键名、INI 格式及 MCP 契约不变。

---

## 阶段 4：分层验证（全部非提权）

按风险与项目基线执行以下验证并记录日志到 `out/`：

1. **构建与 PE 导入核验**：
   - `scripts/build_qt6.ps1`（Qt6 普通 Release，要求 **0 警告**）
   - `scripts/build_qt6.ps1 -Diagnostic`（Qt6 诊断 Release，要求 **0 警告**）
   - `scripts/build_qt5.ps1`（Qt 5.15.2 x64 Release，仅允许既定 `qtmain.lib(qtmain_win.obj) LNK4099`）
   - 正式发版前的升级需补齐 Qt5 x86 构建核验；确认各产物导入 `SDL3.dll` 且无 `SDL2.dll`。
2. **自动化单测与 ASan**：
   - 构建并运行 `QKeyMapper/tests/gamepad/gamepad_test.pro`（Qt6 Release 与 `CONFIG+=asan` Qt6 ASan），要求全部断言通过、0 ASan 违例。
3. **真实驱动 ViGEm 端到端回归（本机具备 ViGEmBus 时强烈推荐）**：
   - 构建 `QKeyMapper/tests/gamepad/vigem_feeder.pro`，运行：
     - `QKeyMapperGamepadTest.exe --vigem-e2e <QKeyMapperViGEmFeeder.exe> --rawinput 0`
     - `QKeyMapperGamepadTest.exe --vigem-e2e <QKeyMapperViGEmFeeder.exe> --rawinput 1`
   - 核对 X360（`0x045E/0xABCD` 黑名单与 `0x045E/0x028E` 常规）、DS4（v1 黑名单与 v2 陀螺仪/触控板）、多设备共存与按住拔出防卡键均通过。
4. **静态分析与卫生检查**：
   - 若修改了第一方 C++ 源码，对受影响文件执行 `scripts/run_static_analysis.ps1`（0 新增诊断）。
   - 执行 `git diff --check`，确认新增/修改的一方文本文件均为 UTF-8 无 BOM + LF。
   - 删除或告知 `out/sdl3_upgrade/` 中的临时 zip。

---

## 阶段 5：交付汇报、补缺映射库联动与本地提交边界

1. 汇总升级前后版本、官方包 SHA-256、PE 导入变化、源码适配点、自动化验证证据与建议的实体手柄抽测项（如飞智冰原狼 2 / DS4）。
2. **补缺映射库同步提示（必做）**：新版 SDL3 内置映射表通常会新增部分手柄支持，可能导致 `QKeyMapper/gamepad/gamecontrollerdb_windows.txt` 中若干条目变为冗余，同时社区库也可能新增设备；完成本次 SDL3 升级汇报时，**必须明确提示用户是否需要立即运行 [qkeymapper-sdl3-dbupdate](../qkeymapper-sdl3-dbupdate/SKILL.md) 技能同步并重新去重 `SDL_GameControllerDB` Windows 补缺库**（未经确认不自动执行）。
3. 明确标明当前是否形成**独立提交切点**，**未经用户明确授权不执行 `git commit` 或 `git push`**；提交时建议使用独立聚焦 commit（如 `build(sdl3): upgrade SDL3 VC SDK from X.Y.Z to A.B.C`）。
