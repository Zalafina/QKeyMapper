# QKeyMapper Workspace Instructions

Shared repository constitution for **Codex**, **Claude Code** (`CLAUDE.md` imports this file), and **Antigravity** (layered with Antigravity-only guardrails in `GEMINI.md`).

## Core Principles

- **Platform & scope**: Windows-only Qt Widgets + WinAPI C++ (plus Rust/Python MCP sidecar & tooling). Keep edits small and local; reuse existing QKeyMapper architecture; avoid new frameworks or large refactors.
- **Encoding & language**: First-party C++/Qt, Markdown, and scripts use **UTF-8 without BOM** and **LF**; new code comments in English. Plans, confirmations, and summaries in **Chinese**; ask clear questions allowing freeform replies when user decisions are needed.
- **Risk escalation**: Call out any change touching stability, driver behavior, or system API side effects and ask the user before proceeding.

## Skill & Entry Routing

| Scenario | Entry | Key Boundary |
|---|---|---|
| Daily dev, UI, i18n, validation & debugging | [qkeymapper-workflow](.agents/skills/qkeymapper-workflow/SKILL.md) | Primary playbook (manually mirrored to `.claude/skills/qkeymapper-workflow/SKILL.md`); tool/sandbox details under its `references/` |
| Workspace gsudo PID cache status / duration | [qkeymapper-gsudo-cache](.agents/skills/qkeymapper-gsudo-cache/SKILL.md) | Timing never grants new test scope or resumes paused work; dev tools stay non-elevated |
| Local unpushed commit review (Gemini ↔ Codex) | [qkeymapper-codex-review](.agents/skills/qkeymapper-codex-review/SKILL.md) | Artifacts in ignored `out/codex_review/`; Reviewer defaults read-only, honors `post_review_action`, never pushes |
| Local unpushed commit review via Codex Dot (Gemini ↔ Codex Dot) | [qkeymapper-codex-dot-review](.agents/skills/qkeymapper-codex-dot-review/SKILL.md) | Isolated thin wrapper reusing `qkeymapper-codex-review` rules & `review_helper.py` (0 edits to original skill); dynamic `<repo_root>`, defers model to Dot custom instructions, 2-file write allowlist |
| Offline Chinese HTML user manual | [qkeymapper-manual-update](.agents/skills/qkeymapper-manual-update/SKILL.md) | `readme/manual/` maintenance only (`readme/manual/build.py`) |
| Chinese `README.md` release notes (+ EN sync) | [qkeymapper-release-notes](.agents/skills/qkeymapper-release-notes/SKILL.md) | Draft review first; two-stage scoped local commits only after approval |
| English `README_en.md` sync | [qkeymapper-readme-en-sync](.agents/skills/qkeymapper-readme-en-sync/SKILL.md) | Draft review first; supports targeted Build/section sync |
| SDL3 VC SDK upgrade & PE guard | [qkeymapper-sdl3-upgrade](.agents/skills/qkeymapper-sdl3-upgrade/SKILL.md) | Evaluate official releases first; apply via `scripts/update_sdl3.ps1` after approval; prompt for DB sync after upgrade |
| SDL3 community gamepad DB sync | [qkeymapper-sdl3-dbupdate](.agents/skills/qkeymapper-sdl3-dbupdate/SKILL.md) | Sync `mdqinc/SDL_GameControllerDB` Windows supplemental mappings via `scripts/update_sdl3_gamecontrollerdb.ps1` without overriding SDL3 built-ins |
| Cross-session / cross-PC handoff | [handoff/README.md](handoff/README.md) | Read canonical plan first; update progress & handoff card at verified checkpoints |
| Pitfalls, verified patterns & lessons | [project-memory.md](.agents/context/project-memory.md) | Scan module invariants before editing; store QKeyMapper `self-improving-agent` lessons only in `.agents/context/lessons/` + `lessons/MEMORY.md` (never global `memory/`) |

## Non-Negotiable Guardrails

- **Localization & Controls**: Use English `tr(...)` / translatable `.ui` text with runtime refresh. Chinese is primary acceptance language; keep validating EN/JA (escalate disproportionate EN/JA visual tradeoffs with evidence—never treat Chinese priority as an automatic waiver). Present EN/ZH/JA three-row recommendations for review; approval authorizes Agent-run formal TS/QM updates via [reviewed TS/QM workflow](.agents/skills/qkeymapper-workflow/SKILL.md#reviewed-tsqm-update) (preserving LF and placeholders). Dialog buttons use `autoDefault=false` and prefer `NoFocus`/`ClickFocus` unless Tab navigation is specifically needed.
- **Qt Compatibility**: Shared source targets **Qt 6.8.3** and **Qt 5.15.2** (centralize shims in `qkeymapper_qt_compat.h`). Run Qt5 checks for affected version-dependent APIs, styles/layout, serialization, or planned compatibility acceptance. Official Qt 5.15.2 x64 `msvc2019_64` and x86 `msvc2019` `qtmain.lib(qtmain_win.obj)` missing-PDB `LNK4099` is a standing user-approved exception under exact playbook rules (keep raw logs; Qt6 zero-warning gate unchanged).
- **Proportional Validation**: Select the smallest checks proving the intended result from purpose, affected paths/configs, concrete risks, and existing evidence—never by file type or control-flow presence alone. State risk, recommended checks, and omissions; offer `精简／推荐／扩展` only for meaningful tradeoffs. Pre-fix **diagnostic-only observation** defaults to diff/sampling-safety review + one incremental diagnostic build and safe output check or user handoff (no default ordinary Release/static-analysis/Qt5/ASan/maintenance-test sweeps); validate the fix separately.
- **Low-Disruption UI & Privileges**: Capture static UI via `scripts/capture_ui_snapshots.ps1` and inspect autonomously with the host image viewer (no routine Computer Use or user visual checks). Prefer private Windows desktops when sufficient; plans must declare necessary `Default` scenarios (reason, method, impact, duration) or state none; after plan approval announce and run planned tests without reconfirming timing, and seek authorization for new input/foreground scope ([desktop-selection rules](.agents/skills/qkeymapper-workflow/SKILL.md#desktop-selection-and-user-disruption)). Keep edits, Git, builds, analysis, and capture non-elevated; only necessary test startup/close may use authorized gsudo + user UAC—never alter the formal manifest.
- **Evidence & Commit Protocol**: Record commit/diff, build config, tested EXE path, target desktop (if applicable), and logs; distinguish current/reused/unperformed checks and disclose diagnostics. No default whole-source fingerprints, repeated hashes, or JSON receipts (hash only when identity/provenance/deployment/handover needs it). Stop once selected checks pass. State **本地开发检查点** vs **独立提交切点**; never commit or push without explicit user instruction (user-forwarded `CHANGES_REQUESTED` prompts under [qkeymapper-codex-review](.agents/skills/qkeymapper-codex-review/SKILL.md) or [qkeymapper-codex-dot-review](.agents/skills/qkeymapper-codex-dot-review/SKILL.md) authorize scoped local fix commits only—still pause for risk escalation, unresolved reviewer disagreement, or removing/stripping `Auxiliary` files, and never `git push`).
- **Knowledge Graph**: `.understand-anything/knowledge-graph.json` is a `2026-06-24` baseline snapshot (`commit 16f98de1`); verify newer changes and subsystems (MCP, IbInput, diagnostics, Rust sidecar, post-June UI/engine updates) directly against current source.

## Architecture Quick Reference

| Layer | Key Files | Responsibility |
|---|---|---|
| **Entry & Compat** | `QKeyMapper/main.cpp`, `qkeymapper_qt_compat.h` | Startup, DPI/scale init, Qt 5.15.2 / 6.8.3 shims |
| **Main UI** | `QKeyMapper/qkeymapper.cpp`, `qkeymapper.h`, `qkeymapper.ui` | Main window, tray, floating panel, crosshair, window matching, INI persistence |
| **Mapping Engine** | `QKeyMapper/qkeymapper_worker.cpp`, `qkeymapper_worker.h`, `qkeymapper_constants.h` | KB/mouse hooks, gamepad dispatch, burst/lock/long-press/double-click, sequences, Forza, constants |
| **Setup Dialogs** | `qitemsetupdialog.*`, `qmacrolistdialog.*`, `qmappingsequenceedit.*`, `qfloatingbuttonsetupdialog.*`, `qgeneraladvanceddialog.*`, `qcrosshairsetupdialog.*`, `qvbuttonpanel.*`, etc. | Mapping/macro/sequence/floating/advanced/crosshair/gyro/device/ignore/record dialogs |
| **MCP Automation** | `QKeyMapper/automation/*` (`automation.pri`, `qkm_local_listener.*`, `qkm_session_server.*`, `qkm_source_snapshot.*`, `qkm_mapping_changes.*`, `qkm_control_dialog.*`, `qkm_demo_*`) | Local IPC, auth/pairing, read/edit preview/commit/save contracts, MCP dialog & demo host |
| **MCP Sidecar** | `mcp_bridge_rust/` (`tools/build_windows.ps1`), `mcp_bridge/` | Production Rust MCP sidecar (`+crt-static` via `build_windows.ps1`) & Python bridge/acceptance drivers |
| **Input & Drivers** | `interception_worker.*`, `Interception/`, `FakerInput/`, `IbInputSimulator/`, `qkm_ibinput_*`, `RazerDriver/`, `QHotkey/` | Interception, FakerInput, IbInputSimulator, Razer & global hotkey backends |
| **Gamepad & Motion** | `QJoysticks/`, `ViGEm/`, `GamepadMotion/` | SDL2 joystick, ViGEm virtual Xbox/DS4, gyro & touchpad |
| **Diagnostics & Support** | `diagnostics/*`, `QSimpleUpdater/`, `volumecontroller.*`, `singleapp/`, `orderedmap/`, `ahk_utils/` | Out-of-process crash reporter & hang monitor, updater, volume, single-instance, AHK helpers |
| **Build, i18n, Tests & Scripts** | `QKeyMapper.pro`, `translations/*`, `QKeyMapper/tests/*` (7 suites), `scripts/*` (`build_qt6/5.ps1`, `capture_ui_snapshots.ps1`, `run_static_analysis.ps1`, `run_asan_check.ps1`, `test_process.ps1`, `release/*`) | QMake config, EN/ZH/JA TS+QM, first-party test suites & repo scripts |
