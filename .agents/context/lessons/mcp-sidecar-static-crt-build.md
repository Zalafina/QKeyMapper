# MCP Rust Sidecar Static CRT Deployment Build

Verified against `QKeyMapper/QKeyMapper.pro`, `mcp_bridge_rust/tools/build_windows.ps1`, `mcp_bridge_rust/tools/package_windows.py`, `mcp_bridge_rust/tools/smoke_windows_bundle.ps1`, and `scripts/release/build_release.ps1` on 2026-12-01. Confidence: high.

## Rule

Always build and update the deployment-slot Rust Sidecar (`QKeyMapper/build/mcp_bridge/x86_64-pc-windows-msvc/release/qkeymapper-mcp-rust.exe`) through the repository build script:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File mcp_bridge_rust/tools/build_windows.ps1 -TargetDirectory QKeyMapper/build/mcp_bridge
```

Do **not** populate or overwrite `QKeyMapper/build/mcp_bridge/...` by copying `mcp_bridge_rust/target/release/qkeymapper-mcp-rust.exe` produced by a bare `cargo build --release`.

## Why

- `build_windows.ps1` pins the expected Rust toolchain, passes `--locked --target x86_64-pc-windows-msvc`, and injects `CARGO_ENCODED_RUSTFLAGS='-Ctarget-feature=+crt-static'`.
- A bare `cargo +stable build --release` links against the dynamic MSVC CRT (`VCRUNTIME140.dll` and `api-ms-win-crt-*`).
- Formal release packaging (`scripts/release/build_release.ps1`) bundles the same x64 standalone sidecar (`qkeymapper_mcp.exe`) into both `Qt6_x64` (MSVC 2022) and `Qt5_x64` (MSVC 2019) archives, so static CRT avoids MSVC runtime minor-version mismatches across kits as well as standalone invocation failures.
- `package_windows.py` (`dumpbin` import-table check) and `smoke_windows_bundle.ps1` (live loaded-module check for `vcruntime*` / `msvcp*`) reject dynamic-CRT binaries during release packaging.

## Verification Tip

Checking only whether `vcruntime140.dll` exists in a Qt release ZIP is not sufficient because `QKeyMapper.exe` itself uses dynamic MSVC CRT (`-MD`). To verify the sidecar directly, inspect its own PE imports with `dumpbin /dependents <sidecar.exe>` and confirm `VCRUNTIME140.dll` and `api-ms-win-crt-*` are absent.
