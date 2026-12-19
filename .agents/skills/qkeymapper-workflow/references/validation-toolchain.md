# Validation & Diagnostic Toolchain Reference

Operational reference for [qkeymapper-workflow](../SKILL.md). Policy and risk-based selection live in `SKILL.md` and `AGENTS.md`; read only the sections required for your selected checks. Do not store task-specific dimensions, pixel-mask coordinates, diagnostic counts, private INI contents, or session transcripts here—keep detailed task evidence under ignored `out/`.

## Build Targets and Runtime Preparation

Run from the repository root, non-elevated:

```powershell
pwsh -NoProfile -File .\scripts\build_qt6.ps1
pwsh -NoProfile -File .\scripts\build_qt6.ps1 -Diagnostic
pwsh -NoProfile -File .\scripts\build_qt6.ps1 -AddressSanitizer
pwsh -NoProfile -File .\scripts\build_qt6.ps1 -Diagnostic -AddressSanitizer
pwsh -NoProfile -File .\scripts\build_qt5.ps1   # Qt 5.15.2 x64 Release; supports -Jobs and -Clean
```

| Target | Output Directory | Notes |
|---|---|---|
| Qt6 Standard Release | `out/build_qt6/` | Performance baseline; zero errors and zero warnings |
| Qt6 Diagnostic Release | `out/build_qt6_diagnostic/` | Enables `LOGOUT_TOFILE`/`DEBUG_LOGOUT_ON`; writes rotating `log/QKeyMapper.log` under EXE dir |
| Qt6 Standard ASan | `out/build_qt6_asan/` | Memory/lifetime instrumentation; not an ordinary-user performance baseline |
| Qt6 Diagnostic ASan | `out/build_qt6_diagnostic_asan/` | Combined diagnostic + ASan |
| Qt 5.15.2 x64 Release | `out/build_qt5_5152/` | Compatibility build; subject to the standing `qtmain.lib` LNK4099 exception below |

- Scripts discover installed MSVC, Qt, and JOM automatically; use the script-reported EXE rather than inventing ad-hoc compiler commands. Do not reuse or fall back to legacy root build directories.
- JOM performs incremental builds; avoid `-Clean` unless required. Resolve compiler errors at their exact source location, use build-generated `ui_*.h`, and check for source-tree shadow headers when `Ui` members disagree.
- A build-output EXE is not a standalone runnable package. Populate an isolated runtime under an ignored `out/` path (verify new paths with `git check-ignore`) containing the intended EXE, matching Qt/third-party DLLs/resources, and a controlled synthetic test INI. Neither `capture_ui_snapshots.ps1` nor `run_asan_check.ps1` deploys dependencies automatically. Never use the user's personal runtime or INI as a test fixture.
- Keep compiler warnings, linker warnings, static diagnostics, and runtime results as distinct evidence. Inspect native tool exit codes directly rather than trusting parsed warning counts alone.

### Synthetic Test INI Defaults (Non-Blocking)

When launching a non-demo `QKeyMapper` test, UI-capture, or ASan runtime with a synthetic `keymapdata.ini` (especially on a private Windows desktop where modal dialogs are invisible on `Default`), include the following `[General]` baseline unless the test explicitly targets those startup/close prompts themselves (in which case intentionally omit or set `false` and document why):

```ini
[General]
CloseToSystemtray=false
CloseToSystemtray_Decided=true
NotShow_FilterKeysDisabled=true
NotShow_VersionUnmatched=true
StartupAutoMonitoring=false
StartupMinimized=false
```

- `NotShow_FilterKeysDisabled=true` suppresses the blocking startup FilterKeys warning (`QKeyMapper::checkFilterKeysEnabled`) when Windows FilterKeys is disabled on the host.
- `NotShow_VersionUnmatched=true` suppresses the blocking startup Qt5-on-64-bit-Win10+ warning (`QKeyMapper::checkOSVersionMatched`).
- `CloseToSystemtray=false` + `CloseToSystemtray_Decided=true` suppresses the blocking first-close tray prompt (`QKeyMapper::isCloseToSystemtray`) so `Close-QkmTestProcess` exits cleanly.
- Keep `StartupAutoMonitoring=false`, `StartupMinimized=false`, and profile `AutoStartMappingChecked=0` unless the scenario specifically exercises auto-monitoring or auto-start.

### Standing Exception: Qt5 `qtmain.lib` Missing-PDB LNK4099

User-approved continuing exception; accept **only** when all three conditions hold simultaneously:

1. The linked library comes from the official Qt 5.15.2 x64 `msvc2019_64` or x86 `msvc2019` kit.
2. The diagnostic identifies `qtmain.lib(qtmain_win.obj) : warning LNK4099`.
3. The cause is a missing vendor PDB (object linked without debug info). Localized linker wording may vary, but kit/library provenance and cause must match; code or basename alone is insufficient.

- **Provenance**: Originally verified on `msvc2019_64` and extended by the user on `2026-10-16` to `msvc2019` x86 after Release validation confirmed identical `qtmain.lib(qtmain_win.obj)` missing-PDB diagnostics and library paths in `Makefile.Release`.
- **Reporting**: Keep every occurrence intact in raw logs. When the Qt5 build otherwise passes, report `"Qt5.15.2 兼容构建通过"` without repetitive routine reminders; if warning counts or full diagnostics are requested, disclose the exact occurrence and accepted status—never claim literal zero warnings.
- **Boundaries**: Other libraries, objects, causes, or Qt versions are excluded. Do not add `/IGNORE:4099`, filter logs, modify build scripts, or rewrite historical results. Qt6 retains strict zero errors and zero warnings.

## Permissions and Test-Process Ownership

- Keep source/doc edits, Git, builds, static analysis, and screenshot capture non-elevated. Only necessary test startup/close (driver privileges or formal administrator manifest) may use already-authorized `-UseGsudo` (with user-confirmed UAC) or the managed workspace controller via [qkeymapper-gsudo-cache](../../qkeymapper-gsudo-cache/SKILL.md).
- Reuse `scripts/test_process.ps1` instead of process-name lookups or custom wrappers:
  - `Start-QkmTestProcess` returns PID, absolute EXE path, start ticks, and elevation mode.
  - `Close-QkmTestProcess` verifies process identity and requests graceful shutdown. Identity mismatch or unclosed process is a reported failure; never force-kill another/user instance or treat a missing/null exit code as clean exit.
- Preserve the formal executable and source manifest. A temporary `asInvoker` copy is strictly limited to isolated UI checks without starting mapping or exercising drivers; document that boundary explicitly.

## Desktop Selection and User Disruption

A **private desktop** is a Windows desktop object (`WinSta0\<name>`) where real Qt windows hold real HWNDs and render without appearing on the user's `Default` desktop or taskbar. It is **not** Qt offscreen rendering, a hidden window, or a Windows Task View desktop. Never alter style, DPI, or product behavior merely to run in the background.

| Intended Evidence | Recommended Execution |
|---|---|
| Fonts, layout, geometry, clipping, programmatic scale changes, creation/destruction, return values | Real windows on an available private desktop + `PrintWindow` + state checks + image inspection |
| Real mouse/keyboard input, foreground focus, user-desktop taskbar/tray, occlusion, z-order | Necessary planned scenarios on `Default` desktop |
| Physical cross-monitor dragging and real focus/DPI recovery | `Default` desktop (programmatic positioning checks run separately in isolation) |
| Private desktop unavailable or capture cannot prove target behavior | Explain the concrete limitation and necessity of `Default`; never elevate or loosen sandbox settings as a workaround |

- Modal dialogs, menus, ComboBox popups, and native file dialogs do **not** require `Default` solely due to their widget type. Programmatic/UIAutomation actions prove observed state transitions, not physical mouse/keyboard behavior.
- Note that `scripts/capture_ui_snapshots.ps1` attempts `SetForegroundWindow` before capture; running it with `-PrintWindow` on `Default` can still steal focus and is not silent. `CreateNoWindow` does not stop a GUI app from creating visible windows.

### Desktop Identity and Evidence Boundaries

- Record tested PID, absolute EXE path, target window's actual desktop, operation/capture methods, and coverage limits.
- Verify target desktop via `GetWindowThreadProcessId` → `GetThreadDesktop` → `GetUserObjectInformation(UOI_NAME)`. Runner thread desktop and `OpenInputDesktop` provide comparison context only. An unqueried or inaccessible desktop must be reported as `"unverified"`, never assumed from `config.toml`, launcher flags, absent console windows, `SetForegroundWindow`, or a saved PNG.
- Inspect the captured image itself: `PrintWindow` can return success with a black/blank frame, and screen capture can include overlapping windows. Report private-desktop presentation checks separately from real user-desktop interaction, and never retroactively assign desktop identity to historical runs.

### Private Capture Helper Startup

Read this section before the first private-desktop capture (including after switching PCs). Target and screenshot helper are separate processes: launching the Qt target on a private desktop does **not** place a subsequent PowerShell/WinForms helper there.

**Critical pitfall**: Do **not** dynamically attach `lpDesktop` to Python's `subprocess.STARTUPINFO` and assume Windows receives it. Verified on CPython 3.11.9 (`2026-11-01`): the dynamic attribute succeeds silently in Python but is ignored by the Win32 launch path, leaving the child on `Default`. Use a native `STARTUPINFO.lpDesktop` launcher—such as the already-installed `pywin32` `win32process.STARTUPINFO` + `CreateProcess`—without installing global packages, elevating capture, changing sandbox settings, or switching the input desktop:

```python
import subprocess
import win32con, win32event, win32process

command = [
    "powershell.exe", "-NoProfile", "-NonInteractive", "-WindowStyle", "Hidden",
    "-ExecutionPolicy", "Bypass", "-File", str(root / "scripts/capture_ui_snapshots.ps1"),
    "-ProcessId", str(scene["pid"]), "-WindowHandle", str(scene["hwnd"]),
    "-PrintWindow", "-Label", f"private_{scene['pid']}_{scene['index']}",
]
startup = win32process.STARTUPINFO()
startup.lpDesktop = "WinSta0\\" + scene["desktop"]
process, thread, helper_pid, _ = win32process.CreateProcess(
    None, subprocess.list2cmdline(command), None, None, False,
    win32con.CREATE_NO_WINDOW, None, str(root), startup,
)
thread.Close()
try:
    assert win32event.WaitForSingleObject(process, 15000) == win32con.WAIT_OBJECT_0
    assert win32process.GetExitCodeProcess(process) == 0
finally:
    process.Close()  # Closing the handle does not terminate a timed-out process.
```

- Keep the owned private desktop alive until the helper exits. Verify both helper thread desktop (`GetThreadDesktop(GetCurrentThreadId())`) and target window desktop/PID before capturing.
- Retain the capture script's HWND-to-PID ownership guard. If a cross-desktop lookup returns zero or fails, check the helper's actual desktop and whether the HWND exists—never strip the guard, assume a crash, or silently fall back to `Default`.
- On startup/capture failure, record the failure, stop waiting for acknowledgement, and gracefully close only owned test instances before retrying under a corrected launch condition.

## Screenshot Capture and Visual Comparison

```powershell
# Launch isolated runtime and capture (output: test_snapshots/snapshot_<Label>.png)
pwsh -NoProfile -File .\scripts\capture_ui_snapshots.ps1 -ExecutablePath .\out\ui_validation\runtime\QKeyMapper.exe -PrintWindow -Label ui_check

# Attach to an already-verified running PID (leaves process running; cannot combine with launch flags)
pwsh -NoProfile -File .\scripts\capture_ui_snapshots.ps1 -ProcessId $testPid -PrintWindow -Label ui_attached
```

- Labels must be valid filename components; archive/preserve prior snapshots before reusing a label. `-WindowHandle` must belong to the specified `-ProcessId`. Add `-UseGsudo` only when necessary and authorized. `-Arguments` validates startup scenarios only, not live runtime actions.
- Use `-PrintWindow` consistently across before/after comparisons (default screen-copy behaves differently under occlusion). Inspect images autonomously with the host's image-viewing tool.
- Match language, theme, INI, client size, OS DPI, populated data, and page-visit history before comparing. Start with Chinese and affected states; expand languages/themes only when touched text/fonts/layout/theme logic affects them.
- Distinguish Qt logical client geometry from physical PNG dimensions (which can include native title bars/borders) and `QT_SCALE_FACTOR` simulations from genuine OS DPI. Do not force one language's nominal width onto another.
- Keep raw images and original diffs; justify every dynamic comparison mask (e.g. live process list or expected dirty dot), and never mask static text, spacing, or geometry regressions.

## State Transitions and Layout Diagnostics

- Confirm the intended Qt signal/state/log effect actually occurred after layout settles—neither a UIAutomation call nor a fixed sleep proves a settled transition. Use bounded observation and report timeouts.
- Focused layout measurements to collect before choosing a fix:
  - Requested vs. actual client size, window state, scale/DPI values;
  - `minimumSize`, `maximumSize`, `sizeHint`/`minimumSizeHint`, `QSizePolicy`, font metrics, actual control geometry;
  - Layout margins, spacing, spacers, hidden-page constraints/visit state;
  - Child visibility/intersection against **every ancestor** (not only immediate parent);
  - Actual table vertical row heights, header/column geometry, viewport, and scrollbars.
- Exclude or redact private mapping text, device identities, and personal window titles from any shared/durable diagnostic excerpts.

## Static Analysis and Memory Safety (ASan)

### Clang-Tidy / Clazy (`scripts/run_static_analysis.ps1`)

```powershell
pwsh -NoProfile -File .\scripts\run_static_analysis.ps1 -Files QKeyMapper\qkeymapper.cpp -BuildDirectory .\out\build_qt6
```

- Pass `-Diagnostic` and `.\out\build_qt6_diagnostic` only when the diagnostic configuration is affected.
- Match compile flags and generated headers to the tested build. Require native exit 0 and 0 project diagnostics in `out/static-analysis/summary.txt`; retain raw `summary.txt`, `clang-tidy.txt`, and `clazy.txt` (preserve before reruns overwrite them). Tool or compiler crashes are never a pass.
- For an explicitly user-authorized incremental gate, preserve the baseline version, full inventory, and diff; compare diagnostic identity (file, rule, message), code context, and multiplicity across shifted lines—equal totals do not prove zero new diagnostics. Always report the strict script's actual exit status and remaining diagnostics separately alongside incremental results; never suppress remaining diagnostics, reinterpret strict failure as an all-project strict pass, or carry a task-scoped incremental exception into future tasks.

### AddressSanitizer (`scripts/run_asan_check.ps1`)

```powershell
pwsh -NoProfile -File .\scripts\run_asan_check.ps1 -ExecutablePath .\out\ui_validation\runtime\QKeyMapper.exe
```

- Must point to an actually ASan-instrumented runtime prepared from `out/build_qt6_asan/` (or `out/build_qt6_diagnostic_asan/`); the script verifies the runtime marker and rejects ordinary Release fallbacks.
- Each run writes to a unique `out/asan/<GUID>/` directory. Verify instrumented execution, graceful exit 0, zero violation reports, and explicitly name exercised vs. unperformed scenarios (startup/close smoke does not cover scale transitions, dynamic widgets, or active mapping).
