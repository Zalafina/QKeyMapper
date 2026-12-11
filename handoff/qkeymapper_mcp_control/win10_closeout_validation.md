# PC-W10 收尾交付验收记录（WIN10-RELEASE-293 ～ WIN10-FORZA-UDP-296）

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
  - **复跑 v2 全通记录**：将三份解包目录完整复制至 `out/win10_release_rehearsal/smoke_runtime/`（保持 `unpacked/` 纯净），仅预置 3 行 `keymapdata.ini`（`CloseToSystemtray=false` / `CloseToSystemtray_Decided=true`），全部 3 个正式 EXE 在独立私有桌面最小 `PATH`（`C:\WINDOWS\System32;C:\WINDOWS`）下均无缺 DLL 报错、正常创建主窗并优雅退出码 **`0`**（`logs/private_minimal_path_smoke_v2.log`）：
    - `Qt6_x64`（`8279DCCF`，PID `29976`，桌面 `QkmRelSmoke2_Qt6_x64_dc04772d07`）：`Qt683QWindowIcon` `"QKeyMapper v1.5.0.20261018 Qt6_x64"` `1145x759`，`native_exit_code=0`；
    - `Qt5_x64`（`4FD48B73`，PID `17484`，桌面 `QkmRelSmoke2_Qt5_x64_b8749468b1`）：`Qt5152QWindowIcon` `"QKeyMapper v1.5.0.20261018 Qt5_x64"` `1145x759`，`native_exit_code=0`；
    - `Qt5_x86`（`18D155EC`，PID `30360`，桌面 `QkmRelSmoke2_Qt5_x86_fc2edbf8fe`）：`Qt5152QWindowIcon` `"QKeyMapper v1.5.0.20261018 Qt5_x86"` `1145x759`，`native_exit_code=0`（WOW64 下 32 位依赖加载正常）。
  - **收尾核实**：`REMAINING_QKM_PROCS=0`；控制器 PID `26496` 快照 `logs/controller_after_slice1.json` 证实 `scope={}`、`owned_targets=[]`、`registered_target_count=0`、`unresolved_starts=[]`。

### 4. 未执行边界与合入 `master` 后正式发布 4 步核对单

- **边界说明**：本切片在特性分支 `codex/qkeymapper-mcp-control` 通过镜像目录完整演练了 `build_release.ps1` 顶层正式入口，**未修改真实 `master` 仓库、未覆盖真实 `F:/work/code/mygit_hub/release/temp/release_packages/latest_release`**，亦未在 `Default` 桌面执行三包真实输入或窗口实屏验证（留归后续切片 2–4）。
- **合入 `master` 后正式发布 4 步核对单（合并、推送与正式发布均为独立授权节点）**：
  1. 获用户授权后将 `codex/qkeymapper-mcp-control` 合入 `master`（按发版日更新 `QKeyMapper/QKeyMapper.rc` `ProductVersion`）、推送至 `origin/master`，并**先将三个真实仓库（`QKeyMapper`、`QKeyMapper_Qt5`、`QKeyMapper_Qt5_x86`）全部快进（`git pull --ff-only origin master`）到拟发布的同一 `master` SHA**；
  2. 按 [Release使用说明.md](../../scripts/release/Release使用说明.md#L15-L26) 的带备份脚本，将仓内 `scripts/release/` 4 文件同步到 `F:\work\code\mygit_hub\release\temp\release_packages\`（替换 `2026-10-19` 旧版 `build_release.ps1`）；
  3. 基于拟发布的 `master` SHA 执行 `build_windows.ps1` + `package_windows.py` 生成 `QKeyMapperMcp-x64.zip`，**并由 stdout JSON 的 `sha256` 字段显式写出 `QKeyMapperMcp-x64.sha256`**，一并放入 `F:\work\code\mygit_hub\release\temp\release_packages\`；
  4. 运行 `.\build_release.bat -CheckOnly` 通过后运行 `.\build_release.bat`，沿切片 1 已验通的同一顶层入口链路完成 `F:\work\code\mygit_hub\release\temp\release_packages\latest_release` 与三个 `Qt*_dump_analyze` 的**逐文件替换（失败时尝试按 `_work\previous_release` 回滚）**。
