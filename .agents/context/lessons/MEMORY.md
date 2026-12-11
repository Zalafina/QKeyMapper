# QKeyMapper Project Memory Index

本索引按 **6 大开发领域** 组织可复用原子卡片（45 篇），并将历史排障/会话实录（16 篇）分离至底部归档区。高频必防红线见 [project-memory.md](../project-memory.md)；构建/截图/私有桌面/静态分析/ASan 与沙箱诊断工具详参已归位至工作流手册：[validation-toolchain.md](../../skills/qkeymapper-workflow/references/validation-toolchain.md)、[headless-sandbox-diagnosis.md](../../skills/qkeymapper-workflow/references/headless-sandbox-diagnosis.md)。

---

## 1. UI 布局、控件交互与高 DPI 恢复

| 卡片 | 触发场景 / 适用模块 | 核心要点 |
|---|---|---|
| [Qt Absolute-Positioning Window Resize Pattern](qt-no-layout-resize-pattern.md) | 无布局管理器对话框新增缩放 | 无布局窗口基准几何与比例重排的核心模式 |
| [settingTabWidget Internal Resize](settingtabwidget-internal-resize.md) | 主窗 `settingTabWidget` 宽度变化 | 绝对定位分页跟随 `QTabWidget` 宽度自适应 |
| [Window Size Persistence](window-size-persistence.md) | 窗口宽高保存与恢复 | 带条件复选框的 INI 尺寸持久化模式 |
| [Qt DPI Window Recovery and Native Visibility](qt-dpi-window-recovery.md) | 跨 DPI 拖动、显示器重连、模态框恢复 | 区分用户基线与系统 resize、Qt6 `setFixedSize` 早退、`QScreen::name()` 跨版本差异与原生可见性校验 |
| [Qt Promoted Widget 边距归零与多列 GroupBox 网格弹簧对齐规范](qt-designer-promoted-widget-and-grid-spacer-pattern.md) | `.ui` Promoted 控件、多列并列 GroupBox | 自定义复合控件内部边距归零与 22px 高度锁定、多列 GroupBox 全员底部垂直弹簧、临时文件放 `scratch/` |
| [Qt 6 QTabBar setTabVisible Scroll Button Bug](qt-tabbar-settabvisible-bug.md) | Qt6 动态隐藏/显示 Tab | `setTabVisible` 滚动按钮计算缺陷与 `removeTab`/`insertTab` 替代方案 |
| [Qt hide/show White Flash Fix Pattern](qt-hide-show-white-flash-fix.md) | 深色主题托盘恢复/窗口重显白闪 | Windows 深色主题 `hide()`→`show()` 恢复期首帧主题色保护模式 |
| [FloatingButton Tooltip — Manual QToolTip::showText](floatingbutton-tooltip-manual-qttooltip.md) | `FloatingButtonWidget` 悬浮按钮提示 | 已实测 `FloatingButtonWidget` 组合标志/样式下 `QEvent::ToolTip` 不触发（内部成因未定），须在 `enterEvent` 手动调 `QToolTip::showText()` 显示、在 `leaveEvent`/`hideEvent` 调 `QToolTip::hideText()` 收起 |
| [Qt QSpinBox Incremental Delta Pattern](qt-incremental-delta-spinbox.md) | SpinBox 联动实时偏移（悬浮按钮等） | `valueChanged` 按步触发，必须用单步增量而非相对备份累计差值 |
| [Bidirectional Cross-Tab Sync](bidirectional-cross-tab-sync.md) | 普通映射表 ↔ 共通映射表联动 | 同步检查必须结合当前显示上下文同时覆盖 A→B 与 B→A 双向 |
| [.ui Button → Menu + State Member Migration](ui-button-to-menu-migration.md) | `.ui` 开关按钮迁入菜单 | 去掉 `.ui` toggle button 依赖并迁为菜单动作 + 成员状态的标准步骤 |
| [Button Popup → Context Menu Migration](button-popup-to-context-menu.md) | 按钮弹出菜单迁入右键子菜单 | ActionPopup 按钮迁为右键子菜单的模式（区别于 toggle button） |
| [Category Filter Header Color Indicator](category-filter-header-color.md) | 分类筛选视觉状态提示 | 用 `QHeaderView` 表头前景色表达筛选状态，替代移除的按钮摘要文字 |
| [sectionPressed vs sectionClicked: QMenu Toggle Timing](sectionpressed-vs-sectionclicked-qmenu-toggle.md) | 点击表头切换弹出 `QMenu` | `QMenu` 在 mouse-press 时关闭导致 `sectionClicked` 误判已关闭，须改用 `sectionPressed` |
| [QMenu Null Action Comparison Pitfall](qmenu-null-action-comparison-pitfall.md) | `QMenu::exec()` 与条件创建的 `QAction*` 比较 | 取消菜单返回 `Q_NULLPTR` 命中未创建的 `Q_NULLPTR` 动作，必须先判空 |
| [Mapping Table Selection Preservation Pattern](mapping-table-selection-preservation-pattern.md) | `QTableWidget` 重建刷新 / 删除接替 | 信号屏蔽、行数守卫、结构重排裁剪、隐藏行分段过滤与删除后可见行重选 |
| [Top-Level Qt Widget Cleanup & Pre-Show Update](qt-toplevel-widget-cleanup-and-update.md) | 无 parent 顶层控件（`Qt::Tool`/`QLabel`） | 顶层无 parent 控件必须在析构显式 `delete`；`show()` 前纯数据准备函数勿用 `!isVisible()` 阻断（轮询重定位方法除外） |

---

## 2. Qt 5.15.2 / Qt 6.8.3 兼容与 C++ 编译陷阱

| 卡片 | 触发场景 / 适用模块 | 核心要点 |
|---|---|---|
| [Qt5 uic Enums and Native UI Evidence](qt5-uic-enums-and-native-ui-evidence.md) | `.ui` 弹簧、Qt5 样式代理、native 回调验证 | Qt5 垂直弹簧必用短枚举 `Qt::Vertical`、`QStyleOptionTabV4`、保 `WA_SetPalette`、原生回调与裁剪证据边界 |
| [Qt Compat Header — Explicit Include & Helpers](qt-compat-header-transitive-include.md) | 跨 Qt5/Qt6 API 差异（`qkeymapper_qt_compat.h`） | 业务 `.cpp` 须显式 `#include "qkeymapper_qt_compat.h"`（`qkeymapper.h` 不再传递包含）；集中复用 `makeQStringList`、`setIniCodecUtf8`、`UiScaleTabOption` 等 helper |
| [Qt Header Name Collision on Windows](qt-header-name-collision-windows.md) | 新增项目 `.h` 头文件 | Windows 大小写不敏感，禁止项目头文件与 Qt 标准头同名或复用其 include guard |
| [Header Default Argument Namespace Qualification](header-default-argument-namespace-qualification.md) | 头文件函数默认参数使用常量 | 默认实参必须显式加命名空间限定符（如 `QKeyMapperConstants::`） |
| [QLatin1String Emoji Pitfall](qlatin1string-emoji-pitfall.md) | 字符串常量含 Emoji / 中文 / 非 BMP Unicode | `QLatin1String` 仅支持 Latin-1；非 ASCII 必须用 `QStringLiteral`，且正则 `[...]` 慎放非 BMP 字符 |
| [Qt if-else Chain Variable Declaration](qt-ifelse-chain-variable-declaration.md) | 长 `if-else if` 链新增带局部变量的分支 | 变量声明在链所在作用域，切勿误用 `else { ... }` 截断原有链条 |
| [Qt Event Trace Debug Logging Pattern](qt-event-trace-debug-log.md) | 排查 Qt 事件未到达原因 | 用 `DEBUG_LOGOUT_ON` 在 `event()` 插桩追踪真实事件到达序列 |

---

## 3. INI 持久化、QSettings 共享缓存与 Dirty 状态

| 卡片 | 触发场景 / 适用模块 | 核心要点 |
|---|---|---|
| [QSettings Save Results and Shared Cache](qsettings-save-result-and-cache.md) | `keymapdata.ini` 保存、失败回滚、格式校验、全局重载 | 显式 `sync()`/`status()`、失败回滚同路径共享缓存 pending、独立临时模板、新鲜格式校验与显式缩放重载 |
| [QVariantMap/QVariantList Save/Load Pattern](qvariantmap-saveload-pattern.md) | `MAP_KEYDATA` / 宏 / 同步说明等结构体序列化 | Qt 原生 `QVariantMap`/`QVariantList` 读写 `QSettings` 范式 |
| [Nested Brace Pitfalls in Save/Load Code](nested-brace-pitfalls.md) | 修改深层嵌套保存/加载函数 | 深层作用域改动引发的条件错位、变量遮蔽与漏写盘陷阱 |
| [loadSetting_flag Constructor Init Order](loadsetting-flag-startup-dirty-guard.md) | 主窗构造初始化与启动期误触发未保存标记 | `loadSetting_flag` 必须覆盖完整构造初始化，`connectSettingDirtySignals()` 必须置于末尾 |
| [First-Time Prompt Decided Flag Pattern](first-time-prompt-decided-flag.md) | “首次使用”弹窗提示逻辑 | 用独立 `_Decided` 标记替代检查目标配置键是否存在 |

---

## 4. 输入 Hook、驱动与映射数据模型

| 卡片 | 触发场景 / 适用模块 | 核心要点 |
|---|---|---|
| [Global Windows Hook Startup Lifecycle Guard](hook-startup-lifecycle-guard.md) | 全局键盘/鼠标 Hook 启动期崩溃 | Hook 线程先于主 GUI 构造完成收事件导致空指针崩溃，用原子生命周期守卫透明透传 |
| [Bitmask No-Fallback in LowLevel Hook](bitmask-no-fallback-lowlevel-hook.md) | `Block-Keyboard/Mouse @N` 低层 Hook 判断 | 设备编号未知时按设备 bitmask 不得回退为 `mask != 0`，仅全局 bool 生效 |
| [FakerInput Resend Consumer Filter Pattern](fakeinput-resend-consumer-filter.md) | FakerInput 发送序列结束重发卡键 | `extraInfo=0` 污染须在消费端（`resendRealKeyCodeOnStop`）过滤而非 Hook 端追踪 |
| [FAKERINPUT_EXTRAINFO Known Limitations](fakerinput-extra-info-limitations.md) | 评估 `FAKERINPUT_EXTRAINFO` 宏 | 该宏无法稳定启用的 5 个 Windows 输入栈与异步清理根因 |
| [Display Row vs Data List Size Pitfall](display-row-vs-data-list-size.md) | 共通映射追加时的表格索引/新增/编辑 | `rowCount()` 不等于 `KeyMappingDataList->size()`，操作自有映射须以后者为准 |
| [SyncGroupId 0 Sentinel Guard](syncgroupid-zero-sentinel-guard.md) | 悬浮按钮同步分组操作 | `FloatingButton_SyncGroupId == 0` 代表未分组哨兵，群组快照/联动必须显式过滤 |
| [Mapping Sequence Comments](mapping-sequence-comments.md) | 映射序列/宏编辑器“备注”列 | 纯数据字段方案、两阶段 pending 提交数据流与 `reconcile` 对齐算法 |
| [WinAPI FilterKeys SettingSelect Session Management](winapi-filterkeys-session-management.md) | 系统筛选键按配置切换管理 | 主线程管理双位基线（`FKF_FILTERKEYSON`/`FKF_CLICKON`）、不快照完整结构体、`WM_SETTINGCHANGE` 指纹识别用户覆盖 |

---

## 5. 并发、跨线程信号与对象生命周期

| 卡片 | 触发场景 / 适用模块 | 核心要点 |
|---|---|---|
| [SendInputTask Controller Completion and Destruction](sendinput-controller-completion-and-destruction.md) | 映射发送线程池停止、暂停、取消、退出 | `QThreadPool::clear()` 不等活跃任务；同锁停/唤、保留 `KEY_UP`、借用保护与先排空后销毁顺序 |
| [Qt QueuedConnection Raw Pointer TOCTOU Pattern](qt-queued-connection-pointer-toctou.md) | 跨线程信号（如热插拔/工作线程→主线程） | `Qt::QueuedConnection` 传裸指针的 TOCTOU 崩溃通用模式及值传递/智能指针修复方案 |
| [QTableWidget Context Menu Stale Pointer](qtablewidget-context-menu-stale-pointer.md) | 带定时刷新的表格右键菜单 | `QMenu::exec()` 内嵌事件循环期间后台刷新导致 `QTableWidgetItem*` 悬空的通用修复模式 |
| [Qt eventFilter Use-After-Free 规避与析构顺序规范](eventfilter-uaf-and-destructor-order.md) | 事件过滤器与窗口析构顺序 | `eventFilter` 事件类型前置短路、`QPointer` 弱引用守卫、析构首部卸载 filter 与 `delete ui` 置空 |
| [Callback Injection Library Extensibility](callback-injection-library-extensibility.md) | 扩展 `QJoysticks` 等三方/子库行为 | 用 `std::function` 回调注入业务逻辑，避免侵入修改底层库架构 |

---

## 6. MCP Sidecar、构建、静态分析与编辑安全

| 卡片 | 触发场景 / 适用模块 | 核心要点 |
|---|---|---|
| [MCP Rust Sidecar Static CRT Deployment Build](mcp-sidecar-static-crt-build.md) | 更新/校验部署位 Rust MCP Sidecar | 必须经 `mcp_bridge_rust/tools/build_windows.ps1`（`+crt-static`）构建，禁止裸 `cargo build --release` 拷贝覆盖；验 `dumpbin /dependents` |
| [Static Analysis from Actual qmake Targets](static-analysis-qmake-target-coverage.md) | Clang-Tidy / Clazy 目标构建与报告门禁 | 按真实 qmake 目标配置分析、独立核验原生退出码、分析期三方兼容参数不回流产品源码 |
| [Large Source Rename Safety](large-file-patch-safety.md) | 大范围修改超大型源码（如 `qkeymapper.cpp`） | 防止重复小补丁截断文件；大批量改名用 `git apply --check` 并核对行数与 diff 规模 |

---

## 历史排障与实施归档（`episodic/`）

> 以下 16 篇为按日期保留的历史会话与深度排障实录，仅用于追溯原始背景与证据；日常开发请优先查阅上方 6 大领域的原子模式卡片。

| 日期 | 归档记录 | 已沉淀卡片 / 归档用途 |
|---|---|---|
| 2026-09-21 | [Qt5 INI Unicode Escape & Shared Cache Race](episodic/2026-09-21-qt5-ini-unicode-escape-shared-cache.md) | Level-2 沙箱排障经典范例；规则见 [qsettings-save-result-and-cache.md](qsettings-save-result-and-cache.md) |
| 2026-08-02 | [FilterKeys SettingSelect Session Management](episodic/2026-08-02-filterkeys-settingselect-session.md) | 历史实现决策记录；规则见 [winapi-filterkeys-session-management.md](winapi-filterkeys-session-management.md) |
| 2026-07-27 | [Agent Workspace Sharing Migration](episodic/2026-07-27-agent-workspace-sharing.md) | 早期 Codex/Claude 工作区共享迁移背景与手动镜像决策记录 |
| 2026-07-24 | [Tray Restore White Flash Fix](episodic/2026-07-24-tray-restore-white-flash.md) | 深色主题托盘白闪排障与回归修正记录；模式见 [qt-hide-show-white-flash-fix.md](qt-hide-show-white-flash-fix.md) |
| 2026-07-24 | [QStringList(int) Qt5 Compat Fix](episodic/2026-07-24-qstringlist-int-constructor-qt5-compat.md) | Qt5 `QStringList(int)` 不兼容修复记录；规则见 [qt-compat-header-transitive-include.md](qt-compat-header-transitive-include.md) |
| 2026-07-24 | [Block-Input @0~9 Device Index Session](episodic/2026-07-24-block-input-device-index.md) | `Block-Keyboard/Mouse @0~9` 扩展全过程；坑点见 [bitmask-no-fallback-lowlevel-hook.md](bitmask-no-fallback-lowlevel-hook.md)、[qlatin1string-emoji-pitfall.md](qlatin1string-emoji-pitfall.md) |
| 2026-07-22 | [Mapping Sequence Comment — Full Session](episodic/2026-07-22-mapping-sequence-comment.md) | 映射序列备注列全部 Bug 排障记录；设计见 [mapping-sequence-comments.md](mapping-sequence-comments.md) |
| 2026-07-20 | [FAKERINPUT_EXTRAINFO Code Review Session](episodic/2026-07-20-fakeinput-extra-info-review.md) | `FAKERINPUT_EXTRAINFO` 审查记录；结论见 [fakerinput-extra-info-limitations.md](fakerinput-extra-info-limitations.md) |
| 2026-07-20 | [FakeInput Resend Bug Fix Session](episodic/2026-07-20-fakeinput-resend-fix.md) | FakeInput 末尾重发卡键修复记录；模式见 [fakeinput-resend-consumer-filter.md](fakeinput-resend-consumer-filter.md) |
| 2026-07-17 | [Joystick Hotplug TOCTOU Crash Fix](episodic/2026-07-17-joystick-hotplug-toctou-crash.md) | 手柄热插拔崩溃实录；模式见 [qt-queued-connection-pointer-toctou.md](qt-queued-connection-pointer-toctou.md)、[callback-injection-library-extensibility.md](callback-injection-library-extensibility.md) |
| 2026-07-17 | [Close-to-Tray CheckBox Session](episodic/2026-07-17-close-to-tray-checkbox.md) | 关闭到托盘复选框实施记录；模式见 [first-time-prompt-decided-flag.md](first-time-prompt-decided-flag.md) |
| 2026-07-12 | [ProcessInfoTable Context Menu Refresh Race](episodic/2026-07-12-processinfo-context-menu-refresh-race.md) | 进程表右键菜单悬空指针实录；模式见 [qtablewidget-context-menu-stale-pointer.md](qtablewidget-context-menu-stale-pointer.md) |
| 2026-07-12 | [DragCoordinateLabel Stale Display Fix](episodic/2026-07-12-drag-coordinate-label-stale-display.md) | 拖拽坐标残留实录；规则见 [qt-toplevel-widget-cleanup-and-update.md](qt-toplevel-widget-cleanup-and-update.md) |
| 2026-07-12 | [Add New Mapping Row Target Bug](episodic/2026-07-12-add-new-mapping-row-target-bug.md) | 共通追加下新增映射索引错位实录；规则见 [display-row-vs-data-list-size.md](display-row-vs-data-list-size.md) |
| 2026-07-11 | [DragCoordinateLabel Memory Leak Fix](episodic/2026-07-11-drag-coordinate-label-memory-leak.md) | VLD 顶层 QLabel 泄漏实录；规则见 [qt-toplevel-widget-cleanup-and-update.md](qt-toplevel-widget-cleanup-and-update.md) |
| 2026-07-08 | [Floating Button Sync Group Session](episodic/2026-07-08-floating-button-sync-group-session.md) | 悬浮按钮同步组 6 文件/5 Bug 完整实录；规则见 [qt-incremental-delta-spinbox.md](qt-incremental-delta-spinbox.md)、[bidirectional-cross-tab-sync.md](bidirectional-cross-tab-sync.md)、[syncgroupid-zero-sentinel-guard.md](syncgroupid-zero-sentinel-guard.md) |
