---
name: qt-compat-header-transitive-include
description: QKeyMapper/qkeymapper_qt_compat.h 现行显式包含要求与 Qt 5.15.2 / Qt 6.8.3 兼容 helper 速查（2026-07 旧传递包含规则已失效）
metadata:
  type: reference
  tags: [qt5, qt6, compat, header, qstringlist]
---

# Qt Compat Header — Explicit Include & Helpers

> **现行包含现状（核实于当前源码）**：`QKeyMapper/qkeymapper.h` **不再包含** `qkeymapper_qt_compat.h`。当前项目头文件中仅 `QKeyMapper/qkm_ui_scale.h` 直接包含它；调用 `QKeyMapperQtCompat` 的业务 `.cpp`（如 `qkeymapper.cpp`、`qmappingsequenceedit.cpp`、`qkeymapper_worker.cpp`、`interception_worker.cpp`、`main.cpp` 等）均**显式**写入 `#include "qkeymapper_qt_compat.h"`。
>
> *历史备注*：文件名沿用 `qt-compat-header-transitive-include.md` 以保留索引稳定；2026-07 早期版本曾由 `qkeymapper.h` 传递包含，该前提已被后续头文件重构取代，勿再假定仅包含 `qkeymapper.h` 即可访问 `QKeyMapperQtCompat`。

## 添加或使用跨版本 compat helper

1. 遇到 Qt 5.15.2 与 Qt 6.8.3 API 差异时，统一在 `QKeyMapper/qkeymapper_qt_compat.h` 的 `QKeyMapperQtCompat` 命名空间内新增或复用 inline helper，避免在业务代码中散落 `#if QT_VERSION`。
2. 在需要调用 `QKeyMapperQtCompat::...` 的 `.cpp` 中显式 `#include "qkeymapper_qt_compat.h"`（除非该 `.cpp` 已明确依赖 `qkm_ui_scale.h` 的公开契约）。
3. 已有常用 helper 速查（修改前以头文件源码为准）：
   - `makeQStringList(int size)`：Qt5 `QList<T>` / `QStringList` 无按大小构造函数（编译报错 C2664），统一用该 helper 填充空串；
   - `resizeQList(...)` / `SplitBehavior` (`KeepEmptyParts`, `SkipEmptyParts`)；
   - `setIniCodecUtf8(...)`：Qt5 INI UTF-8 编码统一入口；
   - `mouseEventGlobalPos(...)` / `mouseEventLocalPos(...)` / `widgetScreen(...)` / `labelPixmap(...)`；
   - `UiScaleHeaderOption` / `UiScaleTabOption`（Qt5 `QStyleOptionTabV4` vs Qt6 `QStyleOptionTab`）；
   - `NativeEventResult`（Qt6 `qintptr` vs Qt5 `long`）。

## Related

- [qt5-uic-enums-and-native-ui-evidence.md](qt5-uic-enums-and-native-ui-evidence.md)
- [2026-07-24-qstringlist-int-constructor-qt5-compat.md](episodic/2026-07-24-qstringlist-int-constructor-qt5-compat.md)
