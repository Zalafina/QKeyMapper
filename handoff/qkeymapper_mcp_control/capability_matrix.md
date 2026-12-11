# 能力与 GUI／MCP 等价性矩阵

[返回唯一计划与进度](qkeymapper_mcp_automation_plan_codex.md) · [PC-W10 收尾验收记录](win10_closeout_validation.md) · [历史验证记录](validation.md) · [目录规则](../README.md)

## 当前状态与填写规则

> **最新基线（`WIN10-RELEASE-293` ～ `WIN10-TASKBAR-ALERT-297 [Gemini]` PC-W10 收尾与 r1 修复 `code_head=a8f81878`，`2026-12-11`）**：前序 `M3-B-PCW11-EXTRA-292`（冻结范围 `6ac07844..0f88d276`）经 Codex r1 复审 **`PASS`** 并推远端，后续已审合入 `cc233e23..3f3c7b91`。PC-W10 已完成：① 切片 1 `WIN10-RELEASE-293`（`2b4ab58d`，`test_build_release.ps1` 170/170、静态 CRT Sidecar `06154B06`、隔离顶层 `build_release.ps1` 三包冷编译与镜像 `Publish-Release`、三包私有桌面最小 `PATH` 各自原生退出码 `0`；明记 v2 包装脚本尾部 `KeyError: 'pid'`，清理以控制器快照为限）；② 切片 2 `WIN10-TARGET07-294`（`9f692cb1`，Win10 4K 150% ↔ 2K 125% 双屏已测子项＋17 张 PNG，含 `Read` Tooltip、模态 `exec()` 重绑＋`confirm`、托盘直开；明记未验 `Configure`/`Run` Tooltip、最小化控制窗与模态 `cancel`）；③ 切片 3 `WIN10-GAMEPAD-GYRO-295`（`67cc219a`，有线 Sony DS4 v2 `0x054C:0x09CC` `devices.read` 脱敏、`× -> A` 与 `Joy-LS-Right -> D` 各 `2/2` 配对、`L1 + Gyro2Mouse` `dx=129/dy=215` 且松开 `0.8 s` 静止、链式落盘 INI；明记停后 `0.5 s` `26 px` 未隔离来源且未重启冷读）；④ 切片 4 `WIN10-FORZA-UDP-296`（`d8f8ce82`，`forza_auto_state` `30662`＋`141` checks、`sendinput_lifecycle` `ibinput_*` 9/9 PASS、**Forza Horizon 6** PID `10516` / 监听 QKeyMapper PID `7196` 在 `127.0.0.1:5300` 324 B `FH_Dash` UDP 实车调节 `RT=15..255 (26 vals)`/`LT=95..192 (13 vals)`、`LT=245` 中停映射 `125.0 ms` 完成后首帧起归零且释放端口，丢包率未量化）；⑤ **切片 5 `WIN10-TASKBAR-ALERT-297`**（`3ac7a934` → `a8f81878`，成对原生 Win32 `FlashWindowEx` 启停与 `ControlDialog::pairingPromptCleared()` 防残留，Qt6 `480E1233` 0 警告、Qt5 `FF590549` 0 产品警告、组件单测 4 passed、Win10 r1 6 张＋r2 连续两次后台配对 5 张任务栏 PNG 全通 `28→824→28 px`，详见 [win10_closeout_validation.md](win10_closeout_validation.md#win10-taskbar-alert-297win10win11-配对提示父主窗任务栏闪烁与防残留清除修复2026-12-11)）。
>
> **前序 PC-W11 实机基线（`M3-B-PCW11-EXTRA-292 [Gemini]`，`6ac07844..0f88d276` Codex r1 `PASS`）**：当前源码已实现 **`31` 个 Rust MCP 工具（无 demo/backup 时 `26` 个）、`182` 项标准 / `174` 项演示映射变更能力（`qkm_get_capabilities` 总 `business_capabilities` 经 PC-W11 正式版 Qt 6.8.3 Release `QKeyMapper.exe` `9B5FA2A1` 实机冷读回确认：`194` 标准 / `185` 演示）**；前序 `M3-B-CLOSEOUT-291`（`62e9820b` → `bedd008e` → `850583e2` → `f47a8308` → `54b26949` → `6ac07844`）已完成 `DEC-07`/`DEC-08` 首版 GUI-only 定案、`BUNDLE_README.md` 零参绑定前台前提、`tool_catalog.json` `toolSummary` 兼容（静态 CRT **`47ABBCB6`**、`QKeyMapperMcp-x64.zip` **`f091df19`**）、`AGY-160` 中文含空格整包 10/10 调用、Qt 5.15.2 Release（`7DB82806`）＋单产物 `E6D3E411` `65/65` 全通、`diagnostics -Runtime` 12/12 全通、B2 ViGEm 热插拔清理与 B1 `FakerInput` 合成触发回归，并经 Codex r1 复审 **`PASS`**（`04_codex_recheck_r1.md`）推送远端。**`M3-B-PCW11-EXTRA-292` 复用未改动 `9B5FA2A1`＋`47ABBCB6` 在 PC-W11 补齐 6 组实机验证（各阶段摘要与最终日志均落盘且 `remaining_qkm_procs=0`；脚本退出码未单独入 JSON，Stage 1/3/4/5 记录 `ini_restored=true`，Stage 2 记录 `all_symlinks_and_temp_dirs_removed=true`，Stage 6 仅持久化 `remaining_qkm_procs=0`）**：① `PERSIST-137` 真实跨 Windows 重启（同用户 `session_id=1`，启动自启＋免重配复用 `persistent_v2`＋旧源 `stale_source`＋保存冷读回）；② 提权 OS 文件级 symlink（`IO_REPARSE_TAG_SYMLINK 0xA000000C`，`QkmSymlinkFixture.exe` `701813E2`）**5/5** 拒返；③ `Mouse2vJoy` 真实物理鼠标数值闭环（正常极性＋`invert_x=true`＋自动回中，实游手感延后至合并 `master` 后）；④ `Interception` 双物理键盘实时过滤（`K@4 -> Z` 按设备隔离＋脚本 `20.0s` 轮询观察下运行时 `Block-Keyboard@4` 零泄漏阻断、调用 `StopMapping` 前采样 `elapsed_seconds=15.05`，非 `DisabledKeyboardList` 勾选框，未验证 IPC／停止迟滞硬释放）；⑤ 真实物理键鼠（`F8->A`/`Mouse-M->M`）＋`VButton{TestBtn}` 点击＋按住 `F9` 连发 `B` 中途 `qkm_stop_mapping`（零迟到／无粘键）与 `after_stop_operation_id` 链式写入 `G->H`（含 GUI 启动源拒返 `unsupported_capability` 负例）；⑥ `DESIGN-58-B` PC-W11 单屏实屏 6 项补证（配对前后前台 HWND 采样一致且控制窗未激活、Topmost 邻窗 Z 序、非模态 `QGeneralAdvancedDialog` 不误劫持＋`cancel` 后外框不再可见、最小化主窗还原及发起配对调用后仍最小化／前台采样一致、最大化 `#FFD400` 4px 外框严贴 `[0,0,2560,1392]`、托盘隐藏触发 Win11 原生通知气泡与点击直开 MCP 控制窗；收尾回写 `false` 与关闭退出码未入摘要；任务栏闪烁、最小化控制窗提醒与提醒送达待 PC-W10 补验；6 张真实 GDI `BitBlt` PNG 已自主核眼）；**B3（`SystemFilterKey` 计时自恢复）正式定案选 C**（不阻塞首版 MCP，本轮未执行 B3 且合成配置均未启用系统筛选键、未采集 `SPI_SETFILTERKEYS` 调用级轨迹，列为后续产品主线独立 PR）。原件存 `PC-W11` 被忽略目录 `out/mcp_product/persist137_reboot_w11_v2/`、`out/mcp_product/pc_w11_extra_20261208/` 与 `out/mcp_closeout_291_*`（不随 Git 同步；有随仓脚本的可重跑，仅存原机的夹具或日志按[目录规则](../README.md#L31)向原机索取）。下方早期 `2026-10` 段落保留为历史演进记录；当前已交付能力与剩余 PC-W10 待办以[唯一主计划顶部卡片](qkeymapper_mcp_automation_plan_codex.md)及下表逐项标注为准。

EDIT-COMMON-155 补充 Common 同表原键冲突：现有启用冲突行保持，当前行禁用或保持禁用，预览只列本行且没有连带确认。需要禁用其他表仍走 154 确认；独立 disabled 开关保持原守卫。[选定验收](mapping_edit_validation.md#edit-common-155common-同表原键冲突)。

EDIT-COMMON-154 接续 153：mapping.update 的 Common 原键更新按行列出采用 Common 的普通表中将被禁用的现有冲突行，含初始禁用的 Common。预览不改源；显式 confirm_conflicts=true 且同一完整计划仍有效才提交。改动只在内存，保存单独确认。Common 同表自禁用和独立开关的连带操作仍拒绝。[选定验收](mapping_edit_validation.md#edit-common-154common-原键更新的连带禁用)。

EDIT-148接续147：普通当前行原键因同表重复或有效Common优先而仅需禁用本行时，候选沿原GUI置Disabled=true并在预览before／after列出；取消不改、提交仅内存／dirty，保存仍独立。影响他行、Common自身冲突禁用／确认仍拒绝，独立disabled启用边界不变，17工具／23能力及Read＋Configure不变。153 已在预览／提交发布 original_key_conflict_policy=disable_current_normal_row_only，旧布尔仍用于通用冲突处理。143／147当时的本行冲突拒绝边界由此有界替代；精确验证与遗漏见[编辑证据](mapping_edit_validation.md#edit-148普通原键冲突仅禁用本行)。

EDIT-147当时共用原键候选纯冲突分析供两处MCP拒绝判断；GUI原确认／写入入口保持。它不增加工具／权限或开放冲突编辑，原143／145支持范围不变；分析及回归事实见[同一编辑证据](mapping_edit_validation.md#edit-147共用纯冲突分析)。

PERSIST-137-A/B：正式产品默认使用稳定v2配对根与当前Session运行目录；桥接新增显式`--persistent-target --executable <可信EXE>`，复用workspace固定参数。旧显式发现／v1凭据保留，不迁移或扫描；首次v2新GUI配对。同登录普通Release启动选择、产品／桥接重启复用、保存冷读和旧引用拒绝已选验，**`M3-B-PCW11-EXTRA-292`（2026-12-08，`out/mcp_product/persist137_reboot_w11_v2/{pre,post}_reboot.json`）已补验 PC-W11 真实跨 Windows 整机重启（同用户 `session_id=1`，`last_boot_utc` `2026-11-21` → `2026-12-08`、`startup_auto_enabled_verified=true`、`v2_pairing_reused_without_repairing=true`、`stale_source`、`A -> [B]` 冷读回与零参 `qkm_list_targets` `persistent_v2`/`ready`；跨用户/RDP 多会话未测）**，见[同一主计划证据](qkeymapper_mcp_automation_plan_codex.md#persist-137-b)。这是目标定位／存储模式，工具及业务能力数仍17／23（当时），无新权限或运行映射能力。

IB-MCP-138新增并选验四项能力：mapping.update.preview／apply、ibinput.preferences.update.preview／apply；工具数仍17，业务能力23。mapping.add的send_method纳入0–3并保留默认0；该片受限更新只改当前可见源行的发送方式，合法Common及可见禁用行可用，隐藏／非当前源拒绝，同移动组冲突不产生修改。两项全局偏好参与预览语义修订、非行足迹、显式完整保存、取消与写失败恢复；被动采样不写配置。Read／Configure正反例、普通Release独立GUI和正式MCP保存冷读、生命周期及私有演示／Default两后端代表结果见[独立证据页](ibinput_mcp_integration_validation.md)。完整M1／M2未完成；主动连接检查／试发工具仍未交付。139增加下述固定Popup角色，工具／能力数仍17／23。

EDIT-143扩展原mapping.update合同，工具／能力数及Read＋Configure不变：当前可见源行至少指定original_key／mapping_key／key_up_mapping_key／send_method之一，省略保持；新键限大写字母／数字，原行须为简单键盘键。抬起仅原发送时机2／3／4，空字符串沿用候选按下键；143当时原键变更需禁用本行／他行或弹确认时明确不支持，完整语法和冲突编辑仍待。候选沿GUI共用校验／值提取及备注对齐，真实变化才刷新／dirty，不隐式保存或运行；参见[分项事实与限制](mapping_edit_validation.md)。仅发送方式保持138原范围，attached_to_ui不表示当前选中源。

EDIT-145在同一合同增加独立disabled布尔字段，不与键值／发送方式混用；false只启用行、不开始映射。启用若会按原互斥规则改他行或触发Common确认／回退，明确拒绝且零修改。候选复用现有完整结构校验，提交刷新与dirty；同值不推进源修订，隐藏后继续写仍拒绝，不自动改筛选。144原Item与表格完整GUI基线和145实际范围分别见同页证据，工具／能力仍17／23，完整互斥与M1尚未完成。

EDIT-GUI-146建立原Item原键冲突的独立GUI基线，未放开正式MCP冲突更新。Common初始禁用仍会询问并可禁用普通冲突行；No恢复模型并保留草稿，内部确认期可见临时原键。`autoDisableRowIfExclusiveGroupConflict(...,false,...)`仍可能弹Common确认并写他行，不能作纯预览。双Qt六场及边界见[分项证据](mapping_edit_validation.md#edit-gui-146原键互斥与common确认gui基线)。

日期：2026-10-28；初始源码基线：`d49a9f57`。**逐控件入口及68条关键链路已盘点。通信／配对、选定状态／目录／源查询／帮助已接；MAP-67-B1增加基本映射内存添加预览／提交／取消／结果查询，SAVE-95接保存只读预览、SAVE-97接完整范围／覆盖确认后的正式保存提交与分段结果，当前共15工具、14项业务能力（107增加windows.read，108增加windows.capture，109／110增加mapping.editor.open／close）。完整增改删、完整保存生命周期、MCP启停及全量GUI等价性仍未完成。** Python字节锁与PC-W11接续见ENV-39，缓存见CACHE-40／CACHE72；入口和链路数量不等于已支持能力数。

UI-73：新增MCP界面及4项主窗口提示已接英文tr／正式三语言QM，NoFocus／ClickFocus遵循用户选择；双Qt各36项、实际产品类双Qt三语言66项及私有截图见[本片证据](ui_localization_validation.md)。仅UI与资源，不新增工具、业务能力或运行态编辑许可；High／Default／Win11边界另列。

DEMO-P1-105：独立ShowWindows／CaptureWindows权限及新配对默认不授予、既有配对GUI追加批准已接；复用原updatePermissions保留密钥、递增权限代次并断开旧连接，取消／无新增不写存储，保存失败关闭接口。双Qt各51项组件／5项IPC、7项Python及12幅正式三语资源私有桌面截图见[同一C1证据](map67c1_validation.md#demo-p1-105独立窗口权限及追加授权2026-10-28pc-w11)。仅授权基础，仍12工具／10业务能力；正式显示／捕获、目标绑定、产物／预热及QQ未交付。

DEMO-P1-107：windows.read／qkm_query(entity=windows)正式只读观察固定main／item_setup角色及真实身份，窗口引用绑定实例／配对权限代次和生命周期；不接任意原生目标，不创建或显示／捕获窗口。双Qt组件及正式SDK真实源码维护产品通过，见[同一C1证据](map67c1_validation.md#demo-p1-107正式窗口只读查询及引用2026-10-28pc-w11)。107当时十二工具／十一能力，旧105的10项保留其当时范围；后续正式捕获及源绑定见108，显示／完整场景仍待。`SAFE-CONTROLS-ROLES-285 [Gemini]` 在保持默认 `windows` 查询 2 项兼容前提下，将显式 `window_role` 观察、`qkm_open_mapping_settings`/`qkm_close_mapping_settings` 无激活私有桌面打开关闭与 `qkm_capture_window` 客户区截图扩展至 8 类新增安全模型对话窗（`general_advanced`/`macro_list`/`ignore_rules`/`table_setup`/`tray_icon_select`/`notification_setup`/`vbutton_panel_setup`/`gyro2mouse_options`，明确排除 `mcp_control` 与原生文件/颜色窗），补齐 `windowInputFingerprint` 控件覆盖、`hasOpenMappingEditor` 忙拦截与 Rust `capture.rs` 元数据校验；私有桌面 `run5` 全部 8 角色打开／忙拦截／截图／关闭／零写盘及双 Qt 组件测试通过（禁用 FakerInput 连接），待 Codex 复核。

M0.2 必须把每个模块拆到实际设置和操作粒度，为每项能力维护稳定 ID、作用范围、类型／单位／约束、GUI 事件入口、允许状态、共用业务状态校验、实际有效状态／缓存／通知及副作用、持久化／生效时机、依赖与风险、阶段、用例及结果。模块行中列出的文件用于导航；未逐项追踪的处理链路明确标为待核对，不在状态限制未核实前声明支持。

同一功能存在多个 GUI 入口时，需要列出每个入口及其调用关系。测试必须比较实际数据、派生状态、联动、保存恢复及适用最终效果；不能只核对控件或将请求值原样回显。完成判据以主计划为准。

EQ-68：MAP_KEYDATA配置相等已补同步组，三Pure列表／LockState排除不变；四处Item编辑变化检测继续共用。双Qt私有各16项见EQ-20261024-68。B1的Qt6 Default另验GUI仅改同步组使正式预览陈旧、提交零部分修改及还原。MCP仍复用已含同步组的完整快照／哈希，无新增operator==调用；身份、权限、内容、到期、状态和代次检查保留，Qt5／Win11该正式分支未验。

MAP-67-B0：cac101be的纯模块参数／预览及结果存储完成选定双Qt检查；当时未接产品，内部schema和结果存储本身不授权写入。后续B1正式接线证据如下，不能倒填为B0当时已验。

MAP-67-A：两条GUI新增入口共用准备／提交和明确插入源行，状态／加载／目标／冲突提交前重检；选定双Qt私有用例见MAP-20261024-67-A。该内部决策本身不是完整修订或MCP许可；B1复用它并补外层守卫，保存冷启动另行接入。

### 基本映射内存添加：MAP-67-B1

选定证据见[MAP-20261025-67-B1](map67b1_validation.md)。当前仅大写字母／数字的单项新增和当前已附着源表；不自动停止、切Tab、关闭编辑窗、保存或开始。完整内容修订继续覆盖全部源及目标上下文，实际提交复核会话／权限／请求、运行修订、5秒写前预算及120秒预览到期；预算不强制打断已开始的同步提交。

| 操作／GUI入口 | 允许状态与共用校验 | 实际副作用／持久化 | 选定验证 |
|---|---|---|---|
| mapping.add.preview；对应GUI键选择与添加意图 | Read+Configure；现有mappingAdditionAllowed和prepareMappingAddition，IDLE／完整清理、当前源、安全访问、无编辑窗 | 仅产生有界预览；不改源／dirty／INI | 双Qt正式产品：独立GUI基线、权限、目标切换／陈旧、取消／替换／到期；源／共通联动预告 |
| mapping.add.apply；GUI添加按钮／既有菜单 | 上述守卫及完整修订提交前重检，consume-once；共用commitMappingAddition | 主数据、派生列表、冲突禁用、界面和dirty更新；saved=false／started=false | 双Qt全部字段／默认值、共通禁用确认和拒绝零部分修改、重放不重复；Qt6 Default实际A→B／释放、运行中GUI禁用与MCP拒绝、同步组陈旧、独立悬浮编辑窗拒绝 |
| mapping.preview.cancel；GUI无同名入口 | Read+Configure及预览归属；无需为了取消停止或关闭编辑窗 | 仅撤销未执行预览，不撤销已提交映射／停止动作 | 双Qt取消／替换／到期，Qt6编辑窗打开时可取消；未知或已消费结果按明确语义返回 |
| operation.read；GUI无同名入口 | Read及实例／配对／权限代次归属 | 仅查询本进程有界历史，失败operation是查询成功；不写盘 | 双Qt断线重连、重复提交、失败结果及重新配对旧结果拒绝 |

运行状态含sampled_at_utc，比较只排除此已校验时间；编辑源、已保存配置和运行态不混用。基本添加不触发整个GUI输入采集历史的写入；全量保存须独立说明其范围并保护其他草稿。Qt5／Win11真实输入、完整编辑会话、STOPPING／超时正式写请求及其他操作仍待验，不能将B1标为M1完成。

### 完整保存：SAVE-95预览／SAVE-97提交

| 操作／GUI对应 | 允许状态与共用校验 | 实际结果／限制 | 已选证据 |
|---|---|---|---|
| configuration.save.preview；GUI完整Save意图的预告 | Read＋Configure，明确setting_name，成功加载及pristine_idle或有效completed_cleanup，无未结算编辑；完整候选／磁盘／缓存及预算复核 | 全部目标／共享键、其他草稿范围、名称效果及实例／组／修订；预览只存有界元数据，不写模型或INI；SAVE-97后apply_supported=true | PC-W11双Qt正式stdio到维护目标生产处理器，普通／Read／全局六场景；完整不变性、目标／新建／覆盖、替换／取消及误提交拒绝，见[同一C1记录](map67c1_validation.md) |

SAVE-95时保存仅预览，误提交按unsupported_capability单次消费；该历史结果范围保留。SAVE-97正式提交须confirm_scope及必要的独立confirm_overwrite，复用SAVE-96重采集与写入栅栏，按原目标记录主文件／重载／备份与失败结果；保存和映射确认不能混用。当前／新建／覆盖／全局、写失败恢复、备份告警、成功重放及添加后独立冷读经双Qt正式stdio维护接线通过；12工具／10能力。原映射线格式兼容，满进行中槽仍保留预览、原截止不续期。完整生命周期和全量等价性待验，受限配对不替代普通Release GUI批准。DEMO专用会话／窗口／捕获／产物为[主计划新增待实现范围](qkeymapper_mcp_automation_plan_codex.md#demo-session基于预置-release-的私有演示与截图会话2026-10-27-新增实施目标)，当前没有图片或QQ发送能力；Win10渠道末期单列。

SAVE-96只补私有保存执行协调：存储元数据重采集，真实授权／原到期／总验证预算及清理许可在写入前复核，源互斥保持到实际重载。双Qt五协调器／两重校验各199项，14进程398项通过；新建／覆盖／全局及拒绝不变性、实际旧表销毁处互斥探针已选验，见同一C1记录。未开放正式保存提交或增加能力，不能据此称C1-C／M1完成；实际输入竞态与正式业务生命周期待后续。

SAVE-97证据：28项Python、双Qt七组件槽，18个正式stdio维护进程／130项CPP检查／443次含连接轮询的SDK调用／14次保存。八组独立GUI基线全组／键／编码值相等，仅当前目标两组原字节相等；范围与键序边界见[同一C1记录](map67c1_validation.md)。不增加运行、窗口捕获或QQ能力。

SAVE-98仅补维护证据：双Qt全局／覆盖真实GUI Save／Yes及四独立冷读，四对完整INI值相等（全局两对原字节相等）；正式重载失败明确已写盘、不备份、加载invalid_mapping_data和重复ID不再保存。最终10进程／52项通过，首轮助手失败与原退出码缺失另列，见同一C1记录。产品仍SAVE-97，12工具／10能力不变；并发、断线和完整生命周期仍待。

SAVE-99：预览后真实Qt名称输入／全局选择改变上下文，旧保存确认拒绝且完整GUI后状态不变；新预览确认才保存。产品一行将旧目标不兼容归stale_preview，保留Qt6红例exit2；四个有效双Qt场景44项（Qt6名称复用未受影响原结果）。能力／权限不变，见同一C1证据。

SAVE-100：已接受且写盘后的正式timeout／qkm_disconnect，经同实例同SDK进程原配对重连，原ID结果可查且只保存／重载一次。双Qt四进程36项、7项工具结果通过；每场一次配对，取消只结束本端等待，已接受操作可能继续。产品执行／权限／原10秒时限不改，完整生命周期与跨重启恢复仍待；见同一C1证据。

SAVE-101：双Qt实际GUI启停／超时后完成清理，再正式保存四场44项通过。Worker STOPPED但所有者仍在途时拒绝源读取／保存，完成后新确认只保存一次并销毁旧表；旧源与未消费预览失效，FilterKeys完整状态不变。仅维护夹具／证据，首次preview_superseded脚本失败原件保留，未改产品。物理输入、设备及更广生命周期仍待；见同一C1证据。

SAVE-102：真实清理后正式新增X→Y、全范围确认保存／源重建及独立冷读，双Qt四场42项通过。新增不写INI，旧修订在新增／重载后失效，暖冷实际A→B／X→Y及完整INI／备份一致；旧实例结果未知。只补维护断言，产品不改，首次SDK结果结构错误原件保留。物理按键、配对跨重启复用与完整生命周期仍待；见同一C1证据。

SAVE-103：实际停止回切Global→McpReturn后新确认保存Q→R，双Qt24项通过。产品一行对称化保留Global目标守卫，旧预览stale_preview、新非法目标invalid_arguments；停止／写盘／权限不改。原产品红例及主表复用维护断言失败两份exit2保留，修正后通过；Widget可复用，业务引用仍按修订失效。实际前台自动匹配／输入与完整生命周期仍待；见同一C1证据。

DEMO-P0-104：新增内部自身Qt窗口PNG捕获底层，Win11双Qt正式MCP从空白建立A→B后真实GUI main／单项窗采样；两进程12项、四图中文与A／B已由Agent检查，DPR1／约45–51KB。捕获与Esc关闭保持源／INI，关闭／错误线程拒绝。无正式截图端点、授权或服务交付，工具仍12／能力10；独立权限、绑定／产物策略、免Python预热与QQ均待。首SDK小记录读取器上限失败exit2原件保留，见同一C1证据。

### 评审接续：REVIEW-59

MAP-67-C1-A：原saveKeyMapSetting调用的四个辅助保存包装器共用三个只读序列化函数；未新增GUI或MCP写盘入口，允许状态／保存时机沿原调用，不能据纯函数放宽业务门禁。字段／Qt类型、OrderedMap顺序、空组名早退、空列表清旧值及同步组空说明过滤保持。双Qt普通私有维护保存各14／独立冷读各11通过，含无关键／dirty不变，见[SAVE-20261025-67-C1-A](map67c1_validation.md)。临时asInvoker副本仅证明数据／文件逻辑，完整保存、High行为和其他草稿保护后续验收；该基础切片当时仍12工具／8能力。

C1-B1：GUI保存的全局／显示／按键收藏历史值共用只读生成，OrderedMap保持写入顺序与Qt类型，保留原语言采样时机。双Qt三种条件的独立旧GUI基线与当前GUI共六对：每个当前场景9项、252键及INI字节完全相同；见同一C1证据。配置／映射及其他保存依赖、失败／正式MCP／冷启动仍待后续覆盖，不增加工具或放宽运行态门禁。

SAVE-71：共通独立备份补两类序列备注的四行保存／读取；旧文件缺字段仍为空。双Qt各两项预期红例，修复后每套GUI保存／冷启动／附着源／旧格式共22项通过，见同一C1证据。其他配置比较仅在维护测试复用operator==，MCP生产继续完整快照／哈希；未开放保存或备注编辑，Pure／运行态语义不变。

唯一主计划记录[评审附件](review_and_improvement_recommendations.md)的采纳决定与进度。BRIDGE-59 已修复 R1 取消恢复；BRIDGE-60 已修复 R2 MCP 错误语义，协议／线程 20 项、工具结果 6 项、双 Qt SDK 各 12、当前 Qt6 正式产品 11／源查询 9 场景通过，具体范围见验证记录。公共停止及输入路径在接口关闭时仍受新增逻辑影响，ENGINE-61 原功能回归与普通 Release 四状态性能对照尚未完成，不得扩大公共引擎改动或据 NoOp 宣称无退化。QUERY-62 保留完整源内容／身份／权限修订与陈旧引用拒绝，先做参数前置校验，目录拆分／缓存待独立契约和测量。

首个写入能力同时交付去重、取消／失败和断线结果查询，并区分编辑／已保存／运行配置与采样状态；保存范围不能连带吞入其他草稿。按键名称、参数范围／单位／默认值、依赖、示例、当前允许操作和错误下一步随能力接入。当前12工具含基本Read+Configure新增，source.read的初始静止及完整清理许可见STOP-57；未开放RunMapping工具。

BRIDGE-60：现有调用失败和 accepted=false 使用 isError=true，保留 ok／error 并提供受控 message／next_steps；成功查询失败状态或失败 operation 数据不误标错。SDK schema 错误仍由 SDK 拒绝，产品业务错误保留有界解释（UTF-8 ≤1024 字节，错误码 1–64 个限定字符），原生／未知错误不泄漏异常文本；七工具与输出字典 schema 不变。真实 Qt6 产品验证 stale_catalog、stale_source、invalid_arguments、context_busy 等；permission_denied 和失败 operation 数据仅由正式 stdio 固定端点证明封装语义，未新增 operation 工具或实际产品权限覆盖。

ENGINE-61-A：Win10 普通 Qt6 Release 四状态各三轮 A→B、6,000 个正式事件、F24 停止后 A 恢复及 GUI 空闲／清理通过，9 项维护工具保护自测通过，见 ENGINE-20261024-61A。仅新增原功能基础证据，不新增 MCP Run／Configure 能力；source.read=pristine_idle 不变。连发／锁定／序列等 ENGINE-61-B 及唤醒、其他系统／设备等缺口继续作为相关接入／发布门槛。新工具复用固定 UIA／原进程管理，Default 仅显式允许且受 engine61 路径／EXE 名限制，不扩展任意窗口控制接口。

ENGINE-61-B1：Win10 普通 Qt6 Release 的七类原功能基线／当前共 14 组通过，完整目标按键轨迹、原键恢复及停止尾部一致，14 项维护自测通过；见 ENGINE-20261024-61B1。覆盖按住停止、连发时序与释放、锁定、等待／取消和定向停止发送；不等同 B2 回切／重启／退出或设备等全范围验收。TEMP-CACHE-61 只改变本机当天测试缓存期限，不改变产品权限、MCP 能力或业务状态门禁。

ENGINE-61-B2：Tab 往返、自动匹配→通用→停止恢复配置、四轮按住／停止／快速重启共 6 组基线／当前对照通过，完整 key/down 轨迹一致，工具自测 15 项通过。退出等待严格断言未通过：当前及基线复核均有 C 多一次抬起，无迟到 E、产品均退出 0；保留为原功能／发布门槛，不放宽断言或称为 MCP 特有退化。见 ENGINE-20261024-61B2；不新增 MCP 能力，不放宽 pristine_idle。

QUERY-62-A：产品采集源表前与直接快照调用方共用纯参数校验，未知字段、类型／范围、字段依赖及引用／修订不一致可在采集前拒绝；真实源索引／分页边界仍在安全快照后校验。双 Qt 各三组维护、Qt6 普通产品构建及私有桌面正式 MCP 10 场景通过；见 QUERY-20261024-62A。source.read 仍为 pristine_idle，完整内容／身份／授权修订和七工具不变；有效请求的重复编码／哈希未解决，未验证新的运行后读取能力。

EXIT-63：公共退出保留 Hook 释放记账直到 Worker 排空，退出关闭新准入，正常启停及 MCP 开关不分支。普通 Qt6 六次退出、三类直接回归、正反四态和一次夹持的 11 组完整性能／清理通过，Qt5 编译通过；见 EXIT-20261024-63。仅为已测 Win10／Qt6 键盘边界，未强制覆盖所有取消调度／多键／设备，不把诊断或 NoOp 当性能或完整无退化。MCP 能力仍为原七工具／只读，运行后读取及写入继续待实现。

STOP-57：在完整清理及必要回切末尾记录根清理代次／活动修订，加载成功且 IDLE／STOPPED 时可用 completed_cleanup 读取；新活动或修订饱和拒绝，安全源复制继续持互斥。快照新增 cleanup_generation，并参与完整修订，所以相同内容跨启停也拒绝旧引用。双 Qt 各三组组件／产品构建、Win10 Qt6 私有桌面正式源查询 10 场景、Default 按住停止／序列取消／四轮重启／实际配置回切，以及后两场景的正式只读 SDK 检查通过；见 STOP-20261024-57。不是源写入许可或完整停止 operation，不新增启停工具。

QUERY-62-B：查询助手复用一次完整绑定编码，原完整哈希字节和精确 4 MiB／帧上限不变；没有缓存、目录拆分或源复制锁变化。双 Qt 前后基准、精确大小／Unicode 绑定／原修订／陈旧引用边界与双 Qt 产品构建、正式 Qt6 私有源查询 10 场景通过，见 QUERY-20261024-62B。2.44 MB 合成快照的助手耗时减少约 36%–43%，不包含产品采集／锁／IPC／GUI，也不代表整个 R4 或输入性能完成；后续更大优化暂缓，先推进业务闭环。

WRITE-64-A／B：A 父源修复提交 7b188d5c；B 在真正空闲时短路源查找、保护按住原键，清理期间保留冻结源，明确 bypass／FakerInput 及虚拟键记账不变。B 三阶段前红／双 Qt 与 ASan 九绿、Default 标签和四原功能回归通过，详见 WRITE-20261024-64。仅为局部公共修复，原 CPU 波动／失败记录保留，不标记完整 R3、源写入安全或新增 MCP 能力。

### 只读语法与键名帮助：HELP-66 ＋ HELP-SYNC-289

qkm_get_help／help.read 使用既有 Read 权限。没有另造 GUI 编辑入口：original_keys／mapping_keys 直接读取 QItemSetupDialog 初始化并供现有校验器使用的有效列表；basic_mapping 复用现有常量，提供 A→B 示例、分隔符、等待／连发的毫秒范围／默认值及映射项重复含义。名称去空／去重、大小写敏感排序，offset／limit 严格校验，帧超限拒绝；不读取映射源、不写 dirty／INI、不产生输入。允许初始化后的只读查询，本轮实测停止态；运行态及完整语法／设备依赖后续补验。

双 Qt 各两组功能边界（含 init／cleanup 各 4 passed）、正式 SDK 各 12 场景，Qt6 原 manifest 私有产品 12 场景及源查询 10 场景通过。实际键名数为原始 233／映射 244，仅描述该版本；分页与错误、状态及整份 INI 不变性已核对。reference_scope=parser_help_only，不把存在于解析器列表当作设备已连接或完整映射已校验，也不授编辑许可；M1／全部操作等价性仍未完成。详见 HELP-20261024-66。

**`HELP-SYNC-289` ＋ `REVIEW-FIX-289-R1 [Gemini]`（2026-12-07）**：保持 `help.read` 能力 ID、`Read=1` 权限位、`31`（无 demo/backup `26`）工具数、`193` 标准 / `184` 演示总能力数以及旧 3 主题（`basic_mapping`／`original_keys`／`mapping_keys`）响应与错误契约 100% 兼容，将 `qkm_get_help` 扩展为按固定顺序排列的 **7 个离线参考主题**：`topics_index`（1 项目录索引与调用前置门禁）、`basic_mapping`（完整保留原基线既有 `sequence_max_items_exclusive=1000000` 及全部字段）、`extended_syntax`（6 项分页：序列排他上限与 `KeySequenceBreak`/`Unlock(Key)`、宏/文本、Tab/悬浮按钮/`VButton{Name}`/准星、解析器接受的 `Mouse-L(x,y)`/`Mouse-Move(x,y)`/`Mouse-Move:R(dx,dy)` 与 `Joy-`/`vJoy-` 语法、发送方式/时机/触发范围、以及 `Run(...)` 直接或经宏传递＋`SendOnMappingStart`/`SendOnMappingStop`/`SendOnSwitchTab` 无放行开关的 MCP 安全门禁与 `mapping.apply_mapping_code` 规则）、`workflows_and_targets`（6 项分页：零参 `qkm_list_targets` 与 `qkm_import_target(discovery_file)`、受限显示/4px `#FFD400` 500ms 外框/300000ms TTL/60000ms 配对时限、权限位掩码、草稿预览应用与独立 `configuration.save` 流程、启停与 `qkm_preview_changes(after_stop_operation_id)` 5 项回执续接条件、2 项默认＋10 项显式安全窗口角色，以及演示模式禁止运行/系统副作用但授权 `configuration.save` 仍写入隔离演示实例 INI 的策略）、`diagnostics_and_ibinput`（3 项分页：256 槽位 `diagnostic_events`、外部 `diagnostics` 只读快照默认 10/上限 20 及 `qkm_probe_ibinput` 空闲清理准入与 `(0,0)` 真实驱动报告提交说明）、`original_keys`、`mapping_keys`。主要业务常量、安全设置窗角色与演示策略直接引用 C++ 头文件（其余 2 组实现时限 `qkm_wait_state` `100..5000ms` 与 `qkm_probe_ibinput` `10000/15000ms` 按现行 C++/Rust 实现对齐）；已通过静态 CRT Sidecar（`60376E4C`，`sidecar_imports.log` 无动态 VC/UCRT 导入、`cargo test` `84 passed`、`test_tool_contract.py` `8/8 PASS`）、r1 正式 Qt6 Release（`B139CF79`，0 warnings）、r1 双 Qt 私有桌面组件测试（Qt6 全量 `94/94 PASS` 含既有窗口用例运行期 `QWARN`、Qt5 定向 `4/4 PASS`）与 r1 `test_ipc_interop.py`（`9/9 PASS`，保留 `transport_only` `unsupported_capability` 反例并在双协议下验证 7 主题 C++/Rust 枚举 1:1 一致、5 个多条主题分页切片与全部 7 主题 `offset==total`/`offset==total+1` 边界）；真实 `QKeyMapper.exe` 端到端全量 7 主题复验留待后续产品综合收口。

### 逐项操作状态与拒绝保护：DESIGN-58（待实现／待验证）

GUI／MCP 采用同一逐项状态限制。现有 GUI 要求空闲的配置及映射编辑，须 IDLE 且相关停止清理完成；运行中 Agent 说明停止及修改内容，由用户选择，获同意才停止、等待清理、重校验和提交，修改后保持停止。拒绝／取消、停止失败或超时不修改，迟到完成也不擅自继续原请求。实际提交复用业务校验，不能只检查 GUI 控件；预览后运行／STOPPING／配置或目标变化、批量拒绝均须保证无部分映射、派生值、dirty 或磁盘修改。

即时显示操作不一律套用编辑门禁，其他显示设置亦不因名称自动获准。下表仅是本轮设计要求与静态入口，不新增已盘点业务链路计数或已开放能力；允许状态仍须按完整 GUI 入口逐项验收。

| 操作／阶段 | GUI 入口 | 允许状态与共用校验要求 | 实际副作用、持久化及用例 |
|---|---|---|---|
| UI-WINDOW-MOVE／M2-B | 主窗口标题栏／系统移动；当前 pos() 由 saveKeyMapSetting 保存 | `WINDOW-GEOM-284 [Gemini]` 已接入空闲态 `general.set_window_geometry` `position`（`-50000..50000`）与 `qkm_query(entity="windows")` `logical_x`/`logical_y`/`maximized` 及 `QEvent::Move` `window_ref` 失效；`EQ-OPSTATE-287`＋`REVIEW-FIX-287-R1 [Gemini]` 已进一步放宽省略 `source_tab_ref` 的映射运行态即时移动并绑定 `main_window_generation` 与 `run_epoch`（不触碰工作线程锁、不标脏、拒 `KEYMAP_STOPPING` 与弹窗／编辑态）；物理标题栏拖动留待 `Default` 桌面验收 | 仅改变实际窗口位置并沿用 `LAST_WINDOWPOSITION` 保存语义，不激活窗口、不修改“启动位置”选项；284（已审 `84fb413b`）＋ 287/r1 私有桌面 `run6`（运行态 `(168,112)`／`(184,126)` 实读回＋`checking→idle→checking` 同几何 `stale_preview`＋零 dirty＋停止保存冷启＋双 Qt INI `changed_other_keys=0`＋演示模式零写盘）已通过（禁用 FakerInput 连接），待 Codex r1 复审 |
| UI-WINDOW-RESIZE／M2-B | 原生窗口边框拖动 → resizeEvent → applyResizeLayout；用户手势更新 m_normalWindowBaseSize | `WINDOW-GEOM-284 [Gemini]` 已提取共用 `applyMainWindowBaseSize()`、`defaultMainTableSplitterSizes()` 与 `collectAutomationMainWindowGeometry()` 接入空闲态 `general.set_window_geometry`（`base_size 1130..8192 x 462..8192`、`splitter_sizes`、`reset_splitter`），最大化／最小化／隐藏进程表按守卫拒接；`EQ-OPSTATE-287`＋`REVIEW-FIX-287-R1 [Gemini]` 已接入省略 `source_tab_ref` 的映射运行态即时缩放与分割条调整并绑定 `main_window_generation` 与 `run_epoch`（不触碰工作线程锁、不标脏、拒 `KEYMAP_STOPPING`）；混合 DPI 物理拖动待 `Default` 桌面另验 | 返回 `actual_geometry` 真实窗口与 `QSplitter` 读回值，同步维护 `m_normalWindowBaseSize` 与 `LAST_WINDOW_SIZE`/`LAST_SPLITTER_POSITION` 保存恢复语义；284（已审 `84fb413b`）＋ 287/r1 私有桌面 `run6`（运行态 `1260x740`／`[455,771]`、`reset_splitter`、`1248x732`／`[448,766]`、停止保存冷启＋双 Qt INI＋演示模式）已通过（禁用 FakerInput 连接），待 Codex r1 复审 |
| SET-STARTUP-POSITION／M2-B | 通用高级设定的启动位置模式／指定坐标及 updateStartupSpecifyPositionState | 这是设定编辑，按该 GUI 实际允许状态及联动校验；不能继承即时移动的运行中许可 | 启动位置 getter、模式／坐标、dirty 及保存／下一次启动语义；不通过移动窗口代替设置提交。EQ-SET-GENERAL、EQ-OPSTATE-02／03 |
| SET-REMEMBER-SIZE／M2-B | 通用高级“保存窗口尺寸”复选框 → setSaveWindowSize／dirty | 221 复用已加载空闲源守卫和既有全局设置；即时窗口尺寸保持 | 221 私有真 GUI 两种冷启尺寸、正式 Rust 草稿、SAVE_WINDOW_SIZE 保存及新进程恢复通过。物理手势、活动态和混合 DPI 另验 |

MAP-ADD／MAP-EDIT／MAP-DELETE 及 SET-SCALE 等现有 GUI 要求空闲的操作继续保留原限制，在其共用业务入口补齐状态与清理守卫；具体参数／链路仍见下文。既有所有设置和操作接入时都按本表字段逐项记录，不以模块级一句“运行中禁止”代替。

| 待验组 | 独立 GUI／正式 MCP 验收判据与当前进度 |
|---|---|
| EQ-OPSTATE-01 运行中显示 | `EQ-OPSTATE-287`＋`REVIEW-FIX-287-R1 [Gemini]` 已实现省略 `source_tab_ref` 的 `general.set_window_geometry.{preview,apply}` 非源绑定运行态通道，并绑定 `main_window_generation` 与 `run_epoch`（私有桌面 `run6` `KEYMAP_CHECKING` 位置／尺寸／分割条／幂等／重置、`checking→idle` 与 `checking→idle→checking` 同几何 `stale_preview` 及演示模式全通过；双 Qt 组件 `windowObservation` 覆核移开回位代次递增；`QKeyMapperSendInputLifecycleTest` `lifecycle_run3` 3 项超时实测验证 `KEYMAP_STOPPING` 下 GUI 准入助手拒接）；真实物理拖动／混合 DPI 与命中匹配窗口实机对照仍留待后续 `Default` 桌面验收，待 Codex r1 复审 |
| EQ-OPSTATE-02 状态拒绝 | `EQ-OPSTATE-287`＋`REVIEW-FIX-287-R1 [Gemini]` 已细化全部空闲态编辑 `context_busy` 提示区分运行／监视中与停止清理中，私有桌面 `run6` 验证启动前预览与运行态 `mapping.add`/`tab.rename`/`general.set_startup_position`/`configuration.save`/带 `source_tab_ref` 几何全拒且零数据／零 `dirty`／零写盘；`QKeyMapperSendInputLifecycleTest` `lifecycle_run3` 验证 `KEYMAP_STOPPING` 及超时态下 GUI 准入助手与既有停止清理栅栏断言（未遍历 `KEYMAP_STOPPING` 下全部正式 MCP IPC 路由）；待 Codex r1 复审 |
| EQ-OPSTATE-03 停止后修改 | `EQ-OPSTATE-287`＋`REVIEW-FIX-287-R1 [Gemini]` 严守无隐式自动停止与无服务端后台排队，支持 `qkm_preview_changes` 可选 `after_stop_operation_id` 并在 `MappingChangePreview` 中持久化、于预览和 `apply` 副作用提交前双向经 `MappingChangeStore::verifyCompletedStop()` 复核（严拒 `already_idle` 无操作回执、超时／迟到完成、跨会话、跨启停与过期凭证，同时保持已完成操作只读重放；双 Qt `QKeyMapperMcpControlTest` 与私有桌面 `run6` 覆盖初始／停后 `already_idle` 拒接、`ignore_rules.upsert` 跨启停周期 `apply` 拒接与已完成 `mapping.add` 重放、不发停止请求对照保持运行［非交互式取消］及正常停止后修改保存保持停止）；待 Codex r1 复审 |
| EQ-OPSTATE-04 显示效果隔离 | `EQ-OPSTATE-287`＋`REVIEW-FIX-287-R1 [Gemini]` 确认运行态几何调整不触碰 `s_SourceReadAccess` 锁、不改映射表与引擎状态、不置 `dirty`，后续停止显式保存并在 `run6` 冷启恢复 `1248x732`、`(184,126)`、`[448,766]` 及双 Qt INI `changed_other_keys=0`；物理拖动／混合 DPI／真实焦点激活对照仍按 `Default` 范围实测，待 Codex r1 复审 |

状态／拒绝保护纳入 M1，纯显示能力逐项接入及完整对照纳入 M2-B；物理操作与混合 DPI 可与主计划 TARGET-07 的 Default 时段合并（`EQ-OPSTATE-287`＋`REVIEW-FIX-287-R1 [Gemini]` 私有桌面与组件选验已闭环，待 Codex r1 复审）。

### 当前只读能力：M1.2a-1

`state.read`／`qkm_get_state` 为固定无参数、Read 权限的只读摘要；从 GUI 线程读取界面选择对应的实际配置组、当前 Tab、dirty、GUI 状态、Worker 原子采样和实际停止键。配置选择不是运行／编辑数据来源证明；业务修订号为 null，Tab index 不能充当稳定编辑目标。初始静止或当前读取许可无效时 stop_completion=unobserved；STOP-57 的当前完整清理只读上下文才为 observed，不是异步 operation 结果。加载／初始化未就绪返回 context_busy，未知参数与超大结果拒绝。

STATE-34：14 项桥接单测，两套正式 SDK 各 12、相关会话各 3 组，Qt6／Qt5 产品各 8 分项通过。独立 GUI 基线先选择可见映射页，读到实际停止快捷键 L-Ctrl+F6 和“映射开始”按钮；正式 MCP 核对空白配置／Tab1／dirty、停止态及重复读取不变，原生负例独立核对 C++ 参数拒绝。未以 MCP 或业务函数替代 GUI 基线。

STATE-34 当时的证明范围为隔离空白配置／停止态摘要；后续加载场景及源快照见 LOAD-37／41、SOURCE-42。全局配置、运行态、加载／初始化忙及超大摘要错误仍待对应场景。完整业务修订、稳定编辑授权、写操作及停止完成等待未实现；下文历史通信记录只适用于其原版本／范围。

### 配置／Tab 目录：M1.2a-2a

`catalog.read`／`qkm_query` 接 configurations／tabs，返回配置选择目录、当前 Tab 元数据和未附着共通表记录。offset／limit 严格检查类型和范围，分页带 catalog_revision；版本按实例、配对、权限代次和实际目录内容计算，每页重核，无缓存／定时器。catalog_ref 仅为目录引用，不是编辑目标或完整业务修订。selected_configuration／is_selected 不代表实际加载身份，attached_to_ui 不表示屏幕可见性。

CAT-36：15 单测、两套 SDK 各 12、两套真正产品各 10 分项通过。独立 GUI 读到 Tab1、空白选择文本和停止键；正式 MCP 返回对应目录，分两页与整页一致，重复读取／同配对重连引用稳定，错误参数／修订拒绝，新 GUI 配对不能沿用旧修订。未通过 MCP 驱动 GUI 基线。

CAT-36 当时是空白配置／停止态选定范围；后续已保存／温切换及实际源表见 LOAD-37／41、SOURCE-42。加载忙／产品大结果、运行／重启及性能仍待对应用例。目录引用本身不是源行或编辑引用，不用本目录读流替代完整等价性。

### 映射加载记录：M1.2a-2b-1

state.read 新增 mapping_load_context，目录中也返回并绑定它：最近加载／空白重置的 generation、既有加载器 outcome、实际解析的 group；scope 仅为 last_mapping_load。加载未完成拒绝查询，非法映射加载失败时 group=null。它不追踪后续行编辑、不证明持久化或共通备份归属，不是业务修订或编辑目标；稳定源行身份及安全读取／写入仍在 2b 后续。

LOAD-37：PC-W10 的 Qt6 空白／已保存／非法／缺失四组，Qt5 已保存／非法两组，各 11 分项通过并正常退出；真实 GUI ValuePattern 与目录／来源记录对照。首次非空配置揭示旧测试助手读取 ComboBox Name 的缺陷，失败保留并清理已观察到的自有配对；修正未改变产品加载逻辑。

LOAD-41：PC-W11 的 Qt6／Qt5 各独立 GUI 七步和正式 MCP 18 分项通过。配置控件按实际支持的 ExpandCollapse／Invoke 展开真实弹窗，窗口 Up／Down／Enter 激活；GUI 实际表格为 A→B、C→D、空表、恢复 A→B、非法加载空表及再次恢复。同内容重选仍增加加载代次；正式 MCP generation=1…7，失败 outcome=invalid_mapping_data／group=null，空白重置 accepted／空组，各步旧目录拒绝、新分页恢复。只读请求前后 GUI、摘要／dirty、整个 INI 字节不变；同项重载摘要除 generation 外不变。空白重置的 dirty=true 来自原 GUI 行为，未被读取清除。首次／冷启动四个产品正常退出，缓存关闭；助手校准失败均保留。没有改产品加载逻辑，也没有提供源行／稳定编辑目标。保存失败／缓存恢复、多个普通 Tab／筛选／共通来源及真正停止完成仍须对应场景。

### 源快照：M1.2a-2b-2／STOP-57

source.read／qkm_query 的 mapping_sources、mappings 返回当前实际普通／共通源表及源行，不读取合成运行表或为查询触发同步回写。mappings 要求 source_revision 与 source_tab_ref；源行含 source_ref、源行号、现有映射码完整字段、派生缓存及 LockState 采样。未附着共通备份独立列出，origin=source_memory 不证明其磁盘组来源。引用绑定实例、配对／权限、源内容、结构代次及加载上下文，仅为 source_snapshot_only；不是完整业务修订或编辑授权。快照 4 MiB、单页原帧预算及严格参数／分页边界见 SOURCE-42。

SOURCE-42：PC-W11 两套产品各 9 分项通过，源码及最终 EXE／日志见验证记录。独立 GUI 的两个普通 Tab 与共通源先于 MCP 建立基线；正式 MCP 验证非当前源、共通重复显示去重、读取／dirty／INI 不变性、实际 GUI 上移和相同内容往返失效、重载／切配置、未附着共通来源范围、失败／恢复和新配对拒绝旧引用。每套源维护 3 组、协议 15、SDK 各 12 通过；助手校准及一次 UAC 取消保留，13 个自有产品均退出 0，最终配对／接口／缓存已清理。

STOP-44 在真实 SendInputTask 构造前补上同一首次活动门禁，直接构造／删除任务也不重新开放。Qt6／Qt5 Release 与 Qt6 ASan 各 9 项无输出生命周期维护用例通过，含队列／runnable 连续存续、拒收／销毁／取消及派生序列；内部计数未作为 MCP 清理完成或运行后查询的放行条件。STOP-43／44 均不是完整停止、设备释放或 GUI／MCP 启停等价验收。

STOP-46 在三处 GUI 按钮调用的共同排队入口创建存续标记并关闭首次门禁，业务处理仍排队到 Worker；退出专用拒收在 LockState 修改前检查。Qt6／Qt5 Release、Qt6 ASan 各两个组件用例通过：排队按钮至真实发送的标记连续，拒收后锁定状态不变。它未增加 MCP 能力或完整停止完成条件，日常停止代次、所有生产者与 GUI 尾部仍待协调。

STOP-49 在 PC-W10 为三个 GUI 生命周期入口及六个 Worker／Hook 排队信号加入同操作共享标记，保留原槽与业务顺序。Qt6／Qt5 Release、Qt6 ASan 各 4 项通过：三对共享请求六次派发计数为 3/3/2/2/1/1，丢弃一个接收器仍为 3、全部丢弃后为 0，既有排队停止动作／按钮预期保留；12 个自有进程均退出 0、ASan 4 项无报告。这不是跨所有者完整栅栏或 GUI／MCP 等价性通过。source.read 门禁与 stop_completion=unobserved 不变，详见主计划及 STOP-49 记录。

STOP-50 为四个原生输入回调、发送包装／同步发送及 Interception 成功接收后至转发结束的区间增加独立栈作用域计数。三配置各 5 项通过：IDLE 回调内真实记账信号计数 1/1、返回后 0，DOWN／UP 记账保持；包装提交两次均被观察，NoOp 同步发送等待为 1、拒收／丢弃负例为 0，退出均归零。原生接收／转发与鼠标／低层 Hook 实际效果本轮只核对源码和编译，未冒充物理输入验证。嵌套作用域不等于线程数，仍不是停止完成条件；新增计数尚未开放任何 MCP 放行能力。

STOP-51 内部三所有者队列确认具有独立代次及取消；Interception 将确认延至本轮迭代退出，会话通知也持有原共享标记并关闭首次门禁。三配置各 5 项通过：延后 Hook 时其余端确认不放行、GUI 推进，旧代被忽略，取消后的晚到确认不完成旧作业，新一代完成一次；合成锁定／解锁计数 2→0，原停止发送／生命周期回归保持。确认本身没有准入、子队列、池或 GUI 清理语义，目前尚未接入产品停止完成或新增 MCP 能力。

STOP-52 修正共用连发清理函数：原始键已不在当前源表时，剩余循环定时器也必须销毁，不能只清空索引。Qt6 基线经真实 Worker 停止入口复现循环定时器未销毁、按压定时器已销毁；两套 Release／Qt6 ASan 各三个原表／异表／清空源表用例均通过，QPointer 确认实际销毁。无系统输出用例不是 GUI 切表／删行或物理连发基线；本修复不新增停止完成声明。

STOP-53 Worker 异步发送观察仅在活动请求时检查两类作用域和真实池排空，带代次及超时／替代／退出通知，不自行停止或删除任务。三配置各 4 项通过：正常等待和超时后新代均排空，替代后忽略旧代，三类非成功通知时任务／控制器仍完整；等待期间 GUI 心跳推进，退出后所有计数归零。它不封闭输入、不含前后所有者栅栏／GUI 尾部，Worker 阻塞时也不代替 GUI 总超时，未开放新的 MCP 完成／编辑能力。

STOP-54 将准入关闭、前后所有者确认、Worker 异步排空、末尾所有者与 GUI 尾部接入既有 GUI 停止入口；GUI 独立总超时仍锁定编辑和重启，继续观察而不重发停止动作，延后配置回切。GUI 状态增加 stopping；摘要并不声明 MCP 停止完成。2026-10-24 PC-W10 三配置各 8 项通过：NoOp 按钮启停／等待超时／退出，Worker 仍 STARTED 时关闭准入且无 Tab 的原始 A DOWN／UP 记账，以及四项相关回归。GUI 完成两例各发一次停止及 DOWN／UP，超时后同一作业完成并保留 timedOut；退出由原 main 清理，无 GUI 完成通知。初轮夹具漏填抬起序列引发启动崩溃，ASan 定位后仅修正测试派生字段与表格刷新，失败不计通过。未做正式 MCP 对照、真实输入／设备、配置回切或循环启停验证；source.read 与编辑授权仍不放行。详情见 STOP-20261024-54。

STOP-55 维护目标专用夹具验证连续两轮 GUI NoOp 启停、首轮超时后重启、正常／超时后的延后回切，并重跑正常停止，三配置共 15 项通过。根作业 1→4；晚到旧 GUI 尾部／drained 通知不提前放行，新轮不保留旧超时；在途发送期间实际源表和加载代次保持，排空后原加载器加载 McpReturn／ReturnTab。测试 friend 只在维护目标启用，不新增产品入口；构造回切条件不是实际前台匹配／正式 MCP 等价性证明。仍未解除任何读取／编辑门禁，见 STOP-20261024-55。

STOP-56 运行历史由不回绕活动修订推导；任务每次构造及非空同步／包装入口在处理前标记，避免“曾运行”后新活动无区别。两个普通组件 kit 各三项边界用例通过（含 init/cleanup 各 5 passed），三配置引擎各四项共 12 项通过，构造／同步／包装／执行修订实录均为 0/1/2/3/4/5/6/10，回切和超时后重启保持。忙期测试改用 GUI 所有者的加载信息／受保护表格，完成后才采实际源。新增互斥未做性能测量；修订不是完整业务版本或停止／写入许可。同步清理／序列控制同样会关闭原初始只读门禁，接口仍为 pristine_idle，见 STOP-20261024-56。

当前读取要求最近加载成功、GUI idle／Worker stopped，且 read_basis 为 pristine_idle 或与当前活动修订相符的 completed_cleanup。后者必须经过既有完整停止清理及必要配置回切；新启停／排队／发送活动失效，不凭 STOPPED 或零计数重开。复制与活动准入互斥，cleanup_generation 初始为 null、完成后为根代次字符串。GUI 入口为原开始／停止按钮及实际快捷键；MCP 仅查询，不代替 GUI 启停。实际副作用只生成快照，正式测试核对源字段／dirty／INI 不变、运行中拒绝且不停止、再次清理旧引用失效。STOPPING／超时的既有 NoOp 证据按原版本保留，本轮未新跑其正式 MCP 路径；Qt5／Win11 运行后源读取、英日源 GUI、大结果／性能、编辑／保存仍待对应验收，不将只读引用升级为稳定编辑授权。

### 普通用户目标选择：TARGET-DESIGN-47（待实现／待验证）

完整设计与 TARGET-01～07 待验场景只在[唯一主计划](qkeymapper_mcp_automation_plan_codex.md)维护。原设计提交 1c3dc6d746409d479d3952983bf4c94659094874，DESIGN-58 本轮补整窗黄色闪烁框，均未实现／未验证。已有显式 discovery-file／可信 EXE、进程／管道身份核验、认证连接及私有存储独占租约；同一 EXE 路径、同一 Windows 会话目前只允许一个实例启用 MCP。管理窗口的可复制连接路径不等于已交付候选选择／导入引导，开发测试助手也不能作为普通用户功能。

最小待补能力为有界候选及目标摘要、已认证且具有独立显示权限的受限窗口显示、只观测显示状态、客户端／MCP 会话绑定确认与主动切换。候选来自已配置／显式导入连接及当前用户默认私有发现根；不自动信任发现文件自报路径，不以标题／前台／顺序选目标。业务摘要需 Read；显示不自动复用 Read，已有配对保留、缺权时 GUI 明确增授。普通连续操作不重复激活，确认输入时只重核实例身份，不要求仍在前台。

| 新增操作 | 入口／允许状态及共用守卫 | 副作用／存续及验收 |
|---|---|---|
| TARGET-HIGHLIGHT／M1，**PC-W11 已实现并完成组件＋前序单屏 Default 选验（2026-12-07，待 r1 复审）** | 已认证且独立显示授权（`Read \| ShowWindows`）的待绑定展示，复用 `showQKeyMapperWindowToTop`；遵循原 GUI 显示限制，不为画框停止映射；共用 `resolveEffectiveTargetWindow()` 自动跟随主窗与所属模态窗，提示窗 HWND 已从 `observeWindowInternal()` 前台判据中排除 | 整窗含标题栏，`TargetPromptFrame` 透明提示窗经 `SetWindowPos` 严格守层不误升置顶、点击穿透、不抢焦、不进任务栏；`#FFD400`、4 逻辑像素、500ms 亮灭重绘，仅最大化按 `rcWork` 裁边（普通窗跨屏保留完整外框），最小化／销毁 owner 安全摘除无残留；不修改映射、dirty 或 INI。保留 `ea0ae4f5` 深色单屏 `Default` 5 项具名检查原件＋`a6ddd697` 双 Qt 组件回归（实鼠标拖动、最大化／动态模态／置顶邻窗实屏、跨屏混合 DPI、`9E60188B` 复验及 Win10 实屏待验） |

展示记录按实例／会话／代次绑定，每实例同时仅一条待确认记录，其他会话不得覆盖或清除；五分钟到期及确认／否认／取消、断线、撤权、关闭／退出清理，旧回调不清新提示。提示框状态／失败原因与实际前台观测分别报告，提示窗 HWND 不充当前台证明。完整规则以唯一主计划为准；出现黄色框不授予绑定或业务权限，不启动窗口捕获。

新目标确认成功后才替换原会话绑定，失败／取消保留原绑定并报告其有效性；旧引用／预览和已接受任务始终归原实例，不迁移或自动重发。上述目标选择能力、Default前台／托盘核验及多实例业务隔离仍未实现或未验证，不列入当前12工具的支持范围；免Python交付归M3-B。STOP-46及此前记录仅按原范围保留。

### 保存准备C1-B2-TABLE（完成本局部切片）

GUI Save复用私有97项有序Qt载荷，原表达式／顺序及前后业务处理保持；完整保存仍未接MCP。双Qt各52项旧基线／60项提取后保存冷读，四对252键／类型和值／INI字节一致，源／派生键／锁／dirty／加载及磁盘只读检查通过。共通附着／脱离、多Tab及空Tab、序列备注和样式覆盖见[map67c1_validation.md](map67c1_validation.md)。无图片时像素选择清空属于原加载规范化；剩余保存范围、其他草稿、修订及失败语义仍待C1-B2-PROFILE／C1-C，不作为新产品能力完成。

### 开发测试公共接入：CACHE72

缓存技能新增登记原生Start／拥有关系Close／固定Gui，正式产品／源查询／输入run和SDK高权限夹具已接公共入口；新目标／case由独立授权绑定精确定义，不新增MCP产品能力。PC-W10普通87、公共助手及维护18、技能结构、新维护25／SDK12、最终整套run26及实际缩短清理／硬到期通过；覆盖及失败证据见[cache72_validation.md](cache72_validation.md)。其他系统、长时、Default输入／性能及产品完整保存闭环不因此算通过。

### 跨机 Python 开发基线：M0.3c

ENV-38 保留为 PC-W10 的版本／漂移检查历史。ENV-39 已在 PC-W11 核实 CPython 3.11.9 x64 安装文件身份、31 项 wheel SHA256 锁和独立 venv 实际哈希重装，环境检查／pip check、6 环境用例及选定协议／SDK／两套产品接续通过；CACHE-40 的同 EXE／同 INI 无缓存与缓存 11 分项、状态及目录业务字段相等。ENV-48 完成 PC-W10 新锁下载／哈希重装、环境检查／pip check、6 环境／15 协议用例、Qt6 原生 IPC 88 项及普通正式 SDK 12 项；未复验最新产品源路径。它们是开发验证基础，不是新的 MCP 业务能力，不补全 UAC 交互、High 截图、真实输入或稳定源行身份。后续换机仍须核对当前锁及本机实际安装；打包工具锁／交付仍待 M3-B。

## 内部通信基础（M1.1a／b／c）

以下为内部组件及通信历史检查，不代表完整用户业务能力；表内未接／未验项以对应历史版本为准。默认关闭的管理窗口和正式 SDK 已接，旧 transport_only 范围保留；当前新增三项 Read 能力及其证明边界见上文。历史结果见 `IPC-20261022-07` 至 `31`，后续状态／目录／加载／源快照分别记录。

| ID | 实现及源码 | 已证明范围 | 未证明范围 |
|---|---|---|---|
| INF-FRAME | [qkm_ipc_frame.cpp](../../QKeyMapper/automation/qkm_ipc_frame.cpp)：大端长度、分段读取、有界 UTF-8 JSON 对象、深度与失败终止 | Qt6.8.3／Qt5.15.2 指定边界用例通过；实际往返保留中文／日文／emoji、转义 NUL，错误不回显旧消息，超限头不分配大载荷 | 首包 schema／版本、读缓存和慢连接见 INF-LISTENER；认证后读写限额、鉴权、速率和业务原子提交由后续层实现 |
| INF-IDENTITY | [qkm_local_identity.cpp](../../QKeyMapper/automation/qkm_local_identity.cpp)：进程创建时间、主 Token SID／登录／会话及实际管道对端身份 | 两套 Qt 下同机独立进程双方查询通过；IPC-22 验证 High／Medium 系统 UAC 互指登录，保留进程／请求原 AuthenticationId 严格检查；不采信自报 PID | 请求上下文组件见 INF-REQUEST-CONTEXT；完整集成／异常恢复、真正异用户／会话、管理员产品与普通桥接、配对／授权及撤销尚未验收；主 Token 快照不等于完整授权 |
| INF-LISTENER | [qkm_local_listener.cpp](../../QKeyMapper/automation/qkm_local_listener.cpp)：默认关闭的原生单实例管道、Qt 接管与清理、严格首包、绝对期限及请求 Token 门禁 | PC-W10 两套 Qt 普通配置各 59 通过；Qt6 故障配置 64 通过；匿名请求不得进入握手入口，在途检查全 listener 限一项，挂起检查超时／恢复失败关闭端点，旧结果不放行重启实例；见 IPC-20261022-11／13 | listener 单独不授权；产品管理窗口、控制器和 SDK 已接入，只读摘要见 STATE-34；本行组件结果不等于业务能力或 GUI 等价性 |
| INF-REQUEST-CONTEXT | [qkm_local_identity.cpp](../../QKeyMapper/automation/qkm_local_identity.cpp)：独立原生线程检查已读管道请求 Token，退出后回所属 Qt 线程报告 | 普通／匿名 SQOS、进程／会话绑定、析构回收通过；已接 listener；专用配置故障注入证明恢复失败、长期挂起及关闭交错不会认证或累积替代线程；见 IPC-20261022-12／13 | 故障注入不等于真实 OS API 故障；真正异用户／会话、管理员产品／普通桥接及完整鉴权尚未验收；不能当作业务权限 |
| INF-AUTH-PROOF | [qkm_auth_proof.cpp](../../QKeyMapper/automation/qkm_auth_proof.cpp)：系统随机、固定格式双向 HMAC-SHA256 和一次性挑战 | 三个方向／用途的固定输入及 MAC 与独立 Python 结果一致；绑定字段逐项变化、版本／类型／长度、32 个错误字节位置、反射／重放／旧 nonce／取消及随机源失败通过；见 IPC-20261022-14 | 已在 INF-SESSION／SDK 接握手及 GUI 授权；本行仅证明组件语义，不单独作为认证或业务权限证据；未测侧信道时序 |
| INF-PAIR-STORE | [qkm_pair_store.cpp](../../QKeyMapper/automation/qkm_pair_store.cpp)：类型化权限／凭据、机器与应用绑定、当前用户 DPAPI、私有 ACL、原子保存 | PC-W10 非提权运行，普通 Qt6／Qt5 各 71、故障 Qt6 77 通过；独立进程读取、错误上下文／损坏／非法权限拒绝、只读失败保留原文件、私有目录与硬链接拒绝，见 IPC-20261022-15 | 已接内部控制器与管理窗口；IPC-22 已证明 High 维护服务写盘、普通桥接配对／重连；真实异用户／跨机器及完整产品未测，不能算业务授权或完整安全边界；默认执行沙箱不具备可用 DPAPI 环境，运行测试使用获准非提权沙箱外上下文 |
| INF-SESSION | [qkm_session_server.cpp](../../QKeyMapper/automation/qkm_session_server.cpp)：连接代次、GUI 权威批准入口、证明及保存后 ready、最小权限、代次更新／撤销、分阶段限额 | IPC-22／31 原范围；STATE-34 相关会话两套各三组；CAT-36 未变会话代码复用，正式产品两套各十分项 | 只读状态／目录选定范围见上；不能把通信结果当作写操作业务等价性，异用户／Win11、写权限和实际效果待对应场景 |
| INF-GUI | [ControlDialog](../../QKeyMapper/automation/qkm_control_dialog.cpp)、[通用高级设置](../../QKeyMapper/qgeneraladvanceddialog.cpp)、[托盘入口](../../QKeyMapper/qkeymapper.cpp)：本次运行启用、只读默认、实际程序／PID、权限批准、拒绝／撤销、窗口关闭与 Escape | IPC-23 修正后两套 GUI 各 18；IPC-31 两套真正产品六分项完整通过，含默认关闭、只读批准／RPC、重连、撤销及冷启动拒绝旧 key | 实际托盘／High 静态截图未验，普通 PrintWindow 失败；三语言同源静态图复用 IPC-21。固定助手 Qt5 选择模式兼容仅属测试工具，无业务等价性结论 |
| INF-DISCOVERY | [实例发现](../../QKeyMapper/automation/qkm_instance_discovery.cpp)、[共享私有存储](../../QKeyMapper/automation/qkm_private_storage.cpp)、[会话启停](../../QKeyMapper/automation/qkm_session_server.cpp)：私有原子 JSON、活跃文件租约、真实进程／登录／预期 EXE、按句柄清理 | IPC-19 组件与 IPC-27 两套 SDK 原结果；IPC-31 两套正式管理员产品默认绑定／发现、关闭清理及冷启动重新启用通过 | 只是连接提示，实际管道身份／新证明仍必需；实际异用户及 Win11 未测，不算业务能力 |
| INF-SDK | [桥接入口](../../mcp_bridge/src/qkeymapper_mcp/__main__.py)、[连接与证明](../../mcp_bridge/src/qkeymapper_mcp/bridge.py)、[Windows I/O](../../mcp_bridge/src/qkeymapper_mcp/windows.py)、[客户端凭据](../../mcp_bridge/src/qkeymapper_mcp/credentials.py) | 官方 mcp 2.3.0；CAT-36 七工具严格参数、15 单测，两套正式 SDK 各 12、产品各 10；High 维护／60 秒范围仍仅复用 IPC-22 | 映射行／写入／启停等未接。历史一次维护退出原因未知，保留 IPC-31 失败索引；打包、异用户、Win11、性能及写操作等价性未验 |
| INF-OFFLINE | [共享私有存储](../../QKeyMapper/automation/qkm_private_storage.cpp)、[会话](../../QKeyMapper/automation/qkm_session_server.cpp)、[窗口](../../QKeyMapper/automation/qkm_control_dialog.cpp)：关闭接口查看／撤销，原生目录及 control.lock 租约 | IPC-21 占用拒绝／只读／损坏／冷启动及 ASan 原范围；IPC-22 High 维护离线撤销，IPC-30 实际产品离线撤销持久化观察，IPC-31 两套产品默认关闭／零配对／冷启动旧 key 拒绝通过 | 不承诺无租约旧原型兼容；实际异用户／Win11 未测，无业务等价性结论 |

## 初始模块索引

下表是模块范围导航。最新实现和等价性见主计划及本表的已注明切片，其余逐项契约仍待核对。拟定用例 ID 是后续测试目标，不表示已存在测试脚本。

| ID | 能力范围 | GUI／源码导航 | 共用链路与有效状态重点 | 阶段／拟定用例 |
|---|---|---|---|---|
| CAP-001 | 能力、实例、运行状态、目录／源快照及帮助 | [主窗口头文件](../../QKeyMapper/qkeymapper.h)、[主程序入口](../../QKeyMapper/main.cpp)、[帮助模块](../../QKeyMapper/automation/qkm_mapping_help.cpp) | 摘要／目录／加载见 STATE-34／CAT-36／LOAD-37／41；初始静止源表／行见 SOURCE-42；`HELP-66`＋`HELP-SYNC-289`＋`M3-B-CLOSEOUT-291` 已由正式版 `QKeyMapper.exe` (`9B5FA2A1`) 私有桌面实机冷读回验证 `194` 标准 / `185` 演示能力、全部 7 主题（`1/1/6/6/4/233/244`）及 `DEC-07`/`DEC-08` 首版 GUI-only 边界声明 | M1／API-STATUS-001（PC-W11 实机已验；Win10 复验待 PC-W10） |
| MAP-001 | 普通映射新增／修改／删除 | [qkeymapper.cpp](../../QKeyMapper/qkeymapper.cpp)，`on_addmapdataButton_clicked()`；[映射项窗口](../../QKeyMapper/qitemsetupdialog.cpp) | 校验、数据来源、派生字段、冲突、刷新和 dirty。ROW-NOTE-182 选验当前可见源行单行备注、原字符保存及独立冷读 | M1／EQ-MAP-001 |
| MAP-002 | 连发、锁定、长按／双击、时机、发送方式、抬起键 | [映射项窗口](../../QKeyMapper/qitemsetupdialog.cpp)、[映射引擎](../../QKeyMapper/qkeymapper_worker.cpp) | 所有参数与相互限制、实际有效数据、Worker 消费值、释放与保存 | M2-A／EQ-ITEM-001 |
| MAP-003 | 映射码、浮动按钮样式码 | [qkeymapper.cpp](../../QKeyMapper/qkeymapper.cpp)，`applyMappingCodeToSourceRow()` | 解析不等于完整业务提交；运行状态、禁用保留、冲突及忽略字段 | M2-A／EQ-CODE-001 |
| MAP-004 | 表格选择、分类／筛选、复制／移动／排序 | [qkeymapper.cpp](../../QKeyMapper/qkeymapper.cpp) | ROW-ORDER-162～167 接未筛选普通表单行与连续行的菜单排序及保存；拖拽、分类和复制待分片 | M2-A／EQ-TABLE-001 |
| MAP-005 | Tab、共通映射、属性及 Tab 快捷键 | [Tab 设定](../../QKeyMapper/qtablesetupdialog.cpp)、[qkeymapper.cpp](../../QKeyMapper/qkeymapper.cpp) | 168～181 选验改名、新建、复制、删除、清空、重排、共通继承、折叠、总开关、显式选择、快捷键、通知三态及颜色。全设计与实际验证范围见主计划。其他 Tab 属性和生命周期侧效应待验 | M2-A／EQ-COMMON-001 |
| MAC-001 | 普通宏、通用宏、分类、重命名／覆盖及导入导出 | [宏列表](../../QKeyMapper/qmacrolistdialog.cpp) | 实际有序宏表、引用解析、范围、依赖与覆盖选择；逐动作盘点 | M2-A／EQ-MACRO-001 |
| CFG-001 | 保存、另存、加载及配置切换 | [qkeymapper.cpp](../../QKeyMapper/qkeymapper.cpp)，`saveKeyMapSetting()`／`loadKeyMapSetting()` | 草稿、同名覆盖、加载副作用、sync／status、冷启动及失败保护 | M1／EQ-SAVE-001 |
| CFG-002 | 配置／单表导入导出、备份及恢复 | [qkeymapper.cpp](../../QKeyMapper/qkeymapper.cpp)、[Tab 设定](../../QKeyMapper/qtablesetupdialog.cpp) | 内存与磁盘来源、全局组范围、覆盖、校验和已有草稿 | M2-A／EQ-TRANSFER-001 |
| WIN-001 | 窗口条件、进程信息、自动匹配与回退 | [qkeymapper.cpp](../../QKeyMapper/qkeymapper.cpp) | 实际匹配条件、前台目标、定时器／事件、加载或切换影响 | M2-B／EQ-MATCH-001 |
| WIN-002 | 忽略窗口规则、恢复默认及正则条件 | [忽略规则窗口](../../QKeyMapper/qignorewindowinfolistdialog.cpp) | 条件、禁用与全局范围、匹配缓存和保存；入口待逐项核对 | M2-B／EQ-IGNORE-001 |
| SET-001 | 语言 | [qkeymapper.cpp](../../QKeyMapper/qkeymapper.cpp)，`on_languageComboBox_currentIndexChanged()` | `SET-GENERAL-UI-269 [Gemini]` 已接入 `general.set_ui_preferences`（`language` `0..2`）与 `get_state.general_ui_preferences`；Qt6 `82C7A474`/Sidecar `DEC4B419`/双 Qt 组件 `A3772351`/`923B02E4`、私有桌面 `run6`（禁用 FakerInput 连接，验证中文→英文→中文联动刷新 Common Tab 名与内置忽略规则翻译、冷启及双 Qt INI 读回 `53F167DC`/`CFC14A11` `changed_other_keys=2`）通过，待 Codex 复核 | M2-B／EQ-LANGUAGE-001 |
| SET-002 | 主题及显示相关设置 | [qkeymapper.cpp](../../QKeyMapper/qkeymapper.cpp)，`on_themeComboBox_currentIndexChanged()` | `SET-GENERAL-UI-269 [Gemini]` 已覆盖 `theme`（`0..2`）及 `notification_position`（`0..6`）、`show_process_list`（见下）；实屏主题视觉观感与开启 FakerInput 待验，待 Codex 复核 | M2-B／EQ-THEME-001 |
| SET-003 | 实时缩放及启动缩放 | [qkeymapper.cpp](../../QKeyMapper/qkeymapper.cpp)，`initScaleMenu()`／`onScaleComboBoxActivated()` | `activated` 与索引变化区别；实际目标比例、补偿、布局、dirty、重载 | M2-B／EQ-SCALE-001 |
| SET-004 | 启动、托盘、窗口尺寸／位置及通用高级 | [通用高级窗口](../../QKeyMapper/qgeneraladvanceddialog.cpp)、[qkeymapper.cpp](../../QKeyMapper/qkeymapper.cpp) | 运行值、即时／保存／重启时机、系统启动项副作用；`SET-GENERAL-UI-269 [Gemini]` 已补齐 `startup_minimized`（布尔，`StartupMinimized`）、`update_site`（`0..1`）、`window_switch_key`（经 `analyzeHotKeyLineEditText()` 规范化与校验），`closeToSystemTray`/`startupAutoMonitoring`/`autoStartup` 等仍待 | M2-B／EQ-GENERAL-001 |
| SET-005 | 开始／停止快捷键、系统筛选键及映射高级 | [qkeymapper.cpp](../../QKeyMapper/qkeymapper.cpp)、[映射高级](../../QKeyMapper/qmappingadvanceddialog.cpp) | 停止入口、系统筛选键会话恢复、驱动筛选的区别；**B3（`SystemFilterKey` 四项计时自恢复）已正式定案选 C（2026-12-08）**：现行双标志恢复（`FKF_FILTERKEYSON`/`FKF_CLICKON`，见 `qkeymapper.cpp:5768`/`5876` 与 `.agents/context/lessons/winapi-filterkeys-session-management.md`）早于首版 MCP 且 `qkm_start_mapping` 已拒绝启用系统筛选键的配置，不阻塞首版 MCP，列为后续产品主线独立 PR（单独恢复路径＋写后指纹校验＋仅撤销本程序改动＋尊重用户手动修改，验证另行单独授权非零计时基线） | M2-B／EQ-FILTER-001（配置读写已验；B3 选 C 归后续主线独立 PR） |
| UI-001 | 浮动按钮、样式及同步组 | [浮动按钮设定](../../QKeyMapper/qfloatingbuttonsetupdialog.cpp)、[qkeymapper.cpp](../../QKeyMapper/qkeymapper.cpp) | 应用／恢复、三态外观、派生布局、组状态及保存 | M2-B／EQ-FBUTTON-001；`UI-FLOAT-267`＋`UI-FLOAT-SYNC-268 [Gemini]` 已选验全部设置与联动子项（视觉绘制、实际拖动与 Win10 待验） |
| UI-002 | 悬浮窗口、Tab 图片及虚拟按钮面板 | [悬浮窗口](../../QKeyMapper/qfloatingwindowsetupdialog.cpp)、[面板设定](../../QKeyMapper/qvbuttonpanelsetupdialog.cpp)、[Tab 设定](../../QKeyMapper/qtablesetupdialog.cpp) | 显示对象、位置／参考点、鼠标穿透、刷新及配置；拆为独立能力 | M2-B／EQ-PANEL-001；`UI-PANEL-261` 已选验虚拟按钮面板，`UI-FWINDOW-264` 已选验 Tab 悬浮窗口设定，`UI-TAB-IMAGE-266` 已选验 Tab 自定义图片设定（3/3） |
| UI-003 | 准星、通知／自定义通知及托盘图标 | [准星](../../QKeyMapper/qcrosshairsetupdialog.cpp)、[通知](../../QKeyMapper/qnotificationsetupdialog.cpp)、[托盘图标](../../QKeyMapper/qtrayiconselectdialog.cpp) | 编辑值与实际叠加／提示／托盘行为、文件依赖及生效时机 | M2-B／EQ-OVERLAY-001；`UI-NOTIFY-262` 已选验通知样式、`UI-TRAY-263` 已选验托盘图标、`UI-CROSSHAIR-265` 已选验准星设定（3/3） |
| UI-004 | 页面、编辑窗、最小化／显示及必要窗口操作 | [qkeymapper.cpp](../../QKeyMapper/qkeymapper.cpp)、各相关对话框 | 与常规 GUI 相同限制；实际显示、焦点影响及未提交编辑内容 | M2-B／EQ-UISESSION-001 |
| INPUT-001 | 原始键／宏录制、序列编辑及坐标采集 | [录制](../../QKeyMapper/qkeymapper.cpp)、[序列编辑](../../QKeyMapper/qmappingsequenceedit.cpp)、[坐标采集](../../QKeyMapper/qpointpickerdialog.cpp) | **首版边界定案（`DEC-07`）**：MCP 的声明式等价严格限于现有接口支持的持久化配置结果（`mapping.add`/`update`/`apply_mapping_code`、`macro.upsert`/`import`、坐标参数化设置与 `window_geometry` 等）；物理按键录制（`QKeyRecord`）、交互式序列编辑与撤销／重做弹窗（`QMappingSequenceEdit`）及全屏屏幕取点（`QPointPickerDialog`）首版保留为 GUI-only，并在 `qkm_get_help(topic="workflows_and_targets")` 明示 | 首版 GUI-only 定案（`DEC-07`；MCP 声明式覆盖现有支持持久化结果的接口） |
| RUN-001 | 开始、停止、切表、任务释放及等待 | [qkeymapper.cpp](../../QKeyMapper/qkeymapper.cpp)，`handleManualMappingSwitchRequest()`／`setKeyUnHook()`；[Worker](../../QKeyMapper/qkeymapper_worker.cpp) | 切换与明确命令区别、停止发送动作、GUI 与 Worker 完成、释放任务；**`M3-B-PCW11-EXTRA-292` Stage 5**（`Default` 桌面、`scopes=7`、`qkm_start_mapping`）实机验讫物理 `F8->A`（`2/2`）、物理 `Mouse-M->M`（`2/2`）、`VButton{TestBtn}->SendText(VB_OK)`×2、按住物理 `F9` 连发 `B` 中途 `qkm_stop_mapping`（`downs=3/ups=3`、`late_b_downs_after_quiescent=0`、`b_stuck_down=false`）及 `after_stop_operation_id` 链式 `G->H` 写入，另附 v1 负例证实 GUI 启动源拒返 `unsupported_capability` | M1／EQ-RUN-001（PC-W11 物理键鼠／`VButton`／按住停止与链式写入已实机验讫） |
| DEV-001 | Interception、多键鼠、设备选择／禁用、驱动筛选 | [设备列表](../../QKeyMapper/qinputdevicelistwindow.cpp)、[Interception](../../QKeyMapper/interception_worker.cpp)、[设备只读观测](../../QKeyMapper/automation/qkm_device_observation.h) | **首版边界定案（`DEC-08`）**：`DEV-OBS-290` 交付纯只读观测 `qkm_query({"entity":"devices"}).interception`（已由 `M3-B-CLOSEOUT-291` 在 PC-W11 正式版 `QKeyMapper.exe` `9B5FA2A1` 实机验证 `driver_state=available`/`context_loaded=true`、6 键＋6 鼠白名单脱敏零泄露，演示模式跳过探测）；**`M3-B-PCW11-EXTRA-292` Stage 4**（`Default` 桌面双真实物理键盘 KB1 `id=3`/`@2`、KB2 `id=5`/`@4`，`keyboard_slot_count=7`）已实机验讫 `4a` `K@4 -> Z` 按设备隔离（脚本 `60.0s` 轮询观察）、`4b` 脚本限时观察（`20.0s` 轮询条件，调用 GUI `StopMapping` 前采样 `elapsed_seconds=15.05`）下运行时 `Block-Keyboard@4`（`s_BlockKeyboardMask`）零泄漏阻断 KB2 且 KB1 正常透传、`4c` 退出后引导窗收到双键人工恢复确认 `H`（注：未覆核 `QInputDeviceListWindow` `DisabledKeyboardList` 勾选框，未验证 IPC／停止迟滞下的硬性释放边界）。运行态启用 Interception／单设备禁用开关保留为 GUI-only，并在 `qkm_get_help(topic="diagnostics_and_ibinput")` 明示 | M3-A／EQ-INTERCEPTION-001（只读观测＋双物理键盘映射／`Block-Keyboard@4` 已实机验讫；`DisabledKeyboardList` 勾选框未测；运行态开关首版 GUI-only `DEC-08`） |
| DEV-002 | FakerInput、ViGEm、虚拟手柄及发送后端 | [qkeymapper.cpp](../../QKeyMapper/qkeymapper.cpp)、[Worker](../../QKeyMapper/qkeymapper_worker.cpp)、[设备只读观测](../../QKeyMapper/automation/qkm_device_observation.h) | **首版边界定案（`DEC-08`）**：`DEV-OBS-290`＋`M3-B-CLOSEOUT-291`＋**`M3-B-PCW11-EXTRA-292`** 已在 PC-W11 正式版 `QKeyMapper.exe` `9B5FA2A1` 实机验证：① 冷读回 `ViGEmBus`/`FakerInput` 连接态（`driver_installed=true`/`connect_state=connected`）；② **B2 私有桌面 GUI ViGEm 目标热插拔清理**（`0→1→0`）；③ **B1 `Default` 桌面原生 GUI 启停实机回归（`SendInput` 受控触发，非物理键鼠）**：4 项配置为 `FakerInput`（`send_method=2`）键输出用例＋1 项走 `sendText()` `WM_CHAR`/Unicode `SendInput` 路径的独立 `SendText(B1_OK)` 输出通过，末端脚本断言失败但 `b1_run.log` L52 与 `runs/b1_summary.json` 证实停机与 INI 还原；④ **Stage 3 `Mouse2vJoy` 数值闭环**（`Default` 桌面真实物理鼠标驱动 `X360` XInput slot `0` `[]→[0]→[]`，正常极性 `LX -9288..+9288`/`LY -20712..+20712`、`invert_x=true` `dx=+25px→LX=-24129`、均回中 `[0,0]`）；⑤ **Stage 5 真实物理键鼠与 `VButton` 触发**（见 `RUN-001`）。运行态 ViGEm 热插拔与 `FakerInput` 映射启动（`qkm_start_mapping` 显式拒接）首版保留为 GUI-only；`Mouse2vJoy` 真实游戏手感留归 PC-W10／日常 | M3-A／EQ-VDEVICE-001（只读观测＋B1/B2＋`Mouse2vJoy` 数值闭环已实机验讫；运行态开关首版 GUI-only `DEC-08`，实游手感留归 PC-W10） |
| DEV-003 | 物理手柄、陀螺仪、触摸板及直连参数 | [陀螺仪选项](../../QKeyMapper/qgyro2mouseoptiondialog.cpp)、[Worker](../../QKeyMapper/qkeymapper_worker.cpp)、[设备只读观测](../../QKeyMapper/automation/qkm_device_observation.h) | 来源、玩家、方向、阈值、有效参数与实际设备能力；`DEV-OBS-290`＋`M3-B-CLOSEOUT-291` 已在 PC-W11 正式版 `QKeyMapper.exe` `9B5FA2A1` 实机验证无外设冷启与 B2 虚拟手柄黑名单识别（`classification_scope="known_vigem_blacklist_only"`、`has_name=true`/`has_serial=false` 零原始标签）；实体手柄实机读回与陀螺仪输入反馈仍待 | M3-A／EQ-GAMEPAD-001（只读观测与黑名单实机已验；实体外设与运行输入待验） |
| GAME-001 | 极限竞速遥测及自动映射 | [qkeymapper.cpp](../../QKeyMapper/qkeymapper.cpp)、[Worker](../../QKeyMapper/qkeymapper_worker.cpp) | 地址／端口、阈值、映射内参数与页面参数、遥测前提和实际目标输出 | M3-A／EQ-FORZA-001 |
| SYS-001 | 启动项、更新、驱动安装／卸载及其他系统动作 | [qkeymapper.cpp](../../QKeyMapper/qkeymapper.cpp)、[更新模块](../../QKeyMapper/QSimpleUpdater/src/QSimpleUpdater.cpp) | **首版边界定案（`DEC-08`）**：涉及系统持久化、外部联网或内核驱动变更的动作（`schtasks` 开机自启、在线更新检查、驱动安装／卸载）首版明确保持 GUI-only，不开放 MCP 写入口，并在 `qkm_get_help(topic="diagnostics_and_ibinput")` `gui_only_actions` 明示 | 首版 GUI-only 定案（`DEC-08`） |
| OBS-001 | 操作完成、运行观测、崩溃／卡死证据与 IbInput 主动探测 | [现有诊断](../../QKeyMapper/diagnostics/README.md)、[诊断事件模块](../../QKeyMapper/automation/qkm_diagnostic_events.h)、[IbInput 客户端](../../QKeyMapper/qkm_ibinput_client.cpp) | 按需 256 槽位事件缓冲（`diagnostic_events`，经 `MappingChangeStore` 集中回调覆盖 `mapping.add`/`mapping.delete` 等变更与 `observeStop` 停止超时／完成 `operation_id`＋三元组 `permission_epoch` 归属隔离，只读重放不重复记）、无锁外部监视器心跳与全句柄绑定落盘扫描（`diagnostics`，`FILE_LIST_DIRECTORY` 禁删除共享锁、`NtCreateFile` 相对打开 `log/` 与 `.txt`、`NtQueryDirectoryFile` 句柄直枚举、64/128 位对象 ID／非重解析点／终路径多阶段复验，已补验静态与动态在位重解析突变及 `.txt` 换位拒返，无绝对路径）、四分支 `qkm_query` Schema、`probeActive()` 专用状态字段、受限 `qkm_probe_ibinput`（默认 `connection_check`、`probe_send` 仅允许显式确认单次固定 `(0,0)`、`reception_verified=false`、历史运行代次后可恢复探测、Worker 单调截止＋Sidecar `15s` 时限、复用既有三语取消文案）；修复前批次 A `normal` 与批次 B 初次 `missing-import` 均退 `13`，`850583e2` 仅调整测试文件 `diagnostics_test.cpp`（未改产品 `crash_client.cpp`/`crash_reporter.cpp`）后 `diagnostics_runtime_v2.log` 证明 `diagnostics/run_checks.ps1 -Runtime` 12/12 全通（含 1 次 `missing-import`）；**`M3-B-PCW11-EXTRA-292` Stage 2**（私有桌面、`QkmSymlinkFixture.exe` `701813E2` 创建 4 个 `IO_REPARSE_TAG_SYMLINK 0xA000000C` 文件级符号链接）已实机验讫 `diagnostics_scan`、`tray_icons_catalog_scan` 及 `general.set_tray_icons`/`configuration.set_custom_icon`/`tab.set_custom_image` **5/5** 正对照通过、文件 symlink 拒返；真实产品崩溃触发与 10s 真机阻塞待另行覆盖 | M1／M3-A／OBS-001（`OBS-IBINPUT-288` Codex r2 `PASS` @ `0348f431`；`diagnostics -Runtime` 12/12 @ `850583e2`；提权文件级 symlink 5/5 已实机验讫） |

盘点参考：[产品手册](../../readme/QKeyMapper使用手册.html)、[手册功能覆盖表](../../readme/manual/coverage.md)、[主窗口 UI](../../QKeyMapper/qkeymapper.ui)、[常量](../../QKeyMapper/qkeymapper_constants.h)。手册旧验证及截图不是本任务当前运行证据。

## 逐能力验收记录格式

M0.2 按稳定能力 ID 扩充以下信息，不重复主计划的任务进度：

| 字段 | 要求 |
|---|---|
| GUI 操作与参数 | 鼠标／键盘／菜单入口；作用域、前置配置、字段类型、单位、约束和默认值 |
| 现有处理链路 | 确认实际调用者、校验、依赖、联动及返回处理，不凭函数名假定安全 |
| 共用操作 | 现有可复用函数，或最小必要提取；明确业务提交与界面回显边界 |
| 允许状态与拒绝保护 | 各 GUI 入口的实际允许状态、相关停止清理条件及共用业务校验；覆盖预览后状态变化和批量拒绝，不能只依赖控件禁用，拒绝不产生部分修改 |
| 有效状态及副作用 | 主数据、派生字段、缓存、Worker／系统接收值、异步完成条件及通知；必要处理不漏执行、不重复执行 |
| 生效及持久化 | 当前内存／即时持久化／保存／下一次开始／重启及取消、失败、恢复规则 |
| 风险与授权 | 停止要求、依赖、实际停止快捷键、外部或系统副作用、恢复边界 |
| 独立用例 | GUI 基线、正式 MCP 路径、相同期望；实际数据、状态、保存恢复和最终效果断言 |
| 分系统结果 | Win10 与 Win11、Qt／构建／源码、通过／失败／未执行、验证记录 ID及必要证据 |

本节静态盘点不声明下表编辑／设置操作已经接入；当前已验只读范围见上文。下列结论用于决定提取位置及验收要求，不替代运行证据；未追踪的参数、持久化分支及动态入口仍须补齐。

## M0.2 已核对的关键业务链路

本节 ID 在实现时保留。源码位置以函数名定位，括号行号仅用于 `d49a9f57` 导航。拟定测试 ID 的 GUI 与 MCP 驱动分别使用 `-G`／`-M` 后缀；目前均未建立运行结果。

| ID／阶段 | GUI 入口与已确认链路 | 有效状态、持久化与风险 | 最小共用操作及独立验收要求 |
|---|---|---|---|
| MAP-ADD／M1 | 主窗口添加按钮 `on_addmapdataButton_clicked`（39033）读取录入键／列表、设备及按压选项；`validateOriginalKeyString`、`validateMappingKeyString`；互斥／共通冲突；`createDefaultKeyMappingData` → `insertNewMappingData` | 新项初始化完整 `MAP_KEYDATA`，同原始键可能自动禁用；新增共通项可禁用其他 Tab 的行。插入位置受 Shift、选区和全局插入模式影响；刷新相关 Tab 并 dirty | 将已采集的明确原始键、映射键、源 Tab、插入位置及冲突选择送入同一提交操作；GUI 保留采集逻辑。不得调用按钮槽后依赖物理修饰键。`EQ-MAP-ADD` 比较默认字段、禁用／联动、源表、位置、草稿、保存恢复及 A→B 按下／释放 |
| MAP-EDIT／M1 | 映射项窗口更新按钮／各字段更新进入 `updateMappingInfoByOrder`（3174）；按焦点／明确顺序正规化并校验三种键串；`updateAllMappingInfoFinally`（3468）最终写入 | 原始键冲突可能取消或禁用其他行；主／抬起键更新同时维护 `Pure_MappingKeys*`、序列拆分及备注对齐；空抬起键回退主映射；刷新相关表和编辑窗并 dirty。代码含对当前全局 `KeyMappingDataList` 的依赖 | 提取接受源表、源行、明确字段与验证顺序的提交操作，保留未指定字段和备注对齐；移除操作目标对当前 UI 的隐含依赖。`EQ-MAP-EDIT` 覆盖非当前源表、同时改原始／映射键、抬起键回退、取消冲突和已有编辑暂存 |
| MAP-DELETE／M1 | 表格 Delete／右键删除 → `deleteSelectedMappingData`（40848）；收集可见选中行并转 `DisplayRowSourceInfo`；拒绝跨普通／共通源表混合批次 | 按源表、去重后的源行逆序删除；`refreshTabsForSourceTabChange`、`updateMousePointsList`、重选最近可见行、dirty；显示行号不能作数据身份 | GUI 采集选区后调用明确源行批量删除；MCP 按查询得到的源引用操作，同样处理混合来源限制。`EQ-MAP-DELETE` 覆盖筛选、分隔行、共通来源、重复引用、最后一行和未提交编辑窗 |
| MAP-CODE／M2-A | 右键／映射项窗口粘贴映射码 → `applyMappingCodeToSourceRow`（10694）→ `parseAndApplyMappingCode`（9751） | 解析器允许忽略未知字段并报告部分解析，不能直接作为严格 MCP 写入口；不等价于正常键串校验；保留 Disabled、更新部分派生键、冲突联动、刷新及 dirty；函数本身没有完整停机守卫 | 正式 MCP 类型边界先拒绝未知字段；映射码导入仍复用与 GUI 一致的业务提交。不能把放宽的解析成功冒充参数全部生效。`EQ-MAP-CODE` 断言被忽略内容、范围校验、冲突及运行中拒绝 |
| CFG-SAVE／M1 | 保存按钮 → `saveKeyMapSetting`（21062）；同步运行态；校验名称／覆盖；收集映射及各设置窗口 getter；`QSettings::sync/status`（22686）→ `loadKeyMapSetting` 重载 | 保存范围不限单条映射；可能包括全局设置及宏。失败恢复本次共享 pending cache；成功仍需确认重载结果。重载会重建 Tab／表格并改变引用；同进程 QSettings 读回不能证明磁盘和冷启动 | 从名称／覆盖交互中提取明确保存决策，沿用序列化及失败分支，报告“内存已修改／磁盘已保存／重载已完成”各自结果。`EQ-CFG-SAVE` 比较全作用域、失败草稿保护、真正新进程恢复、Qt5 编码及保存后引用失效 |
| RUN-START／M1 | 开始按钮下拉、托盘及快捷键 → `handleManualMappingSwitchRequest`（16659）→ `MappingSwitch`（16725） | 开始可能先切离共通 Tab；按钮模式／物理 Ctrl 会决定是否先保存。进入 `KEYMAP_CHECKING` 后启动窗口匹配及事件 Hook；监视已开始不代表目标窗口已匹配或 Worker 已启用 | 共用明确的开始操作，GUI 另行采集保存意图／Ctrl；MCP 提供显式保存策略及目标，不能直接盲调 toggle。`EQ-RUN-START` 比较监视、实际匹配、Worker 生效、配置／Tab 与保存影响；重复开始不停止 |
| RUN-STOP／M1 | 相同 GUI 入口停止 → `MappingSwitch` → `setKeyUnHook`（5369）向 Hook／Worker 发排队信号；GUI 随后设 IDLE | Worker `setWorkerKeyUnHook`（9942）释放、清理控制器、重置设备、执行 `emitSendOnMappingStopKeys`（10131），最后设置 Hook 原子状态 STOPPED（10145）；部分控制器清理和停止发送任务仍可能异步。停止还可能回切配置 | 共用明确停止请求，增加可证实的清理完成边界；GUI IDLE 或 Hook STOPPED 单一指标均不足以放行写入。`EQ-RUN-STOP` 覆盖按键未释放、停止发送、延迟任务、重复停止、超时后禁止修改及回切后目标重新核对 |
| STATE-SOURCE／M1 | 普通／共通显示使用 `DisplayRowSourceInfo`，运行时使用合成的 `s_ActiveKeyMappingDataList` | 显示行包含筛选及共通分隔，运行数据不等于正在编辑的自有表；配置加载／保存会重建源表。设备枚举、目标 HWND 等动态数据另属运行上下文 | 查询必须区分源数据、合成有效配置和运行状态，不读取屏幕文字当真值；查询引用只在对应实例和配置快照有效。`API-STATE-SOURCE` 检查共通重复显示、非当前 Tab、重载及 stale 引用 |
| SET-SCALE／M2-B | `scaleComboBox::activated`（3768）、缩放菜单 → `onScaleComboBoxActivated`（36530） | `SET-SCALE-256 [Gemini]`：抽出共用 `QKeyMapper::setDisplayScaleEnum(int)`，重构 `initScaleMenu()` 复用，并补齐 `general.set_display_scale.{preview,apply}`（120/112 能力项）、`get_state.display_scale` 及 Rust Sidecar 契约。Qt6 `4811ED24`／Sidecar `428232C4`／双 Qt 组件 `E5FA00E6`/`C8B7EF2A`／私有桌面 `run2`（隔离产品 `004A4FEE`，运行副本禁用 FakerInput 分配与连接，开启 FakerInput 连接的运行待验）与双 Qt INI 读回（`D499E7DE`/`5D825297`）通过，待 Codex 复核 | `EQ-SET-SCALE`：已验证 IDLE/常规页签守卫、GUI 组合框与视图菜单联动 `1413x903`／`904x578`、0↔1 重启枚举与 1↔2↔9 实时缩放、保存与冷启及双 Qt INI 读回（`display_scale=9`, `unchanged_other_keys=261`）及 `--demo-configuration-only` |
| SET-GENERAL／M2-B | 通用高级窗口手动连接 valueChanged／toggled；启动位置联动 `updateStartupSpecifyPositionState`，全屏规则联动 `updateGlobalMappingFullscreenState`；文本用 `textEdited` | 部分设置直接以控件作为主存储，由 `getStartupPosition`、`getSaveWindowSize`、`getTableInsertMode` 等 getter 被保存／运行逻辑消费；`setText` 不触发 textEdited／dirty。启动位置为下一次启动语义 | 不强迫全局改成新模型；逐项保留既有 getter 与完整 setter／联动，业务提交显式 dirty。`EQ-SET-GENERAL` 对照位置模式／指定坐标、插入模式、全屏白名单实际匹配、重启及保存范围 |
| SET-GYRO／M2-B | 陀螺仪高级的两个来源、两个反转信号 → `settingsChanged` → 主窗口 `requestSaveSettingDirty`（37159）；Worker 在 `Gyro2Mouse` 相关处理（13057）直接读取四个 getter | `SET-GYRO-257 [Gemini]`：新增 `QGyro2MouseOptionDialog::setGyro2MouseOptions(int,int,bool,bool)` 共用路径并接入 `configuration.set_gyro2mouse_options.{preview,apply}`（122/114 能力项）、`get_state.gyro2mouse_options` 与 Rust Sidecar 契约；Qt6 `C70A1D3A`／Sidecar `E9ED017D`／双 Qt 组件 `FF05736B`/`1B231277`／私有桌面 `run2`（隔离产品 `1C422A02`，运行副本禁用 FakerInput 分配与连接，开启 FakerInput 连接的运行待验）与双 Qt INI 读回（`50BFFBEB`/`CF244312`）通过，待 Codex 复核 | `EQ-SET-GYRO`：已验证 GUI 探针、只读守卫、Schema 边界、部分/无变更更新、Common Tab 与 `QKeyMapperGlobalSetting` 切换编辑、保存/冷启与双 Qt INI 读回（`mouse_x_source=2, mouse_y_source=2, mouse_x_revert=true, mouse_y_revert=true, unchanged_other_keys=258, changed_other_keys=0`）及 `--demo-configuration-only`；真实实体手柄陀螺仪轨迹与开启 FakerInput 连接待验 |
| SET-THRESHOLD／M2-B | 映射高级 `initGamepadThresholdSpinBoxes`（212）连接 LT／RT／LS／RS 每组 Release、Light、Press 三向区间联动及 dirty | `SET-THRESHOLD-258 [Gemini]`：通过 `QMappingAdvancedDialog::setGamepadThresholds()` 在单次事务内放开上下限锁、写入 12 项值并重装 `release <= light <= press/push` 三元约束；接入 `configuration.set_gamepad_thresholds.{preview,apply}`（124/116 能力项）、`get_state.gamepad_thresholds` 与 Rust Sidecar 契约（拒绝合并后非法三元为 `invalid_arguments` 而不夹紧）；Qt6 `25816E98`／Sidecar `84668C38`／双 Qt 组件 `066C665A`/`A7E03A5E`／私有桌面 `run2`（隔离产品 `FF5F057F`，运行副本禁用 FakerInput 分配与连接，开启 FakerInput 连接的运行待验）与双 Qt INI 读回（`F96C0860`/`857C429D`）通过，待 Codex 复核 | `EQ-SET-THRESHOLD`：已验证 GUI 探针三元夹紧/dirty、只读守卫、Schema 边界与合并三元拒绝、预览取消、向上（`90/80/70`、`100/100/100`、`0/0/0`、`85/45/15`）与向下（`40/25/10`）原子更新、无变更判别、Common Tab 与 `QKeyMapperGlobalSetting`、冷启动与双 Qt INI 读回（`unchanged_other_keys=250, changed_other_keys=0`）及 `--demo-configuration-only`；真实实体手柄滞后/Worker 运行输入与开启 FakerInput 连接待验 |
| UI-NOTIFY／M2-B | 通知设定普通／自定义两个实例共用 `QNotificationSetupDialog`；颜色、字体、时间、偏移等手动连接 dirty；字体通过 `m_FontFamily` 表示自定义／默认 | `UI-NOTIFY-262 [Gemini]`：抽出共用 `QNotificationSetupDialog::applyNotificationSettings()`（仅在 14 项字段真实变化时加载并统一触发 dirty，覆盖无信号的颜色与默认字体按钮控件）；新增 `general.set_notification_style.{preview,apply}`（`[General]` 全局样式）、`configuration.set_custom_notification_style.{preview,apply}`（134/126 能力项，须已启用专属通知，未初始化时经 `ensureCustomNotificationStyleInitialized()` 继承全局）与 `get_state.notification_styles`（含 `using_default_font`/`effective_font_family` 与开关/初始化状态），完整校验 14 字段并严守双实例隔离与 Rust Sidecar 契约。Qt6 `2F517B41`／Sidecar `8312B6FA`／双 Qt 组件 `D8729E71`/`5C57D16D`／私有桌面 `run1`（隔离产品 `4A759537`，运行副本禁用 FakerInput 分配与连接，开启 FakerInput 连接的运行待验）与双 Qt INI 读回（`3D15F278`/`6FE0C95F`）通过，待 Codex 复核 | `EQ-UI-NOTIFY`：已验证双实例 GUI 探针、默认字体恢复按钮与 dirty、只读守卫、专属未启用拒绝、14 字段边界/两位小数/色值/单行字体、一般与专属双向隔离、继承初始化、Common Tab 与 `QKeyMapperGlobalSetting` 切换编辑、冷启与双 Qt 6.8.3/5.15.2 INI 读回 28 项键完全一致及 `--demo-configuration-only`；实际通知窗视觉/透明度/动画实观效果与开启 FakerInput 连接待验 |
| UI-PANEL／M2-B | `QVButtonPanelSetupDialog::onAnyControlChanged`（311）→ `settingsApplied` → `onVButtonPanelSettingsAccepted`（46583）；恢复按钮重新 load backup 并应用 | `UI-PANEL-261 [Gemini]`：抽出共用 `QKeyMapper::applyVButtonPanelSettings(settings, syncDialog)` 统一更新 `m_VButtonPanelSettings`、同步面板与 Worker `s_vbutton_panel_defaultshow` 并标 dirty，重构 `onVButtonPanelSettingsAccepted()` 复用；接入 `configuration.set_vbutton_panel_settings.{preview,apply}`（130/122 能力项，支持 Common Tab 与 `QKeyMapperGlobalSetting`，打开设置窗时拒为 `context_busy`）与 `get_state.vbutton_panel`，全量校验 21 字段边界/透明度两位小数/色值/单行字体与 Rust Sidecar 契约。Qt6 `ACED5F9C`／Sidecar `0ABE9A56`／双 Qt 组件 `06E2CABB`/`A90D23B6`／私有桌面 `run2`（隔离产品 `398DCCF7`，运行副本禁用 FakerInput 分配与连接，开启 FakerInput 连接的运行待验）与双 Qt INI 读回（`0B248746`/`98F814A2`）通过，待 Codex 复核 | `EQ-UI-PANEL`：已验证 GUI 打开/修改/恢复与 dirty、只读守卫、21 字段边界与弹窗打开 `context_busy` 拒绝、部分与无变更判别、Common Tab 与 `QKeyMapperGlobalSetting` 切换编辑、冷启与双 Qt 6.8.3/5.15.2 INI 读回 21 字段完全一致（`unchanged_other_keys=241, changed_other_keys=0`）及 `--demo-configuration-only`；真实拖拽偏移反馈与运行态弹出交互待验 |
| UI-FLOAT／M2-B | C++ 构造控件；`applyToCurrentItem()`／同步组与拖动开关写回目标映射项、同步组说明与全局标识；主窗经 `onFloatingButtonSettingsApplied` 同步表格与浮动列并增量移动同步组成员 | `UI-FLOAT-267 [Gemini]` 已接入单行 `mapping.set_floating_button.{preview,apply}`（34 字段＋`style_code`）；`UI-FLOAT-SYNC-268 [Gemini]` 续接入 `general.set_floating_button_drag_coordinate`、`configuration.set_floating_button_sync_group_note`、`mapping.move_floating_button_sync_group`（含 Common 双向联动与夹紧）与 `get_state.floating_button_settings`（Qt6 `FC0CA4C6`／Sidecar `FCB17C75`／双 Qt 组件 `4E4D8A75`/`555B03F4`／私有桌面 `run4` 禁用 FakerInput 连接与双 Qt INI 读回 `F9D9FB50`/`DCFFE969` `changed_other_keys=0` 通过），待 Codex 复核 | `EQ-UI-FLOAT`：已验证 GUI 对话框零误脏、同步组说明/全局拖动开关/双向偏移联动、边界夹紧、关闭共通隔离、冷启与双 Qt INI 读回；实际屏幕浮动按钮渲染/拖动/隐藏开关/穿透热键、开启 FakerInput 连接与 Win10 正式 Release 待验 |
| UI-TRAY／M2-B | `QTrayIconSelectDialog` 四个图标组合框只在 `activated` 手动通知 dirty；外部 `.ico` 导入／删除为额外文件动作 | `UI-TRAY-263 [Gemini]`：抽出共用 `QTrayIconSelectDialog::builtinTrayIcons()`／`availableCustomTrayIcons()`／`availableTrayIcons()`／`getTrayIconSelections()`／`applyTrayIconSelections()`（刷新有效项、写入四态下拉并统一标 dirty ＋ `updateSystemTrayDisplay()`）；接入 `general.set_tray_icons.{preview,apply}`（136/128 能力项，`scope=general`，支持四态内置资源／有效 `custom_trayicons/*.ico` 选择与 `"default"` 恢复，打开选择窗时拒为 `context_busy`）与 `get_state.tray_icons` 及 Rust Sidecar 契约。Qt6 `6C035026`／Sidecar `12438D79`／双 Qt 组件 `4CF6872D`/`5DE52CF8`／私有桌面 `run2`（隔离产品 `D4A552AC`，运行副本禁用 FakerInput 分配与连接，开启 FakerInput 连接的运行待验）与双 Qt INI 读回（`CA6D0DA6`/`508960A1`）通过，待 Codex 复核 | `EQ-UI-TRAY`：已验证 GUI 探针（57 内置与 `activated` dirty）、只读守卫、有效/损坏/缺失 `.ico` 与前后空格校验、`"default"` 恢复、无变更、Common Tab 与 `QKeyMapperGlobalSetting` 切换编辑、冷启与双 Qt 6.8.3/5.15.2 INI 读回四态完全一致（`unchanged_other_keys=258, changed_other_keys=0`）及 `--demo-configuration-only`；外部 `.ico` 复制导入、系统托盘真实视觉刷新与开启 FakerInput 连接待验 |

### M0.2b 第一批补充：Tab、插入及宏（源码 `2b9215ef`）

以下 14 条只完成静态链路核对，连同上表共 30 条；不是 30 项已开放能力。具体约束、GUI／MCP 独立运行和所有后续动态动作仍待逐项补齐。`prepare`、`sync` 或 bool 返回值不自动代表只读／写盘完成。

| ID／阶段 | GUI 入口与已确认链路 | 有效状态、持久化与风险 | 最小共用操作及独立验收要求 |
|---|---|---|---|
| MAP-INSERT-PLAN／M1、M2-A | 粘贴及单表导入 → `prepareMappingDataForInsertion`；目标 Tab、候选行及可选 `pendingCommonConflicts` | GUI 默认分支经用户确认直接禁用其他普通表冲突行。提供 `pendingCommonConflicts` 时仅返回待修复位置；MCP 行复制已使用此分支。两者共用同批互斥及共通冲突的新行禁用规则 | 正式单表导入沿只读分支，确认后提交源行及跨表修复。`EQ-INSERT-PREVIEW` 检查各源、dirty、通知及磁盘不变，覆盖取消、过期及实际提交 |
| TAB-ADD／M2-A | 菜单 Ctrl+N／表格入口 → `addTabToKeyMappingTabWidget(customName, activate)` | 有默认名及重名后缀搜索上限；在共通表之前插入新的源 QList 和真实表格，初始化 Tab 默认字段，维护当前／上一表索引、布局、刷新及 dirty。只有 activate=true 的入口显式守卫 IDLE，加载也使用该函数 | 共用明确新增操作，区分用户新增与加载；预览返回规范名和源位置，不临时切换 UI。`EQ-TAB-ADD` 比较源列表独立性、共通位置、全部默认值、可选激活、索引失效及保存恢复 |
| TAB-COPY／M2-A | Ctrl+D／菜单 → `copyCurrentTabToKeyMappingTabWidget` | IDLE 限制；拒绝共通源；自动命名，新 QList 值拷贝映射及 Tab 属性，复制快捷键／共通包含与折叠／图片及浮窗设定，清空内部名，保持普通类型；刷新显示／索引及 dirty。不是只复制表格文字 | 提取明确源 Tab 的复制操作，保持 GUI 命名和所有复制字段；不得以改变当前表确定源。`EQ-TAB-COPY` 比较全部行／备注／同步组、属性、快捷键重复语义、新旧源隔离及冷启动；运行临时字段的预期另行验证 |
| TAB-REMOVE／M2-A | 菜单／Tab 设置删除 → `deleteMappingTableByTabIndex` 确认 → `removeTabFromKeyMappingTabWidget` | 确认前验证索引，提交后刷新快捷键解析；保护共通及最后一普通表；关闭相关编辑窗，删除实际 QList／表格，调整当前索引、切表／重连事件及 dirty。菜单状态不能替代业务守卫 | 先解析并核实源引用，再由共用操作检查状态／保护项，提交不弹模态框；GUI 另收集确认。`EQ-TAB-REMOVE` 覆盖非当前表、取消、过期目标、共通／最后一表、打开编辑窗、热键缓存及保存恢复 |
| TAB-ORDER／M2-A | `QTabBar::tabMoved` → `KeyMappingTabWidget::onTabMoved`／顺序恢复检查 → `onKeyMappingTabWidgetTabOrderChanged` → `moveTabInKeyMappingTabWidget(from,to)` | 回调时 Qt 页序已经移动；末端函数处理数据侧 IDLE／索引／共通检查、移动 TabInfo、当前／上一表跟踪、切表／重连、热键缓存及 dirty。直接调用末端函数并不包含 Qt 页序移动 | TAB-ORDER-174 通过原 Qt TabBar 信号链，私有真实控件事件及正式 Rust 选验双向排序、当前表保持、共通保护、旧引用与保存重载。系统拖拽、实键热键与冷读未验 |
| TAB-CLEAR／M2-A | 菜单清空 → `clearCurrentMappingTable` 确认 | 清空当前实际源表、刷新依赖显示、清除 Screen／WindowMousePointsList 并 dirty；存在编辑窗关闭分支。不能仅清空可见行或遗漏被筛选／禁用行 | TAB-CLEAR-173 共用 GUI 清空，正式 Rust 选验筛选与隐藏行、普通／空／共通源、确认和保存重载。独立 GUI 核实坐标缓存。非当前源和冷启动未覆盖 |
| TAB-NAME／M2-A | Tab 设置文本编辑／更新 → `on_tabNameUpdateButton_clicked` → `updateKeyMappingTabWidgetTabName` | 校验非空、重复及保留共通显示名；写 TabInfo.TabName、更新真实 Tab 显示并 dirty；不以显示文字作为永久身份 | 复用校验／提交，输入框只采集参数；`EQ-TAB-NAME` 检查重复／保留名拒绝、非当前源、提示和图片组合显示、名称变化后源身份及保存恢复 |
| TAB-HOTKEY／M2-A | Tab 快捷键更新 → 规范空白／提取包装内组合键 → `validateCombinationKey` → `updateKeyMappingTabInfoHotkey` | 保存原规范串、更新显示并调用 `collectMappingTableTabHotkeys`，Worker `detectMappingTableTabHotkeys` 消费该缓存和各 Tab 字段。多个 Tab 的同一快捷键对应有序索引列表，不能自行改成唯一限制 | TAB-HOTKEY-179 共用解析、校验、清除和重建缓存。私有真设置窗与 Rust 选验规范串、同键多目标、错误、旧引用和冷读缓存。物理按键及运行中切换另验 |
| TABLE-EXPORT／M2-A | 菜单／Tab 设置 → `exportMappingTableByTabIndex`；正式 `qkm_export_mapping_table` 按 Read、当前源修订 | 内存源表共用 74 字段。GUI 215 显式同步／失败回退；216 产品生成有界文档，普通 Rust 原子发布至已配置目录，保留宏引用 | 215 真 GUI 占用／正常对照，216 正式 Rust 选验普通／共通、草稿和覆盖，双 Qt 独立进程读回。活动态及超限产品场景另验 |
| TABLE-IMPORT／M2-A | 菜单／Tab 设置 → `importMappingTableByTabIndex` → `importKeyMappingDataFromFile` → MAP-INSERT-PLAN | 共用字段重建跳过无效行，回退空或无效抬起键。按序追加并应用共通优先；保存独立 | 218 双 Qt 有界格式、219 真 GUI、220 真 Rust／产品选验本地文件、已附着源、确认、取消、源修订、保存及冷读。活动态、Qt5 实窗和更广映射用例另验 |
| MACRO-READ／M2-A | 宏列表普通／通用两个页签，均按 OrderedMap 顺序 | 202 私有真实 GUI 与 Rust 选验两个作用域、同名、分页和配置切换。返回逐段备注，读目录不改变草稿或磁盘 | `qkm_query(macros)`，Read 当前加载配置，旧目录修订拒绝。宏编辑与运行仍独立验收 |
| MACRO-UPSERT／M2-A | 按钮／快捷键 → `addMacroToListInternal(allowInsertBySelection)` | 目标取普通／通用 OrderedMap；去首尾空白及换行、非空／名称不含右括号、完整映射串校验，同名需确认。新项可按 Shift／全局插入模式插入；同名更新保持位置。消费待提交逐段备注或按段对齐旧备注，再刷新／dirty；改变输入名称不自动重写旧引用 | 203 通过 `macro.upsert` 选验追加、同作用域同名替换、普通键序列、真实 GUI 校验和备注对齐，确认后只改内存，普通及通用保存和冷读通过。205 选验相对插入，206 选验显式逐段备注、清空与长度校验及保存冷读。嵌套引用与运行另验 |
| MACRO-DELETE／M2-A | Delete／菜单 → `deleteMacroSelectedItems` | 从当前宏表首个连续选区的名称删除相应 OrderedMap 键，刷新／重选并 dirty；未在该路径重写引用该名称的映射／其他宏 | 204 `macro.delete` 选验单作用域名单、同名隔离、取消、旧目录拒绝、真实 GUI、正式 Rust 及保存冷读。原引用保留，名称可能无法再解析。筛选下交互与实际宏展开另验 |
| MACRO-EXPORT／M2-A | GUI 选区或全部；正式 `qkm_export_macros` 按 Read、当前目录修订与作用域 | 207 共用五字段，208 Qt6＋Rust 已验普通权限受限目录写盘、默认拒绝覆盖、占用保留旧文件及配置不变；双 Qt 独立读回 | 宏导入见下一项，表／组文件能力分别推进 |
| MACRO-IMPORT／M2-A | GUI 读取 MacroList_Export 并选择同名决策；`macro.import` 走 Read＋Configure、有界文档与同一草稿事务 | 兼容四／五字段；共享解码、作用域和有序同名策略。保留跳过，同名覆盖移到尾部并须确认。显式保存继续使用配置事务 | 211 Qt6 私有 GUI＋正式 Rust 验证有界格式、权限、取消、旧引用、实际写失败及独立进程读回。MCP 内容限字母／数字序列，运行效果另验 |

后续接口接入必须额外核对：这些内部函数有的依赖当前表／当前编辑框，有的只靠 GUI 启用状态限制运行中操作；不能直接按函数名透传。列表操作会改变源引用，源 Tab、配置修订和编辑会话须在提交前再次核实。

### M0.2b 第二批补充：通用高级与映射高级（源码 `d8e435f4`）

新增 21 条静态链路，连同前两表共 51 条。各行尚未实现 MCP／运行等价性；多轴、四组阈值等共享同一规则的字段在行内逐一列明。GUI 构造及加载默认值不是接口允许静默夹紧参数的理由。

通用高级字段在 `saveKeyMapSetting` 写根设置，由 `loadKeyMapSetting` 的初始／load_all 分支及 `loadGeneralSetting` 读取；普通配置组加载不能一概当作全局重载。映射高级字段则写入当前配置组。两类均须通过现有保存结果检查及独立冷启动确认；关闭这两个窗口不会撤销已经编辑的内存值。

| ID／阶段 | GUI 入口、参数及现有处理 | 实际有效状态／生效／持久化 | 共用操作与独立验收要求 |
|---|---|---|---|
| GEN-STARTUP-MODE／M2-B | 通用高级 startupPositionComboBox 的 currentIndexChanged → updateStartupSpecifyPositionState／dirty；枚举 Default=0、LastSaved=1、Specify=2，缺省 LastSaved | 根 StartupPosition_Index；指定坐标按模式启用。启动检查窗口与可用屏幕相交，屏幕外居中 | 227 `general.set_startup_position` 选验三模式、联动、草稿／保存时保持当前窗、真实冷启和屏幕外回退。混合 DPI 另验 |
| GEN-STARTUP-POINT／M2-B | X／Y valueChanged → dirty；各轴整数 -50000…50000，默认 (0,0)，仅 Specify 时界面可编辑 | 根 StartupPosition_SpecifyPoint；模式切换保留点，旧非法点整体退回默认 | 227 选验负坐标、边界、切换保留、关闭控件时拒绝单独编辑、真实保存及独立进程落点 |
| GEN-SAVE-SIZE／M2-B | saveWindowSizeCheckBox toggled → dirty；bool | 根 SaveWindowSize；保存仍写 LastWindowSize 的 m_normalWindowBaseSize，即逻辑基准尺寸而非当前物理 size。该开关控制加载恢复，取消勾选不删除旧尺寸；resizeEvent 只在实际用户调整且非 live scale／加载／最大化时更新基准 | 共用开关与原尺寸保存／恢复链路，不能把开关 setter 当作 resize。EQ-GEN-SAVE-SIZE 比较勾选／取消、真实调整与缩放、最大化、冷启动和 DPI 换算；无真实 DPI 输入时只记已覆盖部分 |
| GEN-SAVE-SPLITTER／M2-B | saveSplitterPositionCheckBox toggled → dirty；bool | 根 SaveSplitterPosition；开关开启、进程表可见且两分区正数时写 LastSplitterPosition。加载解析两正整数并 setSizes | 225 真 GUI 选验实际分区及即时保持，正式 Rust 验草稿、显式保存及冷读。进程表隐藏、无效值和物理拖动另验 |
| GEN-EDIT-TRIGGER／M2-B | tableEditModeTriggerComboBox currentIndexChanged → dirty；右双击=0／左双击=1；`general.set_table_edit_trigger` 共用 setter | 根 EditModeTrigger。主表、序列编辑及宏窗口读取 getTableEditModeTriggerIndex，各有实际列／Alt／鼠标键规则 | 214 私有 GUI 对照主表代表性左双击打开单项窗或内联编辑，正式 Rust 验证草稿与冷读。其他列、宏／序列窗口及实体键鼠修饰键待验证 |
| GEN-INSERT-MODE／M2-B | tableInsertModeComboBox currentIndexChanged → dirty；Above=0／Below=1，默认 Above；正式 `general.set_table_insert_mode` 共用 setter | 根 TABLE_INSERTMODE；主表 insertNewMappingData、宏及序列编辑在各自插入／Shift／选区分支读取 getTableInsertModeIndex。没有选区或未请求相应插入模式的路径仍可追加 | 213 私有 Qt6 GUI、正式 Rust 选验两档、保持源行、独立持久化及冷读。各插入消费者及真实输入另验 |
| GEN-SOUND／M2-B | soundEffectCheckBox toggled → dirty；bool，默认 true | 根 PlaySoundEffect；isSoundEffectEnabled 被 playStartSound／playStopSound 在事件时读取，控制对应 WAV 的异步 PlaySound；修改开关本身不播放预览，不代表所有系统声音 | 242 [Gemini] 共用 `isSoundEffectEnabled`／`setPlaySoundEffect` 与 dirty；`general.set_sound_effect`＋双 Qt 组件＋Rust 契约＋私有 GUI 探针与隔离产品选验权限、取消、无操作、显式保存、冷启动、演示模式与双 Qt 读回 `PlaySoundEffect=true`（禁用 FakerInput 连接）。开启 FakerInput 连接、真实音频输出与 Win10 待验 |
| GEN-GLOBAL-SWITCH／M2-B | globalSettingSwitchTimerSpinBox valueChanged → dirty；整数毫秒 0…999999999，默认 2000 | 根 GlobalSettingSwitchTimeout；加载同时 setInterval。scheduleGlobalSettingSwitchCheck 停掉旧计时并重新读值，0 为 queued invoke，非阻塞立即重入；界面编辑信号本身只 dirty，不重排已经等待的 timer。全屏拦截重试另用 500 ms | 243 [Gemini] 共用 `setGlobalSettingSwitchTimeout`、dirty 与 `m_CheckGlobalSettingSwitchTimer.setInterval`；`general.set_global_switch_timeout`＋双 Qt 组件＋Rust 契约＋私有 GUI 探针与隔离产品选验权限、边界 `0`/`999999999`/`4500`、无操作、显式保存、冷启动、演示模式与双 Qt `0`/`4500` 读回（禁用 FakerInput 连接）。开启 FakerInput 连接、等待中计时与真实切换触发待验 |
| GEN-FULLSCREEN／M2-B | disableGlobalMappingInFullscreenCheckBox toggled → updateGlobalMappingFullscreenState／dirty；bool，默认 false | 根 GlobalMappingDisableInFullscreen；联动白名单编辑框。shouldBlockGlobalMappingForFullscreen 读取开关，结合实际 HWND／进程判断；handleGlobalMappingBlockedByFullscreen 可发停止、转 CHECKING、隐藏浮窗／提示，仍需等待真正清理 | 244 [Gemini] 共用 `setDisableGlobalMappingInFullscreen`、联动、dirty 与状态守卫；`general.set_fullscreen_global_mapping`＋双 Qt 组件＋Rust 契约＋私有 GUI 探针与隔离产品选验关闭开关保留白名单、开关交互与冷读及双 Qt 读回（禁用 FakerInput 连接）。实际全屏窗口拦截/停止触发与 Win10 待验 |
| GEN-FULLSCREEN-PROCESSES／M2-B | fullscreenGlobalMappingProcessLineEdit textEdited → dirty；QString，分号分隔；setGlobalMappingFullscreenAllowedProcesses 仅 setText | 根 GlobalMappingFullscreenAllowedProcesses；isGlobalMappingFullscreenProcessAllowed 跳过空段、trim，按进程文件名 contains／CaseInsensitive 比较，不是正则、通配符或严格全名。程序 setText 不发 textEdited，会漏掉用户编辑的 dirty 语义 | 244 [Gemini] 保留加载期无 dirty 的 `setGlobalMappingFullscreenAllowedProcesses`，新增共用 `editGlobalMappingFullscreenAllowedProcesses`（`textEdited -> dirty`）；选验清草稿单改白名单置 dirty、禁止关闭开关时改白名单、清空/多段分号串与冷读双 Qt 读回（禁用 FakerInput 连接）。实机白名单进程匹配与 Win10 待验 |
| ADV-MOUSE-SPEED／M2-B | 映射高级 mouseXSpeed／mouseYSpeedSpinBox valueChanged → dirty；两轴整数 1…99，默认 3 | 配置组 KEY2MOUSE_X_SPEED／Y_SPEED；主窗口 getter 直读对话框，Worker 的摇杆／按键转鼠标周期用两轴速度计算位移。不是 OS 鼠标速度设置；无单独 setter 通知刷新缓存 | 245 [Gemini] 共用 `setMouseXSpeed`/`setMouseYSpeed` 与 dirty；`configuration.set_key2mouse_settings`＋双 Qt 组件＋Rust 契约＋私有 GUI 探针与隔离产品选验边界 `1`/`99`、保存 `(18, 42)`、冷读、演示模式及双 Qt 读回（禁用 FakerInput 连接）。受控轨迹实际位移、开启 FakerInput 与 Win10 待验 |
| ADV-MOUSE-POLL／M2-B | mousePollingIntervalSpinBox valueChanged → dirty；整数毫秒 1…99，默认 2 | 配置组 KEY2MOUSE_POLLING_INTERVAL；Worker setWorkerKeyHook／setKeyMappingRestart 在有相关映射时用 getMouseMovePollingInterval 启动 PreciseTimer。当前编辑路径不对活动 timer setInterval | 245 [Gemini] 共用 `setMousePollingInterval` 与 dirty（IDLE 提交、下次开始读取）；隔离产品选验权限、边界 `1`/`99`、清草稿单改 `polling_interval_ms=17` 置 dirty、冷读与双 Qt 读回（禁用 FakerInput 连接）。实际 timer interval、重启刷新与 Win10 待验 |
| ADV-TOUCHPAD-SPEED／M3-A | gamepadTouchpadXSpeed／YSpeedSpinBox valueChanged → dirty；各轴 0…200，2 位小数、步进 0.10、默认 0.5 | `ADV-TOUCHPAD-259 [Gemini]`：复用 `QMappingAdvancedDialog::setGamepadTouchpadXSpeed/YSpeed`（按两位小数判等防无变更误置 dirty），接入 `configuration.set_gamepad_touchpad.{preview,apply}`（126/118 能力项，支持 Common Tab 与 `QKeyMapperGlobalSetting`，拒绝超两位小数或越界为 `invalid_arguments`）与 `get_state.gamepad_touchpad`；Qt6 `BF682275`／Sidecar `2EB732DA`／双 Qt 组件 `BB4069C5`/`901EF0A7`／私有桌面 `run1`（隔离产品 `FD15598C`，运行副本禁用 FakerInput 分配与连接，开启 FakerInput 连接的运行待验）与双 Qt INI 读回（`2D1AA652`/`B94C91F6` -> `x_speed=0.01, y_speed=12.35, unchanged_other_keys=258, changed_other_keys=0`）通过，待 Codex 复核 | `EQ-ADV-TOUCHPAD-SPEED`：已验证 GUI 探针、只读守卫、两位小数与 `0..200` 边界、无变更、Common/Global 切换、保存冷启与双 Qt 读回及 `--demo-configuration-only`；真实触控板滑动与余量清零轨迹、开启 FakerInput 连接与 Win10 正式 Release 待验 |
| ADV-TOUCHPAD-INVERT／M3-A | gamepadTouchpadInvertX／InvertYCheckBox toggled → dirty；两轴 bool | `ADV-TOUCHPAD-259 [Gemini]`：同上共用 `setGamepadTouchpadInvertX/InvertY` 与 `configuration.set_gamepad_touchpad.{preview,apply}`、`get_state.gamepad_touchpad`（与 `ADV-TOUCHPAD-SPEED` 同步验证，双 Qt INI 读回 `invert_x=true, invert_y=true, changed_other_keys=0`，运行副本禁用 FakerInput 连接），待 Codex 复核 | `EQ-ADV-TOUCHPAD-INVERT`：已验证单轴/双轴布尔切换、无变更、Common/Global、冷启动与 `--demo-configuration-only`；真实实体触摸板方向反转轨迹、开启 FakerInput 连接与 Win10 待验 |
| ADV-VIRTUAL-INPUT／M3-A | acceptVirtualGamepadInputCheckBox toggled → dirty；bool，加载缺省 false | 配置组 ACCEPTVIRTUALGAMEPADINPUT_CHECKED，现存键名含 Gamdpad 拼写，接入保留原键名不变；`ADV-VIRTUAL-INPUT-260 [Gemini]`：复用 `getAcceptVirtualGamepadInput`/`setAcceptVirtualGamepadInput`（仅值变化调用 setter 联动 dirty），接入 `configuration.set_accept_virtual_gamepad_input.{preview,apply}`（128/120 能力项，支持 Common Tab 与 `QKeyMapperGlobalSetting`，披露不安装虚拟手柄与反馈回路风险）及 `get_state.accept_virtual_gamepad_input`；Qt6 `3500965D`／Sidecar `AC7E37EB`／双 Qt 组件 `83413EC0`/`356C3028`／私有桌面 `run1`（隔离产品 `4AC99271`，运行副本禁用 FakerInput 分配与连接，开启 FakerInput 连接的运行待验）与双 Qt INI 读回（`4EE5F5AC`/`B78FF264` -> `AcceptVirtualGamdpadInputChecked=true`, `unchanged_other_keys=261, changed_other_keys=0`）通过，待 Codex 复核 | `EQ-ADV-VIRTUAL-INPUT`：已验证 GUI 探针、只读守卫、布尔参数边界、`false->true`、无变更判别、Common/Global、保存冷启、双 Qt 读回及 `--demo-configuration-only`；Worker 五类事件黑名单虚拟手柄过滤实机输入、开启 FakerInput 连接与 Win10 正式 Release 待验 |
| ADV-PROCESS-TRAY／M2-B | ProcessIconAsTrayIconCheckBox toggled → dirty；bool。全局配置加载分支强制 false 并禁用，普通配置恢复可编辑 | 配置组 PROCESSICON_AS_TRAYICON_CHECKED；updateSystemTrayDisplay 在实际映射时按有效 Tab 图片优先、随后可用进程图标、再状态图标选择。setter 本身不直接刷新系统托盘 | 246 [Gemini] 共用 `isProcessIconAsTrayIconEnabled`／`setProcessIconAsTrayIcon` 与 dirty；`configuration.set_process_icon_as_tray_icon`＋双 Qt 组件＋Rust 契约＋私有 GUI 探针与隔离产品选验普通组 `false->true`、显式保存、切换 `QKeyMapperGlobalSetting` 核验 `editable=false` 与 `unsupported_capability` 拒绝、冷读、演示模式及双 Qt 读回 `true`（禁用 FakerInput 连接）。真实 `Default` 托盘图标呈现效果与 Win10 待验 |
| ADV-POINT-KEYS／M2-B | showWindowPointKey／showScreenPointKeyComboBox currentIndexChanged → dirty；各为 None 或 MultiKeyboardInputList 中键名；两个 getter 返回 currentText | 配置组 SHOW_WINDOW_POINT_KEY／SHOW_SCREEN_POINT_KEY；两个键盘处理入口对 down／up 分别维护坐标显示标记并发显示／隐藏信号。None 的界面翻译不应作为公共枚举；旧 setter 对非法串回退默认键，不能将此作为正式请求成功 | 247 [Gemini] 新增 `getCanonicalShowWindowPointKey`/`getCanonicalShowScreenPointKey`（索引 0 规范返回 `"None"`）与严格键名校验，不回退默认键；`configuration.set_point_display_keys`＋双 Qt 组件＋Rust 契约＋私有 GUI 探针与隔离产品选验 `"InvalidKey999"`／`"无"` 拒绝、双键同设 `F10`、改 `"None"`、冷启动、演示模式与双 Qt 读回（禁用 FakerInput 连接）。运行时按下叠加层显示与三语译名展示及 Win10 待验 |
| ADV-THRESHOLDS／M3-A | LT／RT 的 Release≤LightPress≤Press；LS／RS 的 Release≤LightPush≤Push。12 个整数百分比 0…100；initGamepadThresholdSpinBoxes 为四组三项建立动态 min／max 及 valueChanged／dirty | 配置组各 GAMEPAD_*_THRESHOLD_*；Worker joystickLTRTButtonProc 和四个摇杆轴处理读取三阈值，按当前已按状态判断轻／重／释放，触发器还按事件轴范围换算。`REVIEW-FIX-241-ROOT-THRESHOLDS [Gemini]` 将 `loadKeyMapSetting` 改为通过 `QMappingAdvancedDialog::setGamepadThresholds()` 一次性写入 12 值；`SET-THRESHOLD-258 [Gemini]` 正式开放 `configuration.set_gamepad_thresholds` 与 `get_state.gamepad_thresholds`，并在预览／提交均校验合并后四组三元顺序、禁止静默夹紧，Qt6 `25816E98`／Sidecar `84668C38`／双 Qt 组件／私有桌面 `run2`（隔离产品 `FF5F057F`，禁用 FakerInput 连接）及双 Qt INI 读回 `40/25/10`、`100/100/100`、`0/0/0`、`85/45/20`（`unchanged_other_keys=250`）通过，待 Codex 复核 | `SET-THRESHOLD-258 [Gemini]` 已验证四组、相等及 `0/100`、跨配置（含 Common/Global）与保存冷启；真实手柄滞后与实际 down/up、开启 FakerInput 连接及 Win10 正式 Release 待验 |
| ADV-COMMON／M2-A | enableCommonMappingTableCheckBox toggled → commonMappingFeatureEnabledChanged／dirty；bool | 配置组 MAPPINGTABLE_COMMON_ENABLED；主窗口启用时 reconcileCommonPriorityConflicts 会禁用各相关普通源表冲突行并发通知，再 updateCommonMappingTabVisibility 执行 attach／detach、必要切表、全表刷新及 Tab 设置联动。加载临时屏蔽对话框信号，尾部另修复／刷新并保护共通备份 | COMMON-FEATURE-177 共用启用时的冲突计算，需明确确认禁用联动。选验真实开关、分离保留、配置间备份隔离、保存重载及冷读重新启用。实际运行输出与完整兼容矩阵另验 |
| ADV-NOTIFY-ENABLE／M2-B | customNotificationEnableCheckBox toggled → updateCustomNotificationState → customNotificationEnabledChanged → onCustomNotificationEnabledChanged；bool | 配置组 CUSTOM_NOTIFICATION_ENABLED；主窗口 dirty，关闭时关闭专属编辑窗；首次启用可从全局拷贝位置及完整样式并设初始化标记。getCurrentMappingNotificationStyleSettings 根据开关选择实际样式；load 的信号屏蔽路径另载持久化样式 | 248 [Gemini] 共用 `setCustomNotificationEnabled` 与 `onCustomNotificationEnabledChanged` 链路，preview 精确反映 `initializes_from_global_style` 而不提前突变标记；`configuration.set_custom_notification`＋双 Qt 组件＋Rust 契约＋私有 GUI 探针/截图与隔离产品选验首次预览取消不落盘、`baseline_saved`、启用+位置、禁用保留、再启用保留位置与样式、冷启动、14 项样式键保存及双 Qt 读回（禁用 FakerInput 连接）。实际通知弹窗样式与 Win10 待验 |
| ADV-NOTIFY-POSITION／M2-B | customNotificationPositionComboBox currentIndexChanged → dirty；None=0，左／中／右的上、下共六位置=1…6；disabled 时保留值 | 配置组 CUSTOM_NOTIFICATION_POSITION；通知使用自定义样式时取此位置，None 不显示；未启用自定义则使用全局位置。加载缺失／非法值按全局通知位置处理，setter 非法值另回退默认，正式参数应先拒绝 | 248 [Gemini] 先 `setCustomNotificationEnabled` 后 `setCustomNotificationPosition` 共用联动并严格限制 `0..6` 及仅在启用态/同次启用设置；隔离产品选验禁用态与 `enabled=false` 拒绝、`0`（`None`）与 `5`（底部居中）、演示模式及双 Qt 读回 `changed_other_keys=0`（禁用 FakerInput 连接）。实际弹窗位置与 Win10 待验 |

这一批设置进一步确认：若现有有效值本来存于控件，共用业务操作仍须负责校验、dirty／初始化、派生联动、加载区别及生效时机，再将控件作为现有存储／回显使用；“数据存于控件”不能成为只调用 setter 就返回成功的例外。不在本轮重写整个设置模型，Worker 读取一致性按接入项处理。

### M0.2b 第三批补充：配置、窗口匹配和忽略规则（源码 `f73f0db0`）

新增 17 条静态链路，累计 68 条；没有新增 MCP 业务能力。此处特别区分编辑草稿、MAP_PROCESSINFO、自动匹配读取的磁盘配置和实际 HWND／Worker 状态。拟定用例仍未运行；下列静态差异不能当作已复现故障或已完成修正。

| ID／阶段 | GUI 入口与实际处理 | 状态、持久化及已知边界 | 共用操作及独立验收要求 |
|---|---|---|---|
| CFG-LOAD／M2-B | 配置弹出列表 applyPopupSelection → textActivated → loadSelectedSettingGroup → loadKeyMapSetting 及共通优先尾部。Qt6.8.3／Qt5.15.2 均使用 textActivated | 显示描述与实际组名分开。单改索引不会加载。加载会重建 Tab／源表／宏。238 共用 GUI 加载与结束核对，241 扩展为支持无未保存变更的普通组、全局组 `QKeyMapperGlobalSetting` 与干净空白来源互转，保持 INI 与启动选择及空 `group` 拒绝 | 238 选验普通组切换／重载／坏组恢复／草稿拒绝／冷读；241 [Gemini] 补验缺省与有效 `QKeyMapperGlobalSetting`、冷空白加载普通/全局、损坏全局恢复普通/空白及私有 GUI 双向控件状态；`REVIEW-FIX-241-ROOT-THRESHOLDS [Gemini]`（接续 `e94536d9`/`781d0965`）改为经 `reloadRootBlankSettingGroup()` 按磁盘 `[General]` 重载干净空白来源并在 `loadKeyMapSetting()` 经 `setGamepadThresholds()` 原子恢复 12 项阈值，经 `run7` 9 轮实测 `[General]` 非默认 `7/11/F12`＋`LT 70/40/20` 与 `McpSaved` 回退 `50/30/15` 全 27 项高级控件快照一致、`has_unsaved_changes=false`、立即重载 `McpSaved` 与显式 `load_empty` 仍置脏（禁用 FakerInput 连接）。开启 FakerInput 连接、打开编辑窗、监视中及 Win10 待验 |
| CFG-EMPTY／M2-B | 用户选择空白配置 → 组合框槽的空文本分支 → `selectEmptySettingGroup` → `loadEmptyMapSetting` | 清理／重建当前 Tab、宏／同步组备注、MAP_PROCESSINFO 和窗口条件，重置列出的映射参数／快捷键（含 `Key2Mouse_PollingInterval`、`ShowWindowPointKey`/`ShowScreenPointKey`、自定义提示、手柄阈值/触摸板及 `brakeThresholdDoubleSpinBox`）并恢复 `selectSettingCustomIconButton`／`ProcessIconAsTrayIconCheckBox` 等可编辑状态；不删 INI 已存组，交互式清空后 `has_unsaved_changes=true` | 240 [Gemini] 提取共用 `selectEmptySettingGroup`，正式 Rust `configuration.load_empty`＋双 Qt 组件＋私有 GUI 探针选验权限、确认、脏草稿／陈旧拒绝、控件恢复、保存及无 `SettingSelect` 冷空白重载；REVIEW-FIX-241-RESET [Gemini] 补全配置级控件默认重置并通过 `run6` 非默认坏组回退实测（禁用 FakerInput 连接）。开启 FakerInput 连接与 Win10 待验 |
| CFG-REMOVE／M2-B | 配置弹出列表删除 → removeSettingByName → removeSettingByIndex → 确认 | IDLE，空白／GlobalSetting 受保护。删组、顺序项及必要启动选择后同步，失败恢复待写值。删除非当前组保留加载源与草稿；删除当前普通组按 GUI 规则自动切换加载接替配置 | 236/237/239 选验非当前普通组删除、清除 `SettingSelect` 与写失败保护；**`CFG-TRANSFER-EXT-283 [Gemini]` 扩展支持标准实例无未保存更改时的当前普通组删除**（预览报告 `removes_current_group`/`previous_group`/`next_group`，`apply` 释放锁后经 `removeSettingByIndex(..., false, true)` 自动切换重载接替配置；脏草稿返 `unsaved_changes`，演示模式返 `unsupported_mode`，损坏接替组如实返 `save_catalog_refresh_failed`；PC-W11 私有桌面 `run5` 与双 Qt INI 读回通过，禁用 FakerInput 连接，待 Codex 复核）。右键入口、监视中删除及 Win10 待验 |
| CFG-ORDER／M2-B | 配置弹窗按钮、菜单和快捷键 → moveSettingSelectOrderEntry。复位经确认清除自定义顺序 | IDLE 和普通组，根 SettingSelect_OrderList 同步后刷新，保留选择、草稿及同名配置组 | 232／234 真 GUI 和 235 正式 Rust 的移动／复位、显式确认、占用、旧修订及双 Qt 读回通过。物理拖拽、真实监视和 Win10 待验 |
| CFG-EXPORT／M2-A | 导出按钮 → SettingTransferDialog::ExportMode 采集组／文件 → exportSelectedGroups | 数据来自固定磁盘 CONFIG_FILENAME，未保存草稿不在导出中；只拷选择组，General 仅显式选择时包含。通过 QSettings childKeys 逐组复制，未知组跳过；目标已有多余键不清除 | 222/223 选验普通组导出；**`CFG-TRANSFER-EXT-283 [Gemini]` 扩展 `qkm_export_configurations` 支持精确组名 `QKeyMapperGlobalSetting` 与 `General`**（修复根区无 `/` 键 `[General]` 分组编码，拒绝错误大小写及磁盘缺失组，经双 Qt 6.8.3/5.15.2 读回 `export_all3.ini` 与演示模式零写盘验证，禁用 FakerInput 连接，待 Codex 复核）。原生文件选择器与 Win10 待验 |
| CFG-IMPORT／M2-A | 导入窗口采集组／文件 → importSelectedGroups → 同名组确认 → 写固定 CONFIG_FILENAME → 重载及界面／设备状态刷新 | 逐组 childKeys 合并，目标未在源中出现的键保留；外部绝对路径与根区 `[General]` 仍受安全守卫约束，防止高权限任意 INI 写入 | 226/228～231 选验未加载普通组两阶段导入与保存；**`CFG-TRANSFER-EXT-283 [Gemini]` 扩展 `configuration.import`/`save_import`**：支持 `QKeyMapperGlobalSetting`、应用内合法相对图标／Tab 图片（复用 `isSafeInAppRelativeImageSyntax`，继续拦截外部路径／穿越／`ProcessInfo_FilePath`／全局自定义图标）、`AutoStartMappingChecked`（演示禁）与 `EnableSystemFilterKeyChecked`；新增 `MacroList`/`KeyMapData_*`/`CommonMappingData` 全量 `Run(...)` 与 `SendOnMapping*` 拦截；支持标准实例无未保存更改时覆盖当前已加载组并在保存后自动重载（以 `buildSettingSelectDisplayData` 刷新图标）；PC-W11 私有桌面 `run5` 6 阶段与双 Qt INI 读回 `changed_other_keys=0` 通过（禁用 FakerInput 连接，待 Codex 复核）。根区 `General` 导入（按安全边界拒绝）、原生选择器与 Win10 待验 |
| WIN-CRITERIA／M2-B | 主窗进程／标题／类名文本 textEdited 与三种模式 currentIndexChanged → dirty；confirmProcess／WindowTitle／ClassNameLineEdit 对 RegexMatch 的非法表达式仅提示 | 模式 Ignore／Equals／Contains／StartsWith／EndsWith／RegexMatch=0…5。实际 matchForegroundWindow／updateHWNDListProc 使用 MAP_PROCESSINFO 缓存串与当前模式；手工编辑框不直接写缓存，saveKeyMapSetting 写组内字符串／模式后重载。大小写按现有 QString 默认，不能套用全屏白名单的不区分大小写规则；非法 regex 不匹配 | 249 [Gemini] `configuration.set_window_match_criteria`＋`get_state.window_match_criteria`（含 `editable` 与 `cached`）；预览按模式 0..5 校验非空正则，应用以 `setText`＋`markSaveSettingDirty()` 与 `setCurrentIndex` 更新草稿且不提前改缓存，并在全局配置禁用；REVIEW-FIX-241-249 [Gemini] 为状态与预览新增 1024 UTF-16 安全截断及 `truncated_fields`（含全量 UTF-8 SHA-256），经 `run3` 实测 3×16,000 汉字旧配置受控于 256 KiB 预算内、保持可编辑与双 Qt 读回 `changed_other_keys=0`（禁用 FakerInput 连接）。运行时 6 模式对真实窗口匹配与 Win10 待验 |
| WIN-DISPLAY／M2-B | checkDisplayModeComboBox currentIndexChanged → dirty；Ignore=0／Fullscreen=1／Windowed=2 | 配置组 PROCESSINFO_DISPLAYMODE_MATCH_INDEX；displayModeMatches 用实际前台窗口的 isWindowFullscreen 结果判断；当前匹配、自动选配置及进程表双击选择都涉及此条件，后两者的候选规则不同 | 217 选验私有真 GUI 三档及 dirty、正式 Rust 草稿、显式保存和独立进程恢复。实际 HWND、其他条件为空、自动候选优先级及前台变化另验 |
| WIN-PROCESS-SELECT／M2-B | 进程表真实双击 → on_processinfoTable_doubleClicked，IDLE／表格启用守卫；从行取 PID、HWND、标题、类名，查询实际路径和显示模式 | 未按物理左 Ctrl 时先 matchSavedSettings，可能加载已有配置；没有匹配时设置空白选择及默认条件，再 setMapProcessInfo、图标及文本／tooltip；dirty 由既有控件信号决定，setText 本身不发 textEdited。空标题另把编辑串转为空串正则并切 RegexMatch，此时缓存原值和编辑串仍不同。必要时既有逻辑临时尝试 SeDebugPrivilege，不能据旧行直接信任已复用 PID／HWND；全函数不是单纯设置文本 | 共用经核实的目标进程／窗口快照和“尝试加载已有配置”明确意图，GUI 采集 Ctrl，MCP 不伪造键态。EQ-WIN-PROCESS-SELECT 覆盖失效行／进程退出、同 PID 新进程、无路径、空标题、已匹配及未匹配、草稿保护与实际缓存／图标；扩大权限或前台操作另按既定规则 |
| WIN-RESTORE-PATH／M2-B | restoreProcessPathButton → on_restoreProcessPathButton_clicked → 路径非空且与编辑串不同 → 确认后 setText | **已实现并选验（`WIN-RESTORE-PATH-255 [Gemini]`）**：提取共用 `QKeyMapper::restoreProcessPathToProcessLineEdit()`（恢复绝对路径并同步调用 `markSaveSettingDirty()`，重构 `on_restoreProcessPathButton_clicked()` 复用该函数从而修正原 GUI `setText` 不触发 `textEdited` 漏标 dirty 的信号差异），新增 `get_state.restore_process_path` 与 `configuration.restore_process_path.{preview,apply}`（标准/演示双模式开放，预览标明 `updates_cached_process_info_immediately=false`）；Qt6 Release (`9B606FB3`) 零警告、Rust (`3310AD10`, `cargo test` 23+19 passed + 双协议 6 组 PASS)、双 Qt 组件 (`568835D0`/`B7955C2C`) 各 4 passed、私有桌面隔离产品 `1E56ABBC`（运行副本禁用 FakerInput 分配与连接，开启 FakerInput 连接的运行待验）`run4` 全场景通过（GUI 取消保持 clean / 确认置 dirty / 相同路径无弹窗、只读与确认守卫、未保存不改 `cached.file_name`、保存重载刷新缓存、无存储路径返回 `invalid_target`、全局配置返回 `unsupported_capability`、双 Qt 6.8.3 / 5.15.2 读回器 `9317E5D7`/`4ACA411E` `changed_other_keys=0`）；实际窗口匹配切换与 Win10 待验 | 共用明确恢复及 dirty 同步；EQ-WIN-RESTORE-PATH 已覆盖空／相同路径、取消、与当前匹配串不同、dirty 修正、保存缓存更新、冷启动及禁用/演示守卫 |
| WIN-AUTOSTART／M2-B | autoStartMappingCheckBox stateChanged → 联动禁用／启用“发送到相同窗口”，另 toggled → dirty；此 UI 文案为“自动匹配前台” | 配置组 AUTOSTARTMAPPING_CHECKED 存 CheckState；matchAutoStartSaveSettings 从磁盘读取且只认 Qt::Checked，按三条件具体程度优先、并列偏显式显示模式，再受现有组遍历顺序影响。全局自动回退另读 s_GlobalSettingAutoStart；并非此开关一勾就启动引擎，也不是进程启动自动运行开关 | 250 [Gemini] 标准模式专属 `configuration.set_auto_match_foreground`＋`get_state.auto_match_foreground`（`enabled`/`check_state`/`editable`/`global_saved_auto_start`/`send_to_same_windows_editable`），覆盖普通/Common Tab/空白/全局及旧 `PartiallyChecked(1)` 状态转换与联动预览，同步修正 `loadKeyMapSetting()`/`loadEmptyMapSetting()` 跨配置切换后 `sendToSameTitleWindowsCheckBox` 启用态滞后问题；私有桌面 `run5` 7 场景＋双 Qt 6.8.3／5.15.2 读回 `changed_other_keys=0` 通过（禁用 FakerInput 连接），`main.cpp:596` 演示模式禁用与 `unsupported_capability` 已核。真实多窗口优先级匹配、热切换命中与 Win10 待验 |
| WIN-SAME-WINDOWS／M2-B | sendToSameTitleWindowsCheckBox toggled → dirty；autoStartMappingCheckBox 勾选或全局配置下界面禁用，底层勾选值可保留 | 配置组 SENDTOSAMEWINDOWS_CHECKED；getSendToSameTitleWindowsStatus 同时要求“未自动匹配”且本项勾选。updateHWNDListProc 按实际条件枚举 s_last_HWNDList／当前目标；Worker 相应后台键鼠发送路径遍历该列表，不等于所有输入后端都广播 | 251 [Gemini] `configuration.set_send_to_same_windows`＋`get_state.send_to_same_windows`（`enabled`/`effective_enabled`/`editable`/`blocked_by_auto_match`/`blocked_by_global_setting`），复用 `!isEnabled()` 拒绝双锁态、`auto_match_foreground` 联动保留底层勾选值；私有桌面 `run1` 7 场景（含演示模式与 `AutoStartMappingChecked=0` 全局锁）＋双 Qt 6.8.3／5.15.2 读回 `SendToSameWindowsChecked=true`（`changed_other_keys=0`）一次性通过（禁用 FakerInput 连接）。多目标真实广播发送与 Win10 待验 |
| WIN-LAST-MATCH／M2-B | 自动匹配 recordLastAutoMatchedSetting；进入全局回退时 startLastAutoMatchedSettingTimer；停止可 switchBackToLastMatchedSetting | 临时内存组名及 timer；不记录空白／GlobalSetting，恢复前先清记录以免递归，按真实列表找组并完整 load／flush；超时清除。停止可能切换配置，故“停止完成后继续编辑原目标”仍须重新核对配置／修订 | 复用既有恢复而非新增另一套记录；EQ-WIN-LAST-MATCH 覆盖计时有效／过期、配置删除、停止恢复、重复停止不重复恢复、重连及旧目标提交拒绝。完成边界与 RUN-STOP／SRC-26 联验 |
| IGNORE-UPSERT／M2-B | 忽略规则“添加／更新” → on_saveRuleButton_clicked；trim 非空名称、进程／标题／类名／描述、三模式 0…5 及 disabled → s_IgnoreWindowInfoMap[ruleName] | 按名称覆盖保持 OrderedMap 位置，内容变化才 dirty；编辑其他名称会新增，非自动重命名。名称之外该入口不阻止无条件或非法 regex；isWindowInIgnoreList 跳过 disabled／全空条件，启用条件 AND、各规则 OR，区分大小写，非法 regex 不匹配。保存到根 IGNOREWINDOWINFO_RULES 的九字段列表，完整配置保存时写盘 | 252 [Gemini] `qkm_query(entity="ignore_rules")`（含诊断 `has_effective_criteria`/`effective`/`invalid_regex_fields` 与 1024 UTF-16 有界截断及 `full_sha256`）＋`ignore_rules.upsert` 共用 `QKeyMapper::upsertIgnoreWindowInfoRule()`（标准/演示双模式均开放）；私有桌面 `run2` 全 8 场景（GUI 探针、只读分页、新增/部分覆盖原地保序、`confirm_overwrite` 守卫、无变化 `modified=false`、`isWindowInIgnoreList` 冷态命中/大小写/非法正则、2×16,000 汉字超长有界读写及双 Qt 6.8.3／5.15.2 12 规则 INI 读回 `changed_other_keys=0`）通过（禁用 FakerInput 连接）。真实前台遍历过滤、`253` 删除、`254` 恢复默认与 Win10 待验 |
| IGNORE-DELETE／M2-B | 删除按钮从 currentItem 取名称 → 确认 → OrderedMap.remove → 刷新／dirty；若编辑框正在显示该名则清编辑草稿 | **已实现并选验（`IGNORE-DELETE-253 [Gemini]`）**：提取共用 `QKeyMapper::removeIgnoreWindowInfoRules` 与 `clearEditorIfDisplayingRuleNames` 供 GUI 与 `ignore_rules.delete.{preview,apply}` 共用；修正 `loadIgnoreRulesFromINI` 基于 `userType()` 区分 `@Invalid()` 空列表（0 条）、单条 `QVariantMap`、`QVariantList` 与损坏标量回退（9 条默认）；Qt6 Release (`B854C19D`) 零警告、Rust (`56F850C1`, `cargo test` 23+17 passed + 双协议 6 组 PASS)、双 Qt 组件各 4 passed、私有桌面隔离产品 `ED74BAC4`（运行副本禁用 FakerInput 分配与连接，开启 FakerInput 连接的运行待验）`run4` 全场景通过且双 Qt INI 读回 `changed_other_keys=0`；GUI `currentItem` vs 可见选择一致性未改按原状保留，Win10 与 FakerInput 开启运行待验 | 共用明确名称／确认及结果；EQ-IGNORE-DELETE 已覆盖草稿保持／清理、取消、7→1→0 冷启持久化、实时匹配恢复及损坏标量回退 |
| IGNORE-DEFAULTS／M2-B | 恢复默认按钮 → 全量替换确认 → initIgnoreWindowInfoList → 列表／编辑区刷新及 dirty | **已实现并选验（`IGNORE-DEFAULTS-254 [Gemini]`）**：提取 `applyDefaultIgnoreWindowInfoDescriptions`、`QKeyMapper::buildDefaultIgnoreWindowInfoList()`、`QKeyMapper::ignoreWindowInfoMapsEqual()` 与共用 `QKeyMapper::restoreDefaultIgnoreWindowInfoRules` 供 GUI 与 `ignore_rules.restore_defaults.{preview,apply}` 共用（运行期恢复即带当前语言默认描述，仅发生真实变化时返回 `modified=true` 并置 dirty）；Qt6 Release (`6390162F`) 零警告、Rust (`8C059B96`, `cargo test` 23+18 passed + 双协议 6 组 PASS)、双 Qt 组件各 4 passed、私有桌面隔离产品 `E649BD7B`（运行副本禁用 FakerInput 分配与连接，开启 FakerInput 连接的运行待验）`run1` 全部 9 次产品运行一次通过（GUI 取消/确认与草稿清空、只读与确认守卫、增删改后全量替换与无变更二次判别、9 规则冷启恢复匹配、中英日三语描述互异、双 Qt INI 读回 `changed_other_keys=0`、`--demo-configuration-only`）；Win10 与 FakerInput 开启运行待验 | 共用明确全量替换及影响预览，保存仍由意图决定；EQ-IGNORE-DEFAULTS 已覆盖取消、自定义删除与改写还原、九条默认／未禁用状态、三语言描述、有效忽略恢复及冷启动 |
| IGNORE-EDITOR／M2-B | 规则双击 → loadRuleToUI；清空按钮可确认后 initRuleWindowInfoArea | 仅编辑区草稿，不改变 OrderedMap 或磁盘。默认模式为进程／标题 Contains、类名 Ignore，清除五段文本并取消 disabled；名称 textChanged 只改变“添加／更新”文案 | 仅在必要 UI 会话能力中暴露明确选中／清草稿；业务 upsert 不依赖用户当前编辑框。EQ-IGNORE-EDITOR 比较清空确认、未提交内容、列表源未变、关闭再打开及与 MCP 业务更新并发 |

配置迁移、组级导入及恢复不能绕过能力覆盖／停止守卫：General 或普通组可能包含驱动、输入、通知、窗口和全局项，必须先通过共用解析形成已声明能力的完整变更清单，拒绝或明确报告尚未支持的内容，不能将现有 INI 复制函数直接变成高权限远程写任意键的入口。

### 首个编辑闭环的参数补充：SRC-65

PC-W10／a8b8a6fa 的解析及 GUI 链路，当前 WRITE-64 候选不改这些函数。本节补充 MAP-ADD／MAP-EDIT 的参数事实，不新增关键链路或已开放能力计数；帮助／schema 尚待产品接入。状态限制仍由共用操作执行，下面的键串校验函数本身不能代替 IDLE／清理守卫。

| 参数／入口 | 当前源码约束及实际处理 | MCP 接入及待验要求 |
|---|---|---|
| 键名与组合；主窗口录入／映射项更新 | validateOriginalKeyString／validateMappingKeyString 共用 QItemSetupDialog 的有效键名集合；集合来自真实主窗口列表，映射集合另移除仅可作语法的分隔符／前缀／函数占位项。原始组合以 + 拆分并拒绝重复；特殊原始键、SendOn 及 VButton 不可直接加入组合。`KEY-SYNTAX-282 [Gemini]` 补齐 `update_rowindex == -1` 新增路径的显式成对校验参数 | **`KEY-SYNTAX-282 [Gemini]` 与 `START-STOP-EXT-286 [Gemini]` 已接入并选验（PC-W11，待 Codex 复核）**：`mapping.add`/`update`/`apply_mapping_code`、`macro.*` 与 `mapping.start` 开放安全扩展键语法（组合键、长按／双击、`VButton{...}`、多段序列、`Repeat{...}`、`OnlyOnce{...}`、`SendText(...)`、`Macro(...)`/`UniversalMacro(...)`、`Burst`/`Lock`/`SendTiming`/`SendMessage`/`IbInput`），并显式拦截 `Run(...)`（含传递宏链与 `kMaxVisits=4096` fail-closed）、`SendOnMapping*` 与 `FakerInput`；私有桌面 `286 run6` 通过 9 条扩展行启停／幂等重放／清理与 5 类受限组全阻断（不触发真实系统键鼠输入），真实匹配发送待另验 |
| 原始键设备／按压后缀；键盘／鼠标选择、按压类型与 pressTimeSpinBox | 单键解析接受一位 @0～@9；设备语法不证明驱动或设备可用。⏲N／✖N 为 1～9999 ms、默认按压框 500 ms，拒绝前导 0。VButton 的组合／按压有专用拒绝；`KEY-SYNTAX-282 [Gemini]` 已在 `validateSingleOriginalKeyWithoutTimeSuffix` 显式拒绝 `VButton{...}@0..@9` 设备后缀。部分触摸板原始键另有限制 | 单位明确为 ms，语法校验已接入 `KEY-SYNTAX-282 [Gemini]`；真实设备／驱动可用性与运行态触发另验 |
| 映射等待；waitTimeSpinBox → 添加槽／键串解析 | GUI 范围 0～999999 ms；0 表示不追加等待后缀，字面 B⏱0 及前导 0 被拒绝。实际后缀 B⏱N 或 B⏱(min~max) 两端为 1～999999 ms、min≤max；部分功能键不追加该后缀 | 扩展序列与随机等待 `A⏱(20~40)` 语法校验与空白规范化已接入 `KEY-SYNTAX-282 [Gemini]`；真实运行时序待验 |
| 序列／宏；映射键列表、validateSingleMappingKey 及展开 | 空段、重复组合（含去修饰后重复）拒绝；当前完整序列校验要求段数严格小于 KEY_SEQUENCE_MAX=1000000。宏语法通过不检查其存在，存在性在运行展开处理；`KEY-SYNTAX-282 [Gemini]` 通过 `analyzeAutomationMappingSequence`（带环路检测与 `kMaxVisits=4096` 上限）及 `macro.import` 两遍扫描检查依赖与 `Run(...)` 阻断 | 预览输出 `macro_dependencies` 与 `unresolved_macros`，明确不以语法成功保证运行效果；扩展宏实际执行延至 `START-STOP-EXT-286` 及后续运行态验证 |
| 连发／重复；映射项窗口的 SpinBox／更新入口 | 连发按住／间隔各 1～99999 ms，默认 40／20；重复模式 0 无／1 按键／2 次数，次数 0～99999999、默认 1，次数模式 0 为无限。Macro(name)xN 的语法重复与本字段不同；`KEY-SYNTAX-282 [Gemini]` 提取共用 `computeBurstAndLockEligibility` 统一校验 | 跨字段 `SendTiming`/`KeySeqHoldDown`/`RepeatMode`/`Burst`/`Lock` 资格校验已覆盖 `mapping.update` 与 `mapping.apply_mapping_code`；真实连发／重复输出待验 |
| 添加位置与副作用；on_addmapdataButton_clicked → insertNewMappingData | 添加槽包含键名生成、等待／触发后缀和互斥选择；insertNewMappingData 读取物理 Shift／当前选区决定插入位置，刷新、重选及可能打开编辑窗。两者不能作为纯预览 | 共用提交接收明确目标和位置，GUI 仅采集手势；预览不调用插入或冲突修复函数。比较数据／Pure／dirty／通知及磁盘，继续 EQ-MAP-ADD／EQ-INSERT-PREVIEW |

局部差异收口说明（`KEY-SYNTAX-282 [Gemini]`）：原静态差异 `VButton{Button1}@0` 绕过外层设备后缀拒绝分支的问题已在 `validateSingleOriginalKeyWithoutTimeSuffix` 显式修复，并经 `gui_baseline` 与 `security_block`（`VButton{Bad}@0` 返回 `invalid_arguments`）实测通过。

### 动态菜单与事件入口补充

对主窗口、宏列表、序列编辑、Tab 设定、VButton 面板及忽略规则源码进行 `addAction` 静态搜索得到 136 处匹配，其中包含重复入口、动作组、注释或辅助加入操作；**不是 136 个独立能力**。以下按用户意图归并，全部尚待逐操作完整链路核对；不能只扫描 `.ui` 就声明全覆盖。

| 稳定 ID | 实际入口／用户意图 | 源码锚点／阶段／验收关注 |
|---|---|---|
| ACT-TAB-ADD | 菜单、快捷键、表格右键添加空白 Tab | 主窗口构造及表格 `contextMenuEvent`；M2-A；TAB-ADD-169 以真实表格菜单和正式 Rust 选验默认名、新表激活、零本地行、共通继承、旧引用和保存重载 |
| ACT-TAB-COPY | 复制当前 Tab | TAB-COPY-170 私有真菜单及 Rust 选验，覆盖顺序、重名、当前表保留、禁用行、宏引用、共通与保存重载 |
| ACT-TAB-DELETE | 删除当前／指定 Tab | TAB-DELETE-171 选验当前普通源、取消、共通／最后一表保护、接替与热键索引。非当前表待验 |
| ACT-TABLE-CLEAR | 清空当前表 | `clearCurrentMappingTable`／`tab.clear`，TAB-CLEAR-173 选验整源、明确确认与保存重载 |
| ACT-TABLE-EXPORT | 导出映射表 | `exportMappingTableByTabIndex`／`exportKeyMappingDataToFile`；M2-A；导出内存还是磁盘、覆盖与文件权限 |
| ACT-TABLE-IMPORT | 导入映射表 | `importMappingTableByTabIndex`／`importKeyMappingDataFromFile`；M2-A；219／220 选验追加、校验、跨表确认、草稿和保存冷读 |
| ACT-VIEW-PROCESS | 显示／隐藏进程列表 | `m_ActionShowProcessList`／`applyProcessListVisibleSetting()`；M2-B；`SET-GENERAL-UI-269 [Gemini]` 已通过 `general.set_ui_preferences.show_process_list` 与 `get_state.general_ui_preferences` 选验布局切换、dirty、冷启及双 Qt INI 读回（禁用 FakerInput 连接），待 Codex 复核 |
| ACT-VIEW-POINT | 显示／隐藏坐标拾取 | `m_ActionShowPointPicker`；M2-B／M3-A；实际采集和真实输入权限 |
| ACT-VIEW-CATEGORY | 显示／隐藏分类列 | `setCategoryColumnVisible`；M2-A；187 选验列、清除当前筛选、草稿与保存冷读 |
| ACT-VIEW-NOTES | 显示／隐藏映射备注 | `m_ActionShowNotes` 及表格右键；M2-A；187 选验原键旁实际文字及保存冷读 |
| ACT-VIEW-FLOATING | 显示／隐藏悬浮列 | `m_ActionShowFloating`；187 选验表格列和保存冷读，实际悬浮按钮开关另验 |
| ACT-VIEW-DISABLED | 显示／隐藏禁用行 | `m_ActionHideDisabled`；M2-A；186 选验真实菜单、多表、分类筛选叠加和保存冷读，选区恢复另验 |
| ACT-CATEGORY-FILTER | 分类多选／全部／无匹配／空白分类 | `initCategoryFilterControls`／`showCategoryFilterPopup`；M2-A；185 双 Qt 私有 GUI 和 Rust 选验视图、可见行守卫及源／INI 不变 |
| ACT-CATEGORY-ASSIGN | 选定分类／输入新分类／批量分类 | 表格 `contextMenuEvent` 的内嵌文本和 QWidgetAction；M2-A；183～184 选验当前可见源行单条／同源批量赋值、清空、混源及隐藏拒绝、筛选选项和保存冷读 |
| ACT-MAP-STATE | 单项／批量启用禁用、连发开关、锁定开关、浮动按钮开关 | 表格状态菜单与 `keyMappingTableItemCheckStateChanged`；188～194 选验连发／锁定、发送时机、序列、输入与高级选项的配置和冷读，实际输出及悬浮动作另验 |
| ACT-MAP-TRIGGER | 普通／长按／双击及时间的单项／批量更改 | 195～196 真菜单与正式 Rust 单行／批量选验时长、整批冲突拒绝、明确确认、保存和冷读；运行触发另验 |
| ACT-MAP-ORDER | 上移、下移、置顶、置底及拖拽 | `selectedItemsMove*`／`keyMappingTableDragDropMove`；M2-A；单行和连续行的相邻／两端移动共用 GUI；排除筛选、跨表和共通，拖拽待验 |
| ACT-MAP-COPYPASTE | 复制／向顶部、尾部、上方、下方插入 | 197～201 普通／共通源及当前目标复制选验。共通目标预览连带禁用并独立确认，普通目标沿现有继承规则，保存及冷读通过 |
| ACT-MAP-CODE | 复制映射码／应用剪贴板映射码 | 表格／映射项窗口；M2-A；`MAP-CODE-281 [Gemini]` 已接入严格类型化 `mapping.apply_mapping_code`（拒绝未知字段、非空非法颜色、超界数值与跨字段非法组合；顺修 `MAPPINGCODE_COLOR_FIELDS` 准星默认色 `*_DEFAULT_QCOLOR` 缺陷），`KEY-SYNTAX-282 [Gemini]` 已扩展支持扩展键改键并阻断修改或写入含 `Run(...)`/`SendOnMapping*` 行；剪贴板快捷键交互仍待 |
| ACT-MAP-EDIT | 双击／右键编辑、打开单项／表格／浮动按钮设定 | 表格 `contextMenuEvent` 和事件处理；M1／M2；焦点、未提交编辑与明确源目标 |
| ACT-COMMON-JUMP | 从显示的共通映射跳转其真实源表 | 表格 `jumpToCommonAction`；M2-A；不把显示位置作为来源身份 |
| ACT-KEYLIST-COLLECTION | 键名复制／追加、收藏添加删除、收藏管理／清空、最近项目清空／搜索／返回 | `KeyListComboBoxPopup::show*Menu` 及构造；M2-B；作用范围、立即持久化与隐私 |
| ACT-CONFIG-ORDER | 配置上移、下移、置顶、置底、删除、排序模式／搜索 | `SettingSelectComboBoxPopup::showMainListMenu` 及构造；M2-B；列表显示名与配置真实名称、草稿及持久化 |
| ACT-CONFIG-ICON | 选择配置自定义图标／恢复默认 | `showSelectSettingCustomIconButtonContextMenu`；M2-B；外部文件、图标缓存和保存范围 |
| ACT-TAB-IMAGE | 选择 Tab 图片／恢复默认 | `QTableSetupDialog::showSelectCustomImageButtonContextMenu`；M2-B；路径、图像加载、实际显示 |
| ACT-START-MODE | 仅开始／保存并开始模式选择 | `initMappingStartActionMenu`；M1／M2-B；模式设置与一次开始意图、Ctrl 覆写区别 |
| ACT-SCALE-MENU | 菜单中的各缩放选项 | `initScaleMenu`；M2-B；必须汇入 SET-SCALE 真实处理 |
| ACT-TRAY | 托盘开始停止／显示隐藏／退出 | `initSysTrayIcon` 及各 handler；M1／M2-B；复用明确状态语义，退出不作为强制结束接口 |
| ACT-FLOAT-STYLE | 浮动按钮设定、复制样式码、应用剪贴板样式、保存 | 主窗口 `eventFilter`（15936）；M2-B；`UI-FLOAT-267`＋`UI-FLOAT-SYNC-268 [Gemini]` 已接入单行样式/`style_code` 与同步组说明设置及保存 |
| ACT-FLOAT-MOVE | 浮动按钮移动／同步组移动 | 同上；M2-B／M3-A；`UI-FLOAT-SYNC-268 [Gemini]` 已接入 `mapping.move_floating_button_sync_group`（Common 双向联动与 `-50000..50000` 夹紧）；真实拖动反馈与坐标浮标绘制待验 |
| ACT-FLOAT-FLAGS | 穿透／置顶／提示开关、全局拖动坐标开关 | 同上；M2-B；`UI-FLOAT-267`＋`UI-FLOAT-SYNC-268 [Gemini]` 已覆盖单行属性与全局拖动坐标开关（`general.set_floating_button_drag_coordinate`）；运行时右键菜单与瞬时窗口属性联动待验 |
| ACT-FLOAT-VISIBILITY | 隐藏单个／全部、显示全部浮动按钮 | 同上；M2-B；手工隐藏标记与自动开始／停止显示规则 |
| ACT-PANEL | VButton 面板设定／保存／移动 | `QVButtonPanel::showPanelContextMenu`；M2-B；运行面板状态与保存分离 |
| ACT-MACRO | 普通／通用宏编辑、载入、序列编辑；排序／复制／四种插入／删除；宏表导入导出及分类筛选 | `MacroListDataTableWidget::contextMenuEvent`、`QMacroListDialog`；M2-A；`202～212` 已接 `macro.upsert`/`delete`/`export`/`import`，`MACRO-OPS-279 [Gemini]` 已接 `macro.move`（连续段上/下/置顶/置底）、`macro.duplicate`（同/跨作用域四位点复制与三语唯一副本名）及 `macro.rename`（原地改名保留引用）；分类筛选 UI、拖拽与扩展宏语法（含 `Run(...)` 显式门禁）仍待 |
| ACT-SEQUENCE | 序列编辑／载入／排序／复制／替换／四种插入／四种空白插入／删除／撤销重做／确认取消 | `MappingSequenceEditTableWidget::contextMenuEvent`、`QMappingSequenceEdit`；M2-A；`MAP-COMMENTS-278 [Gemini]` 已接入单行按下/抬起分段备注 `mapping.set_key_comments`（`QMappingSequenceEdit::normalizedSegmentComment()` 规范化与 `SendTiming` 守卫，补齐 `collectMappingTableSaveValues` `97/97`）；序列弹窗交互草稿与撤销/重做及复杂序列结构编辑仍待 |
| ACT-PROCESS-COPY | 进程列表信息复制和选中目标载入窗口条件 | `ProcessInfoTableWidget::contextMenuEvent` 及主窗点击事件；M2-B；快照与窗口销毁竞态 |
| ACT-COLOR-RESTORE | 颜色选择器右键恢复默认 | `ColorPickerWidget`；M2-B；预览／提交／取消和消费者联动 |
| ACT-CONFIG-TRANSFER | 配置导入／导出文件选择、配置组多选及确认／取消 | `SettingTransferDialog`／`GroupSelectionWidget`；M2-A；222／223 验真实 GUI 及正式普通组导出。224 真 GUI 验普通组失败保护。226／228～230 验有界解码、同名合并、独立草稿、固定 INI 保存、写失败草稿保留和正式 Rust 冷读。231 验无输入监视、停止清理和旧草稿失效。现限未加载普通组，路径、自动匹配和系统筛选键受限；General、全局及排序续接 |

后续还须对照键盘快捷键、拖拽、表格直接编辑、首选项即时保存、状态／设备按钮及手册覆盖表补漏。宏／序列行暂以动作族归并，不计作逐动作契约完成。原始键／宏录制、真实设备枚举与运行期 DSL 的完整动作域均属于最终覆盖范围，不能用 GUI 控件扫描代替。

## 逐控件候选入口清单（源码静态快照）

扫描范围：根目录下 16 份 `.ui`。原先按常见输入控件得到 294 项；本次另补 12 个颜色控件和 10 个列表／表格／Tab 等交互容器，共 316 个 UI 定义入口。另列 C++ 构造的动态控件。它们是覆盖核对待办，不是正式 MCP 能力，也不是业务链路已完成。

稳定定位 ID 的前缀表示界面归属，后缀沿用 objectName／成员名。显示名可随语言变化，ID 不依赖翻译和行号。一个业务能力可以有多个入口；一个设置也可能需要几个控件共同提交。普通／自定义通知复用同一个 UI 定义，正式命令另带明确实例作用域。

“绑定线索”来自自动槽命名和手动 connect 静态定位，可能同时包含调用位置、兼容分支或停用代码，需结合现有信号、编译条件及调用者核对；未找到线索不代表没有实现。XML 原始值可能被构造代码、加载或联动覆盖，不得直接发布为 API 参数约束。只读状态也可能在 C++ 动态设置。所有未在前述关键链路覆盖的项目，其业务提交、有效状态、持久化和用例仍为待追踪。

### crosshair（14 项）

定义：[qcrosshairsetupdialog.ui](../../QKeyMapper/qcrosshairsetupdialog.ui)；绑定：[qcrosshairsetupdialog.cpp](../../QKeyMapper/qcrosshairsetupdialog.cpp)。

| 稳定定位 ID | 控件类型／原始文案 | 绑定线索（该 cpp 的基线行号） | UI 声明线索 |
|---|---|---|---|
| `U-crosshair/centerColorPicker` | ColorPickerWidget | `connect colorChanged @56` | 静态见 UI-003；`UI-CROSSHAIR-265 [Gemini]` 已接入 `mapping.set_crosshair`／既有 `qkm_query(mappings)` 14 项 `KeyMapData_Crosshair_*`（`"default"`/`#RRGGBB`，Qt6 `61BB5E30`／Sidecar `2F9E3033`／双 Qt 组件／私有桌面 `run6` 与双 Qt INI 读回 `44BBDBE9`/`1BFCE2B7` `changed_other_keys=0` 通过，支持普通与 Common Tab，运行副本禁用 FakerInput 连接，实际屏幕叠加绘制与 Win10 待验） |
| `U-crosshair/centerSizeSpinBox` | QSpinBox | `on_centerSizeSpinBox_editingFinished @309` | `UI-CROSSHAIR-265 [Gemini]` 已接入（`1..500`，私有 GUI 探针/边界/冷启读回通过） |
| `U-crosshair/centerOpacitySpinBox` | QSpinBox | `on_centerOpacitySpinBox_editingFinished @326` | `UI-CROSSHAIR-265 [Gemini]` 已接入（`0..255`，UI 隐藏控件仍读写与 INI 持久化；边界/冷启读回通过） |
| `U-crosshair/showCenterCheckBox` | QCheckBox；Show Center | `on_showCenterCheckBox_stateChanged @224` | `UI-CROSSHAIR-265 [Gemini]` 已接入（布尔，私有 GUI 探针/边界/冷启读回通过；实际叠加显示待验） |
| `U-crosshair/crosshairColorPicker` | ColorPickerWidget | `connect colorChanged @57` | `UI-CROSSHAIR-265 [Gemini]` 已接入（`"default"`/`#RRGGBB`，边界/冷启读回通过；实际叠加染色待验） |
| `U-crosshair/showTopCheckBox` | QCheckBox；Show Top | `on_showTopCheckBox_stateChanged @241` | `UI-CROSSHAIR-265 [Gemini]` 已接入（布尔，边界/冷启读回通过；实际叠加显示待验） |
| `U-crosshair/crosshairLineWidthSpinBox` | QSpinBox | `on_crosshairLineWidthSpinBox_editingFinished @343` | `UI-CROSSHAIR-265 [Gemini]` 已接入（`1..500`，私有 GUI 探针/边界/冷启读回通过） |
| `U-crosshair/showBottomCheckBox` | QCheckBox；Show Bottom | `on_showBottomCheckBox_stateChanged @258` | `UI-CROSSHAIR-265 [Gemini]` 已接入（布尔，边界/冷启读回通过；实际叠加显示待验） |
| `U-crosshair/crosshairLineLengthSpinBox` | QSpinBox | `on_crosshairLineLengthSpinBox_editingFinished @360` | `UI-CROSSHAIR-265 [Gemini]` 已接入（`1..900`，边界/冷启读回通过） |
| `U-crosshair/showLeftCheckBox` | QCheckBox；Show Left | `on_showLeftCheckBox_stateChanged @275` | `UI-CROSSHAIR-265 [Gemini]` 已接入（布尔，Common Tab/冷启读回通过；实际叠加显示待验） |
| `U-crosshair/crosshairOpacitySpinBox` | QSpinBox | `on_crosshairOpacitySpinBox_editingFinished @377` | `UI-CROSSHAIR-265 [Gemini]` 已接入（`0..255`，边界/冷启读回通过） |
| `U-crosshair/showRightCheckBox` | QCheckBox；Show Right | `on_showRightCheckBox_stateChanged @292` | `UI-CROSSHAIR-265 [Gemini]` 已接入（布尔，边界/冷启读回通过；实际叠加显示待验） |
| `U-crosshair/x_offsetSpinBox` | QSpinBox | `on_x_offsetSpinBox_editingFinished @394` | `UI-CROSSHAIR-265 [Gemini]` 已接入（`-5000..5000`，私有 GUI 探针/边界/冷启读回通过） |
| `U-crosshair/y_offsetSpinBox` | QSpinBox | `on_y_offsetSpinBox_editingFinished @411` | `UI-CROSSHAIR-265 [Gemini]` 已接入（`-5000..5000`，边界/冷启读回通过） |

### floating_window（9 项）

定义：[qfloatingwindowsetupdialog.ui](../../QKeyMapper/qfloatingwindowsetupdialog.ui)；绑定：[qfloatingwindowsetupdialog.cpp](../../QKeyMapper/qfloatingwindowsetupdialog.cpp)。

| 稳定定位 ID | 控件类型／原始文案 | 绑定线索（该 cpp 的基线行号） | UI 声明线索 |
|---|---|---|---|
| `U-floating_window/floatingWindow_BGColorPicker` | ColorPickerWidget | `connect colorChanged @86` | 静态见 UI-002；`UI-FWINDOW-264 [Gemini]` 已接入 `tab.set_floating_window`／`get_state.tab_floating_window`（`"default"`/`#AARRGGBB`，Qt6 `C3A78F96`／Sidecar `AE67C24E`／双 Qt 组件／私有桌面 `run3` 与双 Qt INI 读回 `7C4BFC05`/`8BE8BFC8` `changed_other_keys=0` 通过，运行副本禁用 FakerInput 连接，实际叠加渲染与 Win10 待验） |
| `U-floating_window/windowSizeSpinBox` | QSpinBox | `on_windowSizeSpinBox_valueChanged @249` | `UI-FWINDOW-264 [Gemini]` 已接入（`16..640`，私有 GUI 探针/边界/冷启读回通过） |
| `U-floating_window/windowRadiusSpinBox` | QSpinBox | `on_windowRadiusSpinBox_valueChanged @350` | `UI-FWINDOW-264 [Gemini]` 已接入（`0..320`，私有 GUI 探针/边界/冷启读回通过） |
| `U-floating_window/windowOpacitySpinBox` | QDoubleSpinBox | `on_windowOpacitySpinBox_valueChanged @310` | `UI-FWINDOW-264 [Gemini]` 已接入（`0.10..1.00` 两位小数，私有/边界/冷启读回通过） |
| `U-floating_window/referencePointComboBox` | QComboBox | `on_referencePointComboBox_currentIndexChanged @369` | `UI-FWINDOW-264 [Gemini]` 已接入（`0..11`，边界/冷启读回通过） |
| `U-floating_window/windowPositionXSpinBox` | QSpinBox | `on_windowPositionXSpinBox_valueChanged @270` | `UI-FWINDOW-264 [Gemini]` 已接入（`-50000..50000`，边界/冷启读回通过） |
| `U-floating_window/windowPositionYSpinBox` | QSpinBox | `on_windowPositionYSpinBox_valueChanged @290` | `UI-FWINDOW-264 [Gemini]` 已接入（`-50000..50000`，边界/冷启读回通过） |
| `U-floating_window/mousePassThroughCheckBox` | QCheckBox；MousePassThrough | `on_mousePassThroughCheckBox_stateChanged @330` | `UI-FWINDOW-264 [Gemini]` 已接入（布尔，私有 GUI 探针/冷启读回通过；实际鼠标穿透热点待验） |
| `U-floating_window/mousePassThroughSwitchKeyComboBox` | QComboBox | `on_mousePassThroughSwitchKeyComboBox_currentIndexChanged @388` | `UI-FWINDOW-264 [Gemini]` 已接入（`"None"`／`MultiKeyboardInputList`，拒 `"无"`/空白/非法键，冷启读回通过；物理切换热键待验） |

### general（11 项）

定义：[qgeneraladvanceddialog.ui](../../QKeyMapper/qgeneraladvanceddialog.ui)；绑定：[qgeneraladvanceddialog.cpp](../../QKeyMapper/qgeneraladvanceddialog.cpp)。

| 稳定定位 ID | 控件类型／原始文案 | 绑定线索（该 cpp 的基线行号） | UI 声明线索 |
|---|---|---|---|
| `U-general/startupPositionComboBox` | QComboBox | `connect currentIndexChanged @75` | 静态见 GEN-STARTUP-MODE；业务／运行未验 |
| `U-general/startupSpecifyPositionXSpinBox` | QSpinBox | `connect valueChanged @85` | 静态见 GEN-STARTUP-POINT；业务／运行未验 |
| `U-general/startupSpecifyPositionYSpinBox` | QSpinBox | `connect valueChanged @87` | 静态见 GEN-STARTUP-POINT；业务／运行未验 |
| `U-general/saveWindowSizeCheckBox` | QCheckBox；Save Window Size | `connect toggled @95` | 静态见 GEN-SAVE-SIZE；业务／运行未验 |
| `U-general/saveSplitterPositionCheckBox` | QCheckBox；Save Window Splitter Position | `toggled` → dirty | GEN-SAVE-SPLITTER-225 真 GUI 选验复选框、两种分区和启动恢复 |
| `U-general/tableEditModeTriggerComboBox` | QComboBox | `connect currentIndexChanged @89` | 静态见 GEN-EDIT-TRIGGER；业务／运行未验 |
| `U-general/tableInsertModeComboBox` | QComboBox | `connect currentIndexChanged @91` | 静态见 GEN-INSERT-MODE；业务／运行未验 |
| `U-general/disableGlobalMappingInFullscreenCheckBox` | QCheckBox；Disable GlobalKeyMapping in Fullscreen | `connect toggled @80` | 静态见 GEN-FULLSCREEN；244 私有控件联动＋开关与冷读选验（实际全屏匹配拦截与 Win10 待验） |
| `U-general/fullscreenGlobalMappingProcessLineEdit` | QLineEdit | `connect textEdited @93` | 静态见 GEN-FULLSCREEN-PROCESSES；244 私有保留＋清草稿 `edit*` 置 dirty＋分号列表冷读选验（实际进程放行与 Win10 待验） |
| `U-general/soundEffectCheckBox` | QCheckBox；Notification Sound | `connect toggled @99` | 静态见 GEN-SOUND；242 私有控件切换＋MCP 草稿与冷读选验（实际音效输出与 Win10 待验） |
| `U-general/globalSettingSwitchTimerSpinBox` | QSpinBox | `connect valueChanged @101` | 静态见 GEN-GLOBAL-SWITCH；243 私有控件边界与 dirty＋MCP `0`/`999999999`/`4500` 读回与冷启动选验（等待中计时、真实切换触发与 Win10 待验） |

### gyro（4 项）

定义：[qgyro2mouseoptiondialog.ui](../../QKeyMapper/qgyro2mouseoptiondialog.ui)；绑定：[qgyro2mouseoptiondialog.cpp](../../QKeyMapper/qgyro2mouseoptiondialog.cpp)。

| 稳定定位 ID | 控件类型／原始文案 | 绑定线索（该 cpp 的基线行号） | UI 声明线索 |
|---|---|---|---|
| `U-gyro/mouseXInputSourceComboBox` | QComboBox | `connect currentIndexChanged @40` | 运行约束待核 |
| `U-gyro/mouseXRevertCheckBox` | QCheckBox；X Revert | `connect toggled @52` | 运行约束待核 |
| `U-gyro/mouseYInputSourceComboBox` | QComboBox | `connect currentIndexChanged @46` | 运行约束待核 |
| `U-gyro/mouseYRevertCheckBox` | QCheckBox；Y Revert | `connect toggled @55` | 运行约束待核 |

### ignore_rules（14 项）

定义：[qignorewindowinfolistdialog.ui](../../QKeyMapper/qignorewindowinfolistdialog.ui)；绑定：[qignorewindowinfolistdialog.cpp](../../QKeyMapper/qignorewindowinfolistdialog.cpp)。

| 稳定定位 ID | 控件类型／原始文案 | 绑定线索（该 cpp 的基线行号） | UI 声明线索 |
|---|---|---|---|
| `U-ignore_rules/ruleNameLineEdit` | QLineEdit | `on_ruleNameLineEdit_textChanged @358` | 静态见 IGNORE-UPSERT；业务／运行未验 |
| `U-ignore_rules/saveRuleButton` | QPushButton；Add | `on_saveRuleButton_clicked @188` | 静态见 IGNORE-UPSERT；业务／运行未验 |
| `U-ignore_rules/ruleProcessNameMatchTypeComboBox` | QComboBox | 手动／间接绑定待逐项定位 | 静态见 IGNORE-UPSERT；业务／运行未验 |
| `U-ignore_rules/ruleProcessNameLineEdit` | QLineEdit | 手动／间接绑定待逐项定位 | 静态见 IGNORE-UPSERT；业务／运行未验 |
| `U-ignore_rules/ruleWindowTitleMatchTypeComboBox` | QComboBox | 手动／间接绑定待逐项定位 | 静态见 IGNORE-UPSERT；业务／运行未验 |
| `U-ignore_rules/ruleWindowTitleLineEdit` | QLineEdit | 手动／间接绑定待逐项定位 | 静态见 IGNORE-UPSERT；业务／运行未验 |
| `U-ignore_rules/clearRuleButton` | QPushButton；Clear | `on_clearRuleButton_clicked @257` | 静态见 IGNORE-EDITOR；业务／运行未验 |
| `U-ignore_rules/ruleClassNameMatchTypeComboBox` | QComboBox | 手动／间接绑定待逐项定位 | 静态见 IGNORE-UPSERT；业务／运行未验 |
| `U-ignore_rules/ruleClassNameLineEdit` | QLineEdit | 手动／间接绑定待逐项定位 | 静态见 IGNORE-UPSERT；业务／运行未验 |
| `U-ignore_rules/ruleDescriptionLineEdit` | QLineEdit | 手动／间接绑定待逐项定位 | 静态见 IGNORE-UPSERT；业务／运行未验 |
| `U-ignore_rules/ruleDisabledCheckBox` | QCheckBox；Disabled | 手动／间接绑定待逐项定位 | 静态见 IGNORE-UPSERT；业务／运行未验 |
| `U-ignore_rules/ruleListWidget` | QListWidget | `on_ruleListWidget_itemDoubleClicked @365` | 静态见 IGNORE-EDITOR；业务／运行未验 |
| `U-ignore_rules/deleteRuleButton` | QPushButton；Delete | `on_deleteRuleButton_clicked @286` | 静态见 IGNORE-DELETE；业务／运行未验 |
| `U-ignore_rules/restoreDefaultRulesButton` | QPushButton；RestoreDefault | `on_restoreDefaultRulesButton_clicked @333` | 静态见 IGNORE-DEFAULTS；业务／运行未验 |

### devices（4 项）

定义：[qinputdevicelistwindow.ui](../../QKeyMapper/qinputdevicelistwindow.ui)；绑定：[qinputdevicelistwindow.cpp](../../QKeyMapper/qinputdevicelistwindow.cpp)。

| 稳定定位 ID | 控件类型／原始文案 | 绑定线索（该 cpp 的基线行号） | UI 声明线索 |
|---|---|---|---|
| `U-devices/keyboardDeviceTable` | QTableWidget | `connect cellChanged @34` | 运行约束待核 |
| `U-devices/mouseDeviceTable` | QTableWidget | `connect cellChanged @35` | 运行约束待核 |
| `U-devices/confirmButton` | QPushButton；OK | `on_confirmButton_clicked @532` | 运行约束待核 |
| `U-devices/cancelButton` | QPushButton；Cancel | `on_cancelButton_clicked @539` | 运行约束待核 |

### item（46 项）

定义：[qitemsetupdialog.ui](../../QKeyMapper/qitemsetupdialog.ui)；绑定：[qitemsetupdialog.cpp](../../QKeyMapper/qitemsetupdialog.cpp)。

| 稳定定位 ID | 控件类型／原始文案 | 绑定线索（该 cpp 的基线行号） | UI 声明线索 |
|---|---|---|---|
| `U-item/mappingKey_KeyUpSequenceEditButton` | QPushButton；SeqEdit | `on_mappingKey_KeyUpSequenceEditButton_clicked @4407` | `MAP-COMMENTS-278 [Gemini]` 已接入单行抬起分段备注 `mapping.set_key_comments`（`key_up_mapping_key_comments`，仅 `SendTiming` `2/3/4` 允许）；序列弹窗交互草稿待核 |
| `U-item/originalKeyLineEdit` | QLineEdit | `connect returnPressed @179` | 运行约束待核 |
| `U-item/indexValueLineEdit` | QLineEdit | 手动／间接绑定待逐项定位 | readOnly=true |
| `U-item/updateMappingInfoButton` | QPushButton；Mapping Update | `on_updateMappingInfoButton_clicked @4465` | 运行约束待核 |
| `U-item/SetupDialog_MappingKey_KeyUpLineEdit` | KeyStringLineEdit | `connect returnPressed @181` | 运行约束待核 |
| `U-item/mappingKey_SequenceEditButton` | QPushButton；SeqEdit | `on_mappingKey_SequenceEditButton_clicked @4361` | `MAP-COMMENTS-278 [Gemini]` 已接入单行按下分段备注 `mapping.set_key_comments`（`mapping_key_comments`）；序列弹窗交互草稿待核 |
| `U-item/SetupDialog_MappingKeyLineEdit` | KeyStringLineEdit | `connect returnPressed @180` | 运行约束待核 |
| `U-item/oriList_SelectKeyboardButton` | QPushButton | `connect toggled @518` | checkable=true |
| `U-item/oriList_SelectMouseButton` | QPushButton | `connect toggled @520` | checkable=true |
| `U-item/oriList_SelectGamepadButton` | QPushButton | `connect toggled @522` | checkable=true |
| `U-item/oriList_SelectFunctionButton` | QPushButton | `connect toggled @524` | checkable=true |
| `U-item/mapList_SelectKeyboardButton` | QPushButton | `connect toggled @550`<br>`connect toggled @569`<br>`connect toggled @591` | checkable=true |
| `U-item/mapList_SelectMouseButton` | QPushButton | `connect toggled @552`<br>`connect toggled @571`<br>`connect toggled @593` | checkable=true |
| `U-item/mapList_SelectGamepadButton` | QPushButton | `connect toggled @554`<br>`connect toggled @573`<br>`connect toggled @595` | checkable=true |
| `U-item/mapList_SelectFunctionButton` | QPushButton | `connect toggled @556`<br>`connect toggled @575`<br>`connect toggled @597` | checkable=true |
| `U-item/recordKeysButton` | QPushButton；Record Keys | `on_recordKeysButton_clicked @3975` | 运行约束待核 |
| `U-item/SetupDialog_OriginalKeyListComboBox` | KeyListComboBox | `connect currentTextChanged @177` | 运行约束待核 |
| `U-item/SetupDialog_MappingKeyListComboBox` | KeyListComboBox | `connect currentTextChanged @178` | 运行约束待核 |
| `U-item/crosshairSetupButton` | QPushButton；CrosshairSetup | `on_crosshairSetupButton_clicked @4185` | `UI-CROSSHAIR-265 [Gemini]` 已以单行 `mapping.set_crosshair.{preview,apply}` 覆盖弹窗内 14 项设定；私有桌面探针实测点击打开不误标 dirty |
| `U-item/keyRecordLineEdit` | QLineEdit | `on_keyRecordLineEdit_textChanged @4302` | 运行约束待核 |
| `U-item/keyRecordEditModeButton` | QPushButton；Edit | `on_keyRecordEditModeButton_clicked @4254` | 运行约束待核 |
| `U-item/keyRecordCopyButton` | QPushButton；Copy | `on_keyRecordCopyButton_clicked @4282` | 运行约束待核 |
| `U-item/floatingButtonSetupButton` | QPushButton；FloatingButton | `on_floatingButtonSetupButton_clicked @4204` | `UI-FLOAT-267 [Gemini]` 已覆盖 34 项单行字段与 `style_code` `FBS1;...`（Qt6 `6BFCDAB5`/`36C352B3`）；`UI-FLOAT-SYNC-268 [Gemini]` 已覆盖同步组说明、全局拖动坐标开关与多行同步组偏移联动（Qt6 `FC0CA4C6`／Sidecar `FCB17C75`／双 Qt 组件 `4E4D8A75`/`555B03F4`／私有桌面 `run4` 禁用 FakerInput 连接与双 Qt INI 读回 `F9D9FB50`/`DCFFE969` `changed_other_keys=0` 通过）；`m_MousePassThroughSwitchKeyComboBox` 已由 `UI-FWINDOW-264` 覆盖，真实拖动与渲染及开启 FakerInput 待验 |
| `U-item/itemNoteLineEdit` | QLineEdit | `on_itemNoteLineEdit_textChanged @4324`<br>`connect returnPressed @182` | 运行约束待核 |
| `U-item/burstCheckBox` | QCheckBox；Burst | `on_burstCheckBox_stateChanged @3721` | 运行约束待核 |
| `U-item/burstpressSpinBox` | QSpinBox | `on_burstpressSpinBox_valueChanged @3684` | 运行约束待核 |
| `U-item/burstreleaseSpinBox` | QSpinBox | `on_burstreleaseSpinBox_valueChanged @3703` | 运行约束待核 |
| `U-item/lockCheckBox` | QCheckBox；Lock | `on_lockCheckBox_stateChanged @3744` | 运行约束待核 |
| `U-item/mappingKeyUnlockCheckBox` | QCheckBox；MappingKeyUnlock | `on_mappingKeyUnlockCheckBox_stateChanged @4099` | 运行约束待核 |
| `U-item/disableOriginalKeyUnlockCheckBox` | QCheckBox；DisableOriKeyUnlock | `on_disableOriginalKeyUnlockCheckBox_stateChanged @4116` | 运行约束待核 |
| `U-item/disableFnKeySwitchCheckBox` | QCheckBox；DisableFnKeySwitch | `on_disableFnKeySwitchCheckBox_stateChanged` | 194 选验配置、保存及冷读，运行切换另验 |
| `U-item/sendTimingComboBox` | QComboBox | `on_sendTimingComboBox_currentIndexChanged @3797` | 运行约束待核 |
| `U-item/sendMappingKeyMethodComboBox` | QComboBox | `on_sendMappingKeyMethodComboBox_currentIndexChanged @3845` | UI选项=SendInput, SendMessage, FakerInput |
| `U-item/fixedVKeyCodeSpinBox` | QSpinBox | `on_fixedVKeyCodeSpinBox_valueChanged` | 194 选验 0–255、保存及冷读，实际输出另验 |
| `U-item/checkCombKeyOrderCheckBox` | QCheckBox；CheckCombKeyOrder | `on_checkCombKeyOrderCheckBox_stateChanged @3862` | 运行约束待核 |
| `U-item/unbreakableCheckBox` | QCheckBox；Unbreakable | `on_unbreakableCheckBox_stateChanged @4168` | 运行约束待核 |
| `U-item/passThroughCheckBox` | QCheckBox；PassThrough | `on_passThroughCheckBox_stateChanged @3879` | 运行约束待核 |
| `U-item/keySeqHoldDownCheckBox` | QCheckBox；KeySeqHoldDown | `on_keySeqHoldDownCheckBox_stateChanged @3902` | 运行约束待核 |
| `U-item/pasteTextModeComboBox` | QComboBox | `on_pasteTextModeComboBox_currentIndexChanged` | 194 选验两项配置和冷读，实际粘贴另验 |
| `U-item/repeatByKeyCheckBox` | QCheckBox；RepeatByKey | `on_repeatByKeyCheckBox_stateChanged @3990` | 运行约束待核 |
| `U-item/repeatByTimesCheckBox` | QCheckBox；RepeatTimes | `on_repeatByTimesCheckBox_stateChanged @4019` | 运行约束待核 |
| `U-item/repeatTimesSpinBox` | QSpinBox | `on_repeatTimesSpinBox_valueChanged @4047` | 运行约束待核 |
| `U-item/disabledCheckBox` | QCheckBox；Disabled | `on_disabledCheckBox_stateChanged @3768` | `MAP-ENABLE-CONFLICT-280 [Gemini]` 已补齐 `mapping.update(disabled=false)` 同表与 Common 跨表互斥冲突级联确认（`confirm_conflicts=true`）及 Common 优先级阻塞（`blocked_by_common_priority=true`）等价性 |
| `U-item/mappingCodeLineEdit` | QLineEdit | 手动／间接绑定待逐项定位 | readOnly=true |
| `U-item/copyMappingCodeButton` | QPushButton；Copy KMC | 手动／间接绑定待逐项定位 | 运行约束待核 |
| `U-item/applyClipboardMappingCodeButton` | QPushButton；Apply KMC | 手动／间接绑定待逐项定位 | 运行约束待核 |

### main（93 项）

定义：[qkeymapper.ui](../../QKeyMapper/qkeymapper.ui)；绑定：[qkeymapper.cpp](../../QKeyMapper/qkeymapper.cpp)。

| 稳定定位 ID | 控件类型／原始文案 | 绑定线索（该 cpp 的基线行号） | UI 声明线索 |
|---|---|---|---|
| `U-main/processinfoTable` | ProcessInfoTableWidget | `on_processinfoTable_doubleClicked @38789`<br>`on_processinfoTable_clicked @49720` | 运行约束待核 |
| `U-main/keyMappingTabWidget` | KeyMappingTabWidget | `connect currentChanged @3978`<br>`connect tabOrderChanged @3980` | 运行约束待核 |
| `U-main/settingNameLineEdit` | QLineEdit | 手动／间接绑定待逐项定位 | 运行约束待核 |
| `U-main/backupSettingButton` | QPushButton；Backup | `on_backupSettingButton_clicked @49945` | 运行约束待核 |
| `U-main/settingselectComboBox` | SettingSelectComboBox | `on_settingselectComboBox_textActivated @43446`<br>`on_settingselectComboBox_currentTextChanged @46050` | 静态见 CFG-LOAD；业务／运行未验 |
| `U-main/savemaplistButton` | QPushButton；SaveSetting | `on_savemaplistButton_clicked @31908` | 运行约束待核 |
| `U-main/settingTabWidget` | QTabWidget | 手动／间接绑定待逐项定位 | 运行约束待核 |
| `U-main/checkProcessComboBox` | QComboBox | 手动／间接绑定待逐项定位 | 静态见 WIN-CRITERIA；249 私有 0..5 切换＋MCP 合法/非法正则、保存重载与冷读选验（实际窗口匹配与 Win10 待验） |
| `U-main/processLineEdit` | QLineEdit | `connect returnPressed @4034` | 静态见 WIN-CRITERIA；249 私有 `keyClicks`/dirty＋MCP 文本/`markSaveSettingDirty()`/大小写与延迟缓存选验（实际匹配与 Win10 待验） |
| `U-main/restoreProcessPathButton` | QPushButton；Restore | `on_restoreProcessPathButton_clicked @49702` | 静态见 WIN-RESTORE-PATH；业务／运行未验 |
| `U-main/checkWindowTitleComboBox` | QComboBox | 手动／间接绑定待逐项定位 | 静态见 WIN-CRITERIA；249 私有 0..5＋MCP 空串/正则校验、保存重载与冷读选验（实际匹配与 Win10 待验） |
| `U-main/windowTitleLineEdit` | QLineEdit | `connect returnPressed @4035` | 静态见 WIN-CRITERIA；249 私有 `keyClicks`＋MCP 正则保存重载与全局禁改选验（实际匹配与 Win10 待验） |
| `U-main/checkClassNameComboBox` | QComboBox | 手动／间接绑定待逐项定位 | 静态见 WIN-CRITERIA；249 私有模式＋MCP `3`/保存重载与双 Qt 读回选验（实际匹配与 Win10 待验） |
| `U-main/classNameLineEdit` | QLineEdit | `connect returnPressed @4036` | 静态见 WIN-CRITERIA；249 私有 `keyClicks`＋MCP 文本保存、冷启动与双 Qt 读回选验（实际匹配与 Win10 待验） |
| `U-main/checkDisplayModeComboBox` | QComboBox | currentIndexChanged → dirty | WIN-DISPLAY-217 真 GUI 三档与正式 Rust 保存冷读；实际窗口匹配待验 |
| `U-main/descriptionLineEdit` | QLineEdit | 手动／间接绑定待逐项定位 | `SET-MAPPING-HOTKEYS-271 [Gemini]` 已选验 `configuration.set_description`、`get_state.profile_description`、全局禁改 `unsupported_capability`、Common 切换保存与双 Qt INI 读回（待 Codex 复核） |
| `U-main/selectSettingCustomIconButton` | QPushButton；Select Custom Icon | `on_selectSettingCustomIconButton_clicked @50032`<br>`connect customContextMenuRequested @3375` | `SET-CUSTOM-ICON-277 [Gemini]` 已实现共用 `isProfileCustomIconEditable()`/`getProfileCustomIconPath()`/`applyProfileCustomIconPath()` 与 `configuration.set_custom_icon`／`get_state.profile_custom_icon`（复用 `loadSafeInAppImageAsset()` 仅允许 `""` 清除或应用目录内合法 `.ico/.png/.svg` 相对路径，全局配置禁用拒 `unsupported_capability`），私有 `run2` 与双 Qt INI 读回已选验（原生外部文件选择器与渲染待验，待 Codex 复核） |
| `U-main/ignoreRulesListButton` | QPushButton；Ignore Rules List | `on_ignoreRulesListButton_clicked @50001` | 运行约束待核 |
| `U-main/windowswitchkeyLineEdit` | QLineEdit | 手动／间接绑定待逐项定位 | `SET-GENERAL-UI-269 [Gemini]` 已重构 `onHotKeyLineEditEditingFinished()` 共用 `applyWindowSwitchKeySetting()`，私有桌面 `run6` 选验合法规范化／非法拒绝、冷启与双 Qt INI 读回（禁用 FakerInput 连接），待 Codex 复核 |
| `U-main/languageComboBox` | QComboBox | `on_languageComboBox_currentIndexChanged @46285` | UI选项=中文, English, 日本語；`SET-GENERAL-UI-269 [Gemini]` 已选验 `0/1/2` 切换、Common Tab 刷新、冷启及双 Qt INI 读回，待 Codex 复核 |
| `U-main/selectTrayIconButton` | QPushButton；Select Tray Icon | `on_selectTrayIconButton_clicked @49591` | 运行约束待核 |
| `U-main/autoStartupCheckBox` | QCheckBox；Auto Startup | `on_autoStartupCheckBox_stateChanged @46215` | `SET-GENERAL-BEHAVIOR-270` 因调用 Windows `schtasks` 计划任务系统副作用明确排除 |
| `U-main/notificationComboBox` | QComboBox | 手动／间接绑定待逐项定位 | `SET-GENERAL-UI-269 [Gemini]` 已选验 `0..6` 切换、冷启及双 Qt INI 读回，待 Codex 复核 |
| `U-main/notificationAdvancedSettingButton` | QPushButton；Noti Advanced | `on_notificationAdvancedSettingButton_clicked @49596` | 运行约束待核 |
| `U-main/startupMinimizedCheckBox` | QCheckBox；Startup Minimized | `on_startupMinimizedCheckBox_stateChanged @49316`（`#if 0`，由通用 dirty 连接读写） | `SET-GENERAL-UI-269 [Gemini]` 已选验布尔切换及 `min_true`/`final` 双 Qt INI 读回（真实启动托盘落态待验），待 Codex 复核 |
| `U-main/updateSiteComboBox` | QComboBox | 手动／间接绑定待逐项定位 | UI选项=Github, Gitee；`SET-GENERAL-UI-269 [Gemini]` 已选验 `0..1` 切换、冷启及双 Qt INI 读回（在线请求待验），待 Codex 复核 |
| `U-main/checkUpdateButton` | QPushButton；Check Updates | `on_checkUpdateButton_clicked @49445` | 运行约束待核 |
| `U-main/startupAutoMonitoringCheckBox` | QCheckBox；Startup AutoMonitoring | 手动／间接绑定待逐项定位 | `SET-GENERAL-BEHAVIOR-270 [Gemini]` 已选验 `general.set_behavior`、`get_state.general_behavior` 与 `automon_true`/`final` 双 Qt INI 读回（冷启自动开始监测待验），待 Codex 复核 |
| `U-main/scaleComboBox` | QComboBox | `connect activated @3767`<br>`connect currentIndexChanged @16595` | 运行约束待核 |
| `U-main/generalAdvancedButton` | QPushButton；General Advanced | `on_generalAdvancedButton_clicked @49935` | 运行约束待核 |
| `U-main/closeToSystemTrayCheckBox` | QCheckBox；Minimize to tray on close | `connect clicked @37182` | `SET-GENERAL-BEHAVIOR-270 [Gemini]` 已选验 `close_to_system_tray`＋只读 `close_to_system_tray_decided`（未决→已决）及双 Qt INI 读回（首关弹窗与真实托盘隐藏待验），待 Codex 复核 |
| `U-main/themeComboBox` | QComboBox | `on_themeComboBox_currentIndexChanged @49896` | `SET-GENERAL-UI-269 [Gemini]` 已选验 `0..2` 切换、冷启及双 Qt INI 读回（实屏主题视觉待验），待 Codex 复核 |
| `U-main/mappingStartKeyLineEdit` | QLineEdit | 手动／间接绑定待逐项定位 | `SET-MAPPING-HOTKEYS-271 [Gemini]` 已重构 `onHotKeyLineEditEditingFinished()` 共用 `applyMappingStartKeySetting()`，选验合法规范化／非法回滚／全局与 Common 编辑及双 Qt INI 读回（待 Codex 复核） |
| `U-main/autoStartMappingCheckBox` | QCheckBox；Auto Match Foreground | `on_autoStartMappingCheckBox_stateChanged @49333` | 静态见 WIN-AUTOSTART；业务／运行未验 |
| `U-main/mappingStopKeyLineEdit` | QLineEdit | 手动／间接绑定待逐项定位 | `SET-MAPPING-HOTKEYS-271 [Gemini]` 已重构 `onHotKeyLineEditEditingFinished()` 共用 `applyMappingStopKeySetting()`，选验 `run.actual_stop_shortcut` 同步、托盘文案及双 Qt INI 读回（待 Codex 复核） |
| `U-main/enableSystemFilterKeyButton` | QPushButton；SystemFilterKey | `connect clicked @34357` | `SET-SYSTEM-FILTERKEY-275 [Gemini]` 已将弹窗两项 per-profile 开关接通至 `configuration.set_system_filter_key_settings` 与 `get_state.system_filter_key_settings`（编辑仅改内存草稿、不立即调用 `SPI_SETFILTERKEYS`），私有 `run1` 与双 Qt INI 读回已选验（运行态系统 FilterKeys 切换与弹窗交互待验，待 Codex 复核） |
| `U-main/mappingAdvancedSettingButton` | QPushButton；Mapping Advanced | `on_mappingAdvancedSettingButton_clicked @49940` | 运行约束待核 |
| `U-main/sendToSameTitleWindowsCheckBox` | QCheckBox；Send To Same Windows | 手动／间接绑定待逐项定位 | 静态见 WIN-SAME-WINDOWS；业务／运行未验 |
| `U-main/mappingMacroListButton` | QPushButton；Mapping MacroList | `on_mappingMacroListButton_clicked @50083` | 运行约束待核 |
| `U-main/vButtonPanelSetupButton` | QPushButton；VButton Panel | `on_vButtonPanelSetupButton_clicked @30502` | 运行约束待核 |
| `U-main/installFakerInputButton` | QPushButton；Install FakerInput | `on_installFakerInputButton_clicked @46493` | 运行约束待核 |
| `U-main/enableVirtualJoystickCheckBox` | QCheckBox；Enable Virtual Gamepad | `on_enableVirtualJoystickCheckBox_stateChanged @46308` | 运行约束待核 |
| `U-main/virtualGamepadTypeComboBox` | QComboBox | 手动／间接绑定待逐项定位 | UI选项=X360, DS4 |
| `U-main/virtualGamepadNumberSpinBox` | QSpinBox | `on_virtualGamepadNumberSpinBox_valueChanged @47310` | 运行约束待核 |
| `U-main/virtualGamepadListComboBox` | QComboBox | 手动／间接绑定待逐项定位 | 运行约束待核 |
| `U-main/installViGEmBusButton` | QPushButton；InstallViGEm | `on_installViGEmBusButton_clicked @46408` | 运行约束待核 |
| `U-main/directModeCheckBox` | QCheckBox；Direct Mode | 手动／间接绑定待逐项定位 | `SET-VJOY-MOUSE-273 [Gemini]` 已实现共用 `getVJoyMouseSettings()`/`applyVJoyMouseSettings()` 与禁用守卫（`editable` 需 7 控件启用，未启用拒 `unsupported_capability`），私有 `run3` 与双 Qt INI 读回已选验（真实 ViGEmBus 运行与 Codex 复核待办） |
| `U-main/lockCursorCheckBox` | QCheckBox；Lock Cursor | 手动／间接绑定待逐项定位 | `SET-VJOY-MOUSE-273 [Gemini]` 已实现共用 `getVJoyMouseSettings()`/`applyVJoyMouseSettings()` 与禁用守卫，私有 `run3` 与双 Qt INI 读回已选验（真实 ViGEmBus 运行与 Codex 复核待办） |
| `U-main/vJoyRecenterSpinBox` | QSpinBox | 手动／间接绑定待逐项定位 | `SET-VJOY-MOUSE-273 [Gemini]` 已实现 `0..1000`（`0` 为 `Unrecenter`，默认 `50`）共用读写与禁用守卫，私有 `run3` 与双 Qt INI 读回已选验（真实 ViGEmBus 运行与 Codex 复核待办） |
| `U-main/vJoyXSensSpinBox` | QSpinBox | 手动／间接绑定待逐项定位 | `SET-VJOY-MOUSE-273 [Gemini]` 已实现 `0..50000`（默认 `4000`）共用读写与禁用守卫，私有 `run3` 与双 Qt INI 读回已选验（真实 ViGEmBus 运行与 Codex 复核待办） |
| `U-main/vJoyInvertXCheckBox` | QCheckBox；InvertX | 手动／间接绑定待逐项定位 | `SET-VJOY-MOUSE-273 [Gemini]` 已实现共用 `getVJoyMouseSettings()`/`applyVJoyMouseSettings()` 与禁用守卫，私有 `run3` 与双 Qt INI 读回已选验（真实 ViGEmBus 运行与 Codex 复核待办） |
| `U-main/vJoyYSensSpinBox` | QSpinBox | 手动／间接绑定待逐项定位 | `SET-VJOY-MOUSE-273 [Gemini]` 已实现 `0..50000`（默认 `4000`）共用读写与禁用守卫，私有 `run3` 与双 Qt INI 读回已选验（真实 ViGEmBus 运行与 Codex 复核待办） |
| `U-main/vJoyInvertYCheckBox` | QCheckBox；InvertY | 手动／间接绑定待逐项定位 | `SET-VJOY-MOUSE-273 [Gemini]` 已实现共用 `getVJoyMouseSettings()`/`applyVJoyMouseSettings()` 与禁用守卫，私有 `run3` 与双 Qt INI 读回已选验（真实 ViGEmBus 运行与 Codex 复核待办） |
| `U-main/Gyro2MouseXSpeedSpinBox` | QDoubleSpinBox | 手动／间接绑定待逐项定位 | `SET-GYRO-PARAMS-272 [Gemini]` 已实现共用 `getGyro2MouseParamsSettings()`/`applyGyro2MouseParamsSettings()`（0..99.99、2 位小数），私有 `run4` 与双 Qt INI 读回已选验（待 Codex 复核） |
| `U-main/Gyro2MouseMinXSensSpinBox` | QDoubleSpinBox | `connect valueChanged @34724` | `decimals=1`；`SET-GYRO-PARAMS-272 [Gemini]` 已实现 0..200.0、1 位小数、`Min<=Max` 合并校验与原子解锁写回（顺修冷启/切组静默 clamp），私有 `run4` 与双 Qt INI 已选验（待 Codex 复核） |
| `U-main/Gyro2MouseMaxXSensSpinBox` | QDoubleSpinBox | `connect valueChanged @34727` | `decimals=1`；`SET-GYRO-PARAMS-272 [Gemini]` 已实现 0..200.0、1 位小数与 `Min<=Max` 原子写回，私有 `run4` 与双 Qt INI 已选验（待 Codex 复核） |
| `U-main/Gyro2MouseYSpeedSpinBox` | QDoubleSpinBox | 手动／间接绑定待逐项定位 | `SET-GYRO-PARAMS-272 [Gemini]` 已实现 0..99.99、2 位小数（含 `-0.0 -> 0.0`），私有 `run4` 与双 Qt INI 已选验（待 Codex 复核） |
| `U-main/Gyro2MouseMinYSensSpinBox` | QDoubleSpinBox | `connect valueChanged @34732` | `decimals=1`；`SET-GYRO-PARAMS-272 [Gemini]` 已实现 0..200.0、1 位小数、`Min<=Max` 合并校验与原子写回，私有 `run4` 与双 Qt INI 已选验（待 Codex 复核） |
| `U-main/Gyro2MouseMaxYSensSpinBox` | QDoubleSpinBox | `connect valueChanged @34735` | `decimals=1`；`SET-GYRO-PARAMS-272 [Gemini]` 已实现 0..200.0、1 位小数与 `Min<=Max` 原子写回，私有 `run4` 与双 Qt INI 已选验（待 Codex 复核） |
| `U-main/Gyro2MouseAdvancedSettingButton` | QPushButton；Advanced | `on_Gyro2MouseAdvancedSettingButton_clicked @49586` | 见 `GYRO-257`（已接入 `configuration.set_gyro2mouse_options`） |
| `U-main/Gyro2MouseMinThresholdSpinBox` | QDoubleSpinBox | `connect valueChanged @34740` | `decimals=1`；`SET-GYRO-PARAMS-272 [Gemini]` 已实现 0..500.0、1 位小数、`Min<=Max` 合并校验与原子写回，私有 `run4` 与双 Qt INI 已选验（待 Codex 复核） |
| `U-main/Gyro2MouseMaxThresholdSpinBox` | QDoubleSpinBox | `connect valueChanged @34743` | `decimals=1`；`SET-GYRO-PARAMS-272 [Gemini]` 已实现 0..500.0、1 位小数与 `Min<=Max` 原子写回，私有 `run4` 与双 Qt INI 已选验（待 Codex 复核） |
| `U-main/multiInputEnableCheckBox` | QCheckBox；Enable Multi-Device Support | `on_multiInputEnableCheckBox_stateChanged @47283` | 运行约束待核 |
| `U-main/multiInputDeviceListButton` | QPushButton；DeviceList | `on_multiInputDeviceListButton_clicked @47278` | 运行约束待核 |
| `U-main/installInterceptionButton` | QPushButton；Install Driver | `on_installInterceptionButton_clicked @47199` | 运行约束待核 |
| `U-main/filterKeysCheckBox` | QCheckBox；FilterKeys | `on_filterKeysCheckBox_stateChanged @47373` | `SET-MULTI-INPUT-FILTERKEYS-276 [Gemini]` 已实现共用 `getMultiInputFilterKeysSetting()`/`applyMultiInputFilterKeysSetting()` 与禁用守卫（`editable` 需 `filterKeysCheckBox` 启用，未启用拒 `unsupported_capability`，绝不安装或启停 Interception 驱动），私有 `run1` 与双 Qt INI 读回已选验（真实 Interception 驱动运行与 Codex 复核待办） |
| `U-main/brakeThresholdDoubleSpinBox` | QDoubleSpinBox | 手动／间接绑定待逐项定位 | `SET-FORZA-274 [Gemini]` 已实现共用 `getForzaSettings()`/`applyForzaSettings()`（`0.00001..1000.0`、最多 5 位小数、默认 `1.0` -> `GripThresholdBrake`），私有 `run1` 与双 Qt INI 读回已选验；**`WIN10-FORZA-UDP-296 [Gemini]`（PC-W10，`2026-12-11`）** 已补齐 `forza_auto_state`（`30662`＋`141` checks）与 **Forza Horizon 6** 实车 `127.0.0.1:5300` UDP 遥测（`brake_threshold` `0.95→0.90` 链式落盘、实车 `LT` 13 值调节 `95..192`、刹车 `LT=245` 中 `qkm_stop_mapping` 完成后首帧起归零，物理归零瞬间未单测） |
| `U-main/accelThresholdDoubleSpinBox` | QDoubleSpinBox | 手动／间接绑定待逐项定位 | `SET-FORZA-274 [Gemini]` 已实现共用 `getForzaSettings()`/`applyForzaSettings()`（`0.00001..1000.0`、最多 5 位小数、默认 `7.0` -> `GripThresholdAccel`），私有 `run1` 与双 Qt INI 读回已选验；**`WIN10-FORZA-UDP-296 [Gemini]`（PC-W10，`2026-12-11`）** 已补齐 `forza_auto_state`（`30662`＋`141` checks）与 **Forza Horizon 6** 实车 `127.0.0.1:5300` UDP 遥测（`accel_threshold` `1.25→1.50` 链式落盘、实车 `RT` 26 值动态打滑调节 `15..255`） |
| `U-main/dataPortSpinBox` | QSpinBox | 手动／间接绑定待逐项定位 | `SET-FORZA-274 [Gemini]` 已实现共用 `getForzaSettings()`/`applyForzaSettings()`（`1..65535` 整数、默认 `5300` -> `DataPortNumber`），私有 `run1` 与双 Qt INI 读回已选验；**`WIN10-FORZA-UDP-296 [Gemini]`（PC-W10，`2026-12-11`）** 已实测 **Forza Horizon 6** `127.0.0.1:5300` 324 B `FH_Dash` 实车 UDP 绑定（`PID 7196` 占用并在 `qkm_stop_mapping` 后释放）及 `forza_auto_state` 非默认端口 `15300` 生命周期回归 |
| `U-main/oriList_SelectKeyboardButton` | QPushButton | `on_oriList_SelectKeyboardButton_toggled @49623` | checkable=true |
| `U-main/oriList_SelectMouseButton` | QPushButton | `on_oriList_SelectMouseButton_toggled @49633` | checkable=true |
| `U-main/oriList_SelectGamepadButton` | QPushButton | `on_oriList_SelectGamepadButton_toggled @49643` | checkable=true |
| `U-main/oriList_SelectFunctionButton` | QPushButton | `on_oriList_SelectFunctionButton_toggled @49653` | checkable=true |
| `U-main/mapList_SelectKeyboardButton` | QPushButton | `on_mapList_SelectKeyboardButton_toggled @49663` | checkable=true |
| `U-main/mapList_SelectMouseButton` | QPushButton | `on_mapList_SelectMouseButton_toggled @49673` | checkable=true |
| `U-main/mapList_SelectGamepadButton` | QPushButton | `on_mapList_SelectGamepadButton_toggled @49683` | checkable=true |
| `U-main/mapList_SelectFunctionButton` | QPushButton | `on_mapList_SelectFunctionButton_toggled @49693` | checkable=true |
| `U-main/addmapdataButton` | QPushButton；ADD | `on_addmapdataButton_clicked @39033` | 运行约束待核 |
| `U-main/orikeyComboBox` | KeyListComboBox | `connect currentTextChanged @4018` | 运行约束待核 |
| `U-main/mapkeyComboBox` | KeyListComboBox | `connect currentTextChanged @4019` | 运行约束待核 |
| `U-main/originalKeyRecordLineEdit` | QLineEdit | `on_originalKeyRecordLineEdit_textChanged @49874` | 运行约束待核 |
| `U-main/originalKeyEditModeButton` | QPushButton；Edit | `on_originalKeyEditModeButton_clicked @49828` | 运行约束待核 |
| `U-main/originalKeyRecordCopyButton` | QPushButton；Copy | `on_originalKeyRecordCopyButton_clicked @49856` | 运行约束待核 |
| `U-main/keyPressTypeComboBox` | QComboBox | `connect currentIndexChanged @3444` | 运行约束待核 |
| `U-main/pressTimeSpinBox` | QSpinBox | 手动／间接绑定待逐项定位 | 运行约束待核 |
| `U-main/waitTimeSpinBox` | QSpinBox | 手动／间接绑定待逐项定位 | 运行约束待核 |
| `U-main/keyboardSelectComboBox` | QComboBox | `on_keyboardSelectComboBox_currentIndexChanged @49808` | 运行约束待核 |
| `U-main/pushLevelSlider` | QSlider | `connect valueChanged @32001` | 运行约束待核 |
| `U-main/pushLevelSpinBox` | QSpinBox | `connect valueChanged @32002` | 运行约束待核 |
| `U-main/mouseSelectComboBox` | QComboBox | `on_mouseSelectComboBox_currentIndexChanged @49815` | 运行约束待核 |
| `U-main/sendTextPlainTextEdit` | QPlainTextEdit | `on_sendTextPlainTextEdit_textChanged @49906` | 运行约束待核 |
| `U-main/gamepadSelectComboBox` | QComboBox | `on_gamepadSelectComboBox_currentIndexChanged @49822` | 运行约束待核 |
| `U-main/keymapButton` | MappingStartToolButton；MappingStart | `on_keymapButton_clicked @16372` | 启停见 `mapping.start`/`mapping.stop`；下拉启动动作模式 `mapping_start_action_mode`（`0..1`）已在 `SET-GENERAL-BEHAVIOR-270 [Gemini]` 选验（待 Codex 复核） |

### record（4 项）

定义：[qkeyrecord.ui](../../QKeyMapper/qkeyrecord.ui)；绑定：[qkeyrecord.cpp](../../QKeyMapper/qkeyrecord.cpp)。

| 稳定定位 ID | 控件类型／原始文案 | 绑定线索（该 cpp 的基线行号） | UI 声明线索 |
|---|---|---|---|
| `U-record/keyRecordLineEdit` | QLineEdit | 手动／间接绑定待逐项定位 | readOnly=true |
| `U-record/mergeKeyActionsCheckBox` | QCheckBox；Merge key actions | 手动／间接绑定待逐项定位 | 运行约束待核 |
| `U-record/ignoreWaitTimeCheckBox` | QCheckBox；Ignore waittime | 手动／间接绑定待逐项定位 | 运行约束待核 |
| `U-record/recordStartStopButton` | QPushButton；Start Record | `on_recordStartStopButton_clicked @686` | 运行约束待核 |

### macro（15 项）

定义：[qmacrolistdialog.ui](../../QKeyMapper/qmacrolistdialog.ui)；绑定：[qmacrolistdialog.cpp](../../QKeyMapper/qmacrolistdialog.cpp)。

| 稳定定位 ID | 控件类型／原始文案 | 绑定线索（该 cpp 的基线行号） | UI 声明线索 |
|---|---|---|---|
| `U-macro/macroListTabWidget` | MacroListTabWidget | `connect currentChanged @116` | 运行约束待核 |
| `U-macro/macrolistTable` | MacroListDataTableWidget | 手动／间接绑定待逐项定位 | 运行约束待核 |
| `U-macro/universalmacrolistTable` | MacroListDataTableWidget | 手动／间接绑定待逐项定位 | 运行约束待核 |
| `U-macro/macroNameLineEdit` | QLineEdit | `connect returnPressed @124` | 运行约束待核 |
| `U-macro/categoryLineEdit` | QLineEdit | `connect returnPressed @126` | 运行约束待核 |
| `U-macro/macroContentLineEdit` | KeyStringLineEdit | `connect returnPressed @125` | 运行约束待核 |
| `U-macro/macroContent_SequenceEditButton` | QPushButton；SeqEdit | `on_macroContent_SequenceEditButton_clicked @848` | 运行约束待核 |
| `U-macro/macroNoteLineEdit` | QLineEdit | `connect returnPressed @127` | 运行约束待核 |
| `U-macro/mapList_SelectKeyboardButton` | QPushButton | 手动／间接绑定待逐项定位 | checkable=true |
| `U-macro/mapList_SelectMouseButton` | QPushButton | 手动／间接绑定待逐项定位 | checkable=true |
| `U-macro/mapList_SelectGamepadButton` | QPushButton | 手动／间接绑定待逐项定位 | checkable=true |
| `U-macro/mapList_SelectFunctionButton` | QPushButton | 手动／间接绑定待逐项定位 | checkable=true |
| `U-macro/MacroList_MappingKeyListComboBox` | KeyListComboBox | 手动／间接绑定待逐项定位 | 运行约束待核 |
| `U-macro/clearButton` | QPushButton；Clear Editing | `on_clearButton_clicked @820` | 运行约束待核 |
| `U-macro/addMacroButton` | QPushButton；Add Macro | `on_addMacroButton_clicked @814` | 运行约束待核 |

### mapping_advanced（27 项）

定义：[qmappingadvanceddialog.ui](../../QKeyMapper/qmappingadvanceddialog.ui)；绑定：[qmappingadvanceddialog.cpp](../../QKeyMapper/qmappingadvanceddialog.cpp)。

| 稳定定位 ID | 控件类型／原始文案 | 绑定线索（该 cpp 的基线行号） | UI 声明线索 |
|---|---|---|---|
| `U-mapping_advanced/mouseXSpeedSpinBox` | QSpinBox | `connect valueChanged @121` | 静态见 ADV-MOUSE-SPEED；245 私有范围 `1..99`／dirty＋MCP `(18)` 冷读选验（实际鼠标位移与 Win10 待验） |
| `U-mapping_advanced/mouseYSpeedSpinBox` | QSpinBox | `connect valueChanged @123` | 静态见 ADV-MOUSE-SPEED；245 私有范围 `1..99`／dirty＋MCP `(42)` 冷读选验（实际鼠标位移与 Win10 待验） |
| `U-mapping_advanced/mousePollingIntervalSpinBox` | QSpinBox | `connect valueChanged @125` | 静态见 ADV-MOUSE-POLL；245 私有范围 `1..99`／dirty＋清草稿单改 `17` 置 dirty 与冷读选验（实际 PreciseTimer 与 Win10 待验） |
| `U-mapping_advanced/ProcessIconAsTrayIconCheckBox` | QCheckBox；ProcessIcon as TrayIcon | `connect toggled @135` | 静态见 ADV-PROCESS-TRAY；246 私有 toggle/dirty＋普通保存冷读＋全局禁改拦截选验（真实 Default 托盘效果与 Win10 待验） |
| `U-mapping_advanced/acceptVirtualGamepadInputCheckBox` | QCheckBox；Accept Virtual Gamepad Input | `connect toggled @137` | 静态见 ADV-VIRTUAL-INPUT；业务／运行未验 |
| `U-mapping_advanced/enableCommonMappingTableCheckBox` | QCheckBox；Enable Common Mapping Table | `connect toggled @139` | 静态见 ADV-COMMON；业务／运行未验 |
| `U-mapping_advanced/showWindowPointKeyComboBox` | QComboBox | `connect currentIndexChanged @144` | 静态见 ADV-POINT-KEYS；247 私有索引/文本/dirty＋MCP `"None"`/`"F10"`/非法拒绝与冷读选验（实际按下叠加层与 Win10 待验） |
| `U-mapping_advanced/showScreenPointKeyComboBox` | QComboBox | `connect currentIndexChanged @146` | 静态见 ADV-POINT-KEYS；247 私有索引/文本/dirty＋MCP 同设 `F10`/非法拒绝与冷读选验（实际按下叠加层与 Win10 待验） |
| `U-mapping_advanced/customNotificationEnableCheckBox` | QCheckBox；Enable Custom Notification | `connect toggled @114` | 静态见 ADV-NOTIFY-ENABLE；248 私有控件联动/dirty＋MCP 首次样式初始化、禁用保留、冷启动与双 Qt 14 项样式键持久化选验（实际通知渲染与 Win10 待验） |
| `U-mapping_advanced/customNotificationPositionComboBox` | QComboBox | `connect currentIndexChanged @148` | 静态见 ADV-NOTIFY-POSITION；248 私有下拉 `5`/保留＋MCP 禁用态拒绝、`0..6` 切换、冷读与双 Qt 读回选验（实际位置渲染与 Win10 待验） |
| `U-mapping_advanced/customNotificationSetupButton` | QPushButton；Custom Notification Setup | `connect clicked @119` | 静态见 ADV-NOTIFY-ENABLE；业务／运行未验 |
| `U-mapping_advanced/LT_Threshold_PressSpinBox` | QSpinBox | `connect valueChanged @256` | 静态见 ADV-THRESHOLDS；业务／运行未验 |
| `U-mapping_advanced/LT_Threshold_LightPressSpinBox` | QSpinBox | `connect valueChanged @247`<br>`connect valueChanged @251` | 静态见 ADV-THRESHOLDS；业务／运行未验 |
| `U-mapping_advanced/LT_Threshold_ReleaseSpinBox` | QSpinBox | `connect valueChanged @239` | 静态见 ADV-THRESHOLDS；业务／运行未验 |
| `U-mapping_advanced/RT_Threshold_PressSpinBox` | QSpinBox | `connect valueChanged @283` | 静态见 ADV-THRESHOLDS；业务／运行未验 |
| `U-mapping_advanced/RT_Threshold_LightPressSpinBox` | QSpinBox | `connect valueChanged @274`<br>`connect valueChanged @278` | 静态见 ADV-THRESHOLDS；业务／运行未验 |
| `U-mapping_advanced/RT_Threshold_ReleaseSpinBox` | QSpinBox | `connect valueChanged @266` | 静态见 ADV-THRESHOLDS；业务／运行未验 |
| `U-mapping_advanced/LS_Threshold_PushSpinBox` | QSpinBox | `connect valueChanged @310` | 静态见 ADV-THRESHOLDS；业务／运行未验 |
| `U-mapping_advanced/LS_Threshold_LightPushSpinBox` | QSpinBox | `connect valueChanged @301`<br>`connect valueChanged @305` | 静态见 ADV-THRESHOLDS；业务／运行未验 |
| `U-mapping_advanced/LS_Threshold_ReleaseSpinBox` | QSpinBox | `connect valueChanged @293` | 静态见 ADV-THRESHOLDS；业务／运行未验 |
| `U-mapping_advanced/RS_Threshold_PushSpinBox` | QSpinBox | `connect valueChanged @337` | 静态见 ADV-THRESHOLDS；业务／运行未验 |
| `U-mapping_advanced/RS_Threshold_LightPushSpinBox` | QSpinBox | `connect valueChanged @328`<br>`connect valueChanged @332` | 静态见 ADV-THRESHOLDS；业务／运行未验 |
| `U-mapping_advanced/RS_Threshold_ReleaseSpinBox` | QSpinBox | `connect valueChanged @320` | 静态见 ADV-THRESHOLDS；业务／运行未验 |
| `U-mapping_advanced/gamepadTouchpadXSpeedSpinBox` | QDoubleSpinBox | `connect valueChanged @127` | 静态见 ADV-TOUCHPAD-SPEED；业务／运行未验 |
| `U-mapping_advanced/gamepadTouchpadYSpeedSpinBox` | QDoubleSpinBox | `connect valueChanged @129` | 静态见 ADV-TOUCHPAD-SPEED；业务／运行未验 |
| `U-mapping_advanced/gamepadTouchpadInvertXCheckBox` | QCheckBox；Invert X | `connect toggled @131` | 静态见 ADV-TOUCHPAD-INVERT；业务／运行未验 |
| `U-mapping_advanced/gamepadTouchpadInvertYCheckBox` | QCheckBox；Invert Y | `connect toggled @133` | 静态见 ADV-TOUCHPAD-INVERT；业务／运行未验 |

### sequence（13 项）

定义：[qmappingsequenceedit.ui](../../QKeyMapper/qmappingsequenceedit.ui)；绑定：[qmappingsequenceedit.cpp](../../QKeyMapper/qmappingsequenceedit.cpp)。

| 稳定定位 ID | 控件类型／原始文案 | 绑定线索（该 cpp 的基线行号） | UI 声明线索 |
|---|---|---|---|
| `U-sequence/mappingSequenceEditTable` | MappingSequenceEditTableWidget | 手动／间接绑定待逐项定位 | 运行约束待核 |
| `U-sequence/MappingSequenceEdit_MappingKeyLineEdit` | KeyStringLineEdit | `connect returnPressed @72` | 运行约束待核 |
| `U-sequence/mapList_SelectKeyboardButton` | QPushButton | 手动／间接绑定待逐项定位 | checkable=true |
| `U-sequence/mapList_SelectMouseButton` | QPushButton | 手动／间接绑定待逐项定位 | checkable=true |
| `U-sequence/mapList_SelectGamepadButton` | QPushButton | 手动／间接绑定待逐项定位 | checkable=true |
| `U-sequence/mapList_SelectFunctionButton` | QPushButton | 手动／间接绑定待逐项定位 | checkable=true |
| `U-sequence/MappingSequenceEdit_MappingKeyListComboBox` | KeyListComboBox | `connect currentTextChanged @75` | 运行约束待核 |
| `U-sequence/insertMappingKeyButton` | QPushButton；Insert | `on_insertMappingKeyButton_clicked @1159` | 运行约束待核 |
| `U-sequence/confirmButton` | QPushButton；OK | `on_confirmButton_clicked @1168` | 运行约束待核 |
| `U-sequence/cancelButton` | QPushButton；Cancel | `on_cancelButton_clicked @1232` | 运行约束待核 |
| `U-sequence/deleteButton` | QPushButton；Delete | `on_deleteButton_clicked @1237` | 运行约束待核 |
| `U-sequence/undoButton` | QPushButton；Undo | `on_undoButton_clicked @1244` | 运行约束待核 |
| `U-sequence/redoButton` | QPushButton；Redo | `on_redoButton_clicked @1251` | 运行约束待核 |

### notification（15 项）

定义：[qnotificationsetupdialog.ui](../../QKeyMapper/qnotificationsetupdialog.ui)；绑定：[qnotificationsetupdialog.cpp](../../QKeyMapper/qnotificationsetupdialog.cpp)。

| 稳定定位 ID | 控件类型／原始文案 | 绑定线索（该 cpp 的基线行号） | UI 声明线索 |
|---|---|---|---|
| `U-notification/fontColorPicker` | ColorPickerWidget | `connect colorChanged @81` | 运行约束待核 |
| `U-notification/fontFamilyComboBox` | QFontComboBox | `connect currentFontChanged @83` | 运行约束待核 |
| `U-notification/fontFamilyDefaultButton` | QPushButton；Default | `connect clicked @89` | 运行约束待核 |
| `U-notification/fontSizeSpinBox` | QSpinBox | `connect valueChanged @95` | 运行约束待核 |
| `U-notification/fontWeightComboBox` | QComboBox | `connect currentIndexChanged @97` | 运行约束待核 |
| `U-notification/fontItalicCheckBox` | QCheckBox；Italic | `connect toggled @99` | 运行约束待核 |
| `U-notification/displayDurationSpinBox` | QSpinBox | `connect valueChanged @101` | 运行约束待核 |
| `U-notification/fadeinDurationSpinBox` | QSpinBox | `connect valueChanged @103` | 运行约束待核 |
| `U-notification/fadeoutDurationSpinBox` | QSpinBox | `connect valueChanged @105` | 运行约束待核 |
| `U-notification/backgroundColorPicker` | ColorPickerWidget | `connect colorChanged @82` | 运行约束待核 |
| `U-notification/borderRadiusSpinBox` | QSpinBox | `connect valueChanged @107` | 运行约束待核 |
| `U-notification/paddingSpinBox` | QSpinBox | `connect valueChanged @109` | 运行约束待核 |
| `U-notification/opacitySpinBox` | QDoubleSpinBox | `connect valueChanged @111` | 运行约束待核 |
| `U-notification/x_offsetSpinBox` | QSpinBox | `connect valueChanged @113` | 运行约束待核 |
| `U-notification/y_offsetSpinBox` | QSpinBox | `connect valueChanged @115` | 运行约束待核 |

### tab（18 项）

定义：[qtablesetupdialog.ui](../../QKeyMapper/qtablesetupdialog.ui)；绑定：[qtablesetupdialog.cpp](../../QKeyMapper/qtablesetupdialog.cpp)。

| 稳定定位 ID | 控件类型／原始文案 | 绑定线索（该 cpp 的基线行号） | UI 声明线索 |
|---|---|---|---|
| `U-tab/tabNameLineEdit` | QLineEdit | `connect returnPressed @65` | 运行约束待核 |
| `U-tab/tabNameUpdateButton` | QPushButton；Update | `on_tabNameUpdateButton_clicked @586` | 运行约束待核 |
| `U-tab/tabHotkeyLineEdit` | QLineEdit | `connect returnPressed @66` | 运行约束待核 |
| `U-tab/tabHotkeyUpdateButton` | QPushButton；Update | `on_tabHotkeyUpdateButton_clicked @629` | 运行约束待核 |
| `U-tab/exportTableButton` | QPushButton；ExportTable | `on_exportTableButton_clicked @694` | 运行约束待核 |
| `U-tab/importTableButton` | QPushButton；ImportTable | `on_importTableButton_clicked @700` | 运行约束待核 |
| `U-tab/removeTableButton` | QPushButton；RemoveTable | `on_removeTableButton_clicked @705` | 运行约束待核 |
| `U-tab/notificationFontColorPicker` | ColorPickerWidget | `connect colorChanged @69` | 运行约束待核 |
| `U-tab/notificationBackgroundColorPicker` | ColorPickerWidget | `connect colorChanged @70` | 运行约束待核 |
| `U-tab/hideNotificationCheckBox` | QCheckBox；Hide Notification | `on_hideNotificationCheckBox_stateChanged @930` | 运行约束待核 |
| `U-tab/appendCommonMappingTableCheckBox` | QCheckBox；Append Common Mapping Table | `on_appendCommonMappingTableCheckBox_stateChanged @947` | 运行约束待核 |
| `U-tab/selectCustomImageButton` | QPushButton；Select Custom Image | `on_selectCustomImageButton_clicked @710`<br>`connect customContextMenuRequested @67` | 静态见 UI-002；`UI-TAB-IMAGE-266 [Gemini]` 已接入 `tab.set_custom_image`／`get_state.tab_custom_image`（`image_path` 支持 `""` 清除与安全应用目录内 `.ico/.png/.svg` 相对路径；含 Common Tab；Qt6 `34E292CF`／Sidecar `4EDB6880`／双 Qt 组件／私有桌面 `run1` 与双 Qt INI 读回 `577A4166`/`6885F2B6` `changed_other_keys=0` 通过，运行副本禁用 FakerInput 连接，应用外路径 GUI 选择框与 Win10 待验） |
| `U-tab/customImageShowPositionComboBox` | QComboBox | `on_customImageShowPositionComboBox_currentIndexChanged @831` | `UI-TAB-IMAGE-266 [Gemini]` 已接入（`0..2`，Common Tab 拒为 `unsupported_capability`，私有 GUI 探针/冷启读回通过） |
| `U-tab/customImagePaddingSpinBox` | QSpinBox | `on_customImagePaddingSpinBox_valueChanged @848` | `UI-TAB-IMAGE-266 [Gemini]` 已接入（`0..1000`，Common Tab 拒为 `unsupported_capability`，私有 GUI 探针/冷启读回通过） |
| `U-tab/customImageShowAsTrayIconCheckBox` | QCheckBox；Show as TrayIcon | `on_customImageShowAsTrayIconCheckBox_stateChanged @865` | `UI-TAB-IMAGE-266 [Gemini]` 已接入（布尔，Common Tab 拒为 `unsupported_capability`，私有 GUI 探针/冷启读回通过；实际托盘视觉绘制待验） |
| `U-tab/customImageTrayIconPixelComboBox` | QComboBox | `on_customImageTrayIconPixelComboBox_currentIndexChanged @883` | `UI-TAB-IMAGE-266 [Gemini]` 已接入（`"default"`／生效图标 `available_tray_icon_pixels`，切图不匹配自动回落 `"default"`，Common Tab 拒为 `unsupported_capability`，双 Qt `QSize` 读回通过） |
| `U-tab/customImageShowAsFloatingWindowCheckBox` | QCheckBox；Show as FloatingWindow | `on_customImageShowAsFloatingWindowCheckBox_stateChanged @893` | `UI-TAB-IMAGE-266 [Gemini]` 已接入（布尔，同步 `get_state.tab_floating_window.show_as_floating_window`，Common Tab 拒为 `unsupported_capability`，私有 GUI 探针/冷启读回通过；实际悬浮窗绘制待验） |
| `U-tab/floatingWindowSetupButton` | QPushButton；FloatingWindow Setup | `on_floatingWindowSetupButton_clicked @911` | 运行约束待核 |

### tray（5 项）

定义：[qtrayiconselectdialog.ui](../../QKeyMapper/qtrayiconselectdialog.ui)；绑定：[qtrayiconselectdialog.cpp](../../QKeyMapper/qtrayiconselectdialog.cpp)。

| 稳定定位 ID | 控件类型／原始文案 | 绑定线索（该 cpp 的基线行号） | UI 声明线索 |
|---|---|---|---|
| `U-tray/idleStateTrayIconSelectComboBox` | QComboBox | `connect activated @44` | 运行约束待核 |
| `U-tray/monitoringStateTrayIconSelectComboBox` | QComboBox | `connect activated @46` | 运行约束待核 |
| `U-tray/globalStateTrayIconSelectComboBox` | QComboBox | `connect activated @48` | 运行约束待核 |
| `U-tray/matchedStateTrayIconSelectComboBox` | QComboBox | `connect activated @50` | 运行约束待核 |
| `U-tray/addCustomTrayiconsButton` | QPushButton；Add custom trayicons | `on_addCustomTrayiconsButton_clicked @327` | 运行约束待核 |

### vbutton_panel（24 项）

定义：[qvbuttonpanelsetupdialog.ui](../../QKeyMapper/qvbuttonpanelsetupdialog.ui)；绑定：[qvbuttonpanelsetupdialog.cpp](../../QKeyMapper/qvbuttonpanelsetupdialog.cpp)。

| 稳定定位 ID | 控件类型／原始文案 | 绑定线索（该 cpp 的基线行号） | UI 声明线索 |
|---|---|---|---|
| `U-vbutton_panel/btnColorPicker` | ColorPickerWidget | `connect colorChanged @132`<br>`connect previewColorChanged @138` | 运行约束待核 |
| `U-vbutton_panel/bgColorPicker` | ColorPickerWidget | `connect colorChanged @131`<br>`connect previewColorChanged @137` | 运行约束待核 |
| `U-vbutton_panel/pressedColorPicker` | ColorPickerWidget | `connect colorChanged @133`<br>`connect previewColorChanged @139` | 运行约束待核 |
| `U-vbutton_panel/lockedColorPicker` | ColorPickerWidget | `connect colorChanged @134`<br>`connect previewColorChanged @140` | 运行约束待核 |
| `U-vbutton_panel/textColorPicker` | ColorPickerWidget | `connect colorChanged @135`<br>`connect previewColorChanged @141` | 运行约束待核 |
| `U-vbutton_panel/columnsSpinBox` | QSpinBox | `connect valueChanged @106` | minimum=1；maximum=20 |
| `U-vbutton_panel/radiusSpinBox` | QSpinBox | `connect valueChanged @112` | minimum=0；maximum=100 |
| `U-vbutton_panel/maxRowsSpinBox` | QSpinBox | `connect valueChanged @107` | minimum=2；maximum=999 |
| `U-vbutton_panel/opacitySpinBox` | QDoubleSpinBox | `connect valueChanged @110` | minimum=0.100000000000000；maximum=1.000000000000000；decimals=2 |
| `U-vbutton_panel/marginSpinBox` | QSpinBox | `connect valueChanged @111` | minimum=0；maximum=50 |
| `U-vbutton_panel/defaultShowCheckBox` | QCheckBox；Show on Mapping Start | `connect checkStateChanged @100`<br>`connect stateChanged @104` | 运行约束待核 |
| `U-vbutton_panel/btnWidthSpinBox` | QSpinBox | `connect valueChanged @108` | minimum=4；maximum=640 |
| `U-vbutton_panel/dragEnabledCheckBox` | QCheckBox；Drag Move | `connect checkStateChanged @99`<br>`connect stateChanged @103` | 运行约束待核 |
| `U-vbutton_panel/btnHeightSpinBox` | QSpinBox | `connect valueChanged @109` | minimum=4；maximum=640 |
| `U-vbutton_panel/alwaysOnTopCheckBox` | QCheckBox；Always On Top | `connect checkStateChanged @98`<br>`connect stateChanged @102` | 运行约束待核 |
| `U-vbutton_panel/btnFontSizeSpinBox` | QSpinBox | `connect valueChanged @116` | minimum=1；maximum=72 |
| `U-vbutton_panel/btnFontWeightComboBox` | QComboBox | `connect currentIndexChanged @117` | 运行约束待核 |
| `U-vbutton_panel/btnFontFamilyComboBox` | QFontComboBox | `connect currentFontChanged @85`<br>`connect currentFontChanged @118` | 运行约束待核 |
| `U-vbutton_panel/btnFontFamilyDefaultButton` | QPushButton；Default | `connect clicked @90` | 运行约束待核 |
| `U-vbutton_panel/referencePointComboBox` | QComboBox | `connect currentIndexChanged @113` | 运行约束待核 |
| `U-vbutton_panel/offsetXSpinBox` | QSpinBox | `connect valueChanged @114` | minimum=-50000；maximum=50000 |
| `U-vbutton_panel/offsetYSpinBox` | QSpinBox | `connect valueChanged @115` | minimum=-50000；maximum=50000 |
| `U-vbutton_panel/revertButton` | QPushButton；Revert | `on_revertButton_clicked @301` | 运行约束待核 |
| `U-vbutton_panel/okButton` | QPushButton；Apply | `on_okButton_clicked @293` | 运行约束待核 |

### 动态 floating_button（48 项）

定义和连接：[qfloatingbuttonsetupdialog.cpp](../../QKeyMapper/qfloatingbuttonsetupdialog.cpp)。局部循环变量（例如 `cb`、`btn`）代表按数据重复创建的一类入口；重命名时保留此定位 ID 或明确记录迁移。

> `UI-FLOAT-267 [Gemini]` 已以单行 `mapping.set_floating_button` 覆盖下表可编辑单行设定及 `style_code`；`m_MousePassThroughSwitchKeyComboBox` 已由 `UI-FWINDOW-264` 覆盖；其余三项（`m_SyncGroupNoteLineEdit`、`m_ShowDragCoordinateCheckBox`、`m_SyncGroupMoveCheckBox`）已由 `UI-FLOAT-SYNC-268 [Gemini]` 完整覆盖（见 `U-item/floatingButtonSetupButton`）。

| 稳定定位 ID | 类型 | 定位／绑定线索 |
|---|---|---|
| `D-QFloatingButtonSetupDialog/m_ItemOriginalKeyLineEdit` | QLineEdit | 构造 @192；手动／间接绑定待逐项定位 |
| `D-QFloatingButtonSetupDialog/m_ItemNoteLineEdit` | QLineEdit | 构造 @194；手动／间接绑定待逐项定位 |
| `D-QFloatingButtonSetupDialog/m_ItemIndexLineEdit` | QLineEdit | 构造 @196；手动／间接绑定待逐项定位 |
| `D-QFloatingButtonSetupDialog/m_EnableCheckBox` | QCheckBox | 构造 @197；`connect checkStateChanged @582` |
| `D-QFloatingButtonSetupDialog/m_LabelLineEdit` | QLineEdit | 构造 @199；`connect textChanged @586` |
| `D-QFloatingButtonSetupDialog/m_ShowOnStartCheckBox` | QCheckBox | 构造 @200；`connect checkStateChanged @588`<br>`connect stateChanged @597` |
| `D-QFloatingButtonSetupDialog/m_ShowToolTipCheckBox` | QCheckBox | 构造 @201；`connect checkStateChanged @589`<br>`connect stateChanged @598` |
| `D-QFloatingButtonSetupDialog/m_SyncPressedLockedStateCheckBox` | QCheckBox | 构造 @202；`connect checkStateChanged @590`<br>`connect stateChanged @599` |
| `D-QFloatingButtonSetupDialog/m_AlwaysOnTopCheckBox` | QCheckBox | 构造 @203；`connect checkStateChanged @591`<br>`connect stateChanged @600` |
| `D-QFloatingButtonSetupDialog/m_MousePassThroughCheckBox` | QCheckBox | 构造 @204；`connect checkStateChanged @592`<br>`connect stateChanged @601` |
| `D-QFloatingButtonSetupDialog/m_DragToMoveCheckBox` | QCheckBox | 构造 @205；`connect checkStateChanged @593`<br>`connect stateChanged @602` |
| `D-QFloatingButtonSetupDialog/m_EnableGradientFillCheckBox` | QCheckBox | 构造 @206；`connect checkStateChanged @594`<br>`connect stateChanged @603` |
| `D-QFloatingButtonSetupDialog/m_EnableHoverAnimationCheckBox` | QCheckBox | 构造 @207；`connect checkStateChanged @595`<br>`connect stateChanged @604` |
| `D-QFloatingButtonSetupDialog/m_MousePassThroughSwitchKeyComboBox` | QComboBox | 构造 @209；`connect currentIndexChanged @606` |
| `D-QFloatingButtonSetupDialog/m_WidthSpinBox` | QSpinBox | 构造 @225；`connect valueChanged @607` |
| `D-QFloatingButtonSetupDialog/m_HeightSpinBox` | QSpinBox | 构造 @226；`connect valueChanged @608` |
| `D-QFloatingButtonSetupDialog/m_FontSizeSpinBox` | QSpinBox | 构造 @227；`connect valueChanged @609` |
| `D-QFloatingButtonSetupDialog/m_FontWeightComboBox` | QComboBox | 构造 @228；`connect currentIndexChanged @610` |
| `D-QFloatingButtonSetupDialog/m_FontFamilyComboBox` | QFontComboBox | 构造 @229；`connect currentFontChanged @611` |
| `D-QFloatingButtonSetupDialog/m_FontFamilyDefaultButton` | QPushButton | 构造 @230；`connect clicked @617` |
| `D-QFloatingButtonSetupDialog/m_RadiusSpinBox` | QSpinBox | 构造 @231；`connect valueChanged @623` |
| `D-QFloatingButtonSetupDialog/m_BorderWidthSpinBox` | QSpinBox | 构造 @232；`connect valueChanged @624` |
| `D-QFloatingButtonSetupDialog/m_NormalOpacitySpinBox` | QDoubleSpinBox | 构造 @233；`connect valueChanged @625` |
| `D-QFloatingButtonSetupDialog/m_PressedOpacitySpinBox` | QDoubleSpinBox | 构造 @234；`connect valueChanged @626` |
| `D-QFloatingButtonSetupDialog/m_LockedOpacitySpinBox` | QDoubleSpinBox | 构造 @235；`connect valueChanged @627` |
| `D-QFloatingButtonSetupDialog/m_HoverEffectStrengthSpinBox` | QSpinBox | 构造 @236；`connect valueChanged @628` |
| `D-QFloatingButtonSetupDialog/m_HoverGlowStrengthSpinBox` | QSpinBox | 构造 @237；`connect valueChanged @629` |
| `D-QFloatingButtonSetupDialog/m_HoverContrastModeComboBox` | QComboBox | 构造 @238；`connect currentIndexChanged @631` |
| `D-QFloatingButtonSetupDialog/m_HoverAnimationDurationSpinBox` | QSpinBox | 构造 @239；`connect valueChanged @630` |
| `D-QFloatingButtonSetupDialog/m_StyleCodeLineEdit` | QLineEdit | 构造 @240；手动／间接绑定待逐项定位 |
| `D-QFloatingButtonSetupDialog/m_CopyStyleCodeButton` | QPushButton | 构造 @241；`connect clicked @578` |
| `D-QFloatingButtonSetupDialog/m_ApplyClipboardStyleCodeButton` | QPushButton | 构造 @242；`connect clicked @579` |
| `D-QFloatingButtonSetupDialog/m_ReferencePointComboBox` | QComboBox | 构造 @246；`connect currentIndexChanged @636` |
| `D-QFloatingButtonSetupDialog/m_OffsetXSpinBox` | QSpinBox | 构造 @247；`connect valueChanged @637` |
| `D-QFloatingButtonSetupDialog/m_OffsetYSpinBox` | QSpinBox | 构造 @248；`connect valueChanged @642` |
| `D-QFloatingButtonSetupDialog/m_SyncGroupIdSpinBox` | QSpinBox | 构造 @250；`connect valueChanged @647` |
| `D-QFloatingButtonSetupDialog/m_ShowDragCoordinateCheckBox` | QCheckBox | 构造 @251；`connect checkStateChanged @672`<br>`connect toggled @676` |
| `D-QFloatingButtonSetupDialog/m_SyncGroupMoveCheckBox` | QCheckBox | 构造 @252；`connect checkStateChanged @667` |
| `D-QFloatingButtonSetupDialog/m_ButtonCountLineEdit` | QLineEdit | 构造 @254；手动／间接绑定待逐项定位 |
| `D-QFloatingButtonSetupDialog/m_SyncGroupNoteLineEdit` | QLineEdit | 构造 @256；`connect textChanged @653` |
| `D-QFloatingButtonSetupDialog/m_ButtonColorPicker` | ColorPickerWidget | 构造 @260；`connect colorChanged @689`<br>`connect previewColorChanged @696` |
| `D-QFloatingButtonSetupDialog/m_PressedColorPicker` | ColorPickerWidget | 构造 @261；`connect colorChanged @690`<br>`connect previewColorChanged @697` |
| `D-QFloatingButtonSetupDialog/m_LockedColorPicker` | ColorPickerWidget | 构造 @262；`connect colorChanged @691`<br>`connect previewColorChanged @698` |
| `D-QFloatingButtonSetupDialog/m_TextColorPicker` | ColorPickerWidget | 构造 @263；`connect colorChanged @692`<br>`connect previewColorChanged @699` |
| `D-QFloatingButtonSetupDialog/m_BorderColorPicker` | ColorPickerWidget | 构造 @264；`connect colorChanged @693`<br>`connect previewColorChanged @700` |
| `D-QFloatingButtonSetupDialog/m_HoverCustomColorPicker` | ColorPickerWidget | 构造 @265；`connect colorChanged @694`<br>`connect previewColorChanged @701` |
| `D-QFloatingButtonSetupDialog/m_ApplyButton` | QDialogButtonBox 按钮 | addButton @525；`connect clicked @576` |
| `D-QFloatingButtonSetupDialog/m_RevertButton` | QDialogButtonBox 按钮 | addButton @526；`connect clicked @577` |

### 动态 main（20 项）

定义和连接：[qkeymapper.cpp](../../QKeyMapper/qkeymapper.cpp)。局部循环变量（例如 `cb`、`btn`）代表按数据重复创建的一类入口；重命名时保留此定位 ID 或明确记录迁移。

| 稳定定位 ID | 类型 | 定位／绑定线索 |
|---|---|---|
| `D-QKeyMapper/cb` | QCheckBox | 构造 @33264；`connect toggled @33278` |
| `D-QKeyMapper/m_EnableSystemFilterKeyPopupCheckBox` | QCheckBox | 构造 @34346；`connect checkStateChanged @34360`；`SET-SYSTEM-FILTERKEY-275 [Gemini]` 已接通 `configuration.set_system_filter_key_settings.enable_system_filter_key`（默认 `ENABLE_SYSTEM_FILTERKEY_CHECKED_DEFAULT` -> `EnableSystemFilterKeyChecked`），私有 `run1` 与双 Qt INI 已选验（待 Codex 复核） |
| `D-QKeyMapper/m_DisableFilterKeyClickSoundPopupCheckBox` | QCheckBox | 构造 @34347；`SET-SYSTEM-FILTERKEY-275 [Gemini]` 已接通 `configuration.set_system_filter_key_settings.disable_click_sound_on_enable`（默认 `DISABLE_FILTERKEY_CLICKSOUND_ON_ENABLE_DEFAULT` -> `DisableFilterKeyClickSoundChecked`），私有 `run1` 与双 Qt INI 已选验（待 Codex 复核） |
| `D-QKeyMapper/m_CategoryFilterAllCheckBox` | QCheckBox | 构造 @34521；`connect checkStateChanged @34544`<br>`connect stateChanged @34567` |
| `D-KeyListComboBoxPopup/m_SearchLineEdit` | QLineEdit | 构造 @41884；`connect textChanged @41972` |
| `D-KeyListComboBoxPopup/m_FavoritesToolButton` | QToolButton | 构造 @41886；`connect clicked @41973`<br>`connect customContextMenuRequested @41993` |
| `D-KeyListComboBoxPopup/m_RecentToolButton` | QToolButton | 构造 @41887；`connect clicked @41983`<br>`connect customContextMenuRequested @41994` |
| `D-KeyListComboBoxPopup/m_BackToolButton` | QToolButton | 构造 @41891；`connect clicked @41998` |
| `D-SettingSelectComboBoxPopup/m_SearchLineEdit` | QLineEdit | 构造 @43513；`connect textChanged @43590` |
| `D-SettingSelectComboBoxPopup/m_MoveTopToolButton` | QToolButton | 构造 @43515；`connect clicked @43596` |
| `D-SettingSelectComboBoxPopup/m_MoveUpToolButton` | QToolButton | 构造 @43516；`connect clicked @43597` |
| `D-SettingSelectComboBoxPopup/m_MoveDownToolButton` | QToolButton | 构造 @43517；`connect clicked @43598` |
| `D-SettingSelectComboBoxPopup/m_MoveBottomToolButton` | QToolButton | 构造 @43518；`connect clicked @43599` |
| `D-SettingSelectComboBoxPopup/m_ReorderToolButton` | QToolButton | 构造 @43519；`connect clicked @43600` |
| `D-KeyMappingDataTableWidget/inputCategoryLineEdit` | QLineEdit | 构造 @48474；`connect textChanged @48554`<br>`connect returnPressed @48572` |
| `D-KeyMappingDataTableWidget/applyCategoryButton` | QPushButton | 构造 @48486；`connect clicked @48571` |
| `D-KeyMappingDataTableWidget/triggerTypeComboBox` | QComboBox | 构造 @48775；`connect currentIndexChanged @48891` |
| `D-KeyMappingDataTableWidget/pressTimeSpinBox` | QSpinBox | 构造 @48778；`connect valueChanged @48905` |
| `D-SettingTransferDialog/filePathEdit` | QLineEdit | 构造 @50593；`connect textChanged @50640` |
| `D-SettingTransferDialog/browseBtn` | QPushButton | 构造 @50597；`connect clicked @50637` |

### 动态 macro（2 项）

定义和连接：[qmacrolistdialog.cpp](../../QKeyMapper/qmacrolistdialog.cpp)。局部循环变量（例如 `cb`、`btn`）代表按数据重复创建的一类入口；重命名时保留此定位 ID 或明确记录迁移。

| 稳定定位 ID | 类型 | 定位／绑定线索 |
|---|---|---|
| `D-QMacroListDialog/m_CategoryFilterAllCheckBox` | QCheckBox | 构造 @334；`connect checkStateChanged @356`<br>`connect stateChanged @378` |
| `D-QMacroListDialog/cb` | QCheckBox | 构造 @439；`connect toggled @451` |

### 动态 panel_runtime（1 项）

定义和连接：[qvbuttonpanel.cpp](../../QKeyMapper/qvbuttonpanel.cpp)。局部循环变量（例如 `cb`、`btn`）代表按数据重复创建的一类入口；重命名时保留此定位 ID 或明确记录迁移。

| 稳定定位 ID | 类型 | 定位／绑定线索 |
|---|---|---|
| `D-QVButtonPanel/btn` | QToolButton | 构造 @205；`connect pressed @227` |

本清单合计 387 个定义／构造定位项（UI 316，动态 71），不含运行时重复实例数。动态动作族见上节；DSL、设备／驱动能力及快捷键事件仍须独立盘点。

## 历史切片附录压缩索引（DEMO-P1-108 ～ IB-MCP-139，全文固定锚点 `003186d0`）

> `DOC-TRIM-282 [Gemini]` 将 `2026-10-28`～`2026-11-02` 的早期切片附录（`DEMO-P1-108`～`110`、`DELETE-111`～`113`、`DEMO-P2-114`～`129`、`PKG-130`、`DEMO-P3-131`～`133`、`PERSIST-134`～`136A`、`IB-MCP-139`）按固定锚点压缩归档，以保持本矩阵体积远低于 `256 KiB` 建议上限；完整逐行正文随时可通过 `git show 003186d0:handoff/qkeymapper_mcp_control/capability_matrix.md` 取回，对应运行证据保留在 [map67c1_validation.md](map67c1_validation.md) 与 [ibinput_mcp_integration_validation.md](ibinput_mcp_integration_validation.md)。当前最新已实现能力基线以[唯一计划顶部卡片](qkeymapper_mcp_automation_plan_codex.md)为准（`003186d0` 起为 `25` Rust MCP 工具、`180` 标准 / `172` 演示业务能力）。
