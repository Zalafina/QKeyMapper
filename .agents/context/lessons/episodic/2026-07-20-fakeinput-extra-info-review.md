---
name: fakeinput-extra-info-review
description: FAKERINPUT_EXTRAINFO 机制全面审查及 3 个 match 函数优化记录
metadata:
  type: episodic
  date: 2026-07-20
  skill: qkeymapper-workflow
---

# FAKERINPUT_EXTRAINFO Code Review Session (2026-07-20)

## Situation

全面审查 `QKeyMapper.pro` 中默认注释关闭的 `FAKERINPUT_EXTRAINFO` 宏内部逻辑的功能、稳定性与完备性，评估其是否可稳定启用。

## Root Cause & Findings

`FAKERINPUT_EXTRAINFO` 通过 `s_FakerInputClient_Mutex` 序列化发送并以 FIFO 队列（`s_FakerInputKeyboardExtraInfoQueue`）在 Hook 端匹配合成按键，但存在 5 个结构性与 Windows 输入栈层面限制：

1. **相同 VK 的 Windows 去重**（HID 栈底层限制，不可修复）；
2. **FIFO 队列级联失配**（已通过深度搜索缓解）；
3. **Stale 条目慢速排空**（已通过 `while` 循环排空优化）；
4. **物理键 + FakerInput 同 VK 碰撞**（无法完美区分来源）；
5. **序列中断时 `ThreadPool::clear` 丢弃异步 `KEY_UP` 任务**（2026-07-20 评审时状态：可修复但未修复，仅在开启 `FAKERINPUT_EXTRAINFO` 时暴露）。

## Outcome

- 优化 `QKeyMapper/qkeymapper_worker.cpp` 中 3 个 `match` 函数的 `while` 排空与深度搜索逻辑。
- 确认继续保持 `FAKERINPUT_EXTRAINFO` 宏注释关闭是正确决策；后续相关修复应面向 `FAKERINPUT_SUPPORT` 消费端处理，而非依赖 `FAKERINPUT_EXTRAINFO`。

## Related Pattern

- [fakerinput-extra-info-limitations.md](../fakerinput-extra-info-limitations.md)
- [fakeinput-resend-consumer-filter.md](../fakeinput-resend-consumer-filter.md)
