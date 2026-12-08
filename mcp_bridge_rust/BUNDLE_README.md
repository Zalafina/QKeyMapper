# QKeyMapper MCP 使用说明（Windows x64）

将整个目录解压到本机。若清单的 `app_local` 列出 `VCRUNTIME140.dll`，请将它与 Sidecar EXE 放在同一目录。单 EXE 候选的 `app_local` 为空。本组件由普通权限客户端通过 stdio 启动。运行端需要 64 位 Windows 10／11 和包含 MCP 接口的 QKeyMapper，Sidecar 自身无需 Python、Rust 或开发工具。Windows 7 x86 不支持 QKeyMapper MCP 功能，Qt5 x86 Release 不包含 Sidecar。

正式 x64 Release 的 Sidecar 与 `QKeyMapper.exe` 同级，客户端以普通权限用其绝对路径启动。若从独立组件运行，请使用组件清单中 `binary` 指定的 EXE。**推荐使用零参数多目标自动发现模式**（无需在客户端配置文件中硬编码实例路径）：在目标 QKeyMapper 的 MCP 控制窗启用接口后，客户端直接调用 `qkm_list_targets` 发现本机候选实例；若需显式锁定单个目标，也可复制控制窗中的连接信息文件路径，使用 `--executable` 与 `--discovery-file`（或 `--persistent-target`）启动。

## Codex 项目配置

零参数多目标自动发现（推荐）：

```toml
[mcp_servers.qkeymapper]
command = "D:/Tools/QKeyMapper/qkeymapper_mcp.exe"
args = []
```

显式单目标模式（可选）：

```toml
[mcp_servers.qkeymapper]
command = "D:/Tools/QKeyMapper/qkeymapper_mcp.exe"
args = ["--executable", "D:/Tools/QKeyMapper/QKeyMapper.exe", "--discovery-file", "C:/Path/from/management/instance.json"]
```

## Antigravity CLI 工作区配置 `.agents/mcp_config.json`

零参数多目标自动发现（推荐）：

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

显式单目标模式（可选）：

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

- **零参数多目标流程**：先调用 `qkm_list_targets` 枚举当前登录会话内已启用 MCP 的 QKeyMapper 候选实例（必要时可用 `qkm_import_target` 导入显式 `discovery_file`）；若尚无有效配对，先对选定目标执行 `qkm_request_pairing` 并在目标 QKeyMapper 的 MCP 控制窗核对客户端路径与权限后点击批准（涉及可视确认需授予 `ShowWindows` 权限）；随后调用 `qkm_show_target_window` 唤出目标主窗及黄色闪烁确认外框，取得本次 `display_id` 及 `display_foreground_verified`。调用 `qkm_confirm_target_binding`（`action="confirm"`，并传入同一 `target_id` 与本次 `display_id`）的必要前提，是该 `display_id` 在有效期内已锁存同代前台证据（`display_foreground_verified=true`）：若 `qkm_show_target_window` 首次已返回 `display_foreground_verified=true`，可经用户确认后直接用本次 `display_id` 完成确认绑定；若首次 `qkm_show_target_window` 返回 `display_foreground_verified=false`，仅由用户切到或点击目标窗并不足以消费该显示，必须再对同一 `target_id` 与本次 `display_id` 调用只读 `qkm_observe_target_window` 取得 `display_foreground_verified=true` 后再确认，否则 `qkm_confirm_target_binding` 将返回 `foreground_not_verified`。绑定完成后可在同一 Sidecar 会话中按同样流程切换至另一实例。
- **显式单目标流程**：用 `qkm_connect` 复用有效配对并查询 `qkm_get_connection_state`；需要新配对时调用 `qkm_request_pairing`，在目标 QKeyMapper 内确认实际客户端及权限。连接忙碌时由占用方主动断开。项目文件只包含连接参数，客户端配对密钥由 Windows 凭据管理器保存。

`--persistent-target` 是 `--discovery-file` 的显式替代选项，沿用产品现有的持久配对及当前登录发现范围。专用只配置演示部署可选 `--product-demo-record` 或 `--demo-record PATH`；只有宿主明确允许写入演示时才附加 `--enable-demo-mapping`。演示图片由支持 MCP 图片的客户端消费，渠道发送由对应 gateway 处理。

Antigravity CLI 可将 MCP 图片保存为宿主文件。若当前会话的文件权限拒绝回读，可将核验过的本次 PNG 以图像附件交给支持内联图片的客户端。

Rust 是唯一受支持的 Sidecar。仍配置旧 Python 入口时，先断开并退出旧进程，再由用户显式将客户端启动命令改为本包 EXE，保留原目标参数并移除 Python 启动器参数。启动新会话，用 `qkm_connect` 核对实际实例和已有配对。配对凭据继续由 Windows 凭据管理器保护。

构建用组件的 `bundle-manifest.json` 包含依赖清单及文件摘要。第三方许可原件位于 `third-party`，主项目许可见 `QKeyMapper-LICENSE.txt`。正式 x64 Release 的合并许可位于 `licenses/QKeyMapper-MCP-Licenses.txt`。随动态测试组件分发的 Microsoft Visual C++ 运行库适用对应的 Visual Studio 许可和再分发条款。
