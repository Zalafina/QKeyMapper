---
name: qt-toplevel-widget-cleanup-and-update
description: 无 parent 顶层 Qt 控件（如 Qt::Tool / 提示 QLabel）必须在析构函数中显式 delete；show() 前的纯显示数据准备函数不应以 !isVisible() 阻断刷新（须区分带重定位副作用的轮询方法）
metadata:
  type: pattern
  tags: [qt, memory-leak, top-level-widget, destructor, pre-show-update]
---

# Top-Level Qt Widget Cleanup & Pre-Show Update

## 1. 无 parent 顶层控件必须在析构函数中显式释放

- 顶层 `Qt::Tool` / 独立提示 `QLabel` / 悬浮覆盖窗口因为没有父对象（`parent == Q_NULLPTR`），**不会被 Qt 对象树自动销毁**。
- 每次新增 `new` 分配的无 parent 顶层控件成员（例如 `m_FloatingButtonDragCoordinateLabel`、`m_PopupNotification`、`m_FloatingIconWindow`、`m_VButtonPanel` 等），必须同步在 owning class 析构函数（如 `~QKeyMapper()`）中添加标准清理块：

```cpp
if (m_MyTopLevelWidget != Q_NULLPTR) {
    delete m_MyTopLevelWidget;
    m_MyTopLevelWidget = Q_NULLPTR;
}
```

## 2. 区分“显示前数据准备”与“带副作用的隐藏态早退”

- **显示前必须准备的数据刷新（如 `QKeyMapper::updateDragCoordinateLabel()`）**：隐藏态（`hide()` 后）的控件会保留上次显示的文本与位置。当调用顺序是“先更新内容 → 再 `show()`”时，若更新函数内部以 `!widget->isVisible()` 提前返回，新数据会被跳过，`show()` 瞬间就会暴露残留内容。这类纯显示数据准备函数不应加 `!isVisible()` 守卫。
- **轮询驱动、带重定位/状态副作用的更新方法（如 `QVButtonPanel::updatePositionIfWindowRef()`）**：窗口匹配轮询期间若面板未显示，提前返回是**有意且必要**的——若贸然去掉可见性判断，会在隐藏态反复作废位置请求并触发不必要的重定位。
- **判断准则**：修改任何 `update*()` 函数的可见性守卫前，先核对其所有调用方与副作用，仅对“必须在 `show()` 前就绪的纯显示数据准备”去除 `!isVisible()` 阻断。

## Related

- [eventfilter-uaf-and-destructor-order.md](eventfilter-uaf-and-destructor-order.md)
- [2026-07-11-drag-coordinate-label-memory-leak.md](episodic/2026-07-11-drag-coordinate-label-memory-leak.md)
- [2026-07-12-drag-coordinate-label-stale-display.md](episodic/2026-07-12-drag-coordinate-label-stale-display.md)
