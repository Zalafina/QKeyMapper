---
name: qkeymapper-sdl3-dbupdate
description: 为 QKeyMapper 检查、评估并安全同步社区维护的 mdqinc/SDL_GameControllerDB 最新 Windows 段手柄映射至仓库内置补缺库（QKeyMapper/gamepad/gamecontrollerdb_windows.txt）。严格执行只补缺不覆盖 SDL3 内置表策略，搭配 scripts/update_sdl3_gamecontrollerdb.ps1 完成 SHA-256 校验、基于仓内 SDL3.dll 运行时内置表的精确差集去重、-DryRun 预检与回归验证。
---

# QKeyMapper SDL_GameControllerDB 补缺映射库同步工作流

用于维护 QKeyMapper 仓库内随 Qt 资源打包的社区 DirectInput 手柄补缺映射库 [QKeyMapper/gamepad/gamecontrollerdb_windows.txt](../../../QKeyMapper/gamepad/gamecontrollerdb_windows.txt) 及其许可证 [QKeyMapper/gamepad/SDL_GameControllerDB-LICENSE.txt](../../../QKeyMapper/gamepad/SDL_GameControllerDB-LICENSE.txt)，搭配 [scripts/update_sdl3_gamecontrollerdb.ps1](../../../scripts/update_sdl3_gamecontrollerdb.ps1) 执行可审计、只补缺不覆盖 SDL3 官方内置表的标准化同步。

> **与 `qkeymapper-sdl3-upgrade` 的关系**：每当通过 [qkeymapper-sdl3-upgrade](../qkeymapper-sdl3-upgrade/SKILL.md) 升级完 `QKeyMapper/SDL3/` 后，新版 SDL3 内置表通常会吸纳新设备，建议立即触发本技能重新同步并剔除已进入 SDL3 官方内置表的冗余条目；平时也可独立调用本技能随时跟进社区新增冷门 DirectInput 手柄。

## 核心原则

1. **先盘点评估、经用户批准后再落库**：默认先只读对比当前仓内补缺库与上游 `mdqinc/SDL_GameControllerDB` 最新提交，以及相对当前 `QKeyMapper/SDL3/lib/x64/SDL3.dll` 的新增/修改/去重变化，输出中文评估报告并等待批准；**未获批准前不改写受跟踪文件、不提交**。
2. **严格“只补缺、不覆盖 SDL3 内置表”**：
   - 仅保留上游 `platform:Windows` 且 GUID 为合法 32 位十六进制的条目（自动跳过 `xinput` / `default` 等驱动级通配条目）。
   - 直接加载当前仓内 `QKeyMapper/SDL3/lib/x64/SDL3.dll` 查询 `SDL_GetGamepadMappings()`，剔除全部与 SDL3 内置 GUID 精确重合（或 CRC=0 骨架撞车）的条目。
   - 运行期 `QkmGamepadManager` 仍保留二次内置 GUID 差集防线，双重避免倒挂覆盖 SDL3 官方修复。
3. **不触碰外部用户自定义模板与个人配置**：本技能仅更新随资源编译的 `gamecontrollerdb_windows.txt`（及按需同步上游 `LICENSE`），不改写用户运行目录的 `gamepad/gamecontrollerdb.txt` 或无关源码。
4. **全程非提权**：拉取、`-DryRun` 预检、落库替换、增量编译与单测均在普通非提权权限下完成。

---

## 阶段 1：只读盘点与上游增量研判（批准门禁）

1. 读取当前仓内基线信息：
   - 查看 `QKeyMapper/gamepad/gamecontrollerdb_windows.txt` 文件头注释（上游 commit、日期、SHA-256、SDL3 基准版本、净补缺条数）。
   - 查看 `QKeyMapper/SDL3/VERSION.txt`，核对当前锁定的 SDL3 版本。
   - 检查 `git status --short`，确认工作区干净或明确已有改动范围。
2. 查询上游 `https://github.com/mdqinc/SDL_GameControllerDB`（`master` 分支最新提交）：
   - 记录最新 commit SHA、提交日期、提交摘要。
   - 将上游 `gamecontrollerdb.txt` 与 `LICENSE` 下载至仓库忽略目录（例如 `out/sdl3_dbupdate/`，严禁放进受跟踪目录），计算 SHA-256。
3. 运行 `-DryRun` 预检（不改动仓库）：
   ```powershell
   pwsh -NoProfile -File .\scripts\update_sdl3_gamecontrollerdb.ps1 `
     -SourceFile .\out\sdl3_dbupdate\gamecontrollerdb_upstream.txt `
     -LicenseFile .\out\sdl3_dbupdate\LICENSE.txt `
     -ExpectedSha256 <sha256> `
     -SourceCommit <upstream_sha> `
     -SourceDate "<upstream_date>" `
     -DryRun
   ```
4. 向用户输出**中文同步评估摘要**并暂停等待批准：
   - 当前仓内上游基线（commit / 日期 / SDL3 版本 / 条数）→ 上游最新基线；
   - 本次相对当前 `SDL3.dll` 剔除的内置重叠数与净补缺条数；
   - 相对现存 `gamecontrollerdb_windows.txt` 的精确增量（`added` / `modified` / `removed`）；
   - 如无任何条目变化，明确建议“无需更新”；若有变化，请用户确认是否落库。

---

## 阶段 2：落库替换与卫生核验

用户批准后：

1. 正式运行同步脚本写入 `QKeyMapper/gamepad/gamecontrollerdb_windows.txt`（如上游许可证文本有更新则同步更新 `QKeyMapper/gamepad/SDL_GameControllerDB-LICENSE.txt`）：
   ```powershell
   pwsh -NoProfile -File .\scripts\update_sdl3_gamecontrollerdb.ps1 `
     -SourceFile .\out\sdl3_dbupdate\gamecontrollerdb_upstream.txt `
     -LicenseFile .\out\sdl3_dbupdate\LICENSE.txt `
     -ExpectedSha256 <sha256> `
     -SourceCommit <upstream_sha> `
     -SourceDate "<upstream_date>"
   ```
2. 审查 `git status --short`、`git diff --stat` 与 `git diff --check`，确认仅更新预期文件、UTF-8 无 BOM + LF、无异常非 Windows 平台条目或 `xinput` 通配条目混入。

---

## 阶段 3：比例化验证（全非提权）

由于只更新 Qt 资源数据文件，不改动 C++ 逻辑（除非同时配合了 SDL3 SDK 升级）：

1. **增量构建 Qt6 Release**（验证 `.qrc` 资源重新打包且 0 错误 / 0 警告）：
   ```powershell
   pwsh -NoProfile -File .\scripts\build_qt6.ps1
   ```
   若当前需要同步做诊断验证，顺带增量构建 `scripts/build_qt6.ps1 -Diagnostic`。
2. **构建并运行无驱动单测 `QKeyMapperGamepadTest.exe`**：
   - 验证内置社区补缺库成功加载（新增条目数与生成文件一致）、**0 条**覆盖 SDL3 官方内置 GUID，且外部 `gamepad/gamecontrollerdb.txt` 覆盖优先级回归全部绿灯。
3. 清理或告知 `out/sdl3_dbupdate/` 临时下载文件不纳入 Git。

---

## 阶段 4：交付汇报与本地提交边界

1. 汇报上游 commit / 日期 / SHA-256、SDL3 基准版本、补缺条目增量（新增/修改/剔除）及构建与单测结果。
2. 标明当前是否形成**独立提交切点**，**未经用户明确授权不执行 `git commit` 或 `git push`**；提交时建议使用聚焦 commit（如 `chore(gamepad): sync SDL_GameControllerDB Windows supplemental mappings (<short_sha>)`）。
