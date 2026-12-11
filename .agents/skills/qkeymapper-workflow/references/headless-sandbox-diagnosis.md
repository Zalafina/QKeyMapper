# Qt/Windows 复杂底层问题独立无界面沙箱诊断手册

[qkeymapper-workflow](../SKILL.md) 的 Level-2 升级参考手册。日常 90% 以上问题走 Level-1 常规轻量排查；**仅在满足升级门槛且获得用户明确批准后**，才启用本手册中的独立控制台沙箱。

## 1. 两级分阶与用户授权门禁

### Level 1（默认常规轻量排查）
- 适用：业务逻辑、UI 布局样式、参数传递、已知模块内部缺陷。
- 手段：静态读源码、同模块对比、必要局部诊断日志（纯日志采集遵循 `SKILL.md` 的轻量诊断路径）。
- 禁止未经用户批准擅自搭建重型独立编译沙箱。

### Level 2（独立沙箱深度诊断，必须先请示）
须至少满足以下条件之一：
1. **底层机制深水区**：涉及 Qt 未公开内部状态（如 `QConfFile` 全局共享缓存）、Win32 消息/钩子循环或驱动层 I/O；
2. **时序与并发竞争**：跨线程、毫秒级定时器或共享单例与局部实例交织的竞态；
3. **顽固性故障**：Level 1 常规排查与修复后仍稳定复现、静态推理无法解释。

满足门槛时，**暂停工具调用并向用户明确请示**：

> “当前问题涉及 Qt/Win32 底层未显式暴露的内部机制与时序竞争，常规静态分析与局部日志难以直接定性。**是否需要让 Agent 自主搭建完整诊断工作流（独立控制台沙箱 + 微观单步插桩 + 跨版本工具链）来隔离复现并精准定位复杂问题根因？**”

仅在用户明确同意后启动沙箱。

## 2. Windows + Qt 极速编译批处理模板

在 Windows 环境下，直接在 PowerShell 中拼接含括号与空格的 `cl.exe` 命令容易出现引号解析异常，且缺 Qt 运行时 DLL 时可能静默退出。推荐在忽略的临时工作目录（如 `scratch/` 或 `out/sandbox_diag/`）中编写轻量 `.bat`，通过 `cmd.exe /c run_test.bat <target_name>` 运行。

> **跨机路径原则**：不要硬编码单机绝对路径。先探测当前机器的 MSVC `vcvars64.bat` 与目标 Qt Kit 根目录（可参考 `scripts/build_qt6.ps1` / `scripts/build_qt5.ps1` 的自动发现路径），通过环境变量 `VCVARS64` 与 `QT_ROOT` 传入：

```bat
@echo off
setlocal
if "%VCVARS64%"=="" (echo Missing VCVARS64 & exit /b 2)
if "%QT_ROOT%"=="" (echo Missing QT_ROOT & exit /b 2)
if "%QT_LIB%"=="" set QT_LIB=Qt6Core.lib
call "%VCVARS64%" >nul
if errorlevel 1 exit /b %errorlevel%
cl.exe /nologo /EHsc /std:c++17 /Zc:__cplusplus /permissive- /I "%QT_ROOT%\include" /I "%QT_ROOT%\include\QtCore" "%~1.cpp" /link /LIBPATH:"%QT_ROOT%\lib" "%QT_LIB%"
if errorlevel 1 exit /b %errorlevel%
set "PATH=%QT_ROOT%\bin;%PATH%"
"%~1.exe"
```

（Qt 6.8.3 MSVC 必须携带 `/Zc:__cplusplus /permissive-` 以满足 `QtCore/qcompilerdetection.h` 与官方 `mkspecs/common/msvc-version.conf` 要求；切换 Qt 5.15.2 沙箱时将 `QT_LIB` 设为 `Qt5Core.lib`，并将 `VCVARS64`/`QT_ROOT` 指向本机 MSVC 2019 与 `5.15.2\msvc2019_64` 根目录。）

## 3. 微观单步物理探针范式

将可疑调用链剥离到最小单文件控制台程序，在每一步关键语句前后插入物理状态探针，将根因锁定到精确语句：

```cpp
bool checkCorrupted(const QString &filePath) {
    QFile f(filePath);
    if (f.open(QIODevice::ReadOnly)) {
        return f.readAll().contains("\\x5339");
    }
    return false;
}

std::cout << "Step 0 (Initial): " << checkCorrupted(iniPath) << std::endl;
settingFile.setValue("SomeKey", "SomeValue");
std::cout << "Step 1 (After setValue): " << checkCorrupted(iniPath) << std::endl;
{
    QSettings nested(iniPath, QSettings::IniFormat);
    std::cout << "Step 2 (After nested ctor): " << checkCorrupted(iniPath) << std::endl;
}
```

## 4. 端到端 A/B 对照验证

修改产品源码前，在沙箱内并列执行原逻辑与修复逻辑：

```cpp
// Scenario A: 复现原始故障（验证假说与复现率）
void testBuggyScenario(const QString &testPath);

// Scenario B: 验证拟定根除方案（确认问题消除且无新副作用）
void testFixedScenario(const QString &testPath);
```

## 5. 清理与沉淀规范

1. **产物隔离**：测试源码与编译产物仅放仓库忽略的 `scratch/` 或 `out/`，禁止污染产品源码树。
2. **清理中间产物**：诊断完毕及时删除 `.obj`、`.exe` 等临时二进制，避免堆积。
3. **沉淀可复用坑**：确认属于可复用底层陷阱时，按 [project-memory.md](../../../context/project-memory.md) 规范提炼为 `.agents/context/lessons/` 中的原子卡片。

## 6. 实战参考案例

完整排障思维演进与单步插桩抓现行实录见：[2026-09-21-qt5-ini-unicode-escape-shared-cache.md](../../../context/lessons/episodic/2026-09-21-qt5-ini-unicode-escape-shared-cache.md)。
