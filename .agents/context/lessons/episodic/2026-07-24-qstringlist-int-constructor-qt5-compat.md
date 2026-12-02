---
name: qstringlist-int-constructor-qt5-compat
description: Qt5 编译报错 C2664（QStringList(int) 构造函数不存在）修复记录
metadata:
  type: episodic
  date: 2026-07-24
  skill: qkeymapper-workflow
---

# QStringList(int) Qt5 Compat Fix (2026-07-24)

> 注：本记录发生于 Qt 5.12.10 历史基线；当前仓库统一目标为 **Qt 5.15.2** 与 **Qt 6.8.3**，`QStringList(int)` 缺失同样存在于 Qt 5.15.2。

## Situation

Qt5 编译 `QKeyMapper/qmappingsequenceedit.cpp` 与 `QKeyMapper/qkeymapper.cpp` 时报 `C2664`：`QStringList(int)` 构造函数不存在，而 Qt 6.8.3 正常。

## Root Cause

Qt5 的 `QList<T>`（参见 Qt 5.15.2 `QtCore/qlist.h`）及派生类 `QStringList` 本身都没有按元素个数构造的重载（Qt6 才将 `QList` 与 `QVector` 统一并提供 `QList(qsizetype)`），导致 `QStringList(segCount)` 尝试匹配 `QStringList(const QString &)` 报 `C2664`。

## Solution

- 在 `QKeyMapper/qkeymapper_qt_compat.h` 中新增 `QKeyMapperQtCompat::makeQStringList(int size)` inline helper，循环填充空 `QString()`；
- 将两处调用点替换为 `QKeyMapperQtCompat::makeQStringList(...)`。

## Historical Note vs. Current Include Chain

- **2026-07-24 当时反馈**：彼时 `qkeymapper.h` 尚传递包含 `qkeymapper_qt_compat.h`，因此当时无需在 `.cpp` 额外 `#include`。
- **现行代码状态**：后续重构已将 `qkeymapper_qt_compat.h` 移出 `qkeymapper.h`；当前 `QKeyMapper/qkeymapper.cpp` 与 `QKeyMapper/qmappingsequenceedit.cpp` 均**显式**包含 `#include "qkeymapper_qt_compat.h"`。现行包含约定见 [qt-compat-header-transitive-include.md](../qt-compat-header-transitive-include.md)。

## Related Pattern

- [qt-compat-header-transitive-include.md](../qt-compat-header-transitive-include.md)
