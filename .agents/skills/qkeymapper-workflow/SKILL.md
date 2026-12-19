---
name: qkeymapper-workflow
description: QKeyMapper playbook for planning, implementation, debugging, localization, and risk-based validation. Use for QKeyMapper dialog UI, floating buttons, key mapping/Forza logic, INI serialization, MCP automation/Rust sidecar, IbInputSimulator, diagnostics, and Qt5/Qt6 compatibility fixes.
---

# QKeyMapper Workflow

Use this playbook for repository development in QKeyMapper. Keep scope narrow, reuse existing architecture, consult [project-memory.md](../../../.agents/context/project-memory.md) before editing high-risk modules, and validate the smallest slice that proves the change.

Detailed command syntax, runtime preparation, desktop-identity checks, and diagnostic pitfalls live in [validation-toolchain.md](../../../.agents/skills/qkeymapper-workflow/references/validation-toolchain.md) and [headless-sandbox-diagnosis.md](../../../.agents/skills/qkeymapper-workflow/references/headless-sandbox-diagnosis.md).

## Start here

1. Anchor on the user-visible behavior, failing command, or touched file; scan [project-memory.md](../../../.agents/context/project-memory.md) for matching module invariants.
2. Step to the nearest owning function, class, or dialog; check same-module patterns before broad search.
3. Trace affected callers and contracts; keep edits small and reversible without refactoring adjacent code or adding speculative abstractions.
4. Before editing any file, identify a unique anchor for the exact snippet; if the file has repeated similar blocks, do not patch until the target is uniquely disambiguated by nearby literal text or line context. For broad mechanical renames on large files (such as `qkeymapper.cpp`), use `git apply --check` and verify line counts and diff size.

## Core files & modules

- Main & engine: `QKeyMapper/qkeymapper.cpp/.h/.ui`, `QKeyMapper/qkeymapper_worker.cpp/.h`, `QKeyMapper/qkeymapper_constants.h`, `QKeyMapper/qkeymapper_qt_compat.h`, `QKeyMapper/QKeyMapper.pro`
- Dialogs: `qitemsetupdialog.*`, `qfloatingbuttonsetupdialog.*`, `qmacrolistdialog.*`, `qmappingsequenceedit.*`, `qgeneraladvanceddialog.*`, `qcrosshairsetupdialog.*`
- MCP & sidecar: `QKeyMapper/automation/*`, `mcp_bridge_rust/` (`tools/build_windows.ps1`), `mcp_bridge/`
- Input & diagnostics: `interception_worker.*`, `qkm_ibinput_*`, `IbInputSimulator/`, `FakerInput/`, `QKeyMapper/diagnostics/*`
- Verification & scripts: `QKeyMapper/tests/*` (7 first-party suites), `scripts/*`

## Module guidelines

- **Dialog / UI**: Review affected load/apply/save/restore contracts and change only necessary paths; check for source-tree `ui_*.h` shadow files if generated `Ui` members disagree.
- **Dialog focus / buttons**: Set `autoDefault=false` for ordinary buttons in `.ui` or code unless a default action is intentional. Follow the owning window's convention; prefer `NoFocus` for buttons/check boxes and `ClickFocus` for controls needing selection, editing, or copying. Do not enable Tab navigation without a specific need (the General Advanced MCP entry and MCP dialog follow this convention, not blanket `NoFocus`). Retain standard keyboard actions after intentional focus; do not add broad key interception.
- **Floating Button**: Treat constants, worker state, dialog load/apply, runtime visuals, and save/restore as one pipeline; watch resize loops; validate the smallest slice.
- **Forza / runtime mapping**: Keep legacy and new syntax on the same runtime path; verify press/release ordering and per-player state transitions; add `DEBUG_LOGOUT_ON` only at the exact transition point.
- **Serialization / settings**: Keep `keymapdata.ini`, `Save Setting`, load/apply/save/recover paths, and shared `QSettings` pending-cache error recovery in sync.
- **MCP Automation & Rust Sidecar**: Keep GUI and MCP on one shared business entry with explicit preview/commit/save separation. Always build deployment-slot Rust sidecar (`QKeyMapper/build/mcp_bridge/.../qkeymapper-mcp-rust.exe`) via `mcp_bridge_rust/tools/build_windows.ps1` (`+crt-static`); never copy a bare `cargo build --release` dynamic-CRT binary into the deployment slot.
- **IbInputSimulator & Input Drivers**: Keep component/preview probes distinct from real driver, hardware-input, and release evidence.
- **Qt version compatibility**: Code must compile on both **Qt 6.8.3** and **Qt 5.15.2** from one source tree. Centralize version shims in `qkeymapper_qt_compat.h` instead of scattering `#if QT_VERSION`; explicitly `#include "qkeymapper_qt_compat.h"` in each `.cpp` using `QKeyMapperQtCompat` (do not assume transitive inclusion through `qkeymapper.h`).
- **Agent docs / skills**: After modifying workflow docs, skills, or `.agents/context/`, verify relative links, UTF-8/LF cleanliness (`git diff --check`), 1:1 `lessons/MEMORY.md` coverage, and byte-parity between `.agents/` and `.claude/` `qkeymapper-workflow/SKILL.md` (`git diff --no-index`).

## Autonomous quality gates & validation

Select checks from **task purpose, affected paths/configurations, concrete failure risks, and existing evidence**—never by file extension, control-flow statements, changed-line count, or stage labels alone. Ask what each check proves; autonomously execute selected checks without delegating routine builds to the user. Use ordinary Release for user-performance conclusions. State risk, recommended checks, and important omissions; offer `精简／推荐／扩展` with cost/coverage tradeoffs only when a meaningful choice exists.

| Purpose / Impact | Suggested Starting Point (Tailor to Task) |
|---|---|
| Documentation, comments, workflow rules | Diff (`git diff --check`), command/link/mirror consistency; no product build |
| Diagnostic-only log collection / observation | Diff & sampling-safety review; one incremental requested diagnostic build; safe output check or user reproduction handoff |
| Local, low-risk fix | Focused test/probe or affected runtime path proving trigger, fix, and direct boundaries; build relevant config when needed; inspect affected visual area |
| State, persistence, shared mechanism, cross-module logic | Trace affected callers/contracts; cover relevant transition/failure/cancel/restart/lifecycle cases; add targeted static analysis or ASan when it contributes concrete evidence |
| Important integration or release acceptance | Assess cross-module interactions, Qt5 compatibility, and unverified risks explicitly; agree configurations and coverage for this milestone (full gates are an option, not an automatic stage checklist) |

- Prefer existing tests, probes, and capture tools. For behavioral fixes, if none proves the result, add the smallest reproduction/assertion—do not fall back to static-only proof of runtime behavior or build elaborate mocks/permanent test projects for simple fixes.
- Follow shared callers to scope coverage; unrelated modules and complete language/theme matrices are not default coverage.
- Complete a coherent edit before verification. Stop once selected checks pass; re-run only checks whose effective inputs or covered behavior changed, or when failures/unresolved risks justify more. Reuse unchanged-input results with their original version and coverage; never label historical results as current execution.
- Investigate failures at their cause without expanding into unrelated test-infrastructure repair unless explained. Duration informs estimates, never permission to skip necessary checks.

### Log collection before a fix

- Applies strictly to diagnostic-only logging/observation leaving product decisions, native-call parameters/order, input handling, persistence, and ownership unchanged. Review diff, diagnostic guards, sampling side effects, callback lifetime, sensitive fields, and log frequency.
- Build only the requested diagnostic target incrementally (Qt6 zero warnings; accepted Qt5 exception unchanged). Check output via an existing safe entry when convenient, otherwise hand off the build and reproduction steps to the user; agent reproduction is not a delivery prerequisite. Mark unobserved log emission and the defect itself as pending.
- Do not default to ordinary Release, strict Clang-Tidy/Clazy, Qt5, ASan, maintained-test sweeps, new test projects, or source/binary identity proofs. If instrumentation adds threads, changes synchronization/ownership, alters focus/input, or introduces a concrete safety risk, explain the risk and add the smallest relevant check. Validate the later fix separately.

### 1. Build validation (`scripts/build_qt6.ps1`, `scripts/build_qt5.ps1`)

- Standard Qt6 Release: `pwsh -NoProfile -File .\scripts\build_qt6.ps1` (`out/build_qt6/`). Require native exit 0 and 0 errors/warnings when selected.
- Variants: `-Diagnostic` (`out/build_qt6_diagnostic/`), `-AddressSanitizer` (`out/build_qt6_asan/`), `-Diagnostic -AddressSanitizer` (`out/build_qt6_diagnostic_asan/`).
- Qt5 compatibility: `pwsh -NoProfile -File .\scripts\build_qt5.ps1` (`out/build_qt5_5152/`; supports `-Jobs`, `-Clean`). Select for affected version-dependent APIs, styles/layout, serialization differences, or planned compatibility acceptance.
- Keep all validation build trees under ignored `out/`; do not reuse legacy root build trees or default to `-Clean`.

#### Accepted Qt5 vendor linker warning

- Standing user-authorized exception: accept `LNK4099` **only** when all three hold: (1) official Qt 5.15.2 x64 `msvc2019_64` or x86 `msvc2019` kit, (2) diagnostic identifies `qtmain.lib(qtmain_win.obj) : warning LNK4099`, (3) cause is a missing vendor PDB (object linked without debug info). Confirm kit/library provenance; code or filename alone is insufficient.
- Keep raw logs unchanged; say `"Qt5.15.2 兼容构建通过"` in routine summaries (disclose exact occurrences when asked for counts/details; never claim literal zero warnings). Never add `/IGNORE:4099`, filter logs, alter build scripts, or waive other warnings/Qt6 zero-warning gates. Provenance details: [validation-toolchain.md](../../../.agents/skills/qkeymapper-workflow/references/validation-toolchain.md#standing-exception-qt5-qtmainlib-missing-pdb-lnk4099).

### 2. Visual inspection (`scripts/capture_ui_snapshots.ps1`)

- Launch isolated runtime (`-ExecutablePath <out-runtime>\QKeyMapper.exe -PrintWindow -Label <name>`) or attach to a verified PID (`-ProcessId $testPid -PrintWindow -Label <name>`; leaves process running, never combine with launch flags). Inspect PNGs autonomously with the host image viewer for alignment, padding, clipping, and visibility.
- Start with Chinese and affected states/regions; expand languages/themes only when touched text/fonts/layout/theme mechanisms affect them. Match language, theme, INI, client size, OS DPI, capture method, and page-visit history before comparing.

#### Desktop selection and user disruption

- **Before the first private-desktop capture**, read [Private capture helper startup](../../../.agents/skills/qkeymapper-workflow/references/validation-toolchain.md#private-capture-helper-startup). Launch the capture helper on the target's actual desktop via native `STARTUPINFO.lpDesktop` (never dynamically attaching `lpDesktop` to Python `subprocess.STARTUPINFO`), verify both desktops, and retain the HWND-to-PID ownership guard.
- Prefer real windows on an available private Windows desktop with `PrintWindow` when sufficient (fonts, layout, geometry, clipping, programmatic scaling, lifecycle, return values). Use `Default` for necessary real mouse/keyboard, foreground focus, user taskbar/tray, occlusion/z-order, and physical cross-monitor dragging/DPI recovery. Modal dialogs, menus, ComboBox popups, and native file dialogs do not require `Default` solely by type.
- Plans must list every necessary `Default` scenario, reason, capture/input method, visible/focus/input impact, and estimated duration—or explicitly state none. Note `capture_ui_snapshots.ps1` calls `SetForegroundWindow`, so `-PrintWindow` on `Default` can affect focus.
- After plan approval, announce and execute planned tests (including short planned real input) without reconfirming timing; batch visible tests to minimize disruption. Disclose added `Default` scenarios first; obtain user authorization for any new input/foreground scope. Release held keys/buttons and gracefully close only self-started instances.
- Record target PID/EXE, target window's actual desktop (verified via Win32 thread desktop, else `"unverified"`), capture/operation methods, and coverage limits. Report private-desktop checks separately from real user-desktop interaction. Full mechanics: [validation-toolchain.md](../../../.agents/skills/qkeymapper-workflow/references/validation-toolchain.md#desktop-selection-and-user-disruption).

### 3. Static analysis (`scripts/run_static_analysis.ps1`)

- Select strict Clang-Tidy/Clazy only for concrete risks (ownership/lifetime, unsafe data access, error contracts) and restrict to affected translation units/configurations (e.g. `pwsh -NoProfile -File .\scripts\run_static_analysis.ps1 -Files QKeyMapper\qkeymapper.cpp -BuildDirectory .\out\build_qt6`). Require native exit 0 and 0 project diagnostics in `out/static-analysis/summary.txt`. Full inventory includes maintained first-party helpers/tests.
- Any user-authorized incremental gate must preserve a versioned baseline, compare diagnostic identity/context/multiplicity across shifted lines, report the strict script's actual exit status and remaining diagnostics separately, and stay strictly scoped to the authorized task (see [validation-toolchain.md](../../../.agents/skills/qkeymapper-workflow/references/validation-toolchain.md#clang-tidy--clazy-scriptsrun_static_analysisps1)).

### 4. Memory safety (`scripts/run_asan_check.ps1`)

- Select targeted ASan for memory/lifetime risks or planned acceptance. Run against an actually ASan-instrumented runtime prepared from `out/build_qt6_asan/` via `-ExecutablePath` (never substitute ordinary Release). Verify instrumented execution, graceful exit 0, zero violations, and distinguish exercised vs. unperformed scenarios.

### 5. Layered gate protocol & evidence

- Stage completion alone does not trigger full gates. A selected **full gate** covers ordinary & diagnostic Release, Qt5 compatibility, full first-party Clang-Tidy/Clazy, actual ASan, and relevant visual/interaction acceptance; obtain approval before reducing agreed coverage.
- Operational checklist:
  1. Stage test EXE/INI/logs under ignored `out/`; use explicit EXE paths/PIDs and reuse `scripts/test_process.ps1` (never force-kill another/user instance). Synthetic non-demo `keymapdata.ini` fixtures should default to `NotShow_FilterKeysDisabled=true`, `NotShow_VersionUnmatched=true`, `CloseToSystemtray=false`, and `CloseToSystemtray_Decided=true` unless explicitly testing those startup/close prompts (see [validation-toolchain.md](../../../.agents/skills/qkeymapper-workflow/references/validation-toolchain.md#synthetic-test-ini-defaults-non-blocking)).
  2. Keep edits, Git, builds, analysis, and capture non-elevated; only necessary test startup/close uses already-authorized `-UseGsudo` or [qkeymapper-gsudo-cache](../../../.agents/skills/qkeymapper-gsudo-cache/SKILL.md). Preserve formal manifests (temporary `asInvoker` copies are UI-only and never prove driver/admin behavior).
  3. Separate startup arguments from live actions; verify state changes after layout settles rather than fixed sleeps. For layout faults, inspect requested/actual sizes, constraints, hidden pages, and clipping against every ancestor.
  4. Keep raw snapshots/logs/diffs; redact private config, mapping text, device names, and window titles from durable examples.
  5. Routine evidence: source commit/relevant diff, configuration, actual EXE path, checks/results, and necessary logs/PNGs. Hash artifacts only when binary confusion, cross-machine handover, provenance, or reuse identity requires it; no default whole-source fingerprints, JSON receipts, or duplicate manifests. Update progress docs only when relevant.

Full commands & diagnostic procedures: [validation-toolchain.md](../../../.agents/skills/qkeymapper-workflow/references/validation-toolchain.md).

## Advanced diagnostic sandbox (Opt-in Level 2)

- Default to **Level 1** lightweight analysis; never spin up heavy custom build sandboxes for ordinary bugs.
- When an issue hits deep internal mechanisms (Qt shared cache, Win32 hook/message races, driver I/O) or resists standard debugging, ask explicitly first:
  `"是否需要让 Agent 自主搭建完整诊断工作流来解析定位复杂问题根因？"`
- Only after explicit approval, follow [headless-sandbox-diagnosis.md](../../../.agents/skills/qkeymapper-workflow/references/headless-sandbox-diagnosis.md).

## Style & line endings

- Keep scope narrow; reuse existing architecture; new comments in English.
- Keep first-party Qt/C++, Markdown, and script files UTF-8 without BOM with LF line endings. Before committing, verify working-tree line endings with `git ls-files --eol` (`core.autocrlf=input` can hide working-tree CRLF from `git diff`). Do not normalize third-party or unrelated files.

## UI language priority and localization

- **Chinese** is the primary UI acceptance language; verify it first and protect Default/100% presentation. Continue maintaining and validating affected English and Japanese paths.
- Fix minor EN/JA visual defects normally when a small, low-risk change suffices. If Chinese is correct and an EN/JA minor visual defect requires disproportionate stability/performance/architecture cost, present screenshots, conditions, impact, proposed fix, and tradeoffs so the user decides (never treat Chinese priority as advance waiver, and never waive defects hurting comprehension, visibility, or functionality). Record accepted exceptions with exact scope; never claim all three languages fully passed.

### Translation strings

- Use English source literals in `tr(...)` (owning class or explicit context; never hardcoded language-index branching). `.ui` display text must be translatable or refreshed via runtime `tr(...)`.
- Refresh dynamic text on runtime language switch while preserving business state. Protocol keys/error codes, object names, paths, and user data are not translation sources. A language-index test without an installed `QTranslator` does not prove localization.
- Present new/modified strings as a three-row table: `| English | <original> |` / `| 中文 | <translation> |` / `| 日本語 | <translation> |`.

### Reviewed TS/QM update

1. Present the English source and recommended Chinese/Japanese translations in the three-row table above, noting owning context, placeholders, and intended line breaks. Wait for user approval before editing formal TS/QM. Approval authorizes the Agent to complete that scoped resource update without asking the user to run Linguist/lupdate/lrelease manually or re-requesting edit permission; re-submit if wording materially changes.
2. Preserve existing work and record the pre-update resource diff. Run the supported Qt kit's `lupdate-pro QKeyMapper.pro` from `QKeyMapper/` with MSVC environment available (configure Qt `PATH` before `vcvars`, never overwrite compiler `PATH` with a pre-expanded cmd variable). Inspect native exit code and diagnostics. **Standing user-approved exception (`2026-10-30`)**: ignore the known `Unknown module(s) in QT: winextras` diagnostic from `lupdate-pro QKeyMapper.pro` when extraction exits 0 and intended context/source entries exist (keep raw log and complete all normal checks; does not apply to `qmake`, product builds, missing texts, or nonzero exits).
3. Review extraction by context/source/comment and apply only approved entries. Keep unrelated/obsolete entries intact; avoid global cleanup flags or unrelated location/reordering churn. Preserve UTF-8 without BOM, LF, Qt placeholders, and XML escaping; leave no approved entry unfinished.
4. For multiline text, use actual LF breaks inside TS `<source>` and `<translation>` (C++ `\n` becomes a real LF; never literal `\n`, HTML `<br>`, or draft markers). Check intended line-break positions and placeholder multiplicity:

   ```xml
   <source>Selected pairing: %1
   Pair ID: %2</source>
   <translation>选定配对：%1
   配对ID：%2</translation>
   ```

5. Fill reviewed EN/ZH/JA translations and run compatible `lrelease` for all three formal TS files to regenerate QM. Verify XML validity, context/source/comment, placeholders, line breaks, completed entries, and unchanged existing translations; look up each approved entry's translated text from the generated QM via `QTranslator` or a Linguist round-trip and compare against TS (`lrelease` exit 0 or merely loading a QM without checking translated entries does not prove the updated text is active). Apply proportional UI checks to affected pages and runtime language refresh (Chinese first, then EN/JA); a pure resource edit requires no product build or `Default` desktop interaction.
6. Report scoped resource changes and checks with the code change. For multiline entries, point to updated TS fragments and observed rendering for user confirmation (distinguish Agent actual-window checks from user Linguist review).

## Continuous improvement & workspace memory

The repository `.agents/context/` directory is the **sole persistence location** for QKeyMapper-specific experience across Codex, Claude Code, and Antigravity (do not write to any global `self-improving-agent/memory/` directory or depend on an external `apb` CLI).

1. Read [project-memory.md](../../../.agents/context/project-memory.md) before editing high-risk modules or recording a new lesson.
2. Add a new atomic card in `.agents/context/lessons/` (and index it in `.agents/context/lessons/MEMORY.md`) **only** when new, verified, reusable knowledge appears. Routine task completion, single corrections, or failed commands do not mandate a memory update.
3. Keep workflow policy in this playbook (and tool procedures in its `references/`) instead of duplicating policy as a lesson. Whenever this playbook changes, manually mirror it byte-for-byte to `.claude/skills/qkeymapper-workflow/SKILL.md` and verify byte parity (`git diff --no-index`).
