# 手册功能覆盖表

当前新增范围：v1.3（正式版，2026-12-28，源码基线 `master@8f607ad8`，`v1.5.0.20261018 + IbInput + MCP + SDL3 + 鼠标／虚拟摇杆独立调速 + 多虚拟手柄同步`）。当前预览为 `out/user_manual/release/QKeyMapper使用手册.html`（`2,211,498` 字节、`SHA256` 前 8 位 `30C7CF32`、34 章、288 个唯一锚点、59 处内嵌 PNG / 57 唯一、8 处内联 SVG，待审阅批准后同步生成发布副本 `readme/QKeyMapper使用手册.html` 并本地提交，不推送）。状态只描述文档覆盖，未改原有各功能的产品／硬件验收结论。

- **2026-12-28 多虚拟手柄同步进阶用法补充（`joy2vjoy_multi`、`mouse2vjoy_multi`）**：在 `#gamepad-virtual` 与 `#mouse-virtual-stick` 分别增加简洁的“进阶用法：同步控制多台虚拟手柄”提示框（覆盖 6 个 `Joy-*_2vJoy*` 通道与 2 个 `vJoy-Mouse2LS/RS` 入口的 `+` 组合多目标语法、同名／禁重复／禁前缀及 `⏱` 与序列限制、独立目标掩码、中间目标不可用不阻塞与归中／断开释放边界，并提供一键复制示例）；同步更新 `#virtual-special-names`、`#virtual-targets`、`#mouse2vjoy-sensitivity-override`（修正旧单鼠标共享规则表述）及 `#format-virtual` 速查与检索词。Chrome `159.0.8154.113` 与 Edge `159.0.4402.78` 离线检查 6 处受改节深浅主题、390px 窄屏、5 组检索词落点、灯箱放大／Esc、返回按钮与行内复制替身均通过（页面错误与外部请求 0），代表渲染图已自主审阅。

- **2026-12-19 MCP 在线自动升级占用排错补充**：在 `#mcp-troubleshooting` 补充在线自动升级因 AI 客户端占用 `qkeymapper_mcp.exe` 导致 ZipUpdater 提示“复制文件到目标路径失败！”的排查条目与检索词（覆盖旧版关闭／重启客户端或手动解压覆盖、新版更名热替换与 `update_files\zipupdater_error.log`）；Chrome `159.0.8154.60` 与 Edge `159.0.4402.70` 离线检查 `#mcp-troubleshooting`／`mcp` 深浅主题、390px 窄屏及 3 组新检索词首位落点均通过（页面错误与外部请求 0）。

- **2026-12-19 虚拟手柄摇杆灵敏度独立覆盖与 `Mouse2vJoy-Speed[...]` 动态调速修订**：在 `virtual-gamepad` 章新增主教程 `#mouse2vjoy-sensitivity-override`（单行独立灵敏度 `跟随配置`/`0～50000`、与 `Key2Mouse` 同排即时互斥切换、`0` 轴忽略鼠标增量且不等同 `Mouse2vJoy-Hold` 的回中边界、不改单鼠标共享目标虚拟手柄与通配路由规则、旧配置与 `KMC1` 兼容；`Mouse2vJoy-Speed[120]/[400,200]/[X=400,Y=200]/[X=200]/[Y=0]` 录入与合法语法、FPS 按住／切换 `vJoy-Key11(LT)+Mouse2vJoy-Speed[120]` 开镜双灵敏度可照做示例、三层按轴独立回退优先级、锁定／禁连发与 `↓`/`↑`/`⇧`/`↕`/`⇳`/`⇵`/`！` 跨行及序列中断边界，以及 IbInput 冲突保护边界），同步更新 `#item-other-options`、`#mouse-speed-override`、`#virtual-special-names`、`#mouse-virtual-stick`、`#ibinput-rules`、`#keys-gamepad`、`#format-virtual`；在非提权私有桌面虚拟副屏捕获审阅新增 `836×549` 100% 原像素中文深色 PNG（`mouse2vjoy-sensitivity-override.png`）；Chrome `159.0.8154.60` 与 Edge `159.0.4402.70` 经 `out/tools/playwright/node_modules/playwright-core` 离线检查受改节、深浅主题、390px 窄屏、7 组新检索词落点、灯箱放大／Esc、返回按钮与行内复制替身均通过（页面错误与外部请求 0），代表渲染图已自主审阅并复验。

- **2026-12-18 独立鼠标移动速度覆盖与动态调速修订**：在 `mouse` 章新增主教程 `#mouse-speed-override`（单行独立速度覆盖 `跟随配置`/`1～99`、多行同向按住与摇杆分别设速、旧配置与 `KMC1` 兼容；`Key2Mouse-Speed[5]/[8,4]/[X=8,Y=4]/[X=8]/[Y=4]` 录入与合法语法、三层按轴独立回退优先级、锁定／禁连发与 `↓`/`↑`/`⇧`/`↕`/`⇳` 跨行释放边界、`SendMessage` 排除与 IbInput 兼容边界），同步更新 `#mouse-keyboard`、`#item-other-options`、`#mapping-advanced`、`#gamepad-stick-mouse`、`#ibinput-rules`、`#keys-special`、`#format-mouse`；适配 `manual_probe.h` 优先定位至 `2560×1440 / DPR=1.0` 显示器并在非提权私有桌面虚拟副屏捕获审阅 4 张 `836×549` 100% 原像素中文深色 PNG（新增 `mouse-speed-override.png`，更新 `editor.png`、`burst.png`、`ibinput-item.png`）；Chrome `159.0.8154.60` 与 Edge `159.0.4402.70` 经 `out/tools/playwright/node_modules/playwright-core` 离线检查 10 处受改节、深浅主题、390px 窄屏、7 组新检索词落点、灯箱放大／Esc、返回按钮与行内复制替身均通过（页面错误与外部请求 0），代表渲染图已自主审阅。
- **2026-12-14 SDL3 与自定义手柄映射扩展修订**：同步 `#gamepad-boundary`、`#gamepad-first`、`#driver-choose`（含决策树 SVG）、`#motion`、`#faq-devices`、`#keys-gamepad` 为 SDL3 口径，新增 `#gamepad-custom-db` 说明内置 `SDL_GameControllerDB` Windows 补缺库与程序目录 `gamepad\gamecontrollerdb.txt` 外部自定义映射（含三层优先级、UTF-8 BOM/CRLF 兼容、4 MiB 上限与升级备份提醒）；`build.py` 全部结构/锚点/内链/资源校验通过，与 `out/user_manual/release/QKeyMapper使用手册.html` 逐字节一致（当时未执行 Playwright 无头浏览器检查）。
- **2026-12-10 Phase 5B（UI 截图更新，本次发布）**：于非提权私有桌面重拍并逐张审阅 12 张新主图标／最新布局原像素 PNG（`overview.png`、`hotkeys.png`、`stage2-auto.png`、`ibinput-entry.png`、`editor.png`、`burst.png`、`ibinput-item.png`、`stage3-sequence.png`、`stage3-macro.png`、`stage4-mapping-advanced.png`、`stage4-general-advanced.png`、`stage4-tray.png`），其中 `hotkeys`/`stage2-auto`/`ibinput-entry` 为 557×227 原像素紧裁剪。其余次要旧截图沿用并在 `#sample-limits` 注明。
- **2026-12-10 Phase 5A（`151098b4`，内联 SVG 概念图）**：为 `#drivers`、`#troubleshooting`、`#item-settings`、`#profiles`、`#mouse`、`#regex` 新增 6 张双主题自适应离线 SVG 概念图。
- **2026-12-10 Phase 4（`3eafec01`，结构编排、场景配方与检索增强）**：新增 `#learning-paths` 与独立 `#recipes`（8 条配方）、独立拆出 `usage-notice-page` 与 `disclaimer-page`、34 章 DOM 与侧栏严格对齐（`drivers` 移至 `virtual-gamepad` 前）、`#mcp` 6 配置块改 `.tabs`（JSON／TOML 解析校验通过）并折叠提示词 3～8、补齐 70 张未包裹表格 `.table-wrap`、203 处 `data-copy` 并去除 `A~Z` 复制按钮、补齐 62/62 口语中文同义词与语气／术语统一。
- **2026-12-10 Phase 3（`8eae429c`，语法与缺失功能补全，升至 `v1.3`）**：补齐热键 `$` 与 Tab `💾`／`$💾`、序列循环 `0 = 无上限` 与宏循环、内置崩溃／疑似卡死诊断 `#faq-diagnostics`、随包 `utils\` 10 脚本速查 `#command-utils`、选键下拉框快捷键与中键追加、原始键 `A✖500` 与共存／互斥、Build 20261220 精确匹配语义、`CheckCombKeyOrder`／`FixedVKeyCode` 副作用／抬起回退、Tab 通知复选框三态、便携／按目录单实例／`--scale=`／即时缩放／多屏自动回中、`keymapdata_latest.ini` 与在线更新自动备份、5 层嵌套上限、颜色按钮右键恢复默认、`发送到同名窗口`、`#format-prefixes-hotkeys` 及各对话框折叠默认值。
- **2026-12-10 Phase 2（`4c244f71`，离线 HTML 交互升级）**：`build.py` 自动注入 PNG IHDR 宽高；上线宽屏右侧粘性 TOC＋ScrollSpy、窄屏动态折叠目录、移动端侧栏抽屉、可折叠侧栏分组、多词 AND 分词加权搜索＋`<mark>` 高亮＋`Ctrl+K`／键盘导航＋桌面保留结果、4 大速查页表内实时筛选、标题 `#` 锚点复制、章末翻页卡、`↑ 顶部`＋`← 返回`、灯箱翻图／图注／遮罩关闭、`.fold`/`.tabs` 组件与当前章／全册打印双模式。
- **2026-12-10 Phase 1（`07e29cf8`，P0 纠错与基线对齐）**：修复 `#faq-devices` 未定义 `.callout danger` 样式（并统一 5 处 `.callout warning` 为 `.warning`）；修复 `@media print` 改为仅打印当前可见章节与 `#shortcut-manual` 一致；更正 `#shortcut-mouse`／`#floating-window` 悬浮窗直接左键拖动、缩放柄与左 Ctrl＋左键双击保存；在 `#sequence-basics`／`#add-trigger`／`#format-rules`／`#format-sequence` 补充 `⏱(min~max)` 随机区间语法及源码边界；修正 `#virtual-special-names`／`#mouse-virtual-stick`／`#gamepad-virtual`／`#format-virtual` 中 `vJoy-Mouse2LS/RS` 与 `Joy-*_2vJoy*` 双侧 `@` 后缀说明；明确 `#sequence-controls`／`#floating-commands`／`#format-sequence` 中 `KeySequence*(R✖500)` 与 `Unlock/ShowFButton/HideFButton(R✖)` 双击毫秒相反规则并补列无参 `KeySequenceToggle`；修正 `#commands` 错位 `.related`、`#add-controls` 错链 `#keynames`、3 处过期将来时草稿句、`#faq-first` 漏提 `IbInput`、4 处死属性 `data-full`、`style.css` 冗余 `.planned` 与失效 `.search-box > kbd`、`#shortcut-table` 空行，并在 `#sample-limits` 注明混合截图来源；更新 `build.py` `REVIEW_DATE` 为 `2026-12-10`。
- **2026-12-10 主图标 PNG 同步（`c4b07508`，已发布提交）**：配合 `QKeyMapper/image/QKeyMapper.ico` 更新替换 `images/QKeyMapper_icon_128px.png`（`26,463` 字节）与备用 `images/QKeyMapper_icon_256px.png`（`90,564` 字节）；发布 HTML 为 `1,975,905` 字节（`SHA256` 前 8 位 `D94FCB0E`，240 锚点、57 处内嵌 PNG）。

## AI / MCP 控制

| 用户问题 | 主要位置 | 当前覆盖 |
|---|---|---|
| MCP 能做什么、哪些必须手动、哪些可交 AI | mcp-overview | 64 位 Win10／11（`Qt6_x64`/`Qt5_x64`）与根目录 `qkeymapper_mcp.exe` 布局（`Qt5_x86`/Win7 不支持）；按场景概括能力（不写死内部工具／能力数）；明确「必须手动操作」与「可交 AI 代办」安全分工表 |
| 从哪里打开控制窗并启用接口 | mcp-enable | 托盘右键菜单与“通用高级设定”双入口；立即生效开关、按“用户＋程序副本”分别保存普通／演示启动选择、关窗不禁用、连接信息文件不含密钥；同步更新 `stage4-general-advanced.png` 与新增 `mcp-control-enabled.png` |
| 如何把 `qkeymapper_mcp.exe` 接入 AI 客户端 | mcp-setup-client | 按场景分流：日常单实例首选 **固定单目标持久模式**（`--executable`＋`--persistent-target`，批准与后续新 Sidecar 会话均免黄框直连、普通读写不要求「显示窗口」），多实例／多目录切换推荐 **零参数自动发现模式**（`args = []`，明确每个新 Sidecar 会话首次操作前需黄框确认与「显示窗口」），另保留 `--discovery-file` 与 `--macro-backup-directory`；提供双模式 AI 自动配置提示词、醒目的“先重载 MCP，仍未出现则完整退出重启 AI 客户端并新开对话”提示，以及 Codex／Antigravity／Claude Desktop／Cursor／Claude Code／DeepSeek Harness 手动示例 |
| 怎么核验配对申请、五项权限怎么选、如何事后增权或撤销 | mcp-pairing | 升级版首次连接／配对／绑定提示词、非抢焦温和提醒、60 秒倒计时四步人工核验、五项权限详解表（明确全局映射空闲可编辑、`start/stop` 精确边界与手动停后编辑 `QKeyMapperGlobalSetting`、「显示窗口」在零参数下必需及已绑定实例无黄框唤出）、两种模式 `[已连接]` 状态对照、事后“授权窗口权限”与“撤销选中客户端的配对”；配图 `mcp-control-pairing.png`、`mcp-control-connected.png`、`mcp-window-permissions.png` |
| 零参数模式怎么防改错窗口、黄色闪烁外框怎么用 | mcp-multi-target | 明确即使仅运行 1 个实例，零参数模式下每个新 Sidecar 会话首次操作前（及同会话切换副本时）均需重新走 4 像素 `#FFD400` 黄色闪烁外框确认（鼠标穿透、不抢焦点、前台置前复核、5 分钟确认期限），补充已绑定主窗无黄框唤出（切换并存时显式指定目标）及无待确认切换时按目标与展示代次取消外框不解绑说明，并附回链 `#mcp-setup-client` 的固定单目标改配入口；配图 `mcp-target-frame.png` |
| 日常怎么写提示词、AI 修改后是否自动保存 | mcp-daily-use | 8 条一键复制高频提示词（只读体检、基础映射先预览再保存、键鼠模拟虚拟手柄与 Mouse2vJoy、游戏窗口匹配与连发／锁定／长按、连招序列与多 Tab／共通、IbInput 与悬浮按钮／准星、分类／备注／宏整理、状态与诊断排查）；明确驱动启用仍需手动、内存草稿 ≠ 保存设定、高风险动作门禁及应急停止（默认左 Ctrl＋F6） |
| 凭据保存在哪、何时复用、何时失效、有哪些安全边界 | mcp-credentials-security | 本机同用户命名管道（零网络端口）、客户端配置零密钥、DPAPI＋Windows 凭据管理器存储；完整列出自动复用、增权断连重连及 5 类失效重配条件；明确单会话占用、不自动装驱动／不绕 UAC／不截外部窗口 |
| 找不到实例、配置后看不到服务、无法停止全局映射、黄框闪不停或自动升级提示复制失败怎么排查 | mcp-troubleshooting | 12 类常见现象最短排查表（含客户端看不到服务、`target_not_bound`、`unsupported_capability` 无法停止手动／自启全局映射及手动停后编辑指引、黄色闪烁外框持续 5 分钟消框与升级指引，以及在线自动升级因 AI 客户端占用 `qkeymapper_mcp.exe` 导致 ZipUpdater 复制失败的处理指引），串联通用高级设定、保存与切换、应急停止及反馈清单 |

2026-12-09 修订正式发布核对：补充 `#mcp-pairing`、`#mcp-multi-target`、`#mcp-troubleshooting` 的 `start/stop` 精确边界、手动停后可编辑 `QKeyMapperGlobalSetting` 及已绑定主窗无黄框唤出／消框与双端升级／`purpose="show_only"` 启用条件说明（源码基线 `05c1a743`，保持 v1.2、2026-12-09）。`readme/QKeyMapper使用手册.html` 与 `out/user_manual/release/QKeyMapper使用手册.html` 逐字节一致（`1,973,649` 字节、`SHA256` 前 8 位 `59F63B6D`、240 个唯一锚点、全部内部链接、57 处内嵌 PNG、零外部脚本／样式）；Chrome `158.0.8127.108` 与 Edge `158.0.4370.61` 离线回归覆盖 `mcp`、`troubleshooting`、深浅主题、390px 窄屏、检索词（`QKeyMapperGlobalSetting`／`unsupported_capability`／`无黄框`／`黄框闪不停`／`手动停止`／`show_only`）、图片放大／Esc、返回按钮与 `.copy-block-btn` 隔离剪贴板，页面错误与外部请求均为 0，代表截图已自主审阅。未覆盖范围：第三方 AI 客户端真实交互、未改章节全册逐节重测。

2026-12-08 修订正式发布核对：`readme/QKeyMapper使用手册.html` 与 `out/user_manual/release/QKeyMapper使用手册.html` 逐字节一致（`1,970,299` 字节、`SHA256` 前 8 位 `2C82CC82`、240 个唯一锚点、全部内部链接、57 处内嵌 PNG、零外部脚本／样式）；`#mcp-setup-client` 内全部 4 个 JSON／TOML 配置复制块（含拆分后的独立零参数 JSON 与 TOML）均通过语法解析校验；Chrome `158.0.8127.108` 与 Edge `158.0.4370.61` 经 `out/tools/playwright/node_modules/playwright-core` 离线回归覆盖 `mcp`、`troubleshooting` 及全部受改小节（`mcp-setup-client`、`mcp-pairing`、`mcp-multi-target`、`mcp-credentials-security`、`mcp-troubleshooting`）、深浅主题、390px 窄屏、新检索词（`多目录切换`／`固定单目标`／`重启AI客户端`／`移动或重命名`／`target_not_bound`）、图片放大／Esc、返回按钮与 `.copy-block-btn` 隔离剪贴板，页面错误与外部请求均为 0，代表截图已自主审阅（详见维护说明）。未覆盖范围：第三方 AI 客户端真实写配置／热重载与系统剪贴板、未改章节全册逐节重测。

2026-12-07 初版基线记录：新章、侧栏导航（编号 22，后续 23～26 顺延，原有稳定 ID 不变）、多行提示词／配置块一键复制控件（`.copy-block-btn`，含剪贴板不可用／被拒时的纯文本 `window.prompt` 回退）及 `#general-advanced`／`#startup-tray`／`#faq-first`／`#glossary`／`#whole-outline` 交叉链接已更新；生成器检查 240 个唯一锚点、全部内部链接及 57 处内嵌 PNG 通过（已审阅预览 `1,964,114` 字节；正式发布副本 `readme/QKeyMapper使用手册.html` 为 `1,964,105` 字节、`SHA256` 前 8 位 `B3CF46B6`，与已审阅预览仅 3 处状态文字由“审阅预览”恢复为“正式版”）。6 张中文深色原像素 PNG 来自非提权 `QkmManual` 私有桌面（2560×1440／100%，子方案 A 中性示例路径，零个人隐私）并逐张自主审阅。Chrome `158.0.8127.108` 与 Edge `158.0.4370.45` 经仓库内 `out/tools/playwright/node_modules/playwright-core`（自动探测与相对 `--module` 双校验）离线回归 7 章、深浅主题、390px 窄屏、7 组精确检索词落点、图片放大／Esc、返回按钮、`.copy-block-btn` 成功／拒绝／缺失 API 回退及 `#keynames` 既有行内复制无回归均通过（页面错误与外部请求均为 0）。细节见维护说明；不代表真实第三方 AI 客户端自动写文件、系统剪贴板或 Win10 三包实测。

## 此前 v1.1 IbInput 覆盖记录（2026-11-09，已正式发布）

当时基线：v1.1 IbInput正式版，2026-11-09，源码e88daf6a16ea8dff9d1457539728f1b1265b1e6f。状态只描述文档覆盖；用户已批准完整修订稿、发布HTML生成及本地提交，正式副本已从维护源生成。未改原有各功能的产品／硬件验收结论。

## IbInput发送方式

| 用户问题 | 主要位置 | 当前覆盖 |
|---|---|---|
| 已有／未安装G HUB或雷蛇，如何准备 | ibinput-drivers | 集中安装入口、官网下载当前Windows版本、复用现有安装、安装后由软件检测及连接检查；不以实体罗技设备作为准入前提，雷蛇详情链接唯一安装说明 |
| 从哪里选择、如何试第一条映射 | ibinput-start | 隔离A→B例子、发送方式／设置入口、更新与保存、停止快捷键及系统筛选键链接；中文深色真实主窗与编辑窗图 |
| 自动优先谁、如何固定后端、回退何时生效 | ibinput-backend | 既有候选顺序、能力筛选、旧通道当前边界、实际后端与回退、全局偏好／单行方式区别 |
| 刷新／连接检查没有输入是否正常 | ibinput-status | 被动检测、临时连接关闭、历史反馈和查询失败；真实Popup正常未连接图，不伪造检查成功 |
| 各种键鼠／序列是否支持 | ibinput-capabilities | G HUB／雷蛇普通键盘、五按钮、上下轮、横轮、相对和绝对路径；链接物理输入条件，不宣称SDL实机已测 |
| G HUB绝对位置有小偏差 | ibinput-position | 多步逼近、约1～2px、耗时、失败不点击、自动仍优先G HUB及精确需求选择雷蛇／FakerInput；鼠标章只链接引用 |
| 规则错误为什么保存也失败 | ibinput-rules | 同一移动组混用、Common／禁用、合法离线配置可保存、反馈回环及释放失败；不写成同表一律禁止两种方式 |
| 雷蛇驱动如何安装、已有Synapse怎么办 | ibinput-razer | 先检测／连接、条件安装、既有用户兼容与恢复、x64 Win10／11、手动管理、保留DriverStore与分别设置中文字体 |
| 连接成功但仍没收到输入 | ibinput-troubleshooting | 配置→检测／连接→实际后端→简单映射的排查顺序与问题反馈入口 |

新章、主目录及映射项／驱动／坐标／排错／术语引用已更新，231个ID、51处图像的生成器检查通过；三张新增原像素PNG已自主查看。Chrome／Edge受影响11节深浅主题、390px、图片／返回和八个检索落点检查通过；首节行内强调修正后定向复验通过，明细在维护说明和同一主计划，不将历史v1.0结果当成本轮通过。

## 原手册覆盖与历史记录

盘点基线：1a422010，v1.5.0.20261018，2026-10-19。相对旧7d6d3fca，产品更新集中在图标与版本资源，原映射／编辑逻辑未变。状态仅描述文档覆盖，不是产品功能或硬件验收结果。

手册采用独立版本v1.0（正式版）；原六阶段、阅读／复制及手柄图示补充均已获用户确认，技能／v0.7基线为本地提交7f4be3b3。本轮README内容补充也已审阅通过并获批准更新发布HTML及本地提交，不推送。深浅阅读主题共用正文和导航，软件配图仍统一使用深色界面。发布入口为[QKeyMapper使用手册.html](../QKeyMapper使用手册.html)，从维护源重新生成；下方历史制作记录保留当时状态。

## README六类内容对照（2026-10-20，HEAD 0effdb98）

| README内容 | 本轮前覆盖 | 本轮补充与主要位置 |
|---|---|---|
| 免责声明 | 缺少完整声明，已有驱动风险 | `disclaimer`：GPLv3、无担保／责任、安全／合规、商业使用立场与许可权利的区别 |
| 软件使用须知 | Interception风险完整；缺少集中版本／运行库说明，虚拟驱动条件不全 | `usage-notice`汇总；`driver-vigem`补Win7 v1.16.116网址及vJoy共存排查，链接既有驱动风险，不承诺重启／卸载一定恢复 |
| 软件使用建议 | 系统筛选键已说明；缺少启动顺序及Windows手动入口 | `usage-advice`建议先工具后目标；`system-filterkeys`保留状态恢复边界并补Win10／11路径 |
| 已知问题 | `gamepad-stick-mouse`已有标题栏卡住与切换前台提示 | `faq-known-issues`增加可检索索引，保留原主要说明，不泛化为所有卡死原因 |
| B站教学合集 | 缺失 | `support-videos`沿用README链接，注明需联网及视频版本差异 |
| QQ群与二维码 | 测试工具章仅有群号906963961 | `support-qq`集中咨询指引、群号、仓库原PNG二维码及反馈清单；工具章改为链接引用 |

侧栏、快速上手及全册目录增加相关入口，既有稳定ID保持。QQ群图片嵌入单HTML，显示与放大无需联网；外部视频／加群需要联网。本轮已审阅通过，批准更新发布HTML及本地提交，形成独立提交切点。

本轮预览检查通过：生成器、旧ID／风险段落保留、README网址一致性、UTF-8无BOM／LF、diff，以及Chrome／Edge离线8节、深浅主题、390px、六词准确落点、侧栏键盘、返回与二维码原字节／放大／Escape；相关截图已审阅。已审阅预览为1,528,714字节、48处PNG引用、221个唯一ID。尺寸标签纠正后仅重验受影响二维码／须知，其余未变内容复用首轮结果；发布时仅恢复正式版状态并核对与该预览一致性，复用未变内容的浏览器检查。明细及未覆盖范围见维护说明“README内容补充”和`out/user_manual/readme_coverage/`，不构成实际视频播放、扫码加群、产品／驱动或旧系统验收。

本轮手柄补充（2026-10-19，源码d0085a28）：物理章节逐项覆盖左侧73个Joy名称（含10个_Light、17个额外编号、手势与专用转换）；另外在虚拟章节说明左侧2个vJoy鼠标转换入口。虚拟章节逐项覆盖右侧40个vJoy名称（26个基础输出、6个半径／移动／限幅命令及8个Forza名称／模板）。两章各有白色手柄SVG位置图，以01～12关联完整名称表；背键等无统一位置的项目单列，不据图推断真实设备能力。

本轮验证限于文档：清单与旧锚点比对、HTML生成、Chrome／Edge离线深浅主题／390px、SVG文字边界与二倍缩放布局、键盘横向滚动、代表搜索落点、旧截图放大／Escape、历史返回和隔离复制请求。证据留`out/user_manual/gamepad_reference/`；未启动产品、启用设备或操作Default桌面，未覆盖真实手柄／游戏及旧系统浏览器。审阅通过后从维护源重新生成发布HTML，并核对其与已批准预览仅状态文字变化；本轮构成独立提交切点。

已提供：快速上手、添加映射、映射项设定、映射表／Tab／共通、配置／保存／备份／导入导出、进程／窗口条件／图标／自动匹配／高阶忽略规则与正则速查、录制／序列、宏／通用宏、文本／常用命令、鼠标／坐标、界面／启动／托盘、高级设定／提示、准星／悬浮／面板，以及物理／虚拟手柄、陀螺仪／触摸板、驱动、多键鼠和极限竞速。分类／筛选已补成图文教程；首次练习、配置切换及自动匹配均强调未保存丢失风险。应急停止、Interception严重风险及电源建议保留。阶段6新增四章：按键名称、参数格式、快捷键、常见问题；速查名称关联已有教程，右下角“返回”恢复内部跳转前的阅读位置。

## 主窗口七页与主入口

| 实际界面／入口 | 内容归属 | 当前覆盖 |
|---|---|---|
| 主窗口映射表、原始／映射按键选择、分类按钮、原始记录、触发类型、参数、添加 | 添加映射、映射表管理 | 添加操作、选择／复制／排序／分类／Tab与共通；参数按功能说明并有统一索引 |
| 开始按钮及右侧菜单、保存设定、未保存标记 | 快速上手、配置管理 | 阶段1提供新建／切换／保存／覆盖、备份及单表与配置导入导出区别 |
| 窗口信息页：进程、标题、类名、显示模式、描述、图标、忽略规则 | 进程与窗口 | 阶段2提供实际条件、配置图标／恢复、自动选择流程；忽略规则为普通用户无需更改的高阶技巧 |
| 通用设定页：语言、主题、比例、显示切换、启动与托盘、更新、通知 | 界面与辅助 | 阶段4提供操作与保存边界，区分隐藏／停止／退出；更新与自启动系统动作未实际执行 |
| 映射设定页：开始／停止键、自动匹配、系统筛选键、映射高级、宏列表、虚拟按钮面板 | 快速上手、进阶映射、配置管理 | 快捷键、自动匹配、系统筛选键、映射高级、宏及面板；设备参数关联手柄／触摸板教程 |
| 虚拟手柄页：类型、设备、摇杆敏感度、直连与光标锁定等 | 手柄 | 阶段5：驱动前置、创建／即时启用、首条输出、多目标、模拟量／限幅／移动与鼠标转摇杆；未实际创建设备 |
| 陀螺仪鼠标页及高级设置 | 手柄／鼠标 | 阶段5：专用原始键、速度／灵敏度／阈值、来源／反转、Hold／Move及触摸板；无真实传感器效果验证 |
| 多键鼠支持页及设备列表 | 驱动与多键鼠 | 阶段5：保留风险／电源建议，补安装卸载、查看／取消、禁用确认副作用、编号／限定输入、筛选及排错；未启用路径／改禁用列表 |
| 极限竞速页 | 专项功能（后置） | 阶段5：遥测前提、端口、阈值／局部参数与排错；未运行游戏或接收遥测 |
| 顶部映射表操作／视图菜单、映射表右键、Tab右键、配置列表右键 | 映射表管理、配置管理、界面 | 阶段1提供表格／Tab操作、分类／禁用视图、状态列右键及配置列表管理；其他辅助入口阶段4展开 |
| 托盘菜单、显示切换 | 界面与辅助 | 阶段4提供菜单用途、实际快捷键、模态及系统前台限制；无Default托盘／游戏召回实操 |

## 编辑窗、弹窗与辅助界面

依据第一方UI文件、qkeymapper.h声明及实际打开入口核对。复用一个界面类的不同用途也单独列出。

| 实际界面／来源 | 内容归属 | 当前覆盖 |
|---|---|---|
| QItemSetupDialog／qitemsetupdialog.ui | 映射项设定 | 键名更新、保存语义、连发、锁定、时机、单行独立鼠标移动速度／虚拟摇杆灵敏度自动互斥切换与其他选项速查（含 5 张最新 100% 原像素配图） |
| QKeyRecord／qkeyrecord.ui | 连续按键录制 | 阶段3：F11／F12、合并动作／忽略时长、自动复制、粘贴与上层更新；图示等待状态，未进行硬件录制 |
| QMappingSequenceEdit／qmappingsequenceedit.ui | 序列编辑、undo/redo、循环与保持 | 阶段3：步骤与备注、插入／排序／删除／撤销恢复、回填与保存边界、Repeat／OnlyOnce／控制命令 |
| QMacroListDialog／qmacrolistdialog.ui | 普通宏／通用宏、分类及管理 | 阶段3：实际添加图、调用、作用范围、同名更新／确认、管理与备份依赖 |
| QTableSetupDialog／qtablesetupdialog.ui | Tab属性、快捷键及映射表管理 | 阶段1提供管理；阶段4补Tab提示颜色、图片／间距、托盘及悬浮入口和外部文件依赖 |
| QGeneralAdvancedDialog／qgeneraladvanceddialog.ui | 通用高级设定 | 阶段4：位置／尺寸／分界线、直接编辑方式／插入位置、全屏全局限制／允许进程、提示音和回退计时 |
| QMappingAdvancedDialog／qmappingadvanceddialog.ui | 映射高级设定 | 鼠标节奏、图标、共通／虚拟输入、坐标点／自定义通知及设备参数；实际硬件效果未验证 |
| QIgnoreWindowInfoListDialog／qignorewindowinfolistdialog.ui | 忽略规则 | 阶段2提供用途、保持状态边界、增改／禁用／清空／删除／恢复及全局保存；仅查看内置规则，不实际改动 |
| QInputDeviceListWindow／qinputdevicelistwindow.ui | 多键鼠设备、编号及选择 | 阶段5：真实只读列表图、描述／硬件信息／编号、确认与取消边界、禁止误禁唯一输入设备；未操作禁用 |
| QGyro2MouseOptionDialog／qgyro2mouseoptiondialog.ui | 陀螺仪及手柄鼠标参数 | 阶段5：X／Y／Z输入源、两轴反转及默认方向；实际打开截图，不代表读取传感器 |
| QCrosshairSetupDialog／qcrosshairsetupdialog.ui | 十字准星 | 阶段4：两种Crosshair输出、映射触发、中心／线段／偏移、锁定与释放；配图为设定窗 |
| QFloatingWindowSetupDialog／qfloatingwindowsetupdialog.ui | 悬浮窗口 | 阶段4：Tab图片、外观／位置、鼠标穿透及切换键，与按钮区别 |
| QFloatingButtonSetupDialog／qfloatingbuttonsetupdialog.cpp | 悬浮按钮样式与行为 | 阶段4：启用／显示、三态外观／悬停、样式码、组移动、右键／Ctrl拖动及应用恢复／保存 |
| QVButtonPanelSetupDialog／qvbuttonpanelsetupdialog.ui | 虚拟按钮面板、背景及布局 | 阶段4：VButton左侧输入、面板外观／布局／位置、过滤独立悬浮按钮、显示命令、右键／拖动及保存 |
| QTrayIconSelectDialog／qtrayiconselectdialog.ui | 托盘图标 | 阶段4：新43＋原14、四状态、优先级、自定义ICO复制目录、保存；实际私有窗57项及样例截图，不计Default托盘／部署验收 |
| QNotificationSetupDialog／qnotificationsetupdialog.ui | 通知高级设置 | 阶段4：通用位置／字体／时长／背景与偏移，区分实际提示与设定窗 |
| 自定义通知编辑（复用QNotificationSetupDialog） | 自定义通知样式 | 阶段4：配置自定义、Tab颜色／隐藏及保存边界；独立标题截图 |
| SettingTransferDialog／qkeymapper.h | 配置导入／导出 | 阶段1提供分组勾选、General范围、同名提示／覆盖及写盘边界 |
| QPointPickerDialog／qpointpickerdialog.cpp | 坐标拾取 | 阶段3：实际“显示坐标采集悬浮窗”入口、屏幕／客户区、快捷拾取／拖动／取消、标准格式；未进行真实拖动／点击输出 |
| 文件／颜色对话框、CustomMessageBox、第一方Qt消息框 | 跟随所属功能说明确认、取消、复选框及返回结果 | 在保存／覆盖／导入导出、编辑应用／取消和风险流程中解释；不把每条提示重复编成独立章，不声称全部提示均实测 |
| 运行态通知、悬浮图标、准星、悬浮按钮、虚拟按钮面板 | 辅助界面实际用途及停止方式 | 阶段4依当前执行路径说明操作与预期；本批只采集编辑窗，没有发送真实输入或游戏运行图，不冒充效果验收 |

## 全册横向核对

- 当前选择列表的342个唯一基础名称（左右侧分别计496项）已按普通键、特殊输入／输出、手柄分类核对；索引关联主要教程，不等于全部参数组合或硬件执行通过。
- Common与普通表的关系、分类筛选下的选择／排序、保存与配置切换的边界已在阶段1提供；最终整合继续核对一致性。
- 阶段2已提供进程／标题／类名及正则示例，使用真实受控演示窗口，不冒充实际游戏运行。
- 坐标参考范围、设备后缀、物理／虚拟手柄及双重输入。
- 驱动前置条件、实际安装／卸载说明与外部工具的系统兼容条件；警示必须先于操作步骤。
- 每项已知限制按用户可理解的影响说明；不把旧报告或当前机器可用状态写成跨系统保证。

## 阶段5当前覆盖与限制

新增四章并展开既有手柄／Interception两章，增加25个检索小节、8张中文深色配图。内容包括手柄到键鼠的首次练习、物理玩家后缀、直连摇杆／扳机、虚拟输出目标／模拟量、鼠标转摇杆、陀螺仪／触摸板、驱动前置、多键鼠设备查看／限定与Forza遥测。

私有桌面实际打开四页及陀螺仪高级／设备列表，查看设备列表后取消；使用专用INI，添加一条Joy-Key1(A/×)→Space，未发送输入。27项参数经产品校验器检查（21接受、6拒绝）。Forza THR按当前源码修正范围；旧参数指南原文未改，完整迁入核对留阶段6。

驱动说明引用Interception、ViGEmBus、FakerInput及HidHide上游资料，区分版本／系统条件与本机状态。未安装或卸载驱动、启用虚拟设备／多键鼠、操作禁用列表、连接真实手柄／传感器或运行游戏；编辑图不能证明实际硬件效果。未占用Default、修改用户INI或运行产品门禁。

当时单文件1,398,410字节、47处图像引用、170个唯一锚点。Chrome／Edge离线新增导航、16个检索词、8张新图、两主题、390px及图片放大检查通过；PNG与代表页面已自主审阅。阶段证据：`out/user_manual/stage5_v07/review.md`。阶段5随后已获用户确认；以下阶段6记录为最新状态。

## 现有参考文档迁入安排

三份参考文档的知识内容已按下表核对当前源码、校正示例并整合，原文档均保留。每项知识保留一个主要说明位置，其他教程通过内部链接引用。

| 原始内容 | 手册归属 | 当前状态／迁入要求 |
|---|---|---|
| `QKeyMapper_Keyname.md`常用名词 | 术语速查 | 已对照并合并重复抬起词条；补发送后端／时机、特殊原始事件、保存与热键区别 |
| 同文的普通／特殊原始键、映射键与各类手柄键名 | 分类按键名称速查，关联手柄章节 | 普通79行压缩展示154个实际名称；补Joy-Key14～30、DS4触摸板按钮、事件／录制／Fn／屏蔽／发送前缀等；校正左右侧及虚拟输出含义 |
| `QKeyMapper_Parameter_Format_Quick_Reference.md`各类参数与格式索引 | 特殊命令与参数速查，关联序列、宏、鼠标及手柄教程 | 20类均有主要说明及统一索引；36行格式示例可点击直达教程，已核对本版范围与参数顺序 |
| `QKeyMapper_Regex.md`符号、进程／标题／类名示例及注意事项 | 窗口匹配中的正则入门与速查 | 阶段2已迁入并校正，详见下方核对；原文保留 |

正式v1.0单文件已包含以上查阅内容。原三份文档及其他发布入口不在本轮删除／改写范围。

## 阶段2正则指南迁入核对

| 原指南内容 | 手册主要位置 | 处理 |
|---|---|---|
| 11种符号 | regex-symbols | 合并重复解释；纠正点号示例、或符号和Windows路径转义 |
| 6类进程示例 | regex-process-examples、regex-paths | 保留多路径、目录、区域版本、Steam盘符、版本号和启动器；加目录层级及误匹配边界 |
| 6类标题示例 | regex-title-examples | 前缀、多语言、版本、包含、排除和空标题均有模板；排除与忽略规则区别明确 |
| 6类窗口类名示例 | regex-class-examples | 保留各类模板；Qt版本数字改为一个或多个，涵盖本次实际Qt683QWindowIcon |
| 实用技巧、大小写、有效性及效率 | regex-basics、regex-check | 去重；区分界面输入与代码／INI表示；强调正反样本和默认大小写 |
| 在线测试网站与旧网站截图 | regex-check | 保留可选联网入口及隐私提示；不迁入第三方网站旧截图，避免界面过时；不声称已测试网站 |

68组正反样例已在当前Qt6引擎中核对。这证明示例语法与样本结果，不证明实际游戏、Hook或自动切换端到端效果。源码核对表明普通文本匹配亦区分大小写，进程字段比较完整路径；忽略规则不是禁用映射黑名单。

## 阶段3参数迁入与图标更新

| 原参数指南 | 本册主要位置 | 当前状态 |
|---|---|---|
| 1 文本发送 | command-text | SendText／PasteText、剪贴板占位、粘贴模式 |
| 2～3 鼠标点击／移动 | mouse-coordinates至mouse-background | 屏幕／客户区／相对、拾取入口、五类按钮、BG、位置保存／还原 |
| 4 运行命令 | command-run | 路径与引号、Wait、WorkingDir、ShowOption及系统动作；核对实际等待行为，不承诺超时自动结束 |
| 5 音量 | command-volume | 绝对／相对、输出／麦克风、静音及通知标记 |
| 6～8 循环／序列控制／解锁 | sequence-repeat、sequence-controls | Repeat／OnlyOnce、次数与作用范围、全体／指定原始键、长按／双击标识 |
| 9 切换映射表 | command-tabs | 普通切换与💾记住表名，不等于完整保存 |
| 10 宏调用 | macro-call | 普通／通用、次数、作用域、依赖与名称存在性 |
| 11～12 悬浮与虚拟按钮 | floating-commands、vbutton-panel | 阶段4已迁入；区分右侧控制命令与左侧VButton输入，原始键参数／触发后缀及目标存在性 |
| 13 触摸板开关 | touchpad-switch | 阶段5：On／Off／Toggle、通知、物理玩家编号 |
| 14～17 虚拟轻推／编号／扳机／半径 | virtual-targets、virtual-analog | 阶段5：目标范围、格式顺序、0～255、方向覆盖；属于右侧输出 |
| 18 摇杆偏移／鼠标转换 | virtual-move、mouse-virtual-stick | 阶段5：绝对／相对／混合、坐标尺度；鼠标专用项在左侧且目标0，不称按住一个实体vJoy键 |
| 19 物理玩家后缀 | gamepad-players | 阶段5：@0～@9与省略、重连核对，Gyro专用例外 |
| 20 Forza自动扳机 | forza-keys | 阶段5：四种LT／RT与BRAKE／ACCEL组合、INIT／THR；更正为当前0.00001～1000和5位小数，局部默认不等于页面值 |
| 完整格式／按键索引 | parameters、keynames | 阶段6已完成统一索引与逐项对照，旧参考保留 |

48项代表参数由实际产品校验函数核对：45项被接受、3项非法格式被拒绝。其中不存在的宏名仍可通过格式校验，手册明确格式通过不等于引用存在。该检查没有发送输入、运行程序或改变音量。

新主图标用于更新主窗口／映射项／连发／忽略规则4张图；仍准确的其他局部图保留，手册覆盖说明注明混合配图来源。用户提供的128px标识用于侧栏与favicon，256px保留备用。Tray_Q1／Q2／Q3新增14／14／15个资源，原14个名称仍在，默认选择未改；当时后续介绍的托盘选择与保存已于阶段4完成，不把资源核对算作运行验收。

## 阶段4补充与实际覆盖

上述阶段3记录保留原时点；本轮已完成托盘选择等教程。新增interface／advanced／overlays三章18小节，另有save-before-switch保存提醒，覆盖表当前状态以上方总表为准。

- 托盘选择窗实际列出57项，截图展示新资源组合；文件复制目录、运行图标优先级及保存语义核对当前源码，没有调用Default托盘、安装自启动或改变系统筛选键。
- 11张真实编辑窗配图来自普通Qt6观察入口、专用INI和私有Windows桌面；实例正常退出。显示／隐藏、样式与坐标说明按当前调用路径编写，不把配置窗或源码分析当作硬件／游戏效果验收。
- ShowFButton／HideFButton／VButton迁入主要位置已列在上表；另补面板与全体按钮显示命令。实际校验12项右侧命令格式，11接受、1非法拒绝；VButton左侧限制依据当前输入校验源码，未伪称同一右侧校验器验证。
- Chrome／Edge单文件离线导航、搜索、图片、深浅主题、390px及125% CSS内容缩放通过；当前无新增Default范围、产品构建／静态／Qt5／ASan。完整记录见out/user_manual/stage4_v06/review.md。

以上为阶段4当时记录；设备／驱动／Forza随后于阶段5完成，全册参考迁入、排错和覆盖核对见阶段6。

## v0.6.1分类／筛选图文补充

阶段4已获用户确认；本次只补原table-filter教程，增加table-category-edit／filter、table-filter-reset／boundaries四个检索段和四张实际深色配图。覆盖单行／连续多行分类、已有分类复用、空输入不应用、明确清空、全不选／多选／空白／全选，以及分类与禁用行可见性叠加；保存提醒保留。

实际四行示例的内容、可见行数及禁用状态由私有普通Qt6观察实例核对，保存调用后专用INI含对应分类字段。四张PNG为原像素裁切；菜单窗口按同一响应记录的位置叠入主窗口捕获，不重绘控件或冒充硬件操作。最终PID16060正常退出0，无Default或映射输出。

当时生成器141个唯一锚点／内部链接通过；Chrome、Edge离线新内容／六个搜索词／图片放大／深浅主题／390px通过。未变外壳复用既有结果，未做产品全量构建、静态、Qt5或ASan。补充随后获用户确认；细节在out/user_manual/category_v061/review.md。

## 阶段6／v1.0-rc1候选版

- 新增四章24小节，补进现有教程六小节：软件事件、录制命令、Fn／屏蔽、发送前缀、系统功能及键盘转鼠标。普通按键79行覆盖154个实际名称；选择列表核对342个唯一基础名称。参数索引36行关联原指南20类及补充命令；未复制全部参数组合。
- 三份参考文档的知识已整合，原文件不变。纠正旧文档的重复词条、部分左右侧分类及Forza范围；正则、参数主要教程沿用阶段2～5已确认内容。并非逐字抄录旧内容或删掉旧文档。
- 有对应教程的速查名称／写法可点击，普通键不强行链接。右下角“返回”恢复跳转前阅读位置；Chrome／Edge已核对连续跨章及同章跳转、原滚动位置、浏览器前进／后退、主题、键盘跳到正文和历史API受限回退。直接打开不会主动返回手册外。
- 新增23项格式样例由现有普通Qt6校验器核对（21接受、2拒绝）；仅校验文本，没有发送输入或执行系统命令。自启私有实例正常退出0。本轮无产品／助手重建，无Default、驱动或系统设置操作。
- 当前单文件1,450,831字节，47处配图引用、205个唯一ID，图片全部内嵌。Chrome155.0.8059.84、Edge155.0.4283.62离线八章代表页面、两主题、390px、八个检索词、图片放大及代表链接返回通过；另核对14个检索词预期落点和四项键盘目录跳转。页面错误和外部资源请求均为0，相关截图已自主审阅。
- 复用既有图片、正则68例和阶段3～5格式核对；未重做全册产品门禁、真实硬件／游戏、Win7／旧浏览器／Firefox或第二台PC。当前是独立提交切点、待最终Review，未提交阶段6或推送，未标正式v1.0。证据与快照见`out/user_manual/stage6/review.md`。

### 候选版阅读修订（2026-10-19）

按用户Review移除正文中的制作阶段、图片更新批次、截图助手／私有桌面与验证交接细节；用户仍能查到说明对应版本、外观差异、离线阅读和设备兼容前置。维护过程证据留维护文档／会话。搜索快捷键改为框下明确提示；可点击代码保留主题链接色、匹配边框和常显下划线，不可点击代码没有下划线。

当前HTML为1,449,721字节、47处图像引用、206个唯一ID。Chrome／Edge离线检查特殊名称、普通媒体键及阅读说明三处、两主题、390px、两个搜索词和返回；脚本错误及外部资源请求0。额外检查两主题链接／普通代码颜色不同、下划线区别、斜线聚焦搜索／输入／Esc，截图已审阅。未重做未变的图片查看器、连续返回边界或产品门禁。证据为`out/user_manual/reader_cleanup/`；最终确认后才生成`readme/QKeyMapper使用手册.html`，本轮未生成该发布副本或提交。

### 速查复制入口补充（2026-10-19）

用户确认保留常规链接，不采用Ctrl＋单击专用导航。按键及参数索引的链接代码旁增加独立复制按钮，支持键盘和成功提示；并列全角“／”写法分别复制，名称内ASCII斜线和Unicode保留。Clipboard API缺失或拒绝时以纯文本框提供Ctrl+C手动回退。窄窗口允许复制按钮换行，打印隐藏按钮。

当前HTML为1,452,454字节、47处图像引用、207个唯一ID。Chrome／Edge离线三处代表内容、两主题、390px、两词搜索、链接／返回、复制请求内容、Unicode、并列写法、键盘、缺失／拒绝API回退及打印隐藏检查通过，相关PNG已审阅。自动复制使用接口替身，不改用户剪贴板；未把此结果表述为系统剪贴板实测。源码生成／差异／编码通过，证据见`out/user_manual/copy_controls/`；不重复未改产品与图片查看器门禁，保持候选待Review，未提交或生成readme发布副本。

## v1.0正式版确认（2026-10-19）

用户已确认上述候选及补充内容，批准定为正式v1.0并生成readme发布HTML、本地提交。当前发布文件1,452,438字节、47处PNG引用、207个唯一ID；与已验候选仅版本／状态文字不同，交互和图片不变，复用相应浏览器与产品校验结果。本轮重做生成、身份一致性、差异／编码及提交范围检查，不重复产品门禁；既有旧系统／浏览器、真实硬件及系统剪贴板未实测限制仍保留。后续技能先提示审阅批准，明确同意更新发布HTML及本地提交后直接执行，不推送。

集中驱动准备修订已完成：Chrome／Edge对ibinput、ibinput-drivers、ibinput-start、ibinput-razer四个目标的浅深主题／390px及离线交互通过，新安装／版本／驱动准备三词加原八词共11个目标选择通过；代表PNG已查看。当前预览1,691,836字节、231个唯一ID，其他未变内容复用首轮证据，修订稿已获用户明确批准。

本轮正式HTML为1,691,827字节，与out正式副本一致；相对已批准预览仅三处手册状态文字变为正式版，内容／配图／交互不变。检查及范围见维护说明，形成独立文档提交切点。
