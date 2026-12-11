# QKeyMapper Shared Project Memory

Shared durable-knowledge hub for **Codex**, **Claude Code**, and **Antigravity**. Use this file before modifying QKeyMapper code so past pitfalls are caught at design time rather than rediscovered during debugging.

## How to Use

1. **Before editing a module**, scan the matching section in **High-Frequency Invariants** below.
2. When a trigger matches your task, open the linked atomic card or browse the 6-domain index in [lessons/MEMORY.md](lessons/MEMORY.md).
3. Treat every memory entry as verified project experience, **not** a substitute for inspecting the current source tree; confirm an invariant still applies before relying on it.
4. Detailed validation/sandbox procedures belong in the workflow skill references ([validation-toolchain.md](../skills/qkeymapper-workflow/references/validation-toolchain.md), [headless-sandbox-diagnosis.md](../skills/qkeymapper-workflow/references/headless-sandbox-diagnosis.md)), not here.

---

## High-Frequency Invariants (按改动模块触发速查)

### UI 布局、控件交互与高 DPI

- **无布局对话框与缩放基线**：系统 DPI 变化触发的 resize 不得污染用户尺寸基线；Qt 6.8.3 `QWidget::setFixedSize()` 在最小/最大约束未变时会早退，跨 DPI 后需先测再显式恢复（[qt-dpi-window-recovery.md](lessons/qt-dpi-window-recovery.md)、[qt-no-layout-resize-pattern.md](lessons/qt-no-layout-resize-pattern.md)）。
- **多列 GroupBox 与 Promoted 复合控件**：嵌入式自定义控件内部布局必须 `setContentsMargins(0,0,0,0)` 并锁定标准高度；并列 GroupBox 须全员配底部垂直弹簧，防止 Y 坐标错位（[qt-designer-promoted-widget-and-grid-spacer-pattern.md](lessons/qt-designer-promoted-widget-and-grid-spacer-pattern.md)）。
- **Qt6 `QTabBar::setTabVisible` 缺陷**：Qt6 隐藏 Tab 会算错滚动按钮布局，需改用 `removeTab`/`insertTab` 方案（[qt-tabbar-settabvisible-bug.md](lessons/qt-tabbar-settabvisible-bug.md)）。
- **顶层无 parent 控件生命周期与显示前刷新**：手动 `new` 的顶层 `Qt::Tool` / `QLabel` 必须在析构函数显式 `delete`；在“先刷新显示数据 → 再 `show()`”的准备函数（如 `updateDragCoordinateLabel()`）中不要用 `!isVisible()` 阻断数据刷新，但轮询重定位类方法（如 `QVButtonPanel::updatePositionIfWindowRef()`）在隐藏态早退是有意且必要的（[qt-toplevel-widget-cleanup-and-update.md](lessons/qt-toplevel-widget-cleanup-and-update.md)）。
- **右键菜单与表头切换陷阱**：`QMenu::exec()` 取消时返回 `Q_NULLPTR`，必须先判空再与条件创建的 `QAction*` 比较；`QTableWidget` 菜单阻塞期间后台刷新会使 `QTableWidgetItem*` 悬空；表头点击切换 `QMenu` 须用 `sectionPressed` 而非 `sectionClicked`（[qmenu-null-action-comparison-pitfall.md](lessons/qmenu-null-action-comparison-pitfall.md)、[qtablewidget-context-menu-stale-pointer.md](lessons/qtablewidget-context-menu-stale-pointer.md)、[sectionpressed-vs-sectionclicked-qmenu-toggle.md](lessons/sectionpressed-vs-sectionclicked-qmenu-toggle.md)）。
- **表格重建保选区与悬浮按钮提示**：重建表格须屏蔽信号、按数据行数守卫并恢复可见焦点；已核实 `FloatingButtonWidget` 在其组合标志/样式下 `QEvent::ToolTip` 不触发（Qt 内部成因未定），须在 `enterEvent` 手动调 `QToolTip::showText()` 显示，并在 `leaveEvent`/`hideEvent` 调 `QToolTip::hideText()` 收起（[mapping-table-selection-preservation-pattern.md](lessons/mapping-table-selection-preservation-pattern.md)、[floatingbutton-tooltip-manual-qttooltip.md](lessons/floatingbutton-tooltip-manual-qttooltip.md)）。

### Qt 5.15.2 / Qt 6.8.3 兼容与 C++ 陷阱

- **统一兼容层与 Qt5 `.ui` 枚举**：跨版本差异（`makeQStringList`、`UiScaleTabOption`、`setIniCodecUtf8` 等）集中放于 `qkeymapper_qt_compat.h`，使用 `QKeyMapperQtCompat` 的 `.cpp` 须显式 `#include "qkeymapper_qt_compat.h"`（勿假定经由 `qkeymapper.h` 传递包含）；Qt 5.15.2 `uic` 垂直弹簧必须用短枚举 `Qt::Vertical`（[qt-compat-header-transitive-include.md](lessons/qt-compat-header-transitive-include.md)、[qt5-uic-enums-and-native-ui-evidence.md](lessons/qt5-uic-enums-and-native-ui-evidence.md)）。
- **编译与字符避坑**：头文件默认实参常量须显式加 `QKeyMapperConstants::`；非 ASCII/Emoji 严禁放 `QLatin1String`（改用 `QStringLiteral`）；禁止新建与 Qt 标准头同名头文件（Windows 大小写不敏感遮蔽）（[header-default-argument-namespace-qualification.md](lessons/header-default-argument-namespace-qualification.md)、[qlatin1string-emoji-pitfall.md](lessons/qlatin1string-emoji-pitfall.md)、[qt-header-name-collision-windows.md](lessons/qt-header-name-collision-windows.md)）。

### INI 持久化、QSettings 共享缓存与 Dirty 守卫

- **`QSettings` 写盘与同路径共享缓存**：`setValue()` 不证明落盘，必须显式 `sync()` 并检查 `status()`；写失败后必须回滚本轮 pending，防止后续同路径读者/析构意外冲盘；`QTemporaryFile` 必须传显式安全模板（[qsettings-save-result-and-cache.md](lessons/qsettings-save-result-and-cache.md)）。
- **启动 Dirty 守卫与首次提示**：`loadSetting_flag` 必须覆盖整个构造函数初始化，`connectSettingDirtySignals()` 放最后；首次提示用独立 `_Decided` 键而非判断目标键是否存在（[loadsetting-flag-startup-dirty-guard.md](lessons/loadsetting-flag-startup-dirty-guard.md)、[first-time-prompt-decided-flag.md](lessons/first-time-prompt-decided-flag.md)）。

### Hook、驱动与映射数据

- **显示行数 ≠ 自有数据列表长度**：开启共通映射追加后，`rowCount()` 大于 `KeyMappingDataList->size()`，增删改自有数据必须以数据列表为准；`FloatingButton_SyncGroupId == 0` 为“未分组”哨兵，群组操作必守卫（[display-row-vs-data-list-size.md](lessons/display-row-vs-data-list-size.md)、[syncgroupid-zero-sentinel-guard.md](lessons/syncgroupid-zero-sentinel-guard.md)）。
- **Hook 启动竞态、设备掩码与 FakerInput**：全局 Hook 启动期必须用原子生命周期守卫透明透传；低层 Hook 设备编号未知时，禁止将按设备 bitmask 回退为 `mask != 0`；FakerInput `extraInfo=0` 只能在消费端过滤，勿启用 `FAKERINPUT_EXTRAINFO` 宏（[hook-startup-lifecycle-guard.md](lessons/hook-startup-lifecycle-guard.md)、[bitmask-no-fallback-lowlevel-hook.md](lessons/bitmask-no-fallback-lowlevel-hook.md)、[fakeinput-resend-consumer-filter.md](lessons/fakeinput-resend-consumer-filter.md)）。

### 并发、线程与对象生命周期

- **跨线程信号与线程池排空**：`Qt::QueuedConnection` 严禁传递可被发送端销毁的裸指针；`QThreadPool::clear()` 不会等待运行中任务，停止/销毁前必须同锁排空所有已受理任务并保留排队 `KEY_UP`（[qt-queued-connection-pointer-toctou.md](lessons/qt-queued-connection-pointer-toctou.md)、[sendinput-controller-completion-and-destruction.md](lessons/sendinput-controller-completion-and-destruction.md)）。
- **`eventFilter` UAF 守卫**：`eventFilter` 首部先按事件类型短路、再用 `QPointer` 弱引用守卫，析构首部立即卸载 filter 且 `delete ui` 置空收尾（[eventfilter-uaf-and-destructor-order.md](lessons/eventfilter-uaf-and-destructor-order.md)）。

### MCP Sidecar、静态分析与大文件编辑

- **Rust Sidecar 静态 CRT 部署红线**：更新 `QKeyMapper/build/mcp_bridge/.../qkeymapper-mcp-rust.exe` 必须运行 `mcp_bridge_rust/tools/build_windows.ps1`（`+crt-static`），严禁拷贝裸 `cargo build --release` 动态 CRT 产物；核验须查自身 `dumpbin /dependents`（[mcp-sidecar-static-crt-build.md](lessons/mcp-sidecar-static-crt-build.md)）。
- **大文件编辑安全**：对超大型源码文件（如 `qkeymapper.cpp`）做大范围机械替换时，先生成补丁并运行 `git apply --check` 且核对总行数与 diff 规模，防止多轮补丁截断文件（[large-file-patch-safety.md](lessons/large-file-patch-safety.md)）。

---

## Memory Governance & Lifecycle

### When to Add or Update a Lesson

Only persist a lesson when **all four** hold:
1. It encodes **future reusable behavior** (a real pitfall, architectural constraint, or verified pattern).
2. It is **verified** against current source, compiler/tool output, or focused tests.
3. It does **not** duplicate workflow policy (which belongs in `qkeymapper-workflow/SKILL.md` or its `references/`).
4. It excludes chat transcripts, temporary task status, credentials, private INI contents, device IDs, or personal window titles.

### Tier Placement & Authoring Rules

- **Atomic Pattern / Pitfall Card** (`lessons/<topic>.md`, target 1–3 KB): One concrete pitfall or pattern, indexed in one of the 6 domains in [lessons/MEMORY.md](lessons/MEMORY.md). Promote truly recurring, high-cost invariants into a one-line bullet in **High-Frequency Invariants** above.
- **Episodic Archive** (`lessons/episodic/YYYY-MM-DD-<slug>.md`): Only for complex multi-bug investigations whose historical reasoning/evidence is worth preserving; always extract reusable rules into an atomic pattern card and link them. Never create `.json` files in `lessons/`.
- **Format Standards**:
  - UTF-8 without BOM, LF line endings.
  - Anchor source references by **symbol/function name** rather than fragile line numbers.
  - Use **standard relative Markdown links**; never use Obsidian `[[wiki-link]]` syntax or machine-specific `file:///` absolute paths.
  - When adding/removing/renaming files under `lessons/`, keep [lessons/MEMORY.md](lessons/MEMORY.md) in 1:1 sync and verify relative links and UTF-8/LF cleanliness via `git diff --check`.

---

## Agent Asset Policy

- `.agents/context/` is the **sole version-controlled persistence root** for QKeyMapper-specific experience and `self-improving-agent` outputs across Codex, Claude Code, and Antigravity. Never write QKeyMapper lessons to a global `self-improving-agent` `memory/` directory.
- `qkeymapper-workflow` is intentionally maintained as two ordinary, byte-identical files: `.agents/skills/qkeymapper-workflow/SKILL.md` and `.claude/skills/qkeymapper-workflow/SKILL.md` (no Windows junction or setup script). Manually synchronize both whenever the playbook changes and confirm byte parity (`git diff --no-index`).
