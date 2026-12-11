# QKeyMapper MCP 使用说明（Windows x64）

将整个目录解压到本机。若清单的 `app_local` 列出 `VCRUNTIME140.dll`，请将它与 Sidecar EXE 放在同一目录。单 EXE 候选的 `app_local` 为空。本组件由普通权限客户端通过 stdio 启动。运行端需要 64 位 Windows 10／11 和包含 MCP 接口的 QKeyMapper，Sidecar 自身无需 Python、Rust 或开发工具。Windows 7 x86 不支持 QKeyMapper MCP 功能，Qt5 x86 Release 不包含 Sidecar。

正式 x64 Release 的 Sidecar 与 `QKeyMapper.exe` 同级，客户端以普通权限用其绝对路径启动。若从独立组件运行，请使用组件清单中 `binary` 指定的 EXE。请按使用场景二选一：

- **日常固定单实例（首选）**：使用 `--executable "<目录>/QKeyMapper.exe" --persistent-target`。目标 QKeyMapper 启用 MCP 接口并完成一次批准配对后即可直接连接；后续新的 Sidecar 会话与重启均可免黄色确认外框直连，且普通读取与配置修改无需授予「显示窗口」（`ShowWindows`）权限。
- **多实例／多目录切换（推荐）**：使用零参数多目标自动发现模式（`args = []`），无需在客户端配置文件中硬编码副本路径，客户端通过 `qkm_list_targets` 发现并切换本机多个已启用 MCP 的 QKeyMapper 副本或不同版本目录。注意：**即使本机当前仅运行 1 个 QKeyMapper，只要采用零参数模式，新的 Sidecar 会话首次操作目标前（及切换副本时）都需要重新通过黄色闪烁外框确认目标，且需授予「显示窗口」（`ShowWindows`）权限**。

若需临时锁定某次会话的显式连接信息文件，也可使用 `--executable` 与 `--discovery-file`（取自 QKeyMapper「Agent / MCP 控制」窗口）。

> **配置刷新提示**：修改客户端配置文件（含由 AI 自动写入）后，请先在客户端中**重载 MCP 服务**；若服务列表或工具中仍未出现 `qkeymapper`，请**完整退出并重启 AI 客户端**，再新开空白对话发起连接。

## Codex 项目配置

固定单目标持久模式（日常单实例首选）：

```toml
[mcp_servers.qkeymapper]
command = "D:/Tools/QKeyMapper/qkeymapper_mcp.exe"
args = ["--executable", "D:/Tools/QKeyMapper/QKeyMapper.exe", "--persistent-target"]
```

零参数多目标自动发现（多实例／多目录切换推荐）：

```toml
[mcp_servers.qkeymapper]
command = "D:/Tools/QKeyMapper/qkeymapper_mcp.exe"
args = []
```

显式 `--discovery-file` 单目标模式（可选）：

```toml
[mcp_servers.qkeymapper]
command = "D:/Tools/QKeyMapper/qkeymapper_mcp.exe"
args = ["--executable", "D:/Tools/QKeyMapper/QKeyMapper.exe", "--discovery-file", "C:/Path/from/management/instance.json"]
```

## Antigravity CLI 工作区配置 `.agents/mcp_config.json`

固定单目标持久模式（日常单实例首选）：

```json
{
  "mcpServers": {
    "qkeymapper": {
      "command": "D:/Tools/QKeyMapper/qkeymapper_mcp.exe",
      "args": ["--executable", "D:/Tools/QKeyMapper/QKeyMapper.exe", "--persistent-target"]
    }
  }
}
```

零参数多目标自动发现（多实例／多目录切换推荐）：

```json
{
  "mcpServers": {
    "qkeymapper": {
      "command": "D:/Tools/QKeyMapper/qkeymapper_mcp.exe",
      "args": []
    }
  }
}
```

显式 `--discovery-file` 单目标模式（可选）：

```json
{
  "mcpServers": {
    "qkeymapper": {
      "command": "D:/Tools/QKeyMapper/qkeymapper_mcp.exe",
      "args": ["--executable", "D:/Tools/QKeyMapper/QKeyMapper.exe", "--discovery-file", "C:/Path/from/management/instance.json"]
    }
  }
}
```

## 连接、多目标确认绑定及配对

- **固定单目标流程（`--executable` + `--persistent-target` 或 `--discovery-file`）**：用 `qkm_connect` 复用有效配对并查询 `qkm_get_connection_state`（`qkm_connect` 与 `qkm_request_pairing` 为异步入队调用，返回 `accepted=true` 后应查询连接状态确认实际结果）；需要新配对时调用 `qkm_request_pairing`，在目标 QKeyMapper 内核对实际客户端路径并按最小权限原则勾选权限后点击批准（普通读取与配置无需勾选「显示窗口」），批准后自动绑定可用。连接忙碌时由占用方主动断开。项目文件只包含连接参数，客户端配对密钥由 Windows 凭据管理器保存。
- **零参数多目标流程（`args = []`）**：先调用 `qkm_list_targets` 枚举当前登录会话内已启用 MCP 的 QKeyMapper 候选实例（必要时可用 `qkm_import_target` 导入显式 `discovery_file`）；若尚无有效配对，先对选定目标执行 `qkm_request_pairing` 并在目标 QKeyMapper 的 MCP 控制窗核对客户端路径与权限后点击批准（零参数可视确认必须授予「显示窗口」/`ShowWindows` 权限），随后查询 `qkm_get_connection_state` 核实状态。每个新的 Sidecar 会话首次操作目标前（即使当前仅运行 1 个实例），或在同一会话切换至另一待确认目标（`switching=true`）时，均需调用 `qkm_show_target_window`（传入待确认目标 `pending.target_id`）唤出目标主窗及黄色闪烁确认外框，取得本次 `display_id` 及 `display_foreground_verified`。调用 `qkm_confirm_target_binding`（`action="confirm"`，并传入同一 `target_id` 与本次 `display_id`）的必要前提，是该 `display_id` 在有效期内已锁存同代前台证据（`display_foreground_verified=true`）：若 `qkm_show_target_window` 首次已返回 `display_foreground_verified=true`，可经用户确认后直接用本次 `display_id` 完成确认绑定；若首次 `qkm_show_target_window` 返回 `display_foreground_verified=false`，仅由用户切到或点击目标窗并不足以消费该显示，必须再对同一 `target_id` 与本次 `display_id` 调用只读 `qkm_observe_target_window` 取得 `display_foreground_verified=true` 后再确认，否则 `qkm_confirm_target_binding` 将返回 `foreground_not_verified`。绑定完成后可在同一 Sidecar 会话中按同样流程切换至另一实例。
- **已绑定主窗纯唤出与启停映射边界**：对已绑定目标仅需把主窗口从托盘或最小化唤出且不启动 5 分钟闪烁黄框时，可调用 `qkm_show_target_window(purpose="show_only")`（若同时存在待确认切换目标，须显式传入已绑定目标的 `target_id`；`show_only` 不适用于待确认目标）。若对已绑定目标调用了默认 `confirm_binding` 亮起黄框，在当前无待确认切换目标时可携带该次 `target_id` 与 `display_id` 调用 `qkm_confirm_target_binding(action="cancel", target_id=..., display_id=...)` 立即消框且不解绑。`qkm_start_mapping` 仅启动受支持的普通（非全局）配置，`qkm_stop_mapping` 仅停止无停止动作的未匹配监视或由 MCP 启动的已匹配映射，不会停止用户手动或开机自启的全局／已匹配映射；手动停止映射进入空闲后，MCP 可按既有权限正常预览、编辑并显式保存全局按键映射（`QKeyMapperGlobalSetting`）。

`--persistent-target` 是 `--discovery-file` 的显式替代选项，沿用产品现有的持久配对及当前登录发现范围。专用只配置演示部署可选 `--product-demo-record` 或 `--demo-record PATH`；只有宿主明确允许写入演示时才附加 `--enable-demo-mapping`。演示图片由支持 MCP 图片的客户端消费，渠道发送由对应 gateway 处理。

Antigravity CLI 可将 MCP 图片保存为宿主文件。若当前会话的文件权限拒绝回读，可将核验过的本次 PNG 以图像附件交给支持内联图片的客户端。

Rust 是唯一受支持的 Sidecar。仍配置旧 Python 入口时，先断开并退出旧进程，再由用户显式将客户端启动命令改为本包 EXE，保留原目标参数并移除 Python 启动器参数。启动新会话，用 `qkm_connect` 核对实际实例和已有配对。配对凭据继续由 Windows 凭据管理器保护。

构建用组件的 `bundle-manifest.json` 包含依赖清单及文件摘要。第三方许可原件位于 `third-party`，主项目许可见 `QKeyMapper-LICENSE.txt`。正式 x64 Release 的合并许可位于 `licenses/QKeyMapper-MCP-Licenses.txt`。随动态测试组件分发的 Microsoft Visual C++ 运行库适用对应的 Visual Studio 许可和再分发条款。
