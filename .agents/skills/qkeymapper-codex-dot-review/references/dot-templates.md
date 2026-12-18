# `qkeymapper-codex-dot-review` 专用交互口令与提示词模板

本文件为 [SKILL.md](../SKILL.md) 配套模板，专门用于 **Gemini（Antigravity）↔ Codex Dot（默认沿用 Dot 全局自定义指令设定的强模型主子代理）** 的本地提交评审闭环。评审单正文结构（`01`/`02`/`03`/`04` 与 `LATEST.md`）完全沿用 [qkeymapper-codex-review templates.md](../../qkeymapper-codex-review/references/templates.md)。

> **可复制提示词格式规范（双端必守）**：Author（Gemini）与 Reviewer（Codex Dot）提供给用户复制转发给另一端的交互提示词，**必须统一使用 ```` ```text ```` 纯文本代码块包裹**，严禁使用 `>` 引用块，正文内不加多余 Markdown 反引号。

---

## 一、日常发起送审通用口令对照（用户对 Gemini 说）

- **Codex Dot 送审（使用本技能）**：
  ```text
  使用 qkeymapper-codex-dot-review 为当前所有本地未推送提交发起送审（post_review_action=pause_for_user），完成后直接给我一段可复制发给 Codex Dot 的本轮只读评审提示词。
  ```
- **涉及 `handoff/<任务目录>/` 主计划／矩阵／验证记录时的 Codex Dot 送审**：
  ```text
  使用 qkeymapper-codex-dot-review 为当前所有本地未推送提交发起送审（post_review_action=pause_for_user，review_profile=handoff-plan），完成后直接给我一段可复制发给 Codex Dot 的本轮只读评审提示词。
  ```
- **普通工作区 Codex 送审（原技能，完全不受影响）**：
  ```text
  使用 qkeymapper-codex-review 为当前所有本地未推送提交发起送审（post_review_action=pause_for_user），完成后直接给我一段可复制发给 Codex 的本轮只读评审提示词。
  ```

---

## 二、`01_gemini_submission.md` 通道持久化扩展行

`review_helper.py init` 生成 `01_gemini_submission.md` 后，Author 在顶部元信息表 `review_profile` 行正下方追加 1 行：

```markdown
| `review_profile` | `general` |
| `review_channel` | `codex-dot` |
```

该扩展行完全兼容未修改的 `review_helper.py check --strict-meta --check-latest` 与 `sync-latest`，**仅用于**跨会话或 `NEEDS_USER_DECISION` 恢复时回读 `01_gemini_submission.md` 以识别本批次走 Codex Dot 通道（从而选用模板 B）；该标记**绝不**构成任何修复或本地提交授权，且 `review_helper.py` 仅兼容放行该扩展行，不校验通道取值或提交授权。

---

## 三、模板 A：Codex Dot 新批次第 1 轮首审提示词（Gemini 输出给用户粘贴至 Dot）

生成前将 `<repo_root>` 替换为本机当前仓库真实绝对根目录（如 `F:\work\code\mygit_hub\QKeyMapper`），`<python_cmd>` 优先填 `& out/mcp_bridge/venv/Scripts/python.exe`（若该路径不存在则填 `python`）；仅当 `review_profile=handoff-plan` 时保留“专项清单”行，否则删除该行。默认不写入具体模型版本号（完全沿用 Dot 全局自定义指令配置），仅在用户本次显式指定其他模型／档位时补充覆盖说明。

```text
这是独立的新任务。请只依据这条消息、附件和本任务中新提供的资料，不引用之前的对话或记忆。

请按你的全局自定义指令默认委派强模型主子智能体执行（你本人不直接读源码或评审，严禁降级弱模型或自行代做），由主子智能体以 <repo_root> 为工作目录（CWD），对 QKeyMapper 本地提交执行第 1 轮只读评审：

1. 必读协议与入口（均位于 <repo_root> 下）：
   - 评审协议：<repo_root>\.agents\skills\qkeymapper-codex-review\SKILL.md
   - 模板规范：<repo_root>\.agents\skills\qkeymapper-codex-review\references\templates.md
   - Dot 回传规范：<repo_root>\.agents\skills\qkeymapper-codex-dot-review\references\dot-templates.md
   - 专项清单（仅 review_profile=handoff-plan 时保留）：<repo_root>\.agents\skills\qkeymapper-codex-review\references\mcp-handoff-checklist.md
   - 评审入口与送审单：<repo_root>\out\codex_review\LATEST.md 与 <repo_root>\out\codex_review\<batch>\01_gemini_submission.md
2. 评审范围与格式：对批次 <batch>（冻结范围 <base_sha>..<doc_head_sha>，post_review_action=<post_action>，review_profile=<profile>）执行严格只读评审；报告正文与链接严格保持协议规定的仓库相对路径（../../../ 与 ../../），不要写成绝对路径。
3. 读写围栏：仅允许独占新建 <repo_root>\out\codex_review\<batch>\02_codex_review_r1.md，并在核对原指针未意外变更后原位更新 <repo_root>\out\codex_review\LATEST.md（不得调用 review_helper.py sync-latest 生成临时文件，严禁覆盖 01_gemini_submission.md）；严禁修改任何 Git 跟踪文件、严禁 git commit / git push、严禁触发 UAC/gsudo、严禁写入上述 2 个文件之外的任何本地路径。
4. 收尾只读核验（在 <repo_root> 根目录执行）：运行 <python_cmd> -B -X utf8 .agents/skills/qkeymapper-codex-review/scripts/review_helper.py check --batch <batch> --check-latest --strict-meta 确认首审 0 errors / 0 warnings，并运行 git --no-optional-locks status --short 确认零跟踪文件改动。
5. 回传要求：在 02_codex_review_r1.md 第 6 节及聊天回复末尾，附带可直接复制回传给 Gemini 的 text 纯文本代码块提示词（正文不加多余反引号；若结论为 CHANGES_REQUESTED，按 dot-templates.md 模板 C 标注继续使用 qkeymapper-codex-dot-review 并写明修复后输出可直接复制发给 Codex Dot 的 r1 只读复审提示词；若为 PASS / PASS_WITH_P2_P3，严格按 post_review_action 分支执行）。
```

---

## 四、模板 B：Codex Dot 同批次续聊复审提示词（`r1` / `r2+`，Gemini 输出给用户粘贴至 Dot）

同批次复审**严禁**添加“这是独立的新任务”隔离句，改为续聊以复用原主子智能体；`<N>` 为当前复审轮次（如 `1`、`2`），`<author_resp_file>` 为 `03_gemini_response_r1.md`（或 `05`/`07`），`<next_recheck_file>` 为 `04_codex_recheck_r1.md`（或 `06`/`08`），`<next_N>` 为 `N + 1`。

```text
延续当前 QKeyMapper 批次 <batch> 的只读评审推进（任务一沿用原主子智能体），工作目录仍为 <repo_root>：

请按最新 <repo_root>\out\codex_review\LATEST.md 与 <repo_root>\out\codex_review\<batch>\<author_resp_file>，对冻结范围 <base_sha>..<new_head_sha>（聚焦增量 <prev_head_sha>..<new_head_sha>，post_review_action=<post_action>，review_profile=<profile>）执行 r<N> 只读复审。<用 1 句简述本轮重点核查闭环项与新增变更>。

请独占新建 <repo_root>\out\codex_review\<batch>\<next_recheck_file> 写入复审结论，并在核对原指针未意外变更后原位更新 <repo_root>\out\codex_review\LATEST.md（仅允许写这 2 个文件，不得调用 review_helper.py sync-latest 生成临时文件，严禁覆盖既有原件、严禁修改跟踪文件 / git commit / git push / UAC / gsudo，严禁写入上述 2 文件之外的任何本地路径；报告内链接严格保持仓库相对路径 ../../../ 与 ../../）。

写完后在 <repo_root> 根目录只读运行 <python_cmd> -B -X utf8 .agents/skills/qkeymapper-codex-review/scripts/review_helper.py check --batch <batch> --check-latest --strict-meta 与 git --no-optional-locks status --short 核验 0 errors 且零跟踪文件改动（r1 即 04 须 0 warnings；自第 3 轮 06 起若按原协议因本轮真实新 Core P0/P1 合法续审并触发预期轮次预算 WARN，退出码仍为 0，须如实报告警告，严禁为消警改变真实结论），并在 <next_recheck_file> 第 6 节及聊天回复末尾附带可直接复制回传给 Gemini 的 text 纯文本代码块提示词（正文不加多余反引号；若仍为 CHANGES_REQUESTED，按 dot-templates.md 模板 C 标注继续使用 qkeymapper-codex-dot-review 并写明修复后输出发给 Codex Dot 的 r<next_N> 只读复审提示词；若为 PASS / PASS_WITH_P2_P3，严格按 post_review_action 分支执行）。
```

---

## 五、模板 C：Codex Dot 第 6 节及聊天回复末尾回传给 Gemini 的提示词

### 1. 结论为 `CHANGES_REQUESTED`（延续 Dot 通道且保持自动本地修复提交授权）

> 严禁在下方提示词中附加“获准本地提交后”等二次停顿措辞；`git push` 仍严禁。`<next_resp_file>` 为 `03_gemini_response_r1.md`（或 `05`/`07`），`<review_file>` 为 `02_codex_review_r1.md`（或 `04`/`06`）。

```text
请读 out/codex_review/<batch>/<review_file>（继续使用 qkeymapper-codex-dot-review）。本轮对 <base_sha>..<doc_head_sha> 的结论为 CHANGES_REQUESTED（<简述 Core 状态与 P0–P3 发现>）。请逐条核实第 3 节，聚焦修复阻断项并仅本地提交后更新 <next_resp_file> 与 LATEST.md，并输出可直接复制发给 Codex Dot 的 r<N> 只读复审提示词。遵守 post_review_action=<post_action>，严禁 git push。
```

### 2. 结论为 `PASS` / `PASS_WITH_P2_P3`（按 `post_review_action` 终止边界分流）

> 严格遵循 [qkeymapper-codex-review 终止边界表](../../qkeymapper-codex-review/SKILL.md#L53-L61)：`pause_for_user`（默认）与 `fix_only_then_pause` 必须收口暂停；**仅当送审单显式声明 `post_review_action=continue_after_pass` 且与用户指示双重确认一致时**，方可使用下方 2b 写出既定下一项（否则一律回退 2a 暂停，禁止擅自追加未授权下一项；两种分支均严禁 `git push`）。

- **2a. `post_review_action` 为 `pause_for_user`（默认）或 `fix_only_then_pause`（收口暂停）**：

```text
请读 out/codex_review/<batch>/<review_file>。本轮对 <base_sha>..<doc_head_sha> 的结论为 <PASS / PASS_WITH_P2_P3>（<简述 Core 状态与闭环或非阻断延后项>）。请核对第 3 节并确认收口，按 post_review_action=<pause_for_user / fix_only_then_pause> 直接暂停，等待我推送与后续指示，严禁 git push。
```

- **2b. `post_review_action` 为 `continue_after_pass`（仅限送审单与用户指示双重确认时）**：

```text
请读 out/codex_review/<batch>/<review_file>。本轮对 <base_sha>..<doc_head_sha> 的结论为 <PASS / PASS_WITH_P2_P3>（<简述 Core 状态与闭环或非阻断延后项>）。请核对第 3 节并确认收口，按已双重确认的 post_review_action=continue_after_pass 继续执行既定下一项：<明确写明送审单与用户一致授权的下一项>，严禁 git push。
```

### 3. 触发熔断为 `NEEDS_USER_DECISION`（呈报用户三选一裁决，≤ 15 行，与原模板一致）

```text
- 主目标与 Core 状态：<Core 交付物是否已零阻断>
- 当前卡点与边际收益：<简述未决项所属分层 Core/Auxiliary、轮次与低收益/返工风险>
- 请裁决：选项 A（按 PASS_WITH_P2_P3 接受现状收口，剩余项延后/wontfix）；选项 B（移除/剥离引发摩擦的 Auxiliary 文件后仅保留核心交付物收口）；选项 C（指定唯一修复/重构边界再加开 1 轮）。
```
