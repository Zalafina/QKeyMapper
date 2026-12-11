# PC-W10 收尾交付验收记录（WIN10-RELEASE-293 ～ WIN10-TASKBAR-ALERT-297）

[返回唯一主计划](qkeymapper_mcp_automation_plan_codex.md) · [能力与等价性矩阵](capability_matrix.md) · [历史验证总表](validation.md) · [目录规则](../README.md)

本页集中记录在 **PC-W10**（Windows 10 专业版 `10.0.19045` x64，主屏 `\\.\DISPLAY1` `3840x2160` 150% DPI + 扩展屏 `\\.\DISPLAY15` `2560x1440` 125% DPI）接续 `codex/qkeymapper-mcp-control` 最新基线 `3f3c7b91` 完成的首版 MCP 收尾验收证据。原始日志、演练产物与截图均保留在 PC-W10 本地被忽略目录 `out/`，不随 Git 同步。

---

## WIN10-RELEASE-293：Win10 正式三包发布链路隔离全流程演练与最小 `PATH` 烟测（2026-12-11）

- **源码与基线**：`codex/qkeymapper-mcp-control` @ `3f3c7b91e20bd86a78a78464cf59aaabb9670f17`（零产品／Sidecar／脚本／测试源码改动；已包含 `M3-B-PCW11-EXTRA-292` Codex r1 `PASS` 冻结提交 `0f88d276` 及后续已审合入提交 `cc233e23..3f3c7b91`）。
- **工具链与基线配套**：
  - `Qt6_x64`：`C:/Qt/Qt6/6.8.3/msvc2022_64` + VS 2022 BuildTools `14.40.33807` (`amd64`)；
  - `Qt5_x64`：`C:/Qt/Qt6/5.15.2/msvc2019_64` + VS 2019 BuildTools (`x86_amd64`)；
  - `Qt5_x86`：`C:/Qt/Qt6/5.15.2/msvc2019` + VS 2019 BuildTools (`x86`)；
  - `jom.exe`：`C:/Qt/Qt6/Tools/QtCreator/bin/jom/jom.exe`；Rust `1.100.0` (`x86_64-pc-windows-msvc`)；
  - 只读复用的真实三套基线配套目录：`F:/work/code/mygit_hub/release/temp/release_packages/QKeyMapper_{Qt6_x64,Qt5_x64,Qt5_x86}`（全部通过 `Assert-Environment` 版本与架构校验）。
- **权限分层与控制边界**：
  - 所有构建、打包、`test_build_release.ps1`、隔离顶层 `build_release.ps1` 演练、PE 导入核查及 `qkeymapper_mcp.exe --protocol-fixture` 烟测均在**普通非提权（Medium）**环境完成；
  - 正式三包 `QKeyMapper.exe` 含 `/MANIFESTUAC:"level='requireAdministrator' uiAccess='false'"` 与 `QKM_REQUIRE_ADMIN`（即便 `--demo-configuration-only` 仍需管理员权限），其私有桌面最小 `PATH` 启动加载烟测均按 [test-actions.md](../../.agents/skills/qkeymapper-gsudo-cache/references/test-actions.md) 登记受管目标，经本机外部活跃控制器 PID **`26496`**（Medium 完整性，截止 `2026-12-11T23:30:00+08:00`）启停，零 `Default` 桌面干扰。

### 1. 发布脚本全量自检与静态 CRT Rust Sidecar 打包烟测（普通非提权）

| 检查项 | 结果 | 关键证据与指标（本地 `out/win10_release_rehearsal/`） |
|---|---|---|
| `scripts/release/test_build_release.ps1` | **PASS**（exit `0`） | **170/170 checks passed**（覆盖脏仓/分叉/错分支、Qt5 官方 x64 & x86 `qtmain.lib LNK4099` 精确例外、Sidecar 清单与合并许可、三变体打包排除项、ZIP 哈希、`Publish-Release` 失败回滚及传统 CMD `build_release.bat` 退出码保持）；`logs/test_build_release.log` |
| `mcp_bridge_rust/tools/build_windows.ps1`（`+crt-static`） | **PASS**（exit `0`） | `QKeyMapper/build/mcp_bridge/x86_64-pc-windows-msvc/release/qkeymapper-mcp-rust.exe` SHA-256 `06154B06A417EB47FAC2999D9372F1B77D0B513AC2D71212258C1D576F4D8BE9`；`dumpbin /dependents` 仅导入 Windows 系统 DLL（`bcryptprimitives.dll`/`kernel32.dll`/`ntdll.dll`/`api-ms-win-core-synch-l1-2-0.dll`/`advapi32.dll`/`crypt32.dll`/`shell32.dll`/`combase.dll`），零 `vcruntime`/`ucrt` 动态依赖；`logs/sidecar_dependents.log` |
| `cargo test --locked` | **PASS**（exit `0`） | lib `41 passed; 0 failed; 1 ignored` + bin `51 passed; 0 failed; 0 ignored` = **92 passed, 0 failed, 1 ignored**；`logs/cargo_test.log` |
| `mcp_bridge_rust/tests/test_tool_contract.py --exe` | **PASS**（exit `0`） | **8/8 PASS**（legacy + `2026-07-28` 26/demo/backup/multi-target 契约全通）；`logs/tool_contract.log` |
| `package_windows.py` + 显式 `.sha256` + `smoke_windows_bundle.ps1` | **PASS**（exit `0`） | `sidecar_bundle/QKeyMapperMcp-x64.zip`（128 文件，`2,223,230 B`，SHA-256 `ec31f27e252067a54f6322cf7213b4dacb5f55682f677da0824841f22dd76c06`）；由 stdout JSON `sha256` 显式写出 `sidecar_bundle/QKeyMapperMcp-x64.sha256`；最小 `PATH` 烟测 `protocol=2025-11-25`、`image_bytes=75`、`runtime=<null>`、`native_exit=0`；`logs/package_windows.json`、`logs/smoke_bundle.json` |

### 2. 隔离顶层正式入口 `build_release.ps1` 全流程演练（普通非提权）

- **隔离方式与精确差异**：在 `out/win10_release_rehearsal/` 建立共同本地裸远端 `origin.git`（`refs/heads/master` = `3f3c7b91`）、3 个独立干净演练仓 `repos/{Qt6_x64,Qt5_x64,Qt5_x86}` 及镜像运行目录 `mock_release_packages/`（只读复制真实 `QKeyMapper_Qt*` 基线并预置旧版 `v1.5.0.20261016` ZIP 与符号，放入 `QKeyMapperMcp-x64.zip` + `.sha256`）；将仓内 `scripts/release/build_release.ps1`（`B2547094`）复制到镜像目录且**仅替换 3 行 `Repository = '...'` 路径**（精确 3 行 diff 留存于 `logs/rehearsal_script.diff`），不改动真实 `master` 仓库、不覆盖真实 `F:/work/code/mygit_hub/release/temp/release_packages/latest_release`。
- **顶层入口执行结果**：
  - `build_release.ps1 -CheckOnly`：**PASS**（exit `0`，识别 `v1.5.0.20261018` 与 `3f3c7b91`、`logs/build_release_checkonly.log`）；
  - `build_release.ps1 -Jobs 8`：**PASS**（exit `0`，耗时 7 分 29 秒，`logs/build_release_full.log` 及镜像 `_work/logs/latest/` 全套 `console.log`/`summary.txt`/`commands.log`/`Qt*-build.log` 及原始 `.stdout.bin`/`.stderr.bin`），完整覆盖独占锁 `release.lock`、三仓 `git pull --ff-only origin master`、Sidecar 校验烟测、三套冷编译、`Assert-BuildWarnings`、`Assert-SymbolPair`、`Prepare-Package`、`Assert-PackageZip` 与 `Publish-Release` 逐文件替换及旧版 15 文件备份至 `_work/previous_release/`（同时保留 `latest_release/unrelated.zip` 与 `diagnostic/keep.txt`）。
- **原始构建日志告警审计与三包最终产物**：

| 变体 | 构建日志警告 | 最终 ZIP 大小 / SHA-256 前 8 位 | `QKeyMapper.exe` PE / SHA-256 前 8 位 | 打包内容边界校验 |
|---|---|---|---|---|
| `Qt6_x64` | **0 warnings** | `28,644,921 B` / `3A996490` | `0x8664` / `8279DCCF` | 含 `qkeymapper_mcp.exe`、`licenses/QKeyMapper-MCP-Licenses.txt`、`IbInputSimulator.dll` (x64)、`RazerDriver`、`QKeyMapper使用手册.html` v1.3 |
| `Qt5_x64` | 1 条批准例外（官方 `C:/Qt/Qt6/5.15.2/msvc2019_64/lib/qtmain.lib(qtmain_win.obj) LNK4099`，0 产品警告） | `38,373,532 B` / `E4A1381B` | `0x8664` / `4FD48B73` | 同上（x64 全量内容通过 `Assert-PackageZip`） |
| `Qt5_x86` | 1 条批准例外（官方 `C:/Qt/Qt6/5.15.2/msvc2019/lib/qtmain.lib(qtmain_win.obj) LNK4099`，0 产品警告） | `31,356,041 B` / `A6A9859F` | `0x14c` / `18D155EC` | 含 `IbInputSimulator.dll` (x86) 与手册；**严格排除** `qkeymapper_mcp.exe`、`licenses/QKeyMapper-MCP-Licenses.txt` 与 `RazerDriver/` |

### 3. 解包 PE 导入与最小 `PATH`（`C:\WINDOWS\System32;C:\WINDOWS`）烟测

- **PE 与同级 Sidecar 烟测（普通非提权）**：解包全部 3 份最终 ZIP 至 `out/win10_release_rehearsal/unpacked/`，验证 `QKeyMapper.exe`、`QKeyMapperCrashReporter.exe`、`IbInputSimulator.dll` 及 x64 `qkeymapper_mcp.exe` 的 PE 架构与 `dumpbin /dependents`（`logs/unpacked_pe_and_sidecar_smoke.json`、`logs/pe_dependents_*.log`）；在最小 `PATH` 下分别对 `Qt6_x64` 与 `Qt5_x64` 解包目录内同级 `qkeymapper_mcp.exe --protocol-fixture` 实跑协议与 75 字节 PNG 烟测，均 `unexpected_modules=0`、`exit_code=0`。
- **三包正式 `QKeyMapper.exe` 私有桌面最小 `PATH` 启动加载烟测（受管管理员目标，PID `26496`）**：
  - **首轮 v1 观测记录**：未预置 `CloseToSystemtray_Decided=true` 时，`Qt6_x64` 正常在私有桌面 `QkmRelSmoke_Qt6_x64_6f6ed5f57f` 启动创建主窗，但在 `Close` 发送 `WM_CLOSE` 时触发了产品既有首次关闭提示模态 `QMessageBox`（`qkeymapper.cpp:35891` `isCloseToSystemtray()`），致受管 `Close` 返回 `Test process did not close gracefully`（PID `30028` 停留于私有桌面，随后经用户手工终止并注销 `win10-rel-smoke-qt6-x64`；不计作产品缺陷，原件保留于 `logs/private_minimal_path_smoke.log`）。
  - **复跑 v2 三包实测与尾部汇总报错披露**：将三份解包目录完整复制至 `out/win10_release_rehearsal/smoke_runtime/`（保持 `unpacked/` 纯净），仅预置 3 行 `keymapdata.ini`（`CloseToSystemtray=false` / `CloseToSystemtray_Decided=true`）；三份正式 EXE 在各自独立私有桌面最小 `PATH`（`C:\WINDOWS\System32;C:\WINDOWS`）下均无缺 DLL 报错、正常创建主窗并经受管 `Close` 优雅退出码 **`0`**（`logs/private_minimal_path_smoke_v2.log`）：
    - `Qt6_x64`（`8279DCCF`，PID `29976`，桌面 `QkmRelSmoke2_Qt6_x64_dc04772d07`）：`Qt683QWindowIcon` `"QKeyMapper v1.5.0.20261018 Qt6_x64"` `1145x759`，`native_exit_code=0`；
    - `Qt5_x64`（`4FD48B73`，PID `17484`，桌面 `QkmRelSmoke2_Qt5_x64_b8749468b1`）：`Qt5152QWindowIcon` `"QKeyMapper v1.5.0.20261018 Qt5_x64"` `1145x759`，`native_exit_code=0`；
    - `Qt5_x86`（`18D155EC`，PID `30360`，桌面 `QkmRelSmoke2_Qt5_x86_fc2edbf8fe`）：`Qt5152QWindowIcon` `"QKeyMapper v1.5.0.20261018 Qt5_x86"` `1145x759`，`native_exit_code=0`（WOW64 下 32 位依赖加载正常）。
  - **脚本尾部报错与收尾证据边界**：三项产品烟测全部记录 `"passed": true` 后，外层包装脚本在末尾读取 `final_state["pid"]` 汇总输出时抛出 `KeyError: 'pid'` 终止（`logs/private_minimal_path_smoke_v2.log:79-85`），因此未生成包装脚本的汇总文件与总通过标记；另本切片未单独落盘全机进程清查日志，收尾清理证据以控制器 PID `26496` 快照 `logs/controller_after_slice1.json` 为限（证实 `scope={}`、`owned_targets=[]`、`registered_target_count=0`、`unresolved_starts=[]`）。

### 4. 未执行边界与合入 `master` 后正式发布 4 步核对单

- **边界说明**：本切片在特性分支 `codex/qkeymapper-mcp-control` 通过镜像目录完整演练了 `build_release.ps1` 顶层正式入口，**未修改真实 `master` 仓库、未覆盖真实 `F:/work/code/mygit_hub/release/temp/release_packages/latest_release`**，亦未在 `Default` 桌面执行三包真实输入或窗口实屏验证（留归后续切片 2–4）。
- **合入 `master` 后正式发布 4 步核对单（合并、推送与正式发布均为独立授权节点）**：
  1. 获用户授权后将 `codex/qkeymapper-mcp-control` 合入 `master`（按发版日更新 `QKeyMapper/QKeyMapper.rc` `ProductVersion`）、推送至 `origin/master`，并**先将三个真实仓库（`QKeyMapper`、`QKeyMapper_Qt5`、`QKeyMapper_Qt5_x86`）全部快进（`git pull --ff-only origin master`）到拟发布的同一 `master` SHA**；
  2. 按 [Release使用说明.md](../../scripts/release/Release使用说明.md#L15-L26) 的带备份脚本，将仓内 `scripts/release/` 4 文件同步到 `F:\work\code\mygit_hub\release\temp\release_packages\`（替换 `2026-10-19` 旧版 `build_release.ps1`）；
  3. 基于拟发布的 `master` SHA 执行 `build_windows.ps1` + `package_windows.py` 生成 `QKeyMapperMcp-x64.zip`，**并由 stdout JSON 的 `sha256` 字段显式写出 `QKeyMapperMcp-x64.sha256`**，一并放入 `F:\work\code\mygit_hub\release\temp\release_packages\`；
  4. 运行 `.\build_release.bat -CheckOnly` 通过后运行 `.\build_release.bat`，沿切片 1 已验通的同一顶层入口链路完成 `F:\work\code\mygit_hub\release\temp\release_packages\latest_release` 与三个 `Qt*_dump_analyze` 的**逐文件替换（失败时尝试按 `_work\previous_release` 回滚）**。

---

## WIN10-TARGET07-294：Win10 双屏混合 DPI 实屏验收（`TARGET-07` / `DESIGN-58-B` / `show_only` / Tooltip / 模态重绑 / 托盘通知，2026-12-11）

- **源码与测试基线**：`codex/qkeymapper-mcp-control`（代码基线 `3f3c7b91`，接续切片 1 文档提交 `2b4ab58d`；**零产品／Sidecar／测试源码改动**）。直接复用切片 1 正式解包产物 `Qt6_x64` `QKeyMapper.exe`（`8279DCCF`，于白名单隔离目录改名为 `QKeyMapperMcpAcceptance_TargetA.exe`）与静态 CRT `qkeymapper_mcp.exe`（`06154B06`）。
- **显示拓扑与桌面执行边界**：
  - 双显示器混合 DPI 实机环境：主屏 `\\.\DISPLAY1` `3840x2160`（工作区 `[0,0,3840,2100]`，**150% DPI `144`**）＋ 扩展虚拟屏 `\\.\DISPLAY15` `2560x1440`（工作区 `[3840,0,6400,1390]`，**125% DPI `120`**）。
  - Antigravity 内置命令终端位于隔离沙箱桌面 `exebox-WCZEA3BB2ZXFNEWT4EJLYDTL6V`，不可枚举或截取 `WinSta0\Default`；全部 `Default` 桌面枚举、GDI `BitBlt` 实拍与人工鼠标引导均在用户本机外部普通（非提权）PowerShell 终端于真实 `Default` 桌面运行（严格不绕过沙箱），被测正式 `QKeyMapper.exe` 启停与 `product_ui_actions.ps1` UIA 动作经活跃受管控制器 PID **`26496`** 执行，全程零映射按键输入，未触碰用户日常软件。
- **两段原始运行证据**（原件与共 **17 张**真实 GDI `BitBlt` PNG 留存本机忽略目录 `out/win10_target07_294/`，其中 Part 1 引用 15 张、Part 2 引用 2 张 `s2_10`/`s2_11`，已由 Agent 逐张读图核验）：
  - **Part 1（阶段 2.1 ～ 2.6A，`all_passed=false`）**：`run_tag=win10_20261211_150241_be3c7a`，PID `30132`（`main_hwnd=11996864`），`out/win10_target07_294/slice2_summary.json`；阶段 2.1～2.6A 均通过，末尾进入 2.6B 时因隔离目录默认停留在空白草稿（`group=""`），`configuration.save(setting_name="QKeyMapperGlobalSetting")` 触发 [qkeymapper.cpp](../../QKeyMapper/qkeymapper.cpp#L25365-L25369) 既有的 `GlobalSelectionRequired` 保护拒返 `invalid_arguments` 致该轮总标志为 `false`（非产品缺陷，收尾已自动退出清零）。
  - **Part 2（阶段 2.6B 托盘补跑，`all_passed=true`）**：`run_tag=win10_part2_20261211_151350_cd3a82`，PID `29784`（`main_hwnd=1183728`），`out/win10_target07_294/slice2_part2_summary.json`；空白草稿保存至新建隔离配置名 `Win10TrayAcceptance` 以持久化 `[General]/CloseToSystemtray`，`SLICE2_PART2_PASSED`，`native_exit_code=0`。

### 1. 分阶段实屏核验明细（已测子项与 17 张实拍 PNG）

| 阶段 | 验收项 | 结果 | 关键量化指标与审图结论（`out/win10_target07_294/shots/`） |
|---|---|---|---|
| **2.1** | 配对不抢焦点 ＋ 禁用态 `Read` Tooltip | **PASS**（另记 Win10 任务栏观察） | 点击中立引导窗（PID `16928`）置前台后发起零参 `qkm_request_pairing`，`fg_before == fg_after`（`hwnd=50531990`）、`mcp_dialog_visible_without_activating=true`；激活【Agent / MCP 控制】悬停灰色【读取状态与设定（必需）】触发中文 Tooltip（`detected_tooltip_hwnd=65931390`，`s2_01c_tooltip_disabled_read.png` 清晰显示`"必需的基础权限，用于读取状态、配置、映射、宏、诊断信息与备份。不会修改任何设定，也不会发送系统输入。"`）；自动完成 `ApproveConfigure`＋`ApproveShowWindows`＋重连（`scopes=131`，`persistent_v2`） |
| **2.2** | 4K 150% `#FFD400` 4px 亮/灭、Topmost 护栏与待确认槽拒 `show_only` | **PASS** | `qkm_show_target_window` 返回 `display_id=3a9592039ef0a93a7d0e0cc38c9deb55`；外框 HWND `790960` 样式 `layered/transparent/noactivate/toolwindow=true`、`topmost/appwindow=false`，DWM `[1072,464,2769,1593]` vs 外框 `[1073,464,2770,1594]`；Z 序 **`teal_topmost=14 < prompt_frame=54 < main_window=55`**（`teal_px=57,128`，`s2_02_4k150_lit_topmost.png` 蓝绿置顶邻窗稳定压在黄框之上）；净亮 **`33,780 px`** vs 灭相 **`0 px`**（`s2_03a_4k150_lit_clean.png` / `s2_03_4k150_dim.png`）；待确认槽调用 `purpose="show_only"` 严格拒返 `invalid_arguments` 且未误消黄框 |
| **2.3A** | 物理鼠标跨屏混合 DPI 拖拽（4K 150% → 2K 125%） | **PASS** | 实证鼠标拖拽标题栏穿透黄框完整移入 `\\.\DISPLAY15`（`dpi=120` 125%）：主窗 DWM `[4280,301,5695,1243]` vs 外框 `[4280,298,5695,1241]`，底边实测 **5 物理像素**（`4 × 1.25` 精确缩放，宽 `1415 px`），亮 `16,165 px` / 灭 `0 px`（`s2_04`/`s2_04b`；注：`s2_04` 抓图矩形取样时主窗尚未完全停稳、向上继移 `51 px` 致顶边在裁切框上方 `27 px`，完整 4 边 5px 边框由紧随的 `s2_05` 全景印证） |
| **2.3B** | 2K 125% 扩展屏最大化裁边 | **PASS** | 点击标题栏最大化穿透生效；外框 **`[3840,0,6400,1390] == work`** 精确一致（`2k125_maximized_exact_work_match=true`），顶底双边各 5 物理像素全宽 `2560 px`、`lit=39,400 px`，零压任务栏（`s2_05_2k125_maximized.png`） |
| **2.3C** | 拖回 4K 150% 物理缩放 ＋ 主屏最大化 | **PASS** | 拖回 `\\.\DISPLAY1` 后边框物理缩放 `[890,539,2588,1670]` → `[982,615,2806,1849]`（`lit=36,564 px`，`s2_05b_4k150_resized.png` 四边严丝合缝）；4K 主屏最大化外框 **`[0,0,3840,2100] == work`** 精确一致（`4k150_maximized_exact_work_match=true`，`lit=67,784 px`，`s2_06_4k150_maximized.png` 用户置顶 Dock 与 PiP 窗仍正常居于黄框上方） |
| **2.4** | 原生模态 `exec()` 动态子窗重绑 ＋ `confirm` 消框 | **PASS** | 打开模态【设定导出】（`SettingTransferDialog::exec()`，HWND `725462`，`!IsWindowEnabled(main_hwnd)`）后 `qkm_observe_target_window` 报告 **`target_role="modal_dialog"`**，外框精确切换至 `[1553,504,2218,1427]`（模态 DWM `[1552,504,2217,1426]`，`lit=18,912 px`，`s2_07_modal_exec_rebound.png` 清晰环绕模态窗、主窗无残框）；按 `Esc` 关闭后回切 `target_role="main_window"`（`[989,363,2813,1598]`）；`qkm_confirm_target_binding(action="confirm")` 绑定成功并立即消框（`overlay_visible_after_confirm=false`） |
| **2.5** | 已绑定目标 `show_only` 无黄框唤出与清框 | **PASS** | `MinimizeMainWindow` 最小化后调用 `qkm_show_target_window(purpose="show_only")` 成功还原主窗（`display_active=false`、`display_state="shown_without_prompt"`、主窗外围 `#FFD400` 像素 **`0`**，`s2_08_show_only_no_frame.png`）；再调 `confirm_binding` 点亮黄框、继调 `show_only` 立即清除旧黄框 |
| **2.6A** | 最小化主窗态发起配对不误还原／不抢焦点 | **PASS**（另记 Win10 任务栏观察） | `MinimizeMainWindow` 后释放单管道槽并由辅助客户端发起 `qkm_request_pairing`：`main_iconic_before=true` → `main_iconic_after=true`（不误还原）、`fg_before == fg_after`（外部 PowerShell PID `17924` 不被抢焦） |
| **2.6B** | Win10 托盘隐藏通知、点击直开与 `CloseToSystemtray=false` 恢复（Part 2） | **PASS** | MCP `general.set_behavior`＋`configuration.save("Win10TrayAcceptance")` 写入 `CloseToSystemtray=true`，点 `×` 隐藏至托盘后辅助客户端发起 `qkm_request_pairing`：`main_hidden_after_pairing=true`、`fg_unchanged_before_click=true`（PID `16032`），Win10 通知送达（`s2_10_win10_tray_balloon.png` 任务栏右下角操作中心气泡图标点亮为实心白，右下角弹出区由用户桌面置顶 PiP 窗口覆盖）；用户点击通知直开并激活【Agent / MCP 控制】（`mcp_dialog_opened_and_activated_on_click=true`，`s2_11_tray_clicked_mcp_open.png` 显示待批 PID `20880` 与已配对列表）；随后 `show_only` 从托盘无黄框唤出主窗，MCP 回写并落盘 `CloseToSystemtray=false`（`ini_close_to_systemtray_false_verified=true`），受管 `Close` 退出码 **`0`** |

### 2. Win10 平台实测观察、未验子项与收尾核实

- **本切片未覆盖的计划子项（明确标为未验）**：Tooltip 仅实屏核验了禁用态 `Read` 复选框悬停显示（`s2_01c_tooltip_disabled_read.png`），`Configure`／`Run` 复选框 Tooltip 悬停与收起未单独抓图实屏；最小化态仅实屏核验了父主窗最小化，**最小化控制窗**本身提醒未单独实屏；模态重绑清框路径实屏走的是 `confirm`，**模态路径 `cancel` 清框**未单独实屏。
- **Win10 任务栏橙色闪烁实测差异（后续已在切片 5 `WIN10-TASKBAR-ALERT-297` 修复闭合）**：在 `2.1`（主窗后台可见，`s2_01a/b`）与 `2.6a`（主窗最小化，`s2_09a/b`）中，[QKeyMapper::presentMcpPairingPrompt()](../../QKeyMapper/qkeymapper.cpp#L34855-L34895) 在 `3f3c7b91` 上仅调用 `QApplication::alert(m_McpControlDialog, 0)`；由于归属子对话窗 `m_McpControlDialog` 在 Win10（`10.0.19045`）无独立任务栏项，未点亮父主窗任务栏图标橙色高亮（该观察后续已在切片 5 `3ac7a934` → `a8f81878` 补修并实屏复验闭合）。
- **收尾核实**：Part 1 与 Part 2 结束后均核实 `remaining_qkm_procs=0`，受管控制器 PID `26496` 快照证实 `status="active"`、`scope={}`、`owned_targets=[]`、`registered_target_count=0`、`unresolved_starts=[]`。

---

## WIN10-GAMEPAD-GYRO-295：Sony DualShock 4 v2 实体手柄与陀螺仪输入闭环（2026-12-11）

- **源码与硬件基线**：`codex/qkeymapper-mcp-control`（代码基线 `3f3c7b91`，接续切片 2 文档提交 `9f692cb1`；**零产品／Sidecar／测试源码改动**）。复用切片 1 正式解包 `Qt6_x64` `QKeyMapper.exe`（`8279DCCF`）与静态 CRT `qkeymapper_mcp.exe`（`06154B06`）；实体硬件为本机有线连接的 **Sony DualShock 4 v2**（`USB\VID_054C&PID_09CC&MI_03` / `HID\VID_054C&PID_09CC&MI_03`）。
- **权限与安全边界**：由外部普通 `Default` 终端运行 [run_slice3.py](../../out/win10_gamepad_gyro_295/run_slice3.py)（受管控制器 PID `26496` 启停，最终轮次 `run_tag=win10_slice3_20261211_174100_b8e97c`，PID `20656`，`main_hwnd=2887854`，`receiver_hwnd=1577012`）；按安全护栏（`product_ui_actions.ps1:46` 拒绝在 `Default` 桌面自动代勾 `RunMapping`），由用户在【Agent / MCP 控制】人工核对并批准 `scopes=7`（`read` / `configure` / `run_mapping`）；MCP 仅配置精准匹配自有接收窗（`process_name="python.exe"` `CONTAINS` + `window_title="Win10Slice3Ds4Receiver"` `EQUALS`、`auto_match_foreground=false`），零向系统其他应用发键。

### 1. 分阶段实机验证结果（原始证据 `out/win10_gamepad_gyro_295/slice3_summary.json`）

| 阶段 | 验收项 | 结果 | 关键实测指标 |
|---|---|---|---|
| **3.1** | `devices.read` 实体 DS4＋陀螺仪脱敏读回 | **PASS** | `snapshot_bytes=5,735 B`（`<= 12 KiB`）；`sdl_initialized=true`、`total_count=1`、`non_blacklisted_count=1`、`virtual_blacklisted_count=0`；精确识别 `vendor_id_hex="0x054C"`、`product_id_hex="0x09CC"`、`catalog_vendor_name="Sony Corp."`、`catalog_product_name="DualShock 4 [CUH-ZCT2x]"`、`axes_count=6`、`buttons_count=16`、`power_level="wired"`、`player_index=0`/`player_suffix="@0"`、`is_virtual_blacklisted=false`、`has_gyro=true`、`has_accel=true`、`sensor_disabled=false`、`gyro_state="enabled"`；严格仅输出 `has_name=true`/`has_serial=true` 布尔标记，零原始设备名／序列号泄漏 |
| **3.2** | MCP 配置 `Win10Slice3Ds4`、`Gyro2Mouse` 参数保存与 `qkm_start_mapping` | **PASS** | 经 `qkm_preview_changes`＋`qkm_apply_changes` 写入窗口匹配、`auto_match_foreground=false`、4 行映射（`Joy-Key1(A/×) -> A`、`Joy-LS-Right -> D`、`Joy-Gyro2Mouse -> Joy-Gyro2Mouse`、`Joy-Key5(LB) -> Gyro2Mouse-Move`）、`gyro2mouse_params`（`x/y_speed=12`、`min/max_sens=10/20`、`min/max_threshold=1/15`）与 `gyro2mouse_options`（`mouse_x_source=1`、`mouse_y_source=0`、`revert=false`），显式 `configuration.save("Win10Slice3Ds4")` 落盘后调用 `qkm_start_mapping`（`operation_id=de1dd1851a46447db4dfca45b0c14c92`、`status="completed"`、`monitoring_enabled=true`） |
| **3.3** | 实体 DS4 按键（`×`）与左摇杆（`LS-Right`）物理触发 | **PASS** | 接收窗获焦后观测到 `gui_state="mapping_matched"`；物理按压 DS4 `×` 触发 `A` **`2/2` 配对收放**（`raw_downs=2, raw_ups=2`），右推左摇杆回中触发 `D` **`2/2` 配对收放**（`raw_downs=2, raw_ups=2`），`still_down_after_release=[]`、`a_stuck_vk=false`、`d_stuck_vk=false` |
| **3.4** | 实体 DS4 陀螺仪 `Gyro2Mouse` 体感鼠标闭环 | **PASS** | 按住 DS4 `L1`（`Gyro2Mouse-Move`）转动/俯仰手柄产生有效 X/Y 鼠标位移 **`cum_abs_dx=129 px`、`cum_abs_dy=215 px`**（`nonzero_move_samples=4`）；松开 `L1` 静置后在 `0.8 s` 静止窗内 **`post_release_max_drift_px=0`**，无失控漂移 |
| **3.5** | `qkm_stop_mapping` ＋ `after_stop_operation_id` 链式写入与落盘 INI 校验 | **PASS**（另记未隔离位移采样与冷读边界） | `qkm_stop_mapping`（`operation_id=e68edcbb7cbf4b769e7e358acea0a2ba`、`status="completed"`）后 `qkm_get_state` 报 `gui_state="idle"`、`worker_state_sample="stopped"`、`stop_completion="observed"`（`A`/`D` 均无粘键）；停后另一次 `0.5 s` 光标采样记录到 `26 px` 位移（因脚本仅比对两点坐标、**未隔离位移来源**，该项既不能归因为手动/桌面扰动，也不能单独证明停后陀螺仪位移为零；松开 `L1` 后 `0.8 s` 静止窗 `0 px` 与停止完成态仍有效）；以该 `stop_operation_id` 链式 `after_stop_operation_id` 预览提交 `Joy-Key2(B/○) -> B` 并保存，直接读盘校验 `keymapdata.ini` 包含 `[Win10Slice3Ds4]`、`Joy-Gyro2Mouse`、`Joy-Key2(B/○)` 与 `Gyro2Mouse_XSpeed=12`（**已落盘校验，未另起独立进程验证重启冷读回**） |

### 2. 收尾与边界核实

- **退场核实**：受管 `Close` 优雅退出 `native_exit_code=0`，`remaining_qkm_procs=0`；控制器 PID `26496` 快照（`out/win10_gamepad_gyro_295/controller_after_slice3.json`）核实 `status="active"`、`scope={}`、`owned_targets=[]`、`unresolved_starts=[]`（早先因脚本将 `process_match_mode` 误设 `1=EQUALS` 中止的一次目标登记 ID `win10-s3-3fa46193` 无运行中进程且授权范围已清空，留待控制器到期回收）。
- **边界披露**：① 本切片实测了 DS4 `gyro_state="enabled"` 常态传感器读回与 `Gyro2Mouse` 闭环，未额外实测在系统／手柄侧手动禁用传感器以触发 `gyro_state="disabled"` 分支（该分支已由双 Qt 组件单测 `deviceObservation` 覆盖）；② 3.5 的停后 `0.5 s` `26 px` 采样未隔离位移来源，且链式保存后仅核对了磁盘 INI，未另起进程做重启冷读回。

---

## WIN10-FORZA-UDP-296：Forza 离线／私有桌面回归、IbInput 9 项专项回归与 Forza Horizon 6 实车 UDP 遥测闭环（2026-12-11）

- **源码与环境基线**：`codex/qkeymapper-mcp-control`（代码基线 `3f3c7b91`，接续切片 3 文档提交 `67cc219a`；**零产品／Sidecar／测试源码改动**）。切片 **4A** 在当前基线 `3f3c7b91` 上分别构建并全通了两套独立维护回归（明确区分职责边界，不混记）：`forza_auto_state`（Forza 遥测自动油门/刹车状态机与 Worker 启停/切表生命周期）与 `sendinput_lifecycle` `ibinput_*` 9 项专项回归（近期 `86705f26..3f3c7b91` IbInput 直接切表、旧表输出释放与停止清理修复）。切片 **4B** 复用切片 1 正式解包 `Qt6_x64` `QKeyMapper.exe`（`8279DCCF`）与静态 CRT `qkeymapper_mcp.exe`（`06154B06`），联调真实 **Forza Horizon 6**（`forzahorizon6.exe`，窗口标题 `Forza Horizon 6`）与本机 `ViGEmBus` 虚拟 `X360` 手柄（`Slot 0`）。

### 1. 切片 4A：离线并发与私有桌面专项回归（均基于 `3f3c7b91`，0 警告）

| 子项 | 目标与构建产物 | 运行方式与桌面／权限 | 结果与原始日志（`out/win10_forza_udp_296/`） |
|---|---|---|---|
| **4A-1a** | `QKeyMapper/tests/forza_auto_state` 默认并发套件（Qt 6.8.3 Release，`QKeyMapperForzaAutoStateTest.exe` `SHA-256: DA3BA15C...`，**0 警告**） | 普通权限无窗口控制台，`PID 9188` | **PASS**（`exit=0`）：`last_release_interleave`、`threshold_stack_and_both_triggers`、`same_mutex_reentry_boundary`、`empty_keys_fallback_and_invalid_indices`、`concurrent_press_release_reset_and_reuse` 5/5 全通，共 **`PASS 30662 checks`**（`forza_auto_state_qt6/build.log`、`forza_default.log`） |
| **4A-1b** | `QKeyMapper/tests/forza_auto_state` Worker 生命周期入口（`QKM_FORZA_TEST_LIFECYCLE=1`，同产物 `DA3BA15C...`） | 普通权限私有桌面 `QkmForza_689e3134`，独立隔离 runtime + 合成 INI（`ForzaLifecycleFixture=true`、`DataPortNumber=15300`），`PID 29852`、`HWND 1772938` | **PASS**（`exit=0`）：`lifecycle_stop_start_restart_tab_switch` 通过，共 **`PASS 141 checks`**（原日志含非提权枚举 HID 设备时预期的 `CreateFile failed: 5` 随后 `Success: Found my device..`；`forza_lifecycle.log`） |
| **4A-2** | `QKeyMapper/tests/sendinput_lifecycle` `ibinput_*` 9 项专项回归（Qt 6.8.3 Release + `CONFIG+=ibinput_output_probe`，`QKeyMapperSendInputLifecycleTest.exe` `SHA-256: bce639c6...`，**0 警告**） | 经受管 `gsudo` 控制器 PID `26496` 在 9 个独立私有桌面 `QkmIbInput_1..9_*` 顺序运行（`run_ibinput_suite.py`） | **9/9 PASS**：`ibinput_direct_switch_deadlock`（PID `27800`）、`ibinput_restart_stop_deadlock`（PID `8260`）、`ibinput_seamless_to_sendinput_leak`（PID `27056`）、`ibinput_zero_timeout_global_switch`（PID `29736`）、`ibinput_duplicate_unhook_preserves_stop_action`（PID `4284`）、`ibinput_mixed_switch_releases_outputs`（PID `10844`）、`ibinput_defer_load_preserves_stop_action`（PID `28828`）、`ibinput_direct_switch_uses_old_source`（PID `11072`）、`ibinput_abc_switch_preserves_old_source`（PID `25944`）全部 `exit=0`、`workAtExit=0`、`producersAtExit=0`、`ib_passed=True`、`faults=[]`；控制器登记已注销（`sendinput_lifecycle_qt6/build.log`、`ibinput_suite_summary.json`、`ibinput_results/*.json`） |

### 2. 切片 4B：Forza Horizon 6 实车 UDP 遥测（`127.0.0.1:5300`）与虚拟 X360 扳机归零闭环

- **权限与安全边界**：由外部普通 `Default` 终端运行 [run_slice4b_forza.py](../../out/win10_forza_udp_296/run_slice4b_forza.py)（受管控制器 PID `26496` 启停隔离副本 `QKeyMapperMcpAcceptance_TargetA.exe`，最终轮次 `run_tag=win10_slice4b_20261211_181034_23a2a0`，`PID 7196`）；用户在【Agent / MCP 控制】人工核对并批准 `scopes=7`（`read` / `configure` / `run_mapping`）；MCP 仅配置精准匹配 `forzahorizon6.exe`（`CONTAINS`）的临时档案 `Win10Slice4bForzaFH6`（`auto_match_foreground=false`），未改动日常配置。

| 阶段 | 验收项 | 结果 | 关键实测指标（`out/win10_forza_udp_296/slice4b_summary.json`） |
|---|---|---|---|
| **4B.0** | FH6 进程探测与 `127.0.0.1:5300` 被动 UDP 遥测嗅探 | **PASS** | 启动前核实 `5300` 空闲（`preflight_port_owners=[]`）；探测到 `forzahorizon6.exe`（`PID 10516`，`Forza Horizon 6`）；实收 618 帧 UDP 包中采满 15 帧 `is_race_on=1` 有效遥测，包长稳定 **`324 B`（`FH_Dash`）**、`timestamp_ms_delta=469 ms`、`car_ordinal=1229`、`car_class=5`、`car_pi=900`、`drivetrain=2`、`engine_max_rpm=8500.0`；采样后立即关闭嗅探套接字并核实端口释放 |
| **4B.1** | ViGEm 虚拟 X360 挂载、MCP 配置 `forza_settings` 与 `qkm_start_mapping` | **PASS** | 隔离实例启动后新建 XInput 虚拟手柄 **`Slot 0`**（`xinput_before=[]`）；`devices.read` 核实 `virtual_backends.vigem` `available=true`/`virtual_gamepad_enabled=true`/`active_target_count=1`/`configured_slots=[{index:0,type:"X360",attached:true}]`；经正式 MCP 写入窗口匹配、`auto_match_foreground=false`、`forza_settings`（`data_port=5300`、`brake_threshold=0.95`、`accel_threshold=1.25`）及 4 行映射（`W -> vJoy-Key12(RT)_ACCEL`、`S -> vJoy-Key11(LT)_BRAKE`、`A -> vJoy-LS-Left`、`D -> vJoy-LS-Right`），保存为 `Win10Slice4bForzaFH6` 并校验 INI 落盘；调用 `qkm_start_mapping`（`operation_id=4a22bdb6d4d046a9a40a37170fb7270f`、`status="completed"`） |
| **4B.2** | FH6 实车驾驶 UDP 端口绑定与 `RT`/`LT` 实时遥测调节 | **PASS** | FH6 前台匹配（`matched_seen=true`），经 Win32 `GetExtendedUdpTable` 核实隔离实例 `PID 7196` 实际绑定 **`127.0.0.1:5300`**（`udp_bound_by_qkm=true`）；100 Hz `XInputGetState(0)` 采得实车加速与刹车动态调制曲线：**`RT` 26 个非零调节值（范围 `15..255`，自默认初始 `191` 上冲至 `255`、打滑时最低回撤至 `15` 再恢复至 `255`）**、**`LT` 13 个非零调节值（范围 `95..192`，自默认初始 `95` 随遥测动态递增调节）** |
| **4B.3** | 扳机非零输出中触发 `qkm_stop_mapping` 与停后归零校验 | **PASS** | 在实车持续按住刹车键、虚拟手柄输出 **`LT=245, RT=0`**（`packet=102`，持续非零 ≥400 ms）的状态下调用 `qkm_stop_mapping`（`operation_id=995f18440837462989b2ef1ce0002b14`；从发出停映射请求到轮询确认 `status="completed"` 共耗时 `stop_call_duration_ms=125.0 ms`，状态报 `gui_state="idle"`、`worker_state_sample="stopped"`、`stop_completion="observed"`）；停止完成后的首个样本（`dt_ms=0.0`）已归零 **`LT=0, RT=0`**（未单独测量物理归零瞬间延迟），连续 50 帧（500 ms）均保持 `post_stop_max_lt=0`、`post_stop_max_rt=0`，且 `GetExtendedUdpTable` 核实 `127.0.0.1:5300` 已释放（`post_stop_qkm_udp_owners=[]`） |
| **4B.4** | `after_stop_operation_id` 链式更新 `forza_settings`、落盘与退场核实 | **PASS** | 凭停止回执 `995f18440837462989b2ef1ce0002b14` 链式调用 `configuration.set_forza_settings`（更新为 `brake_threshold=0.90`、`accel_threshold=1.50`、`data_port=5300`）并 `configuration.save`，核实状态回读与 `keymapdata.ini` 数值落盘一致；受管 `Close` 优雅退出 `native_exit_code=0`，`vjoy_slot_detached=true`（XInput Slot 0 干净卸载），`remaining_qkm_procs=0`，受管控制器 PID `26496` 目标登记已注销且 `scope={}`、`owned_targets=[]`、`unresolved_starts=[]` |

### 3. 收尾边界披露

- **实车端口与采样口径**：本次 FH6 实车全程沿用默认端口 `127.0.0.1:5300`（游戏进程 `forzahorizon6.exe` PID `10516`，监听的隔离 `QKeyMapper` PID `7196`）；**本轮成功收包并驱动虚拟手柄调制，未见端口绑定冲突，产品侧收包率／丢包未量化**，因此未触发实车备用非默认端口对照分支（`DataPortNumber=15300` 证据限于 `forza_auto_state` Worker 生命周期测试）。
- **职责不混记**：4A-1（`forza_auto_state`）、4A-2（`sendinput_lifecycle` `ibinput_*` 9 项）与 4B（FH6 实车 UDP + ViGEm X360 实机闭环）三组证据独立建档、互不替代。

---

## WIN10-TASKBAR-ALERT-297：Win10/Win11 配对提示父主窗任务栏闪烁与防残留清除修复（2026-12-11）

- **修复背景与演进**：
  - **首轮修复（`3ac7a934`）**：响应切片 2（`WIN10-TARGET07-294`）Win10 实屏观察，给 `ControlDialog` 新增 `pairingPromptCleared()`（`finishPending()` 且 `hadPending` 为真、或 `changeEvent(ActivationChange && isActiveWindow())` 时发出），在 `QKeyMapper` 中对非隐藏非活动父主窗追加任务栏提醒，并新增 `clearMcpPairingAlert()`（连接 `pairingPromptCleared()` 与主窗激活）调用 `FlashWindowEx(FLASHW_STOP)` 防残留。
  - **r1 复审发现与闭环修复（`a8f81878`）**：Codex r1 指出 `3ac7a934` 混合使用 `QApplication::alert(this, 0)` 启动与原生 `FlashWindowEx(FLASHW_STOP)` 停止会导致 Qt Windows 后端内部 `AlertState` 残留，使同一未激活后台父 HWND 在超时或断连后的第 2 次连续配对被跳过。`a8f81878` 将 `QKeyMapper::presentMcpPairingPrompt()` 与 `clearMcpPairingAlert()` 中的启动与停止统一收口为单一原生 Win32 助手 `setWidgetTaskbarAlert(QWidget *, bool)`（在已存在的 `internalWinId()` 上成对调用 `FlashWindowEx(FLASHW_ALL | FLASHW_TIMERNOFG)` 与 `FlashWindowEx(FLASHW_STOP)`），彻底绕开 Qt `AlertState` 状态分叉；同时在 `test_mcp_control.cpp` 的 `controlDialogUxRefinements()` 中增补客户端断连取消配对（`pairClient3.kill()`）触发 `pairingPromptCleared()` 的断言。
- **比例验证结果（原始日志与截图存本机忽略目录 `out/win10_taskbar_alert_297/` 与 `out/win10_taskbar_alert_297/r2/`）**：
  1. **r1 轮（基于 `3ac7a934`，保留原件）**：Qt 6.8.3 Release（`CE3BD6A4`，0 警告，`build_qt6.log`）、Qt 5.15.2 Release（`3E6F5988`，0 产品警告＋1 条批准 `qtmain.lib LNK4099`，`build_qt5.log`）、Qt6 `QKeyMapperMcpControlTest`（4 passed，`mcp_control_test.log`）及 Win10 `Default` 桌面 A/B/C 3 场景＋**6 张实拍任务栏 PNG**（`shots/tb_00..05.png`，PID `12760`，`taskbar_flash_summary.json`）：后台主窗亮橙 `28→824 px` 不抢焦、直接点 MCP 子弹窗【拒绝】回落 `28 px`、最小化主窗亮橙 `28→824 px` 保最小化不抢焦且 `Disable` 回落 `28 px`，`native_exit_code=0`、`remaining_qkm_procs=0`。
  2. **r2 修复复验（基于 `a8f81878`）**：
     - **Qt 6.8.3 Release 增量构建**：`out/build_qt6/release/QKeyMapper.exe`（`SHA-256: 480E1233...`，**0 警告**，`r2/build_qt6.log`）；
     - **Qt 5.15.2 Release 增量构建**：`out/build_qt5_5152/release/QKeyMapper.exe`（`SHA-256: FF590549...`，**0 产品警告**，仅既有批准官方 `qtmain.lib LNK4099`，`r2/build_qt5.log`）；
     - **Qt 6 组件单测 `QKeyMapperMcpControlTest`**（0 警告，`r2/build_mcp_control_qt6.log`）：`controlDialogUxRefinements`（覆盖批准、服务端超时与客户端断连 3 条 `pairingPromptCleared` 路径及无待批禁用不误发）＋`targetPromptFrameLifecycle` **4 passed, 0 failed**（2 用例＋初始化/清理，`5676 ms`，`r2/mcp_control_test.log`）；
     - **Win10 `Default` 桌面连续后台配对实屏复验与自主审图**（`run_taskbar_flash_check_r2.py`，`r2/taskbar_flash_r2_summary.json`，隔离副本 `480E1233` `PID 28044`，**5 张实拍任务栏 PNG `r2/shots/tb_r2_00..04.png` 全量自主审图核眼**）：固定同一未激活后台父主窗 `main_hwnd=55447190`（两轮之间不激活、不最小化、不关闭父窗，前台窗始终为引导窗 `PID 30332` `hwnd=2691524`，`fg_unchanged_all=true`）：第 1 轮配对亮橙 **`28 → 824 px`（`+796 px`）** → 断开客户端连接触发 `connection_closed` 后 4 帧稳定回落 **`28 px`** → 等待过 1 s 限流后直接发起第 2 轮连续配对，同一后台父 HWND 再次亮橙 **`28 → 824 px`（`+796 px`）** → 断开第 2 客户端后 4 帧稳定回落 **`28 px`**；受管 `Close` 退出码 **`0`**、`remaining_qkm_procs=0`。
- **说明**：合入 `master` 后按既定 4 步发布核对单重编正式三包时将自然纳入本修复；切片 1–4 在 `3f3c7b91` 上已验证的发布链路、双屏、DS4/陀螺仪与 FH6 实车结论按其基线和范围复用。Win11 未单独重跑本批实屏。
