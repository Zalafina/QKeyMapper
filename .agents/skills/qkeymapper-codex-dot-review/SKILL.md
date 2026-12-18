---
name: qkeymapper-codex-dot-review
description: QKeyMapper 仓库内 Gemini 与 Codex Dot（沿用 Dot 全局自定义指令默认强模型子代理）之间的本地未推送提交只读代码审查、复审与修复闭环专用技能。零改动复用 qkeymapper-codex-review 核心协议与 review_helper.py，补齐非绑定工作区场景下的绝对仓库路径、精确双文件写白名单、新批次隔离／同批次续聊切换与回传通道延续标记。
---

# QKeyMapper 本地未推送提交双端评审工作流（Codex Dot 专用通道）

本技能是 [qkeymapper-codex-review](../qkeymapper-codex-review/SKILL.md) 面向 **Codex Dot**（不固定单一仓库工作区、具备本机全局权限、由 Dot 全局自定义指令统一管理强模型子代理与思考深度）的**独立薄封装入口**，用于在不触碰原有普通 Codex 评审技能的前提下，完成 QKeyMapper 本地未推送提交的只读评审、修复与复审闭环。

## 一、单一真相源继承（与原技能彻底隔离但零重复）

本技能**不复制**原协议正文或脚手架代码；以下核心规范与红线**100% 继承自 [qkeymapper-codex-review SKILL](../qkeymapper-codex-review/SKILL.md)**，严禁另立冲突标准：

- `out/codex_review/` 目录布局、单向追加铁律（`01`/`02`/`03`/`04`...，禁止覆盖对方既有原件）与相对链接层级（轮次文件引用仓库文件用 `../../../`、同级 `out/` 用 `../../`；`LATEST.md` 引用仓库文件用 `../../`）；
- 冻结提交范围与固定 SHA 三元组（严禁 `..HEAD`）；
- `post_review_action` 终止边界（默认 `pause_for_user`）；
- **Author 本地修复自动提交授权边界**：用户将 Reviewer 的 `CHANGES_REQUESTED` 回传提示词直接转发给 Author 时，即视为授权 Author 对核实成立的阻断项修复并比例补验后**直接生成聚焦本地 commit（严禁 `git push`）**、写入 `03/05` 回复单、同步 `LATEST.md` 并输出复审提示词；若触发 [AGENTS.md](../../../AGENTS.md) 风险升级、与 Reviewer 存在未决分歧，或拟删除／剥离 `Auxiliary` 文件，仍须先暂停请示用户；
- `Core / Auxiliary` 文件分层、P0–P3 严重级、复审收敛棘轮与人工熔断（`NEEDS_USER_DECISION` 三选一裁决）；
- 涉及 `handoff/<任务目录>/` 主计划／矩阵／验证记录时的专项附加检查表 [mcp-handoff-checklist.md](../qkeymapper-codex-review/references/mcp-handoff-checklist.md)；
- 同一份非提权辅助脚手架 [review_helper.py](../qkeymapper-codex-review/scripts/review_helper.py)（`status` / `init` / `sync-latest` / `check`）。
- 用户仅询问用法或读取本技能时，不修改 `out/codex_review/` 下任何文件。

## 二、Author（默认 Gemini）Codex Dot 通道执行规范

1. **初始化并持久化 `review_channel=codex-dot`**：
   - 在当前切片开发与比例验证完成、工作区干净且已形成聚焦本地 commit 后（严禁 `git push`），使用原脚本 `review_helper.py init` 生成 `out/codex_review/<batch>/01_gemini_submission.md` 与 `out/codex_review/LATEST.md`。
   - 补全 `01_gemini_submission.md` 时，在顶部元信息表 `review_profile` 行下方追加 1 行：
     `| \`review_channel\` | \`codex-dot\` |`
     （完全兼容未修改的 `review_helper.py check --strict-meta --check-latest`，仅用于在跨新会话、上下文压缩或 `NEEDS_USER_DECISION` 熔断恢复后回读识别本批为 Codex Dot 通道，不构成修复或本地提交授权）。
   - 运行 `review_helper.py check --batch <batch> --check-latest --strict-meta` 确认 `0 errors, 0 warnings`。
2. **动态生成可复制发给 Codex Dot 的提示词（严禁硬编码个人盘符与具体模型版本号）**：
   - 发送前动态探测当前本机仓库真实绝对根路径 `<repo_root>`（如 `F:\work\code\mygit_hub\QKeyMapper`）与可用 Python 命令：若 `<repo_root>\out\mcp_bridge\venv\Scripts\python.exe` 存在则使用 `& out/mcp_bridge/venv/Scripts/python.exe`，否则使用 `python`。
   - **模型解耦原则**：默认不在生成的提示词中写死具体模型版本号或思考深度，完全交由 Dot 全局自定义指令设定的默认强模型主子代理执行；仅当用户本次显式指定特定模型／档位时，才在提示词中附带该显式覆盖要求。
   - **新批次第 1 轮首审（`r1`）**：套用 [references/dot-templates.md](references/dot-templates.md)「模板 A」，开头**必须**包含 Dot 独立新任务隔离句，显式给出 `<repo_root>`、绝对协议/模板路径（若 `review_profile=handoff-plan` 追加 `mcp-handoff-checklist.md`）、2 文件绝对写入白名单、相对链接保持约束、收尾 `review_helper.py check` 与 `git status` 门禁，以及第 6 节回传格式要求。
   - **同批次复审（`r1` / `r2+`）——通道识别与修复授权严格分离**：
     - **通道识别（仅用于选择模板，绝不构成修复或提交授权）**：跨会话恢复、上下文压缩或熔断恢复时，通过回读 `01_gemini_submission.md` 中的 `review_channel=codex-dot`（或用户转发的 Dot 回传标记）确认本批走 Codex Dot 通道，从而在输出复审提示词时选用 [references/dot-templates.md](references/dot-templates.md)「模板 B」；`review_channel` 标记本身**不得**被视为修复或本地提交授权。
     - **修复与本地提交授权（按场景分别核对）**：
       - **常规 `CHANGES_REQUESTED` 续审**：须先核对当前最新评审单结论确为 `CHANGES_REQUESTED`，再严格区分三类授权边界（均严禁 `git push`）：
         1. **未获授权**：仅读到既有退回单而用户尚未转发本轮正式 `CHANGES_REQUESTED` 回传提示词、也未另行指示修复时，严禁自行改动工作区、提交或写入回复单；
         2. **仅授权修复／验证（未转发正式回传提示词且未明确授权本地提交）**：仅执行已获准的工作区修改与比例补验，**严禁生成本地 commit、严禁写入 `03/05` 回复单或将 `LATEST.md` 推进至 `WAITING_R*_RECHECK`**，完成后暂停呈报变更与补验结果等待用户授权提交；
         3. **已获本地提交授权（用户直接转发本轮正式 `CHANGES_REQUESTED` 回传提示词，或用户明确授权本批修复并本地提交／批准提交当前已验修复）**：按第一部分及 [AGENTS.md](../../../AGENTS.md#L33) / [qkeymapper-codex-review SKILL](../qkeymapper-codex-review/SKILL.md#L68-L69) 授权边界核实修复、比例补验后直接生成聚焦本地 commit（已转发正式提示词路径不再附加二次提交确认停顿；但若触发风险升级、与 Reviewer 存在未决分歧或拟删除／剥离 `Auxiliary` 文件仍须先暂停请示），再写入回复单并同步 `LATEST.md`。
       - **`NEEDS_USER_DECISION` 熔断恢复**：须先取得用户明确的三选一裁决（`option_a` / `option_b` / `option_c`），按原协议在回复单头部记录 `- **\`user_decision\`**：\`...\`` 后再按对应裁决边界续接（`option_a` 不新增提交；`option_b` / `option_c` 按用户指定边界生成本地提交）。
     - **回复单与复审提示词**：仅在完成上述已获本地提交授权的聚焦提交（或已获用户裁决的 `option_a` / `option_b` / `option_c` 续接）后，写入 `03_gemini_response_r1.md`（或 `05/07`），运行 `review_helper.py sync-latest`（Author 不受 Reviewer 双文件围栏限制）与 `review_helper.py check --batch <batch> --check-latest --strict-meta`（`03`/`05` 须 `0 errors, 0 warnings`；第 3 轮及以后如 `07+` 若按原协议合法续审并出现预期轮次预算 `WARN`，须 `0 errors` 且退出码 `0`，并在回复单如实记录该警告，不得为消警篡改流程），随后套用 [references/dot-templates.md](references/dot-templates.md)「模板 B」输出**同批次续聊复审提示词**（**去掉**独立新任务隔离句，改为“延续当前 QKeyMapper 批次 `<batch>` 的只读评审推进（任务一沿用原主子智能体）”）。
   - **代码块硬规则**：所有在聊天回复末尾输出给用户复制发给 Codex Dot 的提示词，**必须统一使用 ```` ```text ```` 纯文本代码块包裹**（严禁使用 `>` 引用块，正文不加多余 Markdown 反引号）。
3. **熔断与收口**：
   - 收到 `NEEDS_USER_DECISION` 时严禁自行继续提交修复，等待用户三选一裁决并按原协议记录 `- **\`user_decision\`**：\`option_a\`|\`option_b\`|\`option_c\``；若续接复审，依据 `01_gemini_submission.md` 中的 `review_channel=codex-dot` 继续套用模板 B。
   - 收到 `PASS` / `PASS_WITH_P2_P3` 时严格按原协议 [终止边界表](../qkeymapper-codex-review/SKILL.md#L53-L61) 执行：当 `post_review_action` 为 `pause_for_user` 或 `fix_only_then_pause` 时确认收口并暂停等待用户推送与后续指示；仅当送审单显式声明 `post_review_action=continue_after_pass` 且与用户指示一致时，方可在确认收口后按既定下一项继续（任何模式均严禁 `git push`）。

## 三、Reviewer（Codex Dot 主子代理）专属执行边界

1. **显式绑定工作目录与绝对入口**：以提示词给定的 `<repo_root>` 为工作目录（CWD），按绝对路径读取 [../qkeymapper-codex-review/SKILL.md](../qkeymapper-codex-review/SKILL.md)、[../qkeymapper-codex-review/references/templates.md](../qkeymapper-codex-review/references/templates.md)、[references/dot-templates.md](references/dot-templates.md)（涉及 `handoff-plan` 时加读 `mcp-handoff-checklist.md`）以及 `LATEST.md` 与当前送审／回复单；以真实 `git --no-optional-locks log`/`diff`、工作区源码及已有 `out/` 产物为最终事实依据。
2. **整机权限下的严格只读与双文件写白名单**：仅允许写入当前轮次偶数评审单（`02_codex_review_r1.md`、`04_codex_recheck_r1.md`...）与 `out/codex_review/LATEST.md` 这 **2 个绝对路径**（严禁放宽白名单）：
   - Dot Reviewer 须独占新建当前偶数评审单，核对既有 `LATEST.md` 未被他人意外变更后仅**原位更新** `LATEST.md`（UTF-8 无 BOM、LF），**严禁调用 `review_helper.py sync-latest`**（该命令会在同目录创建 `.LATEST.md.<pid>.<随机值>.tmp` 第三路径，违反双文件白名单）；
   - 严禁覆盖既有奇数送审／回复原件、严禁修改任何 Git 跟踪文件、严禁 `git commit` / `git push`、严禁触发 UAC/gsudo、严禁写入上述 2 文件之外的任何本机路径。
3. **严格保持文档内相对路径链接**：尽管提示词使用绝对路径定位仓库，写入 `02`/`04`/`06` 评审单与 `LATEST.md` 的所有 Markdown 链接**必须保持协议规定的仓库相对路径**（`../../../`、`../../`），严禁写入带盘符的绝对路径链接。
4. **收尾只读自检门禁（按轮次区分警告边界）**：写完评审单并原位更新 `LATEST.md` 后，在 `<repo_root>` 根目录依次运行：
   - `<python_cmd> -B -X utf8 .agents/skills/qkeymapper-codex-review/scripts/review_helper.py check --batch <batch> --check-latest --strict-meta`：
     - **首审（`r1`，即 `02_codex_review_r1.md`）**：须确认 `0 errors, 0 warnings`（退出码 `0`）；
     - **后续复审（`04_codex_recheck_r1.md` 及以后）**：始终要求 `0 errors`（退出码 `0`）；第 2 轮（`04`）应为 `0 warnings`；自第 3 轮（`06_codex_recheck_r2.md`）起，若按原协议因本轮真实新引入或新暴露的可复现 `Core` `P0`/`P1` 合法续审，脚手架会输出预期轮次预算 `WARN`（退出码仍为 `0`），此时须在评审单如实报告该警告，并严格按原协议分流规则判定续审或 `NEEDS_USER_DECISION` 熔断，**严禁为消除警告而改变真实评审结论**；
   - `git --no-optional-locks status --short`（确认零跟踪文件改动）。
5. **回传给 Gemini 的提示词规范**：按 [references/dot-templates.md](references/dot-templates.md)「模板 C」将回传提示词同时附在评审文件第 6 节及聊天回复末尾（统一用 ```` ```text ```` 纯文本代码块包裹，严禁 `>` 引用块且正文不加多余 Markdown 反引号）：
   - `CHANGES_REQUESTED` 时在开头标注 `（继续使用 qkeymapper-codex-dot-review）`，结尾明确写 `并输出可直接复制发给 Codex Dot 的 rN 只读复审提示词`（保持“聚焦修复阻断项并仅本地提交后”授权措辞，严禁附加“获准本地提交后”二次停顿）；
   - `PASS` / `PASS_WITH_P2_P3` 按原协议 `post_review_action` 终止边界分流（`pause_for_user` / `fix_only_then_pause` 指示确认收口并暂停等待用户推送与后续指示；仅当送审单显式声明 `continue_after_pass` 且与用户指示双重确认一致时，方写出既定下一项；任何模式均严禁 `git push`）；
   - `NEEDS_USER_DECISION` 保持原标准 ≤ 15 行三选一裁决格式不变。

## 四、复用脚手架命令速查（在 `<repo_root>` 根目录执行）

直接复用未修改的 `.agents/skills/qkeymapper-codex-review/scripts/review_helper.py`（无本机 venv 时改用 `python -B -X utf8`）：

```powershell
# 1. 查看当前评审指针与 Git 本地待审状态（只读，双端可用）
& out/mcp_bridge/venv/Scripts/python.exe -B -X utf8 .agents/skills/qkeymapper-codex-review/scripts/review_helper.py status

# 2. [仅 Author] 初始化送审目录与 LATEST.md（随后在 01_gemini_submission.md 表内追加 review_channel = codex-dot）
& out/mcp_bridge/venv/Scripts/python.exe -B -X utf8 .agents/skills/qkeymapper-codex-review/scripts/review_helper.py init `
  --batch 20261217_example_tag --base <base_sha> --head <head_sha> --post-action pause_for_user --profile general

# 3. [仅 Author] 写入 03/05 回复单后，严格推导并原子同步 LATEST.md
#    注意：Dot Reviewer 须遵守双文件写入白名单，不得调用本命令（会创建 .LATEST.md.*.tmp 第三路径），应核对后原位更新 LATEST.md
& out/mcp_bridge/venv/Scripts/python.exe -B -X utf8 .agents/skills/qkeymapper-codex-review/scripts/review_helper.py sync-latest `
  --batch 20261217_example_tag

# 4. 校验编码（UTF-8 无 BOM / LF）、命名顺序、相对链接与元信息绑定（只读，双端可用）
& out/mcp_bridge/venv/Scripts/python.exe -B -X utf8 .agents/skills/qkeymapper-codex-review/scripts/review_helper.py check `
  --batch 20261217_example_tag --check-latest --strict-meta
```

完整 Codex Dot 首审／复审／回传模板见 [references/dot-templates.md](references/dot-templates.md)；评审正文结构模板沿用 [../qkeymapper-codex-review/references/templates.md](../qkeymapper-codex-review/references/templates.md)。
