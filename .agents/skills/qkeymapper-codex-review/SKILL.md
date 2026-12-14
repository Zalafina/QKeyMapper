---
name: qkeymapper-codex-review
description: QKeyMapper 仓库内 Gemini 与 Codex（或 Author 与 Reviewer）之间的本地未推送提交只读代码审查、复审与修复闭环工作流。支持 `$qkeymapper-codex-review`、`/qkeymapper-codex-review` 与跨会话／跨 PC 复用，固定提交范围与 `post_review_action` 终止边界。
---

# QKeyMapper 本地未推送提交双端评审工作流

本技能将 Gemini 完成本地提交后交由 Codex 只读评审、问题修复与复审收口的流程固化到仓库，使任意新会话或另一台同步本仓库的 PC 均可直接复用。

## 双层架构与文件归属

- **随 Git 跨机同步（只放规范、模板与脚手架）**：
  - [SKILL.md](SKILL.md)：本协议正文；
  - [agents/openai.yaml](agents/openai.yaml)：Codex 原生 `$qkeymapper-codex-review` 元数据；
  - [references/templates.md](references/templates.md)：送审单、评审/复审单、修复回复单、`LATEST.md` 模板与极简双端交互口令；
  - [references/mcp-handoff-checklist.md](references/mcp-handoff-checklist.md)：提交涉及 `handoff/` 主计划或能力矩阵时的专项附加检查表；
  - [scripts/review_helper.py](scripts/review_helper.py)：非提权零依赖辅助脚本（`init` / `sync-latest` / `check` / `status`）。
- **本机 `.gitignore` 忽略（不入 Git、不污染提交历史）**：
  - `out/codex_review/LATEST.md`：当前活跃轮次唯一指针；
  - `out/codex_review/<YYYYMMDD>_<tag>/`：本机该批次评审与修复原件。
- 用户仅询问用法或读取本技能时，不修改 `out/codex_review/` 下任何文件。

## 单向追加铁律与文件命名

每轮交互文件放在 `out/codex_review/<batch>/`，严格按序号单向追加，**禁止覆盖、改写或删改对方已写入的原件**：

```text
out/codex_review/
├── LATEST.md
└── <YYYYMMDD>_<tag>/
    ├── 01_gemini_submission.md   # [仅 Author / Gemini] 送审清单、固定 SHA 与证据索引
    ├── 02_codex_review_r1.md     # [仅 Reviewer / Codex] 第 1 轮只读评审结论与发现清单
    ├── 03_gemini_response_r1.md  # [仅 Author / Gemini] 逐条核实、修复 commit 与补验证据
    └── 04_codex_recheck_r1.md    # [仅 Reviewer / Codex] 第 1 轮复审（如需多轮按 05/06 递增）
```

- 每次写完自己的文件后，顺手更新 `out/codex_review/LATEST.md` 的当前状态、最新文件指针与下一步约束。
- **相对路径规范**：
  - 从 `out/codex_review/<batch>/` 引用仓库根路径文件（如 `AGENTS.md`、`QKeyMapper/`、`handoff/`）统一使用 **`../../../`**；
  - 从 `out/codex_review/<batch>/` 引用同级 `out/` 下原件使用 **`../../`**；
  - 从 `out/codex_review/LATEST.md` 引用仓库根路径文件使用 **`../../`**。

## 冻结提交范围与固定 SHA 三元组

- 每轮送审与评审必须写清完整固定引用，**严禁用移动的 `..HEAD` 作为冻结已审范围**：
  - `branch`：当前工作分支；
  - `remote_tracking`：远端跟踪引用及短 SHA（若存在），若本地领先存在未纳入本批审查的提前提交，必须在 `deferred_commits` 显式列出；
  - `review_range`：`base_sha..doc_head_sha`（具体 8 位或完整提交哈希）；
  - `code_head`：本批实际代码／测试／配置终点 SHA；
  - `doc_head`：本批文档／送审终点 SHA（纯代码与文档同提交时同 `code_head`）。
- 若复审期间分支有额外提交，需在新一轮元信息与 `LATEST.md` 显式固定新端点，不得继续引用旧范围覆盖新提交。

## 强制终止边界：`post_review_action`

`01_gemini_submission.md` 头部必须明确声明 `post_review_action`（`review_helper.py init` 默认设为 `pause_for_user`）：

| 取值 | 含义 | Reviewer 允许动作 |
|---|---|---|
| `pause_for_user`（默认） | 本批评审收口后直接暂停 | 退回 `CHANGES_REQUESTED` 时仅核实本批并指示聚焦修复阻断项、仅本地提交后报复审（**不要附加“获准本地提交后”造成二次停顿**）；触达熔断输出 `NEEDS_USER_DECISION` 时暂停等待用户三选一裁决；通过 `PASS` / `PASS_WITH_P2_P3` 时指示确认收口并暂停等待用户推送／后续指示；**禁止自行追加“通过后继续下一切片”** |
| `fix_only_then_pause` | 仅修完本批发现并复审收口后暂停 | 同上，仅围绕当前批次闭环 |
| `continue_after_pass` | 用户已明确授权通过后自动衔接下一项 | 仅当送审单显式声明且与用户指示一致时，方可在第 6 节写出既定下一项 |

## 双角色职责与红线

### Author（默认 Gemini）

1. 完成当前切片全部既定开发与比例验证，在工作区干净且形成聚焦本地 commit 后（**严禁 `git push`**），用 `review_helper.py init` 生成送审目录与 `01_gemini_submission.md`，补全**本次核心目标**、**`Core / Auxiliary` 文件分层**、变更摘要、重点审阅项、证据索引与明确未验范围，并运行 `review_helper.py check --strict-meta`；在聊天回复末尾输出给用户复制发给 Reviewer 的评审提示词时，**必须使用 ```` ```text ```` 纯文本代码块包裹**（严禁使用 `>` 引用块，正文不加多余 Markdown 反引号），方便在 Antigravity 和 Codex 中直接点击复制按钮。
2. 收到 Reviewer 的 `CHANGES_REQUESTED` 后，按顺序读审阅报告，**先逐条核实真实源码再独立判断处置**。**本地修复提交授权边界**：用户将 Reviewer 的 `CHANGES_REQUESTED` 回传提示词直接转发给 Author 时，即视为授权 Author 对核实成立的阻断项在完成聚焦修复与比例补验后**直接生成聚焦本地 commit（严禁 `git push`）**、写入 `03_gemini_response_r1.md`（或 r2+）、同步 `LATEST.md` 并输出复审提示词，无需再单独暂停请示本地 commit；但若触发 [AGENTS.md](../../../AGENTS.md) 风险升级（稳定性、驱动行为、系统 API 副作用或架构改向）、与 Reviewer 存在未决分歧，或拟删除／剥离 `Auxiliary` 文件，仍须先暂停请示用户，不得直接提交。具体有 4 种合法应对：
   - **采纳修复**：对核实成立的 `P0`/`P1` 及 `Core` 阻断型 `P2` 聚焦修复并比例补验，按上述授权边界直接形成聚焦本地提交（严禁 `git push`），随后写 `03_gemini_response_r1.md`（或 r2+）并更新 `LATEST.md` 报复审；聊天末尾输出给用户复制发给 Reviewer 的复审提示词同样**必须使用 ```` ```text ```` 纯文本代码块包裹**（严禁 `>` 引用块，正文不加多余 Markdown 反引号）；
   - **有据反驳／建议降级**：对不成立、边际收益极低或属于 `Auxiliary` 非安全边缘项的意见，基于真实源码与目标给出理由，建议降级为非阻断 `P3`；
   - **止损剥离**：若某非必需 `Auxiliary` 文件（如辅助校验脚本）引发的评审返工成本已高于其价值，可直接建议移除或拆出本批次（若经用户确认删除，形成干净剥离 commit 后报复审收口）；
   - **主动暂停请示用户**：当同一非 `P0/P1` 议题连续拉扯 ≥ 2 轮、或 Author 判断继续盲修明显偏离主目标时，**允许不新增冗余 commit、不写 `03/05` 回复单，直接在聊天中暂停并向用户呈报三选一裁决**。
3. 收到 `NEEDS_USER_DECISION` 时，**禁止自行继续提交修复**，等待用户明确三选一裁决后再写入下一奇数回复文件（`03/05/07...`）并在头部声明 `- **`user_decision`**：`option_a` | `option_b` | `option_c``（未记录 `user_decision` 禁止续接；前序结论已为 `PASS` / `PASS_WITH_P2_P3` 后亦禁止在同一批次追加回复）：
   - **选项 A（`option_a`）**：不新增任何提交，范围沿用原冻结终点 `<prev_head>..<prev_head>`（若存在纯文档尾段则沿用原 `code_head`），记录用户收口裁决与延后项后由 Reviewer 写入下一偶数文件确认 `PASS_WITH_P2_P3`（或 `PASS`）收口；若 Reviewer 发现无法按原范围收口的阻断，须输出 `NEEDS_USER_DECISION` 保持人工暂停（严禁直接退回 `CHANGES_REQUESTED`），待用户作出新裁决后再续接；
   - **选项 B / C（`option_b` / `option_c`）**：用户明确裁决后即授权按选定边界新增聚焦剥离或指定修复的本地提交（`<prev_head>..<new_head>` 非空，严禁 `git push`），由 Reviewer 写入下一偶数文件复审。
4. 收到 `PASS` / `PASS_WITH_P2_P3` 时，确认并记录是否采纳或延后非阻断建议，按 `post_review_action` 停止并等待用户推送与指示。

### Reviewer（默认 Codex）

1. 读取 `out/codex_review/LATEST.md` 与当前 `01_gemini_submission.md`（或最新 `03/05` 回复单），**默认严格只读**：
   - 以真实 `git --no-optional-locks log <base>..<head>`、`git --no-optional-locks diff`、工作区源码及已有 `out/` 产物／SHA256 为最终事实依据，`01_gemini_submission.md` 仅作导航；
   - **禁止修改任何 Git 跟踪文件**，禁止执行 `git commit` / `git push`；
   - **禁止触发 UAC、调用 gsudo 修改状态或启停需要提权的产品进程**；如仅需非提权静态核验，或用户单独授权额外只读检查，须在评审单中如实写明命令与范围。
2. 当送审批次声明 `review_profile=handoff-plan`，或提交范围涉及 `handoff/<任务目录>/` 下的主计划、`capability_matrix.md` 或验证记录时（仅改顶层导航 `handoff/README.md` 除外），额外按 [references/mcp-handoff-checklist.md](references/mcp-handoff-checklist.md) 逐项复核。
3. 严格遵守下方**「收敛纪律、文件分层与人工熔断」**：按 `Core` 与 `Auxiliary` 分层适用阻断门槛；复审阶段只查闭环与本轮修复直接引入的真实回归，显式写明 `Core` 清零状态；触达熔断条件时果断输出 `NEEDS_USER_DECISION` 与三选一裁决摘要，**不因低收益细枝末节无限拉扯**。
4. 将结果写入当前批次下一个偶数文件（`02_codex_review_r1.md`、`04_codex_recheck_r1.md`...）并更新 `LATEST.md`；严格遵循模板输出，并将可直接复制回传给 Author（或在 `NEEDS_USER_DECISION` 时呈报用户）的简短提示词**同时附在评审文件第 6 节及对用户的聊天回复末尾**（严格继承 `post_review_action`），且**必须统一使用 ```` ```text ```` 纯文本代码块包裹**（严禁使用 `>` 引用块，正文不加多余 Markdown 反引号），方便用户在 Antigravity 和 Codex 中直接点击复制按钮。当结论为 `CHANGES_REQUESTED` 时，提示词统一写“聚焦修复阻断项并仅本地提交后更新 `03_gemini_response_r*.md`（或对应 `05/07`）与 `LATEST.md` 报复审”，**不要额外附加“获准本地提交后”等二次确认措辞**，避免打断修复—复审闭环（`git push` 仍严禁）。

## 问题严重级与总体结论定义

- **`[P0]` 阻断**：崩溃、数据损坏、安全／权限／路径穿越绕过、输入热路径回归或破坏 QKeyMapper 原有核心功能。
- **`[P1]` 高危**：MCP／GUI 操作等价性错误、核心边界漏校验、状态／dirty／冷启动持久化不一致、Qt 6.8.3 警告或受影响路径 Qt 5.15.2 兼容破损。
- **`[P2]` 中危（严格区分阻断型与非阻断型）**：
  - **允许触发 `CHANGES_REQUESTED` 的阻断型 `P2`（极窄白名单）**：仅限 ① 位于 **`Core` 交付物**中且会造成用户可见功能异常、真实数据／INI／协议字段错写、或核心文档与源码关键事实明显矛盾；② `review_profile=handoff-plan` 下破坏锚点或证据真实性红线（如虚报未验项、关键 SHA／路径错误）。
  - **禁止阻断的非阻断型 `P2`（必须随 `PASS_WITH_P2_P3` 收口并标明可延后）**：位于 `Auxiliary` 辅助文件的非安全边界缺陷、防御性增强、局部可维护性或理论极端输入，以及对本次主目标边际收益极低的“更优雅写法”。
- **`[P3]` 建议**：非阻断优化建议，不影响推送与收口。
- **总体结论（四选一）**：
  - `PASS`：无遗留 P0–P3；
  - `PASS_WITH_P2_P3`：无 `P0`/`P1` 且无阻断型 `P2`，仅含非阻断 `P2`/`P3`（写明可延后还是建议后续单列）；
  - `CHANGES_REQUESTED`：存在 `P0`/`P1` 或符合白名单的 `Core` 阻断型 `P2`，必须修复后复审；
  - `NEEDS_USER_DECISION`：触达下方熔断条件，暂停双端自动往复并向用户呈报三选一裁决（用户决定收口、剥离低收益文件，或指定唯一边界加开 1 轮后按正常编号续接）。

## 收敛纪律、文件分层与人工熔断

1. **`Core` 与 `Auxiliary` 文件分层（防次要文件绑架主目标）**：
   - 送审单第 2 节声明本次**核心目标**并将改动分为 **`Core`（核心交付物）** 与 **`Auxiliary`（辅助／顺带文件，如文档校验脚本、临时工具）**。
   - 对 `Auxiliary` 文件：**仅安全、数据破坏或破坏仓库基线**（如误改跟踪文件、越界写入、命令注入、破坏构建／主测试）可标 `P0`/`P1` 阻断；其余边界健壮性、写法风格、理论罕见输入**最高标为非阻断 `P2`/`P3`**，严禁单独阻断核心交付物收口。若某辅助脚本缺陷较多且非主目标必需，Reviewer 应直接建议**剥离或删除该文件**，而非要求多轮重写。
2. **复审收敛棘轮（`04_codex_recheck_r1.md` 及以后必守）**：
   - **只查闭环与真实新回归，不扩大战线**：复审仅核实上轮遗留项的闭环情况，以及本轮修复提交自身直接引入的真实回归（`P0`/`P1` 或 `Core` 阻断型 `P2`）；禁止对未改动旧代码反复“二刷挑刺”。
   - **禁止「修补引发新边缘挑刺」循环**：Author 为响应上轮意见新增的局部防御代码，除非引入真实 Bug 或安全风险，不得对其再发新一轮边缘阻断项。
   - **显式声明 `Core` 清零状态**：复审第 2 节必须明确写出 `Core` 交付物是否已零阻断；一旦 `Core` 已清零，严禁因 `Auxiliary` 细枝末节继续发回 `CHANGES_REQUESTED`。
3. **轮次软上限（默认 3 轮）与防误熔断分流规则**：
   - **低收益／停滞提前熔断（第 2 轮 `04_recheck_r1` 起即可触发）**：若同一条**非 `P0`/`P1`** 议题连续拉扯 ≥ 2 轮仍未收敛，或 `Core` 已零阻断仅剩 `Auxiliary` 非安全摩擦，直接输出 `NEEDS_USER_DECISION` 暂停并呈报用户。
   - **第 3 轮软上限（`06_codex_recheck_r2.md`）分流——保护真实新问题不被误熔断**：
     - **继续聚焦修复（不误熔断）**：若前几轮都在实质性推进并收敛不同问题，且第 3 轮**确因本轮修复新引入了真实、可复现的 `Core` `P0`/`P1` 回归**（或新暴露此前未出现过的真实 `Core` `P0`/`P1` 严重缺陷），Reviewer 须在结论中明确说明「精确位置、触发／复现路径及为何属真实新 `Core` `P0`/`P1`」，仍可输出 `CHANGES_REQUESTED` 单点聚焦续审 **1–2 轮**（严禁顺带夹带其他非阻断项）。
     - **强制熔断（`NEEDS_USER_DECISION`）**：若第 3 轮未发现上述真实新 `Core` `P0`/`P1`（卡点仍在旧争议、`P2` 或 `Auxiliary` 细枝末节），**或累计至第 5 轮（`10_codex_recheck_r4.md` 起）仍反复引入新 `P0`/`P1`（表明方案本身存在系统性返工风险）**，必须输出 `NEEDS_USER_DECISION` 暂停往复，向用户给出 ≤ 15 行的「三选一裁决摘要」：
       - **选项 A（Core 已清零时推荐）**：按 `PASS_WITH_P2_P3` 接受现状收口，剩余项记为延后或 `wontfix`；
       - **选项 B（低收益辅助文件止损）**：从本批次移除／剥离引发摩擦的 `Auxiliary` 文件，仅保留已通过的核心交付物收口；
       - **选项 C**：用户明确拍板重构方向或指定唯一修复边界后再加开 1 轮。

## 辅助脚手架用法（非提权 Python 3）

从仓库根目录运行（本机首选 `out/mcp_bridge/venv/Scripts/python.exe -B -X utf8`，其他同步仓库且无该 venv 的 PC 可改用 `python -B -X utf8`）；脚本全程使用 `--no-optional-locks` 只读查 Git、`O_CREAT | O_EXCL` 独占创建 `01` 并原子更新 `LATEST.md`（不覆盖既有 `01` 原件，拒绝符号链接／NTFS 联接／硬链接及工作区外链接；`init`、`check --strict-meta` 与 `sync-latest` 共用 `code_head..doc_head` 纯文档尾段校验，拒绝源码／测试／脚本／配置落入文档尾段；作者后续写入 `03/05` 回复单时须沿用 [templates.md](references/templates.md) 的冻结范围与 `post_review_action` 头字段，回应 `NEEDS_USER_DECISION` 须显式记录 `- **\`user_decision\`**：\`option_a\`|\`option_b\`|\`option_c\``，常规修复默认将 `code_head` 绑定为 `<new_head_sha>`，末尾存在纯文档提交时以 `- **\`code_head\`**：\`<hex>\`` 显式固定；`check --strict-meta --check-latest` 同步核对 `01` 冻结基线与 `LATEST.md` 当前分支／远端／延后提交区间及 Reviewer 第 1/2 节绑定，严格推导并校验真实状态与文件指针）：

```powershell
# 1. 查看当前评审指针与 Git 本地待审状态
& out/mcp_bridge/venv/Scripts/python.exe -B -X utf8 .agents/skills/qkeymapper-codex-review/scripts/review_helper.py status

# 2. 基于真实 git log 初始化送审目录与 LATEST.md（要求工作区干净，否则需 --allow-dirty；涉及 handoff/<任务>/ 时必选 handoff-plan）
& out/mcp_bridge/venv/Scripts/python.exe -B -X utf8 .agents/skills/qkeymapper-codex-review/scripts/review_helper.py init `
  --batch 20261127_example_tag --base <base_sha> --head <head_sha> --post-action pause_for_user --profile general

# 3. 写入 03/05 回复单后，或评审结束／init 更新 LATEST.md 失败后，在不触碰已有原件前提下从已校验轮次原件严格推导并原子同步 LATEST.md（传 --status 仅作一致断言，冲突即报错）
& out/mcp_bridge/venv/Scripts/python.exe -B -X utf8 .agents/skills/qkeymapper-codex-review/scripts/review_helper.py sync-latest `
  --batch 20261127_example_tag

# 4. 校验送审单／回复单／评审单／LATEST.md 的编码（UTF-8 无 BOM / LF）、命名顺序、相对链接与元信息绑定
& out/mcp_bridge/venv/Scripts/python.exe -B -X utf8 .agents/skills/qkeymapper-codex-review/scripts/review_helper.py check `
  --batch 20261127_example_tag --check-latest --strict-meta
```

完整模板与双端标准启动口令见 [references/templates.md](references/templates.md)；涉及 `handoff/` 主计划任务时配合 [references/mcp-handoff-checklist.md](references/mcp-handoff-checklist.md)。
