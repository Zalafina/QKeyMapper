# 中文使用手册维护说明

当前手册：v1.3（正式版），核对日期 `2026-12-28`（源码核对基线 `master@8f607ad8`，`v1.5.0.20261018 + IbInput + MCP + SDL3 + 鼠标／虚拟摇杆独立调速 + 多虚拟手柄同步`）。本次围绕 `joy2vjoy_multi`（`11d1fc2f..d07c1f6c`）与 `mouse2vjoy_multi`（`abeb7a3c..8f607ad8`）在 [chapters.html](chapters.html) 做简明进阶用法补充：在 `#gamepad-virtual` 与 `#mouse-virtual-stick` 分别新增“进阶用法：同步控制多台虚拟手柄”提示框（含可一键复制的摇杆／扳机／鼠标转摇杆 `+` 组合示例与同名、禁重复目标、禁前缀／`⏱`／序列、独立掩码与归中边界），并同步更新 `#virtual-special-names`、`#virtual-targets`、`#mouse2vjoy-sensitivity-override`（修正旧“单鼠标共享规则”表述）与 `#format-virtual` 速查入口及检索词。同步更新 [build.py](build.py) 核对基线与日期；保留全部既有 288 个稳定 ID、既有 59 处内嵌 PNG 与 8 处内联 SVG（零新截图、零外部依赖）。预览文件 `out/user_manual/release/QKeyMapper使用手册.html` 已生成（`2,211,498` 字节、`SHA256` 前 8 位 `30C7CF32`）；Chrome `159.0.8154.113` 与 Edge `159.0.4402.78` 经 `out/tools/playwright/node_modules/playwright-core` 完成 6 处受改节深浅主题、390px 窄屏、5 组检索词落点验证、图片放大／Esc、返回按钮与行内复制替身检查（页面错误与外部请求均为 0），代表渲染图已自主审阅。待用户审阅批准后更新正式发布副本 [QKeyMapper使用手册.html](../QKeyMapper使用手册.html) 并本地提交（不推送）。

## 此前 MCP 在线自动升级占用排错补充（2026-12-19，已发布）

配合 `976fc2dd` 在 [chapters.html](chapters.html) 的 `#mcp-troubleshooting` 补充在线自动升级因 AI 客户端占用 `qkeymapper_mcp.exe` 导致 ZipUpdater 提示“复制文件到目标路径失败！”的排查条目（含旧版关闭／重启客户端重试与新版更名热替换说明、`update_files\zipupdater_error.log` 入口及 `复制文件到目标路径失败`／`zipupdater`／`自动升级` 检索词），预览文件 `out/user_manual/release/QKeyMapper使用手册.html` 当时为 `2,208,268` 字节、`SHA256` 前 8 位 `5AE56559`、34 章、288 个唯一锚点、59 处内嵌 PNG / 57 唯一、8 处内联 SVG、零外部依赖，Chrome `159.0.8154.60` 与 Edge `159.0.4402.70` 离线检查通过。

## 此前虚拟手柄摇杆灵敏度独立覆盖与动态调速同步（2026-12-19，已发布）

配合虚拟手柄摇杆灵敏度独立覆盖与动态调速映射键 `Mouse2vJoy-Speed[...]`（`f68acd21`、`988cdfb7`），在 [chapters.html](chapters.html) 的 `virtual-gamepad` 章节新增主教程节 `#mouse2vjoy-sensitivity-override`（含单行独立虚拟摇杆灵敏度 `跟随配置`/`0～50000`、与 `Key2Mouse` 底部同排窗口内即时互斥切换、`0` 轴忽略鼠标增量且不等同于 `Mouse2vJoy-Hold` 的精确回中语义、不改变单鼠标共享目标虚拟手柄与通配路由规则、旧配置与 `KMC1` 兼容；`Mouse2vJoy-Speed[...]` 五种合法参数写法、FPS 按住／切换 `vJoy-Key11(LT)+Mouse2vJoy-Speed[120]` 开镜双灵敏度可照做示例、三层按轴独立回退优先级、锁定／禁连发与 `↓`/`↑`/`⇧`/`↕`/`⇳`/`⇵`/`！` 跨行及序列中断边界，以及 IbInput 冲突保护边界），同步更新 `#item-other-options`（含联动禁用折叠列表与映射码说明）、`#mouse-speed-override`、`#virtual-special-names`、`#mouse-virtual-stick`、`#ibinput-rules`、`#keys-gamepad`、`#format-virtual` 交叉入口与检索词；增量构建当前 `HEAD` UI-only 观察助手，在非提权私有桌面 `QkmManual_9f8ee0e2be824f629ceb44d9407cb5b8` 定位至 `2560×1440 / 100%` 虚拟副屏（`VDD by MTT`，`dpr=1`，`exit.txt=0`）捕获并自主审阅 1 张 `836×549` 100% 原像素中文深色 PNG（新增 `images/mouse2vjoy-sensitivity-override.png`，原图留存 `out/user_manual/mouse2vjoy_20261219/captures/`）。预览文件 `out/user_manual/release/QKeyMapper使用手册.html` 与正式发布副本 [QKeyMapper使用手册.html](../QKeyMapper使用手册.html) 均已生成并核对逐字节一致（`2,207,418` 字节、`SHA256` 前 8 位 `0D3F864C`、34 章、288 个唯一锚点、保留全部既有 287 个稳定 ID、59 处内嵌 PNG / 57 唯一、8 处内联 SVG、零外部依赖）；Chrome `159.0.8154.60` 与 Edge `159.0.4402.70` 经 `out/tools/playwright/node_modules/playwright-core` 完成离线检查（受改章节／小节、深浅主题、390px 窄屏、7 组新检索词落点、图片放大／Esc、返回按钮与行内复制替身均通过，页面错误与外部请求均为 0，代表渲染图已自主审阅并修正步骤内行内 `<b>` 样式后复验通过，未推送）。

## 此前独立鼠标移动速度覆盖与动态调速同步（2026-12-18，已发布）

配合单行鼠标移动速度覆盖（Stage 1A）与动态调速映射键 `Key2Mouse-Speed[...]`（Stage 1B）及 3 轮评审收敛提交（`2695809f..b3445545`），在 [chapters.html](chapters.html) 的 `mouse` 章节新增主教程节 `#mouse-speed-override`（含单行独立速度覆盖、`Key2Mouse-Speed[...]` 五种合法参数写法、三层按轴独立回退优先级、锁定／连发与 `↓`/`↑`/`⇧`/`↕`/`⇳` 前缀边界、`SendMessage` 排除与 IbInput 兼容边界），同步更新 `#mouse-keyboard`、`#item-other-options`（含联动禁用折叠列表）、`#mapping-advanced`、`#gamepad-stick-mouse`、`#ibinput-rules`、`#keys-special`、`#format-mouse` 交叉入口与检索词；同时适配技能观察助手 [manual_probe.h](../../.agents/skills/qkeymapper-manual-update/assets/manual_probe.h) 优先定位至 `2560×1440 / DPR=1.0` 显示器并支持按行号打开编辑窗（通过 `prepare_probe.py --self-test`），在非提权私有桌面 `QkmManual_*` 定位至 `2560×1440 / 100%` 虚拟副屏（`VDD by MTT`，`dpr=1`，`exit.txt=0`）捕获并自主审阅 4 张 `836×549` 100% 原像素中文深色 PNG（新增 `images/mouse-speed-override.png`，同步更新 `images/editor.png`、`images/burst.png`、`images/ibinput-item.png`，原图留存 `out/user_manual/mouse_speed_20261218/captures/`）。同步生成 [QKeyMapper使用手册.html](../QKeyMapper使用手册.html)（`2,135,420` 字节、`SHA256` 前 8 位 `76702884`、34 章、287 个唯一锚点、保留全部既有 286 个稳定 ID、58 处内嵌 PNG / 56 唯一、8 处内联 SVG、零外部依赖，与已审阅预览 `out/user_manual/release/QKeyMapper使用手册.html` 逐字节一致）；并按需在仓库忽略目录 `out/tools/playwright/` 安装 `playwright-core` 后完成 Chrome `159.0.8154.60` 与 Edge `159.0.4402.70` 双浏览器离线检查（10 处受改章节／小节、深浅主题、390px 窄屏、7 组新检索词精确落点、图片放大／Esc、返回按钮与行内复制替身均通过，页面错误与外部请求均为 0，代表渲染图已自主审阅，未推送）。

## 此前 SDL3 手柄子系统与自定义映射库同步（2026-12-14，已发布）

配合 SDL3 手柄子系统迁移与社区补缺映射库同步，在 [chapters.html](chapters.html) 更新手柄/驱动/陀螺仪/排错章节的 SDL3 表述，新增 `#gamepad-custom-db`（`gamepad\gamecontrollerdb.txt` 外部自定义手柄映射扩展说明、三层加载优先级、操作步骤与升级备份提醒）并补充 `#faq-devices` 交叉链接；同步生成 [QKeyMapper使用手册.html](../QKeyMapper使用手册.html)（`2,053,994` 字节、`SHA256` 前 8 位 `7EEEC32B`，34 个 `<article>`、286 个唯一锚点、保留全部既有 285 个稳定 ID、57 处内嵌 PNG / 55 唯一、8 处内联 SVG、零外部依赖，与 `out/user_manual/release/QKeyMapper使用手册.html` 逐字节一致；当时未安装 `out/tools/playwright`，未执行无头浏览器离线遍历）。

## 全册体验与内容大升级 v1.3：Phase 2 ～ Phase 5（2026-12-10，已发布待最终总审）

继 Phase 1（`07e29cf8`）之后，按经批准的五阶段计划依次完成并分阶段提交：
- **Phase 2（`4c244f71`，离线 HTML 交互与布局升级）**：升级 `build.py` 自动读取 PNG IHDR 补齐 `width`/`height` 并报告重复内嵌字节；升级 `shell.html`、`style.css` 与 `manual.js`——宽屏三栏粘性右侧“本页目录”＋ScrollSpy、`<1360px` 动态挂载章首折叠目录、`≤760px` 粘性顶栏＋滑出式侧栏抽屉（关闭态 `visibility: hidden; pointer-events: none`）、可折叠侧栏分组记忆与路由自动滚入、空格多词 AND 分词加权搜索＋安全 DOM `<mark>` 高亮＋相关词提示＋桌面端保留结果＋`/` 与 `Ctrl+K`＋`↑`/`↓`/`Enter`/`Esc` 键盘导航、参考页（`keynames`／`parameters`／`troubleshooting`／`glossary`）顶部即时行筛选栏、章节标题 `#` 锚点链接复制、章末 `上一章／下一章` 翻页卡、右下角 `↑ 顶部`＋`← 返回` 浮窗、灯箱点击遮罩关闭／双击缩放／`←`/`→` 切图与图注显示、`.fold` 折叠框与 `.tabs` 无障碍选项卡（锚点跳转自动展开祖先节点，**Interception 红色高危警示永不折叠**）、`@media print` 默认仅打印当前章节并新增“打印全部章节”按钮；同步更新 `#shortcut-manual`。
- **Phase 3（`8eae429c`，语法、引擎边界与缺失功能补全，升至 `v1.3`）**：补充软件热键透传前缀 `$` 与 Tab 切换热键记忆前缀 `💾`（固定顺序 `$💾`、多 Tab 同键轮询与按序按下）；序列循环次数 `0 = 无上限（Unlimited）`（`0～99,999,999`）及单条宏映射循环叠加；内置崩溃与疑似卡死自动诊断（`#faq-diagnostics`，`QKeyMapperCrashReporter.exe` 同目录要求、`log\QKM_Diag_v1_*` 成对 `.dmp`＋`.txt`、保留最近 10 组、纯本地不上传、`keymapdata.ini` 开关／超时与排查版 `100 MB × 10` 日志轮转）；随包 `utils\` 10 个 AHK／VBS 辅助脚本速查（`#command-utils`）；按键下拉列表搜索／`Ctrl+F` 常用项／`Ctrl+R` 最近使用（20 条）／`Ctrl+C`／中键追加与 11 个符号项右键复制；原始键 `A✖500` 格式与长按共存／双击互斥；Build 20261220 精确基础键及 `@N` 匹配与共享键抬起清理；`CheckCombKeyOrder`（默认开启）、`IbInput...` 快捷按钮、`FixedVKeyCode` 非 `0` 绕过 `FakerInput`／`IbInput` 副作用、抬起映射为空自动回退；Tab “不显示提示信息”复选框三态；便携性与按目录单实例、`--scale=`／`QT_SCALE_FACTOR`／即时缩放与 `PassThrough`、多屏断开启动自动回中；`keymapdata_latest.ini`／`keymapdata_backup.ini` 与在线更新 `Github`/`Gitee` 自动备份流程；`Repeat`/`OnlyOnce`/`Macro` 5 层嵌套上限与展开顺序；颜色按钮右键“恢复默认颜色”（17 类）、`发送到同名窗口` 说明、`原始键【备注】` 内联编辑、禁用行梅红色、可拖拽分隔栏、主窗口按 `Ctrl` 临时按钮 `Add New`／`Save & Start`、坐标拾取 `Ctrl+C`／`Esc`、宏列表表头筛选与右键备份、悬浮按钮横纵布局拖拽／组计数／组备注／会话级同步移动／4 种悬停模式、`KMC1`/`FBS1`、`VButton{Button1~999}`、`QKeyMapper-Fn` 三态循环、`#format-prefixes-hotkeys` 与各对话框折叠默认值／范围；`#mcp-pairing` 补充权限复选框 tooltip 提示并加入 `qkm_probe_ibinput` 检索词。
- **Phase 4（`3eafec01`，结构编排、学习路径、场景配方与检索增强）**：将 `#usage-notice`＋`#usage-advice` 与 `#disclaimer` 从 `quickstart` 拆为独立页面（`usage-notice-page`、`disclaimer-page`，保留全部原 ID）；`quickstart` 顶部新增 4 卡学习路径（`#learning-paths`）；新增独立 `常见场景配方中心`（`#recipes`，含 8 条可一键复制的高频端到端配方与功能边界提醒）；重排全部 34 个 `<article>` DOM 顺序与侧栏严格 1:1 一致（并将 `drivers` 调至 `virtual-gamepad` 之前）；将 `#mcp` 6 个手动配置块收纳为单行 `.tabs`（4 份 JSON／TOML 均通过 `json.loads`/`tomllib.loads` 校验）、提示词 3～8 收纳为折叠块；为剩余 70 张表格全部补齐 `.table-wrap`（全册 0 未包裹表）；全部 `.related` 移至 `<section>` 外部并补齐断链；全册扩展至 203 处 `data-copy` 一键复制并去除 `A~Z` 范围占位复制按钮；补齐 62/62 高频口语中文同义词（`延迟`、`管理员权限`、`连点器`、`屏蔽原键`、`卡键`、`切窗失效`、`换电脑`、`暗黑`、`崩溃日志`、`杀毒误报`、`云同步`、`压枪`、`随机延迟` 等全部命中）；清理 QA 证据体图注与内部术语（`Sidecar`→桥接进程、`脏状态`、`落盘`、`回执`），统一正文 `<strong>`、`<kbd>`、`.tag` 徽章并收敛 `#profiles` 重复红框。
- **Phase 5A（`151098b4`，6 张双主题离线内联 SVG 概念图）**：分别在 `#drivers`（驱动选型决策树）、`#troubleshooting`（排错四路分流图）、`#item-settings`（正常／长按／连发／`⏱(min~max)` 时序图）、`#profiles`（配置层级与内存→磁盘→备份数据流）、`#mouse`（屏幕／`:W` 客户区／`:R` 相对位移坐标系）与 `#regex`（Windows 路径正则 `(?i)^D:\\Games\\Game\.exe$` 五段解剖图）嵌入原创双主题自适应 SVG，全部逐张目视复核并修正像素间距与图注 `\\` 转义。
- **Phase 5B（本次提交，12 张原像素 UI 截图更新）**：在忽略目录 `out/user_manual/observer/` 重新生成 `QKeyMapper.res` 与 `qrc_image.cpp` 并增量编译部署非提权 UI-only 观察助手（Qt `6.8.3` x64 Release，不修改正式源码与 manifest），于私有 Windows 桌面 `QkmManual_788bde4845c44c9783b66496b4ddba57`（`PID=20600`，`DPR=1`，`exit.txt=0`）与 `QkmManual_22ec3005b9b64378bbccbfb134dfb337`（`PID=7040`，`DPR=1`，`ExitCode=0`，仅临时会话 INI 追加 `AutoStartMappingChecked=0`）下捕获原图并留存 `out/user_manual/phase5b_20261210/`，零 `Default` 桌面打扰、零 gsudo 提权。逐张审阅隐私与新主图标后更新 12 张原像素 PNG：`overview.png`（单行演示进程、已保存态、未勾选自动匹配、含 `IbInput设置` 与新主图标）、`hotkeys.png`／`ibinput-entry.png`（557×227 原像素紧裁剪，未勾选自动匹配）、`stage2-auto.png`（557×227 原像素紧裁剪，已勾选自动匹配）、`editor.png`（含 `IbInput...` 与新主图标）、`burst.png`、`ibinput-item.png`、`stage3-sequence.png`、`stage3-macro.png`、`stage4-mapping-advanced.png`、`stage4-general-advanced.png`、`stage4-tray.png`。

最终发布核对：`readme/QKeyMapper使用手册.html` 与 `out/user_manual/release/QKeyMapper使用手册.html` 逐字节一致（`2,050,239` 字节、`SHA256` 前 8 位 `F38C023E`）。Chrome `158.0.8127.108` 与 Edge `158.0.4370.61` 经 `out/tools/playwright/node_modules/playwright-core` 完成**全册 34 章离线遍历**（`56/56` 正文 PNG 解码、`8/8` 内联 SVG 正常、`1440×1000` 与 `390×844` 均 0 横向溢出、0 页面错误、0 外部请求、`随机 延迟` 首位命中 `#sequence-basics`、隔离剪贴板拒绝回退 `window.prompt` 与锚点跳入折叠 `<details>` 自动展开均通过）及 13 项 `verify_phase2.cjs` 交互断言。未覆盖范围：其余次要章节旧截图（共约 20 张非高频弹窗／演示图）继续沿用历史截图（已在 `#sample-limits` 提示）；未改动或验证产品正式 EXE 编译、真实系统剪贴板、真实硬件／驱动与第三方 AI 客户端联调。

## 此前全册优化 Phase 1：P0 纠错与基线对齐（2026-12-10，`07e29cf8`，已发布）

基于 `c4b07508` 对照当前源码完成 8 项 P0 修复（保留全部 240 个既有稳定锚点、57 处内嵌 PNG、零新增外部依赖）：
- 修复 `#faq-devices` 的 Interception 重装系统警告使用未定义 `.callout danger` 导致退化为普通蓝色提示框的缺陷，并将全部 5 处 `.callout warning` 统一为 `.warning`；清理 `style.css` 冗余 `.planned` 与失效 `.search-box > kbd`。
- 修正 `@media print` 去除强制显示全部 `<article>`，使打印行为与 `#shortcut-manual`“打印当前章节”描述一致（Phase 2 再追加可选“打印全册”入口）。
- 补全 `#sequence-basics`、`#add-trigger`、`#format-rules`、`#format-sequence` 的 `⏱(min~max)` 随机区间语法及源码边界（`A⏱(50~70)`、`NONE⏱(100~300)`、英文 `()` 与 `~`、闭区间整数 `1～999999`、禁前导零、仅 `KEY_DOWN` 生效、`⇵` 先按约 20ms 后等待、单步含 `⏱` 禁连发／锁定、需在映射项／序列／宏编辑框手动输入、且全仓仅 `⏱` 支持随机区间）。
- 更正 `#shortcut-mouse` 与 `#floating-window`：关闭鼠标穿透后支持直接左键拖动（无需 Ctrl）、拖动右下角缩放柄改尺寸及左 Ctrl＋左键双击保存设定。
- 修正 `#virtual-special-names`、`#mouse-virtual-stick`、`#gamepad-virtual`、`#format-virtual` 中 `vJoy-Mouse2LS/RS` 与 `Joy-*_2vJoy*` 支持左侧 `@0～@9`、右侧同名映射项 `@0～@3`（省略默认 0 号）。
- 明确 `#sequence-controls`、`#floating-commands`、`#format-sequence` 中两组命令相反的双击规则（`KeySequence*(R✖500)` 须保留精确毫秒，`Unlock/ShowFButton/HideFButton(R✖)` 禁止带毫秒），并补列无参 `KeySequenceToggle`。
- 将 `#commands` 错位插在章中的 `.related` 移至章末；修正 `#add-controls` 错链 `#keynames`、3 处残留将来时草稿句（L139／L216／L516 及 L517 补链）、`#faq-first` 漏提 `IbInput`、4 处无效 `data-full` 与 `#shortcut-table` 空行；在 `#sample-limits` 注明部分截图可能保留早期主图标或少量次要布局差异。
- 同步 `build.py` 的 `REVIEW_DATE = '2026-12-10'` 及 `coverage.md` 的 2026-12-09／2026-12-10 滞后基线。

## 主图标同步更新（2026-12-10）

配合 `QKeyMapper/image/QKeyMapper.ico` 主图标更新，同步替换 `readme/manual/images/QKeyMapper_icon_128px.png`（26,463 字节，用于侧栏左上角 44×44 CSS 像素标识及 `<link rel="icon">` favicon 内嵌）与备用的 `readme/manual/images/QKeyMapper_icon_256px.png`（90,564 字节，未内嵌），未修改手册正文、既有 57 处内嵌 PNG 与原样式／脚本。

正式发布核对：`readme/QKeyMapper使用手册.html` 与 `out/user_manual/release/QKeyMapper使用手册.html` 逐字节一致，生成器全部检查（240 个唯一锚点、全部内部链接、57 处内嵌 PNG、1 处内嵌 favicon、零外部脚本／样式）通过；Chrome `158.0.8127.108` 与 Edge `158.0.4370.61` 经 `out/tools/playwright/node_modules/playwright-core` 离线校验 `quickstart` 深浅主题及 390px 窄屏均通过（页面错误与外部请求均为 0），代表截图（`out/user_manual/icon_update_20261210/`）已自主审阅确认新标识渲染清晰。未覆盖范围：正文既有界面截图未因主图标重拍，未重测未改章节。

## MCP 启停边界、全局映射编辑与无黄框唤出说明修订（2026-12-09，已审阅通过）

结合单实例日常运行反馈、`1-B + 2-A` 定案（代码基线 `05c1a743`）与评审 P3 排错文案补充，修订 `chapters.html` 的 `mcp` 章节 3 处小节（保留全部 240 个稳定 ID、既有 57 处内嵌 PNG 与原样式／脚本，零新增截图）：
- **`#mcp-pairing`（第三步权限表与提示）**：在权限表中明确「更改映射与软件设定」空闲时支持编辑与保存全局按键映射（`QKeyMapperGlobalSetting`，拦截 `Run(...)` 与启停触发行）、「开始与停止映射」的精确启停边界（不停止手动／自启的全局或已匹配映射），以及「显示窗口」支持已绑定实例无黄框唤出；并在表下方补充“手动停止全局映射进入空闲后可由 AI 编辑保存”的简明提示。
- **`#mcp-multi-target`（目标确认与外框）**：补充已绑定主窗纯唤出的无黄框模式说明（存在待确认切换目标时显式指定已绑定目标），以及无待确认切换时按目标与展示代次取消黄框不解绑的边界说明。
- **`#mcp-troubleshooting`（排错）**：新增两行高频排错条目（“已授予启停权限但无法停止全局／手动映射 `unsupported_capability`”与“主窗口黄色闪烁外框一直闪不停”，并明确需同时升级 `QKeyMapper.exe` 与配套 `qkeymapper_mcp.exe` 并以无黄框模式 `purpose="show_only"` 唤出已绑定主窗口，默认确认展示仍亮 5 分钟闪烁外框），同步更新检索关键词。

正式发布核对：`readme/QKeyMapper使用手册.html` 与 `out/user_manual/release/QKeyMapper使用手册.html` 逐字节一致（`1,973,649` 字节、`SHA256` 前 8 位 `59F63B6D`，240 个唯一锚点、57 处内嵌 PNG、零断链、零外部脚本／样式）。Chrome `158.0.8127.108` 与 Edge `158.0.4370.61` 经仓库内 `out/tools/playwright/node_modules/playwright-core` 离线回归覆盖 `mcp`、`troubleshooting`、深浅主题、390px 窄屏、新检索词（`QKeyMapperGlobalSetting`／`unsupported_capability`／`无黄框`／`黄框闪不停`／`手动停止`／`show_only`）、图片放大／Esc、返回按钮与 `.copy-block-btn` 隔离剪贴板检查，页面错误与外部请求均为 0，受改小节截图（`out/user_manual/mcp_show_only_20261209/section_shots/` 与 `out/user_manual/mcp_show_only_p3_20261209/`）已自主审阅。未覆盖范围：第三方 AI 客户端真实交互、未改章节全册逐节重测。

## 此前 MCP 首次接入与单实例配对引导修订（2026-12-08，已审阅通过）

结合日常单实例实机接入反馈与 r1 审阅收口，修订 `chapters.html` 的 `mcp` 章节（保留全部 240 个稳定 ID、既有 57 处内嵌 PNG 与原样式／脚本，零新增截图）：
- **`#mcp-setup-client`（第二步）**：移除“单副本直接连接”误导表述，按单／多实例场景清晰分流——日常只固定使用 1 份 QKeyMapper 首推 **固定单目标持久模式（`--executable` + `--persistent-target`）**（首次批准及后续新 Sidecar 会话重启均可免黄色确认外框直连，普通读写不要求「显示窗口」），多实例／多目录切换推荐 **零参数自动发现模式（`args = []`）**（明确说明即使仅运行 1 个副本，每个新 Sidecar 会话首次操作前也需走黄色闪烁外框确认并授予「显示窗口」）；同步更新方式 A 一键复制提示词与方式 B 四类客户端（Codex、Antigravity／JSON、Claude Code、DeepSeek Harness）配置示例，并将零参数 JSON 与 TOML 示例拆分为两个各自可直接解析的独立复制块，同时在方式 A 下方新增醒目刷新提示（配置后先重载 MCP 服务，仍未出现时完整退出含托盘后台进程并重启 AI 客户端、新开空白对话）。
- **`#mcp-pairing`（第三步）**：升级首次连接／配对／绑定引导提示词，要求 AI 按接入模式列出最小权限并在用户回复“已批准”后立刻查询连接状态（零参数待确认时主动调用窗口展示亮黄框）；在 `mcp-control-connected.png` 下方补充两种模式 `[已连接]` 的状态对照，并细化「显示窗口」权限勾选时机。
- **`#mcp-multi-target`（目标确认）**：保留原锚点，标题更新为“零参数模式的目标确认与黄色闪烁外框”，明确“每个新的 Sidecar 会话首次操作目标前（及同会话切换副本时）均需重新确认目标”与前台置前复核说明，并附回链 `#mcp-setup-client` 的固定单目标改配入口。
- **`#mcp-troubleshooting`（排错）** 及 `#mcp-overview`／`#mcp-enable`／`#mcp-credentials-security` 同步：排错表顶部新增“配置后客户端看不到 `qkeymapper` 服务”与“显示 `[已连接]` 但 AI 报 `target_not_bound`”两行，目录迁移／换目录行同步提示固定单目标模式需一并更新 `args` 中的 `--executable` 路径，并统一“无需手动复制 `instance.json`”与凭据回退表述。

正式发布核对：`readme/QKeyMapper使用手册.html` 与 `out/user_manual/release/QKeyMapper使用手册.html` 逐字节一致（`1,970,299` 字节、`SHA256` 前 8 位 `2C82CC82`，240 个唯一锚点、57 处内嵌 PNG、零断链、零外部脚本／样式）；`#mcp-setup-client` 内全部 4 个 JSON／TOML 配置复制块均直接通过 `json.loads` / `tomllib.loads` 语法校验（含独立零参数 JSON 与 TOML `args=[]`）。Chrome `158.0.8127.108` 与 Edge `158.0.4370.61` 经仓库内 `out/tools/playwright/node_modules/playwright-core` 离线回归覆盖 `mcp`、`troubleshooting` 与全部受改小节（`mcp-setup-client`、`mcp-pairing`、`mcp-multi-target`、`mcp-credentials-security`、`mcp-troubleshooting`）、深浅主题、390px 窄屏、新检索词（`多目录切换`／`固定单目标`／`重启AI客户端`／`移动或重命名`／`target_not_bound`）、图片放大／Esc、返回按钮与 `.copy-block-btn` 隔离剪贴板检查，页面错误与外部请求均为 0，代表渲染图（`out/user_manual/mcp_ux_20261208/`、`mcp_ux_20261208_sections/`、`mcp_ux_20261208_final/`、`mcp_ux_20261208_r1_preview/`）已自主审阅。未覆盖范围：第三方 AI 客户端真实写配置／热重载与系统剪贴板、未改章节全册逐节重测。

## 此前 AI / MCP 控制章节补充与 Playwright 工具固化（2026-12-07，已审阅通过）

新增 `mcp` 一章八节（侧栏序号 22，原 22～25 顺延为 23～26，原有稳定 ID 全部保留），以 64 位 Windows 10／11 Release 包根目录单文件 `qkeymapper_mcp.exe` 为准（明确 `Qt5_x86`／Win7 不支持 MCP），正文不写死内部工具数或能力数。内容覆盖能力与人机安全分工、托盘／通用高级设定双入口启用、默认零参数多实例与固定单目标接入（每项可交 AI 的步骤均提供「可一键复制提示词让 AI Agent 自动配置」与「手动配置」双路径，手动示例涵盖 Codex、Antigravity／Claude Desktop／Cursor、Claude Code 与 DeepSeek Harness `dsh` `cordis.patch.yml`）、60 秒配对核验与五项权限、事后“授权窗口权限”与撤销、4 像素 `#FFD400` 黄色闪烁确认外框、8 条覆盖虚拟手柄／窗口匹配／连发锁定／序列多 Tab／IbInput 与悬浮准星等高频场景的实用提示词与保存规则、凭据存储／失效条件／安全边界及排错表；并同步 `#general-advanced`、`#startup-tray`、`#faq-first`、`#glossary` 与 `#whole-outline` 交叉入口。

交互与技能维护同步更新：在 `style.css` 与 `manual.js` 新增多行提示词／配置块一键复制控件（`.copy-block` / `.copy-block-btn`，复用 Clipboard API 与 `window.prompt` 纯文本回退，打印自动隐藏按钮，不改动 `#keynames`／`#parameters` 既有行内复制逻辑）。同时固化仓库技能 `qkeymapper-manual-update`：`check_browser.cjs` 支持自动探测仓库被忽略路径 `out/tools/playwright/node_modules/playwright-core`、修复相对 `--module` 路径解析并新增 `.copy-block-btn` 隔离剪贴板检查；`SKILL.md` 与 `references/tools.md` 明确缺失时可按需在 `out/tools/playwright` 安装 `playwright-core`（不下载额外浏览器、不改全局环境，安装时向用户明确反馈）。

6 张中文深色配图（更新 `stage4-general-advanced.png`，新增 `mcp-control-enabled.png`、`mcp-control-pairing.png`、`mcp-control-connected.png`、`mcp-window-permissions.png`、`mcp-target-frame.png`）全部在非提权私有桌面 `QkmManual_12426ee96af44a028315e294cef305e8`（2560×1440、DPR 1、中文、深色、默认缩放、隐藏真实办公进程）通过适配当前 `main.cpp` 的 UI-only 观察助手捕获并正常退出 `0`（不启 Hook／Interception／真实映射，不改产品源码与正式 manifest，零 `Default` 桌面打扰）。按用户确认的子方案 A，仅在观察副本内将 `连接信息文件` 与 `系统核实的程序` 两处只读文本框显示为中性 Release 示例路径并在图注明示示例；`mcp-target-frame.png` 按同一时点记录的 `DWMWA_EXTENDED_FRAME_BOUNDS` 与 `overlayWin` 坐标（`1132×754`）将真实 `TargetPromptFrame` 渲染外框叠加于真实主窗 `PrintWindow` 原图，未重绘控件或缩放像素。原图留 `out/user_manual/mcp_20261207/captures/`，6 张审阅后原像素 PNG 复制进 `images/`。

正式发布核对：`readme/QKeyMapper使用手册.html` 与 `out/user_manual/mcp_20261207/final/QKeyMapper使用手册.html` 及 `out/user_manual/release/QKeyMapper使用手册.html` 逐字节一致（`1,964,105` 字节、`SHA256` 前 8 位 `B3CF46B6`，240 个唯一锚点、57 处内嵌 PNG、零外部脚本／样式）。与已审阅预览（`1,964,114` 字节）相比，仅 3 处“审阅预览”恢复为“正式版”；正文、图片、索引与脚本字节不变，复用上述双浏览器与编码核对结果。`prepare_probe.py --self-test` 通过。Chrome `158.0.8127.108` 与 Edge `158.0.4370.45` 通过 `out/tools/playwright/node_modules/playwright-core`（自动探测与相对 `--module` 双校验）离线回归 7 章（`mcp`、`advanced`、`interface`、`troubleshooting`、`glossary`、`roadmap`、`keynames`）及二轮 DeepSeek Harness／高频提示词补验、深浅主题、390px 窄屏、检索词精确落点、图片放大／Esc、返回按钮、`.copy-block-btn` 成功／拒绝／缺失 API 隔离剪贴板回退及 `#keynames` 既有行内复制无回归均通过（页面错误与外部请求均为 0），代表渲染图已自主审阅。未覆盖范围：第三方 AI 客户端（含 DeepSeek Harness）真实改写配置实操、真实系统剪贴板、未改章节全册逐节重测、Win10 正式三包与跨机运行。

## 此前 v1.1 IbInput完整说明（2026-11-09，已正式发布）

新增 `ibinput` 一章九节，统一说明G HUB／雷蛇驱动准备与安装、发送方式入口、A→B练习、全局后端／自动顺序及启动前回退、刷新与连接检查、键鼠能力、G HUB近似绝对定位、混用／回环／释放保护、雷蛇手动驱动包与排错。G HUB精度只在本章主要说明，鼠标、驱动、映射项、术语及排错入口链接引用；未为绝对定位单独制作另一份手册。

雷蛇说明先检查现有兼容通道；已有设备／Synapse用户不直接替换驱动。包仅Qt6_x64／Qt5_x64、64位Win10／Win11，不支持Win7／x86／ARM64，安装／移除均为用户自行执行；CMD和管理员PowerShell分别选择NSimSun字体。来源背景核对上游README／issue #7，产品能力以本分支源码和主计划记录为准，不从上游旧版本限制外推当前配套补丁结果。

用户首轮审阅要求另补集中安装说明，已新增ibinput-drivers：已有G HUB直接复用、未安装从官网获取当前Windows版本、安装后检测／检查；雷蛇按现有接口与兼容条件处理。修订稿已再次审阅并获批准，正式HTML从该版本生成。

三张新图为当前源码的UI-only观察副本：中文、深色、2560×1440、DPR1、自有QkmManual私有桌面；实际窗口正常显示，个人进程列表仅保留明确标注的演示窗口。只编辑隔离INI，未开始映射／连接检查／真实输入。原图保留 `out/user_manual/ibinput-20261109/captures`，审核PNG原像素复制到images。正式产品manifest不变；观察副本的asInvoker处理仅遵循技能既有机制。首次捕获因传入相对输出路径失败，改用绝对路径后通过；没有因此改用Default。

观察助手部署补齐当前产品新增的IbInputSimulator.dll；实际增量构建／启动／三图捕获及正常退出通过，技能基础quick_validate通过，不将结构检查当作运行验证。原有全册稳定ID、风险警示和既有截图保留；新增侧栏入口并顺延后续序号，正文图片继续可放大。

预览：`out/user_manual/ibinput-20261109/QKeyMapper使用手册.html`。生成器已检查231个唯一ID、内部链接、51处PNG及无外部脚本／样式；最终单HTML 1,691,836字节。Chrome156.0.8078.80／Edge156.0.4314.58离线检查11个受影响小节、深浅主题、390px、图片放大／Escape和返回通过，页面错误／外部请求均0。截图发现步骤内strong被原样式分成块，已仅将新章的行内强调改为b，重建后复查首节及两浏览器交互通过；其他未变小节复用首轮。八个检索词确认可选中对应IbInput小节；“IbInput”沿现有顺序先列映射项入口，未改全册搜索排序。复制控件／其他章节交互沿未变脚本的既有证据，不称本轮全部重测。配图不是驱动输出证明；A3和原IbInput各产品自动验证范围仅见唯一主计划34节及各历史切片。未执行Win10 Release打包、其他指针设置／多屏实机或可选实体手柄补验。

## 此前v1.0状态（2026-10-20，历史）

## README内容补充（2026-10-20，已审阅通过）

在HEAD `0effdb98` 对照中文README的六类内容：免责声明、软件使用须知、软件使用建议、已知问题、B站合集、QQ群与二维码。Interception风险、系统筛选键和手柄左键点击标题栏卡住已有主要说明，本轮补齐缺口并用内部链接串联，不改产品或README。

快速上手新增须知、建议、免责声明三个可搜索小节；驱动章补Win7 v1.16.116入口及vJoy共存排查，筛选键章补Windows手动入口，排错章增加已知问题索引。新增“教学视频与咨询”章及侧栏／全册入口；群号906963961和原二维码来自仓库README／screenshot，复制原PNG到images并内嵌，保留群号搜索回退。B站沿用README合集网址，不把视频写成当前版本的实测结果。

免责声明对照仓库LICENSE及GNU GPLv3，保留无担保、责任、安全与合规提示；区分项目不鼓励商业使用的立场与GPL授予的权利，按适用法律／书面约定限定免责，不把运行软件写成必须接受GPL的条件。运行库按程序位数选择，旧系统需另核对安装包支持范围；微软运行库说明及ViGEm上游／项目Win7资源已查阅。既有Interception红色警示、用户报告与不保证恢复的边界不变。

预览：`out/user_manual/release/QKeyMapper使用手册.html`；本轮浏览器及检查证据放`out/user_manual/readme_coverage/`，已审阅原预览保存为`approved_preview.html`。不启动产品、安装／卸载驱动、改变系统设置或使用Default桌面，不验证实际QQ群加入、视频播放及旧系统兼容。本轮用户已明确批准发布及本地提交；后续修订仍遵守下方审阅流程。

预览检查已完成：已审阅单文件1,528,714字节、48处PNG引用、221个唯一ID，生成器内部链接／资源检查通过；原有ID及Interception严重风险／编号／电源和手柄标题栏主要说明完整保留，当时README／发布HTML未改，UTF-8无BOM／LF及diff检查通过。Chrome155.0.8059.84、Edge155.0.4283.62离线检查8个受影响小节、深浅主题和390px，页面错误／外部请求均为0；六类搜索均能到达对应小节，侧栏键盘入口、代表链接返回、原二维码字节一致性、放大及Escape通过，代表PNG已审阅。尺寸自检曾发现新标签高度误填366，已按原PNG的357×375纠正；最终重新生成并重验二维码和须知，其余未变小节复用首轮检查。发布阶段只恢复正式版状态，从同一维护源生成发布副本并与已审阅预览比较；正文、图像与交互不变，复用上述浏览器结果，未验证范围不变。本轮形成独立提交切点。

发布核对通过：从维护源生成的正式HTML为1,528,705字节、48处PNG引用、221个唯一ID，与已审阅预览仅三处状态文字不同；out正式预览与发布副本逐字节一致，原二维码及UTF-8无BOM／LF不变。本轮当前检查为重新生成、一致性、编码与提交范围；浏览器结果复用上述已审阅内容的验证，不重复产品门禁。

## 使用仓库技能维护

在Codex调用 `$qkeymapper-manual-update` 并说明希望修订的内容，例如“补充分类筛选例子并更新配图”或“为新增功能补教程及搜索词”。技能位于[SKILL.md](../../.agents/skills/qkeymapper-manual-update/SKILL.md)，可复用工具及依赖说明见[tools.md](../../.agents/skills/qkeymapper-manual-update/references/tools.md)。其他Agent也可按这两个入口执行，不依赖本会话或旧out。

新PC拉取后，正文生成只需Python 3.9+；浏览器检查另需Node／Playwright及已安装的Chrome／Edge，新截图另需Qt6／MSVC／Windows SDK／PowerShell 7。工具支持传入本机路径，不随仓库分发EXE、DLL或构建缓存，也不依赖被忽略的plan发布包。修订完成后提示用户审阅并批准更新发布HTML及本地提交；明确批准后直接生成并本地commit，不重复确认、不推送。仅调用技能或确认文字正确，不扩大为提交、驱动操作或Default输入授权。

## 生成单文件

维护端需要 Python 3.9 或以上，仅使用标准库：

```powershell
python readme/manual/build.py
```

默认输出到 `out/user_manual/release/QKeyMapper使用手册.html`。也可用 `--output` 指定生成文件。

用户审阅并明确批准更新发布文件及本地提交后，执行：`python readme/manual/build.py --output readme/QKeyMapper使用手册.html`。维护源与该发布HTML一起提交，避免内容不同步；日常预览仍使用out，不在每次草稿编辑时覆盖发布副本。不手工编辑生成文件，不自动推送。

发布时只复制生成的HTML，不需要随包附带本目录、Python、图片文件夹或Web服务器。正文、样式、JavaScript、PNG和手柄SVG图示均已内嵌。外部参考链接仍需联网，不属于离线资源。

在线查阅支持：
- 官方在线站点（GitHub Pages）：`https://zalafina.github.io/QKeyMapper/`（由 `.github/workflows/deploy-manual.yml` 在推送 master 分支时自动发布）。
- 国内免翻墙镜像（Cloudflare Pages）：`https://qkeymapper.pages.dev/`（关联 master 分支自动同步发布，国内直连高速免翻墙）。
- 离线场景：直接在本地电脑双击 `readme/QKeyMapper使用手册.html` 单文件即可在任意浏览器中离线打开使用。

## 文件与更新

- `chapters.html`：分章正文及可检索关键词。每个article有稳定ID及data-title；直接子section用于搜索分段，须有唯一ID。
- `shell.html`、`style.css`、`manual.js`：外壳、视觉和离线交互。常用查阅入口在搜索期间也保持可见。
- `images/`：审核后的真实截图。正文通过 `data-src="images/文件名.png"` 引用，打包时内嵌；首次进入相应章节才加载。
- `coverage.md`：从当前界面和源码盘点的覆盖表；“规划中”不表示已编写或验证。
- `build.py`：集中维护手册版本、编写状态、软件核对基线和核对日期，生成时替换页面标记。
- 左上角标识与浏览器favicon复用用户提供的`images/QKeyMapper_icon_128px.png`并内嵌；标识显示44×44 CSS像素，256px原图保留备用，本版不重复内嵌。较小PNG可减少体积，无需额外分发图标文件。生成器支持正文懒加载`data-src`和标识立即加载`src`两种内嵌PNG，不放宽外部脚本或样式限制。浏览器可能缓存旧图标，必要时关闭标签页后重新打开。

正文中的内部链接须指向现有ID，生成器会检查重复ID、失效锚点、未内嵌图片与外部脚本／样式。不要手动修改生成HTML来代替源文件更新。

正文面向最终用户，不放制作阶段、截图来源批次、观察助手／私有桌面、校验过程及Review／交接叙述；这些记录留本说明、覆盖表、计划或会话。对用户有用的软件版本、外观差异、操作前置及兼容风险仍保留。速查中的代码链接以主题链接色、边框和常显下划线区分；搜索下方明确说明“按 / 聚焦搜索”，它是快捷键提示，不是功能按钮。

按键名称及参数索引的链接代码旁有独立“复制”按钮，点名称导航、点按钮复制原文；全角“／”分隔的候选写法拆开提供，名称内的ASCII斜线不拆。成功有文字反馈及读屏提示；浏览器不提供或拒绝Clipboard API时打开纯文本框供Ctrl+C手动复制。窄窗口可把按钮换到下一行，打印隐藏复制控件。检查自动复制请求时隔离接口，不改用户系统剪贴板；不要把接口替身检查写成所有系统实际剪贴板验收。

按键／参数表有详细教程时，名称或格式示例直接链接到主要说明；普通字母键等没有独立教程的内容保留简述。右下角“返回”使用浏览器历史，恢复内部跳转前的章节及滚动位置，支持连续返回；直接打开时没有上一处则不可用，不主动离开手册。浏览器前进／后退也可使用。历史API受限时禁用该按钮，保留普通链接与搜索。阅读状态不写入产品INI。

## 阅读主题与排版

手册提供深色、浅色两种阅读主题，分别参考Nord的冷灰蓝和Notion／One浅色的柔和中性色，不承诺逐色复刻。首次默认深色；浏览器允许时，用本地存储的`qkm-manual-theme`记住选择。文件移动、浏览器或本地文件存储策略变化可能使偏好失效；读写受限时仍可在本次页面切换，不写入QKeyMapper的INI。

两种主题共用布局和语义颜色变量；正文及目录17px，侧栏副标题、版本、分组、搜索、常用入口与页脚说明，以及正文图注、标签、速查表和补充文字均至少16px。用语义颜色、字重和留白区分用途；桌面侧栏324px，较窄桌面300px，手机布局保留可读字号。切换不重新路由或清空搜索。风险警示、应急停止和键盘焦点须在两种主题下清晰可见，打印使用浅色样式。软件截图始终保留真实深色图像，不随阅读主题反色。

静态标签（新手入门、完整样章、样章、规划中等）统一无边框、柔和填色与胶囊形状，没有点击、悬停或键盘焦点行为。主题等功能按钮保留边框、手型、悬停、选中与键盘焦点。“配图：中文／深色”仅描述软件截图，不表示手册当前主题。

## Interception电源建议

原始参考为`plan/readme/Windows_USB键鼠防死锁设置指南.md`，保留原文。本手册采用分层建议：优先评估快速启动；USB选择性暂停与相关集线器省电作为症状相关的兼容排查。说明启动速度／耗电取舍、原值记录和还原，保留微软一般建议及其来源链接。不采用“永久杜绝”“100%稳定”等保证，不将用户报告中的怀疑写成已定位原因，不据此改变系统或复现驱动失效。

## 现有参考文档整合

三份旧文档的迁入归属见`coverage.md`。正则操作内容、名词与按键名称、参数指南20类已按当前源码核对并整合；阶段6新增统一索引、快捷键与排错，补充遗漏的事件、录制控制、Fn／屏蔽、发送前缀及系统功能边界。教程链接唯一的主要说明，不重复复制整张速查表。发布HTML已包含这些用户查阅内容，不需要同时分发三份参考文档；原文继续保留作维护对照，未经授权不删除旧文件或改写其他发布入口。

## 截图规范

### 手柄位置图与完整名称补充（已审阅通过）

2026-10-19在源码d0085a28工作区核对：左侧手柄列表75项（其中73个Joy名称、2个vJoy鼠标转换入口），右侧40个vJoy名称（含4个待填参数模板）。物理／虚拟章节分别提供原创内嵌SVG位置图和完整名称表；26个基础虚拟输出逐项列出，参数命令链接原教程。额外编号、背键及转换命令不强行安排到通用手柄图上。统一速查仍链接唯一主要说明，原有锚点保留。

手柄为说明用途的矢量图，不是真实软件截图或设备连接证据；两种阅读主题共用柔和白色外壳与深灰按键，外部文字／引线随主题变化。窄窗口图示可通过触控／键盘左右滚动，新增表格改为逐行纵向呈现。图中使用01～12关联表格，避免部分Windows字体对大于10的带圈数字显示不清。SVG直接维护在正文，样式仅限controller类；无需额外资源文件或生成依赖。

当前检查：源码清单比对、生成器、Chrome／Edge离线深浅主题、390px布局、图中文字边界、SVG二倍缩放布局、键盘横向滚动、代表搜索落点、旧截图放大／Escape、历史返回及既有速查复制请求。复制检查使用隔离接口，不触碰系统剪贴板。证据在`out/user_manual/gamepad_reference/`，预览为`out/user_manual/release/QKeyMapper使用手册.html`；不启动产品、驱动或Default桌面，不代表真实手柄、游戏、旧浏览器或跨机验证。

审阅通过后按明确授权，将维护状态恢复正式版并从维护源重新生成发布HTML；正文与已审阅预览保持一致，仅状态文字变化。发布副本与维护源同步本地提交，不推送；上述未覆盖项不变。

### 软件界面截图

统一中文、深色主题、软件默认比例、系统2560×1440／100%。唯一例外是介绍主题切换时的深浅对照图。保留原始截图，图片文字必须清晰；不要用生成图替代实际界面。

本批图片为Qt6普通Release产品源码配隔离观察入口，临时asInvoker副本在真实私有Windows桌面捕获；未启用键盘Hook、Interception循环或实际映射。添加、编辑和保存使用实际产品入口，保存仅作用于专用INI。

总览图调整了进程列表列宽，仅展示隔离环境中的辅助进程，没有办公窗口；未伪造游戏运行或测试输出。录入区域与快捷键图是相应完整截图的像素裁切，编辑窗为完整截图。原始PNG、窗口状态及构建记录保留在 `out/user_manual/`，不要把该目录的测试EXE或INI打入release。

修改正文后检查步骤与图片一致，特别是A → B方向、未勾选自动匹配、停止快捷键、连发时间和是否保存。风险文字不能改成“安全模式必能恢复”“固定USB接口就一定安全”或“QKeyMapper会自动屏蔽物理手柄”。

## 分阶段交付与停止点

阶段0为已确认的快速上手、添加映射、映射项设定，以及术语、应急停止、测试工具、Interception风险／电源建议和手柄边界。阶段1新增映射表／Tab／共通管理与配置／保存／备份／导入导出。阶段2新增进程／窗口匹配、配置图标、自动匹配及正则速查；忽略规则放在章末高阶技巧，明确普通用户无需更改。完整目录持续区分已提供和规划中内容。

每阶段交付同一路径最新HTML、独立阶段快照、简短新增清单，更新计划与coverage后暂停；用户确认后才开始下一阶段。技能及v0.7维护基线已按授权本地提交7f4be3b3。阶段6及阅读／复制补充已获用户批准，定为v1.0并生成readme发布文件，本次按授权一起本地提交，不推送。后续修订遵守上方审阅批准流程。

### 阶段6交付

新增按键名称、参数格式、快捷键和常见问题四章，保留所有旧锚点。普通键79条压缩展示行涵盖154个实际名称；按当前左右侧选择列表核对342个唯一基础名称（按侧计496项），不是全部参数组合或硬件效果验收。参数索引36行关联20类原指南及补充命令。未增加配图，沿用47处已审核PNG引用。

本轮生成检查与Chrome／Edge离线检查覆盖八个代表章节、深浅主题、390px、搜索与图片放大；另核对14个搜索词的预期落点及返回导航边界。23项新增命令格式经现有产品校验器核对，没有发送输入或执行系统命令。产品及截图助手未改，不重复产品构建、静态或ASan。原始检查与候选快照留`out/user_manual/stage6/`；旧系统／浏览器、真实硬件及第二台PC仍未实测。

### 既往制作记录（不是新PC依赖）

以下保留各阶段当时的制作方法与证据位置。新PC使用上述技能及其维护工具，不需要迁移这些历史out目录或EXE。

阶段1的新增PNG来自同一真实私有桌面、普通权限观察入口与专用INI；表格裁切保留原像素。辅助入口调用实际排序、复制、粘贴、单表导入导出、配置保存及导入导出流程。导入文件路径／分组通过观察入口载入，后续由真实对话框确认，不代表已实操原生文件选择器；没有启动映射或驱动循环。不要在用户手册正文中堆放这些维护端验证细节，覆盖限制记录在阶段交付说明中。

阶段2增加4张真实深色截图（进程列表、窗口信息、自动匹配及内置忽略规则查看）。受控“星际练习场（演示）”与截图助手共用进程，不代表游戏已运行；图标来自用户提供文件。正则示例使用Qt实际引擎核对正反样本；没有启动实际自动映射、操作驱动或修改用户INI。共享字号变化检查已有章代表页面、两种阅读主题、窄窗口和长表达式；图片查看器与搜索沿用既有实现。

阶段3采用当前图标资源的普通Qt6观察入口，增加5张配图，重拍主窗口、映射项、连发及忽略规则4张旧图；其他仍准确的局部图沿用旧版本并在手册说明。坐标拾取器按实际中文入口“显示坐标采集悬浮窗”描述。宏添加、序列回填与48项参数语法在隔离实例核对；录制图保持等待状态，拾取图展示入口，不代表硬件录制、拖动、后台鼠标、Run或音量效果已验证。

阶段4新增三章、18个检索小节、11张深色编辑界面配图。说明三套43个新托盘图标与原14个选项、四状态、自定义ICO复制目录及图标优先级；区分全局／配置／Tab／映射项设定、即时内存变化／应用检查点／磁盘保存，以及四类运行辅助用途。首次练习、手动切换和自动匹配均加强“保存设定”提醒。12项悬浮／面板／准星命令格式由实际产品校验器核对；截图不等于实际游戏或桌面运行效果。

当前UI观察入口复用阶段3编译产物，本轮无构建；PID11760在真实私有桌面完成窗口打开、参数采样与PrintWindow捕获，已正常退出0。专用INI，未启动实际映射、Hook／Interception循环、Default输入或系统设置操作。浏览器轻量检查、原始PNG及边界记录在`out/user_manual/stage4_v06/review.md`。

交付后等待用户确认，不自动铺开其余章节、不自动提交或推送。制作计划位于 `plan/readme/qkeymapper_user_manual_plan.md`（忽略目录）。

v0.6.1只展开原table-filter小节，增加四个检索分段和四张深色配图：完整分类表、批量输入、筛选菜单及结果。以实际四行练习核对单条／批量分类、复用／清空、全不选／多选／空白／全选、禁用行叠加与保存；不说明Ctrl离散选择，保持当前连续选区规则。菜单PNG按同一时点记录的位置叠在实际主窗口PNG上，属于私有PrintWindow捕获合成，未重绘控件、伪造选项或缩放像素。

截图助手仅在out内做局部适配／增量构建，普通Qt6产品源码未改。第一批夹具末行缺换行造成演示Tab名拼接，已修正；早期窄列配图未采用，最终图片完整显示分类文字。原始证据和轻量检查在`out/user_manual/category_v061/`及`captures_category/`，保留原阶段快照。未启动映射或占用Default，未运行产品全量门禁。

阶段5新增四章并展开既有手柄／Interception两章，增加25个检索小节及8张真实深色配图；包含物理输入、玩家后缀、模拟量／虚拟输出、鼠标转摇杆、陀螺仪／触摸板、驱动差异、多键鼠设备步骤和Forza。严重驱动风险与Windows电源建议完整保留；设备禁用确认、输入路径／虚拟设备启用的即时副作用单独强调。

本轮复用当前Qt6普通UI观察EXE，无构建。私有实例仅查看设备列表并取消、编辑参数／添加一条Joy输入，不连接物理手柄、不启用虚拟设备／多键鼠、不安装驱动、不运行实际映射或游戏。27项右侧格式由产品校验器核对（21接受、6拒绝）；Forza THR按当前0.00001～1000／最多5位小数修订。新图为实际编辑窗，真实手柄／传感器与游戏效果仍缺少验证；不会用配置截图补作硬件证据。交付与来源见`out/user_manual/stage5_v07/review.md`。

集中驱动准备修订已完成：Chrome／Edge对ibinput、ibinput-drivers、ibinput-start、ibinput-razer四个目标的浅深主题／390px及离线交互通过，新安装／版本／驱动准备三词加原八词共11个目标选择通过；代表PNG已查看。当前预览1,691,836字节、231个唯一ID，其他未变内容复用首轮证据，修订稿已获用户明确批准。


正式发布核对：readme/QKeyMapper使用手册.html与out/user_manual/ibinput-20261109/final内副本逐字节一致，1,691,827字节。与已审阅预览相比，仅三处“审阅预览”变为“正式版”；正文、图片、索引及交互字节不变。生成器再次通过，浏览器结果复用已批准内容的定向检查，未重跑产品测试或Win10 Release打包。此手册版本不等同软件已经发布v1.5.1。
