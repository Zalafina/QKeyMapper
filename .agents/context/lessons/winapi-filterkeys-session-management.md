---
name: winapi-filterkeys-session-management
description: Windows 系统筛选键按 SettingSelect 作用域在主线程管理双位基线（FKF_FILTERKEYSON / FKF_CLICKON），并用 WM_SETTINGCHANGE 指纹区分自触发与用户覆盖
metadata:
  type: pattern
  tags: [winapi, filterkeys, settingselect, wm-settingchange]
---

# WinAPI FilterKeys SettingSelect Session Management

## Core Rules

1. **主线程所有权**：FilterKeys 会话状态归主线程 `QKeyMapper` 管理（而非 Worker 单一标志），因为映射启停状态与当前 `SettingSelect` 均由 UI 线程权威维护。
2. **仅管理双位基线，不快照完整结构体**：只捕获与恢复 `FKF_FILTERKEYSON` 和 `FKF_CLICKON` 两个标志位；切勿对整个 `FILTERKEYS` 结构体做全量快照回写。
3. **写前重读保留无关标志**：每次调用 `SystemParametersInfo(SPI_SETFILTERKEYS, ...)` 前，先读取当前系统 `FILTERKEYS` 并保留所有无关 `dwFlags`；仅在实际需要写入时按既定行为清零四个 timing 字段。
4. **通知匹配与自触发指纹**：只要 `WM_SETTINGCHANGE` 的 `wParam == SPI_SETFILTERKEYS`（无论 `lParam` 为何）即视为 FilterKeys 变更通知。写后读取的完整结构体**仅作自通知指纹**，严禁当作恢复基线数据。
5. **用户覆盖暂停与切表重立基线**：映射运行期间收到与自写指纹不同的变更通知，说明用户在系统侧手工覆盖，此时更新双位基线并暂停当前 `SettingSelect` 的自动管理；切换到其他 `SettingSelect` 时，基于当前系统状态重新建立基线并恢复管理。

## Verification Boundary

修改相关路径时需在真实 Windows 会话中验证系统筛选键切换、手工覆盖与配置切换恢复；原始记录见 [2026-08-02-filterkeys-settingselect-session.md](episodic/2026-08-02-filterkeys-settingselect-session.md)。
