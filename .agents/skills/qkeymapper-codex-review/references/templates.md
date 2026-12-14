# `qkeymapper-codex-review` 模板与极简双端交互口令

本文件供 Author（Gemini）与 Reviewer（Codex）在每轮评审时直接套用，统一元信息字段、链接层级与回传格式。

## 一、日常三句极简双端交互口令

> **可复制提示词格式规范（双端必守）**：Author（Gemini）与 Reviewer（Codex）在评审文件第 6 节及双方聊天回复末尾提供给用户复制转发给另一端的交互提示词，**必须统一使用 ```` ```text ```` 纯文本代码块包裹**，严禁使用 `>` 引用块，正文内不加多余 Markdown 反引号，以便在 Antigravity 与 Codex 中直接点击复制按钮。

1. **发起送审（对 Gemini 说）**：
   `使用 qkeymapper-codex-review 为 <base..head 或当前切片> 发起送审（默认 post_review_action=pause_for_user）。`
2. **开始只读评审／复审（对 Codex 说）**：
   `使用 $qkeymapper-codex-review 按 out/codex_review/LATEST.md 执行只读评审（或复审）。`
3. **回传修复／收口（将 Codex 第 6 节的 ```` ```text ```` 纯文本代码块直接点击复制发给 Gemini）**：
   见下文第 6 节模板；必须明确保留 `post_review_action` 终止条件。用户直接转发 `CHANGES_REQUESTED` 提示词即视为授权 Author 对核实成立的阻断项修复并补验后直接生成聚焦本地提交（严禁 `git push`）并回写 `03/05` 与 `LATEST.md`；若触发风险升级、存在未决分歧或拟删除／剥离 `Auxiliary` 文件，仍须先暂停请示。

---

## 二、`out/codex_review/LATEST.md` 模板

````markdown
# Codex 本地提交 Review 交互入口

- **当前活跃评审批次**：`<YYYYMMDD_tag>`（`<摘要>`）
- **当前分支与远端基线**：`<branch>`；远端 `<origin/branch>` @ `<upstream_sha>`（未纳入本批的提前提交：`<无 或 deferred_range>`）
- **本轮冻结审查范围**：`<base_sha>..<doc_head_sha>`（代码终点 `<code_head_sha>`，文档终点 `<doc_head_sha>`）
- **终止边界（`post_review_action`）**：`pause_for_user`
- **评审模式（`review_profile`）**：`general`（或 `handoff-plan`）
- **当前评审状态**：**<WAITING_R1_REVIEW / CHANGES_REQUESTED / WAITING_R1_RECHECK / NEEDS_USER_DECISION / PASS / PASS_WITH_P2_P3>**
- **最新送审／回复文档**：[<YYYYMMDD_tag>/01_gemini_submission.md](<YYYYMMDD_tag>/01_gemini_submission.md)
- **最新 Codex 评审／复审**：<暂无 或 `[<YYYYMMDD_tag>/02_codex_review_r1.md](<YYYYMMDD_tag>/02_codex_review_r1.md)`>
- **仓库权威协议**：[qkeymapper-codex-review SKILL](../../.agents/skills/qkeymapper-codex-review/SKILL.md)
- **当前约束（必读）**：
  1. Reviewer 默认严格只读：仅核对真实 `git log`/`git diff`、源码与已有 `out/` 产物，严禁修改任何 Git 跟踪文件、严禁 `git commit` / `git push`、严禁触发 UAC/gsudo。
  2. 结论写入 `<YYYYMMDD_tag>/02_codex_review_r1.md`（或对应 `04/06` 复审文件）并更新本页状态，严禁覆盖既有奇数送审／回复原文；将 2–4 句「回传给 Gemini 的确认提示词」同时附在评审文件第 6 节及对用户的聊天回复末尾（统一用 ```` ```text ```` 纯文本代码块包裹，严禁使用 `>` 引用块且正文不加多余 Markdown 反引号）。
  3. 严格遵守 `post_review_action=pause_for_user`：收口或发回修复指示后等待，不擅自追加“通过后推进后续切片”。
````

---

## 三、`01_gemini_submission.md` 模板

从轮次子目录引用仓库文件使用 `../../../`，引用同级 `out/` 原件使用 `../../`。Author 完成送审后，在聊天回复末尾输出给用户转发给 Codex 的只读评审提示词亦须用 ```` ```text ```` 纯文本代码块包裹（不用 `>` 引用块，正文不加多余反引号）。

````markdown
# Gemini 本地提交送审单：`<YYYYMMDD_tag>`

| 字段 | 值 |
|---|---|
| `branch` | `<branch>` |
| `remote_tracking` | `<origin/branch>` @ `<upstream_sha>` |
| `deferred_commits` | `<无 或 upstream_sha..base_sha 延后范围及原因>` |
| `review_range` | `<base_sha>..<doc_head_sha>` |
| `code_head` | `<code_head_sha>` |
| `doc_head` | `<doc_head_sha>` |
| `post_review_action` | `pause_for_user` |
| `review_profile` | `general`（仅顶层 `handoff/README.md` 亦属此项；涉及 `handoff/<任务>/` 下主计划／矩阵／验证记录时必为 `handoff-plan`） |

- **现场核对**：`git status --short` 为空；`git diff --check <base_sha>..<doc_head_sha>` 退出 0；本批未执行 `git push`。
- **评审约束**：请 Codex 按 [qkeymapper-codex-review SKILL](../../../.agents/skills/qkeymapper-codex-review/SKILL.md) 执行只读评审，将结论写入 `02_codex_review_r1.md` 并更新 [LATEST.md](../LATEST.md)；收口或发回时严格继承 `post_review_action`，并将简短「回传给 Gemini 的确认提示词」同时附在评审文件第 6 节及对用户的聊天回复末尾（统一用 ```` ```text ```` 纯文本代码块包裹，严禁使用 `>` 引用块且正文不加多余 Markdown 反引号）。

---

## 1. 待审本地提交清单

| 顺序 | SHA (8位) | 类型／切片 | 提交信息 |
|---|---|---|---|
| 1 | `<sha>` | `<scope>` | `<subject>` |

## 2. 变更摘要与重点审阅项

- **本次核心目标**：1–2 句写明本批真正要交付的成果与验收初衷。
- **文件分层（`Core` / `Auxiliary`）**：
  - `Core`（核心交付物）：列出主源码、核心文档、配置、契约或主测试（适用完整 P0–P3 阻断标准）；
  - `Auxiliary`（辅助／顺带文件，无则写 `无`）：列出非主链路辅助脚本／校验工具（仅安全、数据损坏或破坏仓库基线可阻断）。
- 列出架构/边界取舍与希望 Codex 重点核验的风险点（精确到仓库相对链接 `../../../...`）。

## 3. 验证与原始证据索引

- 区分本次实跑构建/测试产物路径、SHA256 前 8 位、退出码与日志位置（相对链接 `../../...`）。
- 明确说明 `handoff/` 专项核对项（若 `review_profile=handoff-plan`，对照 [mcp-handoff-checklist.md](../../../.agents/skills/qkeymapper-codex-review/references/mcp-handoff-checklist.md)）。

## 4. 明确未验范围

- 诚实列出本轮未执行构建、平台、外设或外部环境项目。
````

---

## 四、`02_codex_review_r1.md` / `04_codex_recheck_r*.md` 模板

> `check --strict-meta --check-latest` 与 `sync-latest` 会核对第 1 节（`## 1. 评审元信息` / `## 1. 复审元信息`）中的冻结 `<base>..<doc_head>`（及 `code_head != doc_head` 时显式声明的 `code_head`）和第 2 节（`## 2. 总体结论` / `## 2. 结论`）中的规范结论（`**PASS**` / `**PASS_WITH_P2_P3**` / `**CHANGES_REQUESTED**` / `**NEEDS_USER_DECISION**`），以此自动推导并校验 `LATEST.md` 的状态与评审文件指针。

````markdown
# QKeyMapper Codex 本地提交评审 r1（或复审 rN）

## 1. 评审元信息

- 日期与机器、实际分支 `<branch>`、实际远端基线 `<upstream_sha>`、冻结核对范围 `<base_sha>..<doc_head_sha>`（代码 `<code_head_sha>`，文档 `<doc_head_sha>`）、`post_review_action` `<原样继承>`。
- 工作区与暂存区清洁度、`git diff --check` 结果；明确声明只读复核，未修改跟踪文件、未提交或推送、未调用 UAC/gsudo。
- 参考：[送审单](01_gemini_submission.md) · [仓库协议](../../../.agents/skills/qkeymapper-codex-review/SKILL.md)

## 2. 总体结论

**<PASS / PASS_WITH_P2_P3 / CHANGES_REQUESTED / NEEDS_USER_DECISION>。** 总结本批结论、遗留项情况及终止动作；复审（`r1+`）必须显式写明 **Core 交付物是否已零阻断**（若第 3 轮及以后因本轮修复新引入真实可复现的 `Core` `P0`/`P1` 回归而续审，需写明精确触发点与单点收敛边界；若触达熔断则明确停机请示用户；若 `post_review_action=pause_for_user`，收口后暂停等待用户推送与后续指示）。

## 3. 发现清单（按 P0 → P3 排序）

### P0
（无，或按 `[P0] <ID> · <标题> · 原因/影响/建议与精确行号链接` 逐条列出）

### P1
无（或同上）

### P2
无（或同上；明确区分「阻断型 Core P2」与「非阻断可延后 P2」）

### P3
无（或同上）

## 4. 证据抽查与未验范围

- 列明核对过的真实 diff/源码、复算产物哈希、测试报告与日志原件，以及与送审单一致或需收紧的未验边界。

## 5. 协作／规范核对（按需）

- 当 `review_profile=handoff-plan` 或送审提出流程协作问题时，逐条答复防跑偏、锚点与边界结论；普通 `general` 提交可简写“不涉及主计划变更”。

## 6. 回传给 Gemini 的确认提示词（或 `NEEDS_USER_DECISION` 用户三选一裁决提示，同时附在聊天回复末尾）

以下正文统一使用 `text` 纯文本代码块包裹（严禁 `>` 引用块，正文不加多余 Markdown 反引号）；当结论为 `CHANGES_REQUESTED` 时统一写“聚焦修复阻断项并仅本地提交后更新 03_gemini_response_r*.md 与 LATEST.md 报复审”，**不要额外附加“获准本地提交后”等二次停顿措辞**：

常规回传（`PASS` / `PASS_WITH_P2_P3` / `CHANGES_REQUESTED`）：

```text
请读 out/codex_review/<YYYYMMDD_tag>/02_codex_review_r1.md。本轮对 <base_sha>..<doc_head_sha> 的结论为 <PASS / PASS_WITH_P2_P3 / CHANGES_REQUESTED>（<简述 Core 状态与 P0–P3 发现或无阻断项>）。请逐条核实第 3 节：<若需修改则聚焦修复阻断项并仅本地提交后更新 03_gemini_response_r1.md 与 LATEST.md 报复审；若已通过且 post_review_action=pause_for_user 则确认收口并直接暂停，等待我推送与后续指示>。
```

触发熔断时（`NEEDS_USER_DECISION`，直接呈报用户，≤ 15 行，Author 禁止自行继续修补）：

```text
- 主目标与 Core 状态：<Core 交付物是否已零阻断>
- 当前卡点与边际收益：<简述未决项所属分层 Core/Auxiliary、轮次与低收益/返工风险>
- 请裁决：选项 A（按 PASS_WITH_P2_P3 接受现状收口，剩余项延后/wontfix）；选项 B（移除/剥离引发摩擦的 Auxiliary 文件后仅保留核心交付物收口）；选项 C（指定唯一修复/重构边界再加开 1 轮）。
```
````

---

## 五、`03_gemini_response_r*.md` 修复回复模板

> `check --strict-meta --check-latest` 与 `sync-latest` 会严格解析并链式绑定下方 `前置基线 → 新增本地提交`（须为固定十六进制 `<prev>..<new>`）与 `post_review_action` 两行，请保留精确前缀且不要重复填写。`code_head` 默认绑定为 `<new_head_sha>`；仅当末尾存在纯文档提交（`code_head..doc_head` 不含源码、测试、脚本或配置变更）导致 `code_head != doc_head` 时，才额外添加一行 `- **\`code_head\`**：\`<code_head_sha>\`` 显式固定。
> 若前序评审结论为 `NEEDS_USER_DECISION`，回复头部（首个 `## ` 节之前、非围栏代码块内）**必须**增加一行 `- **\`user_decision\`**：\`option_a\` | \`option_b\` | \`option_c\`` 记录用户裁决（常规 `CHANGES_REQUESTED` 回复头部严禁填写该字段，正文或代码块中的示例不视为头字段）：其中 `option_a` 不新增提交，范围固定沿用原冻结终点 `<prev_head>..<prev_head>`（并保持原 `code_head` 不变），供 Reviewer 写入下一偶数文件以 `PASS_WITH_P2_P3`（或 `PASS`）确认收口——若 Reviewer 发现无法按原范围收口的阻断，须输出 `NEEDS_USER_DECISION` 保持人工暂停（严禁直接退回 `CHANGES_REQUESTED`）；`option_b`／`option_c` 须包含非空新增提交 `<prev_head>..<new_head>`。
> 若 Author 核实后判断继续修补低收益/争议项已触发熔断且无需新增 commit，请直接暂停并在聊天中向用户呈报三选一裁决，不要伪造空提交或无意义改写。
> 按 [SKILL.md](../SKILL.md) Author 第 2 条授权边界，收到用户转发的 `CHANGES_REQUESTED` 回传提示词且未触发风险升级、未决分歧或删除／剥离 `Auxiliary` 文件时，完成修复与比例补验后可直接形成聚焦本地提交（严禁 `git push`），随即写完 `03/05` 回复单并同步 `LATEST.md`；聊天回复末尾输出给用户转发给 Codex 的只读复审提示词同样**必须使用 ```` ```text ```` 纯文本代码块包裹**（严禁使用 `>` 引用块，正文不加多余 Markdown 反引号）。

```markdown
# Gemini 评审修复与确认回复 r1：`out/codex_review/<YYYYMMDD_tag>`

- **回应对象**：[02_codex_review_r1.md](02_codex_review_r1.md)
- **前置基线 → 新增本地提交**：`<prev_head_sha>..<new_head_sha>`（常规修复与 `option_b`/`option_c` 须非空；仅 `option_a` 无新增提交时沿用 `<prev_head_sha>..<prev_head_sha>`，未执行 `git push`）
- **`user_decision`**：`<仅回应 NEEDS_USER_DECISION 时必填：option_a / option_b / option_c，常规 CHANGES_REQUESTED 省略本行>`
- **`post_review_action`**：`<继承原设定>`

## 1. 逐条核实与处理结果

| 发现 ID / 级别 | 核实结论 | 处理方式／降级或剥离理由 | 源码／提交证据 |
|---|---|---|---|
| `<ID>` (`P?`) | 已核实 / 部分复现 / 不成立 / 低收益 Auxiliary | `<修复措施 / 建议降级 P3 / 建议剥离或已移除辅助文件>` | `../../../<file>#L..` · `<commit_sha>` |

## 2. 比例补验与编码核对结果

- 写明修复后重新运行的构建/测试输出、SHA256、退出码、`git diff --check` 与 `review_helper.py check` 结果。

## 3. 请 Codex 复审／收口边界

- 请按 [LATEST.md](../LATEST.md) 对 `<base_sha>..<new_head_sha>` 执行只读复审并写入 `04_codex_recheck_r1.md`，遵守 `post_review_action`。
```
