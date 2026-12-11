---
name: fakeinput-resend-fix
description: resendRealKeyCodeOnStop 错误重发 FakeInput 序列末尾按键的修复记录
metadata:
  type: episodic
  date: 2026-07-20
  skill: qkeymapper-workflow
---

# FakeInput Resend Bug Fix Session (2026-07-20)

## Situation

用户报告使用 FakerInput 发送模式执行按键序列 `F1→A⏱100+B⏱200»C⏱200` 时，序列末尾的 `C` 键被 `resendRealKeyCodeOnStop` 错误重发，导致 `C` 键卡在按下状态。

## Root Cause

`FAKERINPUT_EXTRAINFO` 宏在 `QKeyMapper.pro` 中被注释关闭；FakerInput 通过内核驱动发送按键时 `extraInfo == 0`，低层 Hook 无法区分合成按键与物理按键，因而将其加入 `pressedRealKeysList`。序列结束时 `resendRealKeyCodeOnStop` 在 `pressedRealKeysList` 中看到 `C`（Hook 尚未收到 `KEY_UP`），错误重发了 `C KEY_DOWN`。

## Solution

在 `QKeyMapper/qkeymapper_worker.cpp` 的 `resendRealKeyCodeOnStop()` 中检查行的 `SendMappingKeyMethod`：当为 `SENDMAPPINGKEY_METHOD_FAKERINPUT` 时跳过 `Pure_MappingKeys` 的 resend 检查。FakerInput 发出的合成键本就不应被视作真实按下键，出现在 `pressedRealKeysList` 中属于驱动层 `extraInfo=0` 导致的污染数据。

## Lesson & User Feedback

- FakerInput 驱动的 `extraInfo=0` 限制无法在 Hook 层面根治，最安全的处理是在消费端过滤，而非在 Hook 端追踪。
- 用户反馈确认：`FAKERINPUT_EXTRAINFO` 宏此前已证实无法稳定启用，本方案绕开该依赖且在 `FAKERINPUT_EXTRAINFO` 关闭下测试通过。

## Related Pattern

- [fakeinput-resend-consumer-filter.md](../fakeinput-resend-consumer-filter.md)
- [fakerinput-extra-info-limitations.md](../fakerinput-extra-info-limitations.md)
