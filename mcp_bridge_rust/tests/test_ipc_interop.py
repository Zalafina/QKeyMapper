"""Compare the Rust and Python clients against the existing private Qt fixture."""

import argparse
import asyncio
import json
import os
import sys
import time
from pathlib import Path

from mcp import Client, StdioServerParameters
import win32api
import win32file
import win32security

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "mcp_bridge/tests"))
from test_sdk_interop import Fixture, call, connection, elevation, identity, pending
from test_tool_contract import TOOLS
from qkeymapper_mcp.credentials import CredentialStore


def rust_parameters(args, discovery, executable):
    return StdioServerParameters(command=str(args.rust_exe),
        args=["--discovery-file", str(discovery), "--executable", str(executable)],
        cwd=str(args.output))


def new_discovery(output, name, user, value, *, private=True):
    path = output / name
    security = win32security.SECURITY_ATTRIBUTES()
    unexpected_ace = "" if private else "(A;OICI;FR;;;SY)"
    security.SECURITY_DESCRIPTOR = win32security.ConvertStringSecurityDescriptorToSecurityDescriptor(
        f"O:{user}D:P(A;OICI;FA;;;{user}){unexpected_ace}", 1)
    win32file.CreateDirectory(str(path), security)
    hint = path / "instance.json"
    hint.write_text(json.dumps(value, ensure_ascii=False), encoding="utf-8")
    return hint


async def read_mapping_help(client, fixture):
    fixture.command("enable-help")
    await fixture.wait(lambda value: value.get("sequence") == fixture.sequence)

    rust_help = next(tool for tool in (await client.list_tools()).tools if tool.name == "qkm_get_help")
    rust_topics = rust_help.input_schema["properties"]["topic"]["enum"]

    caps = (await call(client, "qkm_get_capabilities"))["result"]
    assert caps["stage"] == "business"
    help_cap = next(c for c in caps["business_capabilities"] if c["id"] == "help.read")
    cpp_topics = help_cap["arguments_schema"]["properties"]["topic"]["enum"]
    assert cpp_topics == rust_topics == [
        "topics_index",
        "basic_mapping",
        "extended_syntax",
        "workflows_and_targets",
        "diagnostics_and_ibinput",
        "original_keys",
        "mapping_keys",
    ], (cpp_topics, rust_topics)

    index_page = (await call(client, "qkm_get_help", {"topic": "topics_index"}))["result"]
    assert index_page["total"] == 1 and index_page["next_offset"] is None
    assert [t["id"] for t in index_page["items"][0]["topics"]] == cpp_topics

    basic_page = (await call(client, "qkm_get_help", {"topic": "basic_mapping"}))["result"]
    assert basic_page["total"] == 1 and basic_page["items"][0]["sequence_max_items_exclusive"] == 1000000

    ext_p1 = (await call(client, "qkm_get_help", {"topic": "extended_syntax", "offset": 0, "limit": 2}))["result"]
    assert ext_p1["total"] == 6 and len(ext_p1["items"]) == 2 and ext_p1["next_offset"] == 2
    ext_all = (await call(client, "qkm_get_help", {"topic": "extended_syntax"}))["result"]
    assert len(ext_all["items"]) == 6 and ext_all["next_offset"] is None
    ext_by_id = {entry["id"]: entry for entry in ext_all["items"]}
    assert "Mouse-Click" not in json.dumps(ext_by_id["mouse_and_gamepad"])
    assert "SendOnSwitchTab" in ext_by_id["mcp_safety_gates"]["blocked_in_qkm_start_mapping"]
    assert ext_by_id["mcp_safety_gates"]["override_flags_supported"] is False

    wf_p1 = (await call(client, "qkm_get_help", {"topic": "workflows_and_targets", "offset": 0, "limit": 2}))["result"]
    assert wf_p1["total"] == 6 and len(wf_p1["items"]) == 2 and wf_p1["next_offset"] == 2
    wf_page = (await call(client, "qkm_get_help", {"topic": "workflows_and_targets"}))["result"]
    assert wf_page["total"] == 6 and len(wf_page["items"]) == 6 and wf_page["next_offset"] is None
    wf_by_id = {entry["id"]: entry for entry in wf_page["items"]}
    assert "post_stop_chaining_argument" not in wf_by_id["run_and_stop_lifecycle"]["stop_tool"]
    assert wf_by_id["run_and_stop_lifecycle"]["post_stop_preview_chaining"]["consumer_tool"] == "qkm_preview_changes"
    assert "disk_ini_writes_disabled_in_demo" not in wf_by_id["demo_mode_differences"]
    assert len(wf_by_id["window_observation_and_capture"]["explicit_settings_window_roles"]) == 10

    diag_p1 = (await call(client, "qkm_get_help", {"topic": "diagnostics_and_ibinput", "offset": 0, "limit": 2}))["result"]
    assert diag_p1["total"] == 4 and len(diag_p1["items"]) == 2 and diag_p1["next_offset"] == 2
    diag_page = (await call(client, "qkm_get_help", {"topic": "diagnostics_and_ibinput"}))["result"]
    assert diag_page["total"] == 4 and len(diag_page["items"]) == 4 and diag_page["next_offset"] is None
    assert any(item["id"] == "device_and_backend_observation" and item["entity"] == "devices" for item in diag_page["items"])

    orig_page = (await call(client, "qkm_get_help", {"topic": "original_keys", "offset": 0, "limit": 2}))["result"]
    assert orig_page["total"] == 3 and len(orig_page["items"]) == 2 and orig_page["next_offset"] == 2
    map_p1 = (await call(client, "qkm_get_help", {"topic": "mapping_keys", "offset": 0, "limit": 2}))["result"]
    assert map_p1["total"] == 3 and len(map_p1["items"]) == 2 and map_p1["next_offset"] == 2
    map_page = (await call(client, "qkm_get_help", {"topic": "mapping_keys"}))["result"]
    assert map_page["total"] == 3 and map_page["next_offset"] is None

    for topic, total in (
        ("topics_index", 1),
        ("basic_mapping", 1),
        ("extended_syntax", 6),
        ("workflows_and_targets", 6),
        ("diagnostics_and_ibinput", 4),
        ("original_keys", 3),
        ("mapping_keys", 3),
    ):
        empty_end = (await call(client, "qkm_get_help", {"topic": topic, "offset": total}))["result"]
        assert empty_end["total"] == total and empty_end["items"] == [] and empty_end["next_offset"] is None
        await call(client, "qkm_get_help", {"topic": topic, "offset": total + 1}, error="invalid_arguments")


async def read_device_observation(client, fixture):
    fixture.command("enable-devices-standard")
    await fixture.wait(lambda value: value.get("sequence") == fixture.sequence)

    caps = (await call(client, "qkm_get_capabilities"))["result"]
    dev_cap = next(c for c in caps["business_capabilities"] if c["id"] == "devices.read")
    assert dev_cap["method"] == "qkm_query" and dev_cap["required_scopes"] == 1 and dev_cap["read_only"] is True
    assert dev_cap["max_snapshot_bytes"] == 12288 and dev_cap["max_gamepads"] == 16

    std = (await call(client, "qkm_query", {"entity": "devices"}))["result"]
    assert std["entity"] == "devices" and std["runtime"]["demo_mode"] is False
    assert std["runtime"]["observation_scope"] == "standard"
    assert std["gamepads"]["sdl_initialized"] is True
    assert std["gamepads"]["classification_scope"] == "known_vigem_blacklist_only"
    assert std["gamepads"]["non_blacklisted_count"] == 1 and "physical_count" not in std["gamepads"]
    gp0 = std["gamepads"]["items"][0]
    assert gp0["has_name"] is True and gp0["has_serial"] is True
    assert "name" not in gp0 and "serial" not in gp0
    assert gp0["catalog_product_name"] == "DualSensePad"
    assert std["virtual_backends"]["vigem"]["available"] is True and std["virtual_backends"]["vigem"]["active_target_count"] == 1
    assert std["interception"]["driver_state"] == "available"
    assert std["interception"]["reboot_required"] is False and std["interception"]["reboot_flag_set"] is False
    kbs = std["interception"]["keyboards"]
    assert len(kbs) == 2 and kbs[0]["hardware_model_id"] == "HID\\VID_046D&PID_C539&MI_00"
    assert kbs[0]["is_last_operated"] is True and kbs[1]["is_last_operated"] is False
    assert kbs[0]["catalog_vendor_name"] == "U" * 127
    assert kbs[0]["catalog_product_name"] == ("V" * 126) + "\U0001F3AE"
    assert "description" not in kbs[0] and "manufacturer" not in kbs[0] and "product_name" not in kbs[0]
    assert kbs[1]["hardware_model_id"] is None and kbs[1]["disabled"] is True
    raw_std = json.dumps(std)
    for secret in (
        "INTEROPSECRET",
        "PRIVATE_TOKEN",
        "INTEROP_PAD_SECRET",
        "INTEROP_DESC_SECRET",
        "INTEROP_MFG_SECRET",
        "INTEROP_PROD_SECRET",
        "hardware_id_sha256_prefix",
    ):
        assert secret not in raw_std, f"Unexpected secret token leaked: {secret}"

    for bad_args in ({"entity": "devices", "offset": 0}, {"entity": "devices", "limit": 10}):
        denied = await client.call_tool("qkm_query", bad_args)
        assert denied.is_error is True and denied.structured_content is None

    fixture.command("enable-devices-demo")
    await fixture.wait(lambda value: value.get("sequence") == fixture.sequence)
    demo = (await call(client, "qkm_query", {"entity": "devices"}))["result"]
    assert demo["runtime"]["demo_mode"] is True and demo["runtime"]["observation_scope"] == "configuration_only_demo"
    assert demo["gamepads"]["sdl_initialized"] is False and demo["gamepads"]["items"] == []
    assert demo["virtual_backends"]["vigem"]["driver_installed"] is None
    assert demo["virtual_backends"]["fakerinput"]["driver_installed"] is None
    assert demo["interception"]["driver_state"] == "unavailable_in_demo"
    assert demo["interception"]["driver_file_present"] is None and demo["interception"]["keyboards"] == []


async def read_wait_states(client, fixture, instance):
    async def set_observation(observation):
        fixture.command(observation)
        await fixture.wait(lambda value: value.get("sequence") == fixture.sequence)

    async def wait(condition, timeout_ms):
        value = (await call(client, "qkm_wait_state", {
            "condition": condition, "timeout_ms": timeout_ms
        }))["result"]
        assert value["condition"] == condition and value["state"]["instance"] == instance
        return value

    await set_observation("wait-idle")
    idle = await wait("stopped_and_quiescent", 200)
    assert idle["outcome"] == "timed_out" and idle["state"]["run"]["stop_completion"] == "unobserved"
    assert (await call(client, "qkm_get_connection_state"))["status"] == "connected"

    await set_observation("wait-checking")
    monitoring = await wait("monitoring_enabled", 1000)
    assert monitoring["outcome"] == "satisfied" and monitoring["state"]["run"]["gui_state"] == "checking"
    samples = (await fixture.wait(lambda value: "wait_samples" in value))["wait_samples"]
    waiting = asyncio.create_task(wait("mapping_active", 4000))
    try:
        await fixture.wait(lambda value: value.get("wait_samples", 0) > samples)
        await call(client, "qkm_get_state", error="busy_or_closed")
        await set_observation("wait-active")
        active = await waiting
        assert active["outcome"] == "satisfied" and active["state"]["run"]["gui_state"] == "mapping_matched"
    finally:
        if not waiting.done():
            waiting.cancel()
            await asyncio.gather(waiting, return_exceptions=True)

    await set_observation("wait-cleaned")
    stopped = await wait("stopped_and_quiescent", 1000)
    assert stopped["outcome"] == "satisfied" and stopped["state"]["run"]["stop_completion"] == "observed"

    await set_observation("wait-stall")
    samples = (await fixture.wait(lambda value: "wait_samples" in value))["wait_samples"]
    waiting = asyncio.create_task(call(client, "qkm_wait_state",
        {"condition": "monitoring_enabled", "timeout_ms": 4000}, error="cancelled"))
    try:
        await fixture.wait(lambda value: value.get("wait_samples", 0) > samples)
        await call(client, "qkm_disconnect")
        await waiting
        await connection(client, "disconnected")
    finally:
        if not waiting.done():
            waiting.cancel()
            await asyncio.gather(waiting, return_exceptions=True)

    await call(client, "qkm_connect")
    assert (await connection(client, "connected"))["instance"] == instance
    started = time.monotonic()
    await call(client, "qkm_wait_state", {"condition": "monitoring_enabled", "timeout_ms": 300}, error="timeout")
    assert time.monotonic() - started < 3
    assert (await connection(client, "failed"))["error"] == "timeout"


async def exercise(args):
    assert elevation(win32api.GetCurrentProcess()) == 0
    checks = []

    def passed(name):
        checks.append(name)
        print("PASS", name, flush=True)

    async with Client(rust_parameters(args, args.output / "absent/instance.json", args.test_exe)) as client:
        assert {tool.name for tool in (await client.list_tools()).tools} == TOOLS
        assert (await client.call_tool("qkm_connect", {"unexpected": True})).is_error
        assert (await call(client, "qkm_get_connection_state"))["status"] == "disconnected"
        await call(client, "qkm_connect")
        assert (await connection(client, "failed"))["error"] == "application_unavailable"
    passed("bounded Rust tool catalog, invalid arguments, absent target")

    fixture = Fixture(args.test_exe, args.qt_bin, args.output)
    store = None
    owns_credential = False
    try:
        state = await fixture.wait(lambda value: value.get("enabled"))
        discovery = Path(state["discovery"])
        own = identity(os.getpid())
        assert own.same_login(identity(fixture.pid))
        store = CredentialStore(discovery, args.test_exe, own.session)
        assert store.load() is None, "fixture must start without a stored credential"
        owns_credential = True
        rust = rust_parameters(args, discovery, args.test_exe)
        original = json.loads(discovery.read_text(encoding="utf-8"))

        async with Client(rust_parameters(args, discovery, Path(sys.executable))) as client:
            await call(client, "qkm_request_pairing")
            assert (await connection(client, "failed"))["error"] == "executable_rejected"
        for name, changed, is_private, reason in (
            ("bad-acl", original, False, "unsafe_discovery"),
            ("bad-created", {**original, "created": str(int(original["created"]) + 1)}, True, "identity_rejected"),
            ("bad-exe", {**original, "executable": sys.executable}, True, "executable_rejected"),
            ("bad-pipe", {**original, "pipe": original["pipe"] + "0"}, True, "invalid_discovery"),
        ):
            hint = new_discovery(args.output, name, own.user, changed, private=is_private)
            async with Client(rust_parameters(args, hint, args.test_exe)) as client:
                await call(client, "qkm_request_pairing")
                assert (await connection(client, "failed"))["error"] == reason
        assert not fixture.state()["pending"] and store.load() is None
        passed("actual EXE and creation stamp, private ACL and fixed pipe validation")

        async with Client(rust) as client:
            await call(client, "qkm_connect")
            await connection(client, "pairing_required")
            await pending(client, fixture)
            await call(client, "qkm_connect", error="busy_or_closed")
            await call(client, "qkm_get_capabilities", error="busy_or_closed")
            started = time.monotonic()
            await call(client, "qkm_disconnect")
            await connection(client, "disconnected")
            await fixture.wait(lambda value: not value.get("pending"))
            assert time.monotonic() - started < 3 and store.load() is None
            await asyncio.sleep(1.05)
            await pending(client, fixture)
            fixture.command("reject")
            await connection(client, "failed")
            assert store.load() is None
        passed("busy admission, native cancellation, GUI fixture refusal")

        await asyncio.sleep(1.05)
        async with Client(rust) as client:
            await pending(client, fixture)
            fixture.command("approve")
            bound = await connection(client, "connected")
            assert bound["scopes"] == 1
            cap = (await call(client, "qkm_get_capabilities"))["result"]
            assert cap["instance"] == bound["instance"] and cap["stage"] == "transport_only"
            assert cap["scopes"] == 1 and cap["business_capabilities"] == []
            await call(client, "qkm_get_state", error="unsupported_capability")
            for tool, arguments in (
                ("qkm_wait_state", {"condition": "monitoring_enabled", "timeout_ms": 1000}),
                ("qkm_get_help", {"topic": "basic_mapping"}),
                ("qkm_query", {"entity": "tabs", "offset": 1, "limit": 5}),
                ("qkm_get_operation", {"operation_id": "a" * 32}),
            ):
                denied = await call(client, tool, arguments, error="unsupported_capability")
                assert denied["message"] == "Business capability is not connected."
            for tool, arguments in (
                ("qkm_preview_changes", {"action": "configuration.save", "setting_name": "Synthetic"}),
                ("qkm_apply_changes", {"preview_id": "a" * 32}),
                ("qkm_cancel_changes", {"preview_id": "a" * 32}),
                ("qkm_stop_mapping", {"instance": bound["instance"], "request_id": "b" * 32}),
            ):
                await call(client, tool, arguments, error="permission_denied")
            revision = "a" * 64
            tab = revision + ":source:0"
            row = revision + ":row:0:0"
            editor = {"source_ref": row, "presentation": "private_background"}
            settings = {"source_tab_ref": tab, "presentation": "private_background"}
            window = "b" * 64
            await call(client, "qkm_start_mapping", {"instance": bound["instance"], "request_id": "c" * 32,
                "source_revision": revision, "source_tab_ref": tab, "save_policy": "start_only"}, error="permission_denied")
            for tool, arguments in (
                ("qkm_open_mapping_editor", editor),
                ("qkm_close_mapping_editor", {**editor, "window_ref": window}),
                ("qkm_open_mapping_settings", settings),
                ("qkm_close_mapping_settings", {**settings, "window_ref": window}),
                ("qkm_capture_window", {"role": "main", "window_ref": window,
                    "source_revision": revision, "source_tab_ref": tab}),
            ):
                await call(client, tool, arguments, error="permission_denied")
            await fixture.wait(lambda value: value["authenticated"] == 1)
        assert store.load() is not None
        async with Client(rust) as client:
            await call(client, "qkm_connect")
            assert (await connection(client, "connected"))["instance"] == bound["instance"]
            await fixture.wait(lambda value: value["authenticated"] == 2)
            async with Client(rust) as other:
                await call(other, "qkm_connect")
                status = await connection(other, "failed", timeout=7)
                assert status["error"] in ("pipe_busy", "connection_closed", "identity_rejected"), status
            assert (await call(client, "qkm_get_capabilities"))["result"]["scopes"] == 1
            fixture.command("revoke")
            await fixture.wait(lambda value: value["pair_count"] == 0)
            await call(client, "qkm_get_capabilities", error=("connection_closed", "identity_rejected"))
        async with Client(rust) as client:
            await call(client, "qkm_connect")
            await connection(client, "failed")
            assert not fixture.state()["pending"]
        passed("v1 DPAPI credential, Rust reconnect, busy peer and revocation")

        store.forget()
        await asyncio.sleep(1.05)
        async with Client(rust) as client:
            await pending(client, fixture)
            fixture.command("approve")
            assert (await connection(client, "connected"))["scopes"] == 1
        async with Client(rust, mode="legacy") as client:
            await call(client, "qkm_connect")
            assert (await connection(client, "connected"))["instance"] == bound["instance"]
            assert (await call(client, "qkm_get_capabilities"))["result"]["scopes"] == 1
        await fixture.wait(lambda value: value["authenticated"] == 4)
        passed("fresh v1 credential reused by a new legacy stdio session")

        await asyncio.sleep(1.05)
        started = time.monotonic()
        async with Client(rust) as client:
            await pending(client, fixture)
        await fixture.wait(lambda value: not value.get("pending"))
        assert time.monotonic() - started < 5
        assert fixture.state()["authenticated"] == 4
        passed("closing stdio drains a pending native job")

        for mode in ("legacy", "2026-07-28"):
            async with Client(rust, mode=mode) as client:
                await call(client, "qkm_connect")
                connected = await connection(client, "connected")
                assert connected["scopes"] == 1
                await read_mapping_help(client, fixture)
                await read_device_observation(client, fixture)
                await read_wait_states(client, fixture, connected["instance"])
            passed(f"{mode} bounded wait, 7-topic qkm_get_help and devices.read over private IPC")
    finally:
        try:
            if store is not None and owns_credential:
                store.forget()
                assert store.load() is None
        finally:
            fixture.close()
    passed("dedicated credential removed, private fixture exit 0")
    (args.output / "result.json").write_text(
        json.dumps({"checks": checks, "desktop_scope": "private", "server_integrity": "medium",
                    "fixture_exe": str(args.test_exe), "rust_exe": str(args.rust_exe)}, indent=2) + "\n",
        encoding="utf-8")


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--rust-exe", required=True, type=Path)
    parser.add_argument("--test-exe", required=True, type=Path)
    parser.add_argument("--qt-bin", required=True, type=Path)
    parser.add_argument("--output", required=True, type=Path)
    args = parser.parse_args()
    if sys.flags.optimize:
        parser.error("Run the fixture with assertions enabled.")
    for key in ("rust_exe", "test_exe", "qt_bin", "output"):
        setattr(args, key, getattr(args, key).resolve())
    out = ROOT / "out"
    if out not in args.output.parents or out not in args.test_exe.parents or out not in args.rust_exe.parents:
        parser.error("Use only repository out/ artifacts and a fresh output directory.")
    if args.test_exe.name != "QKeyMapperMcpControlTest.exe":
        parser.error("The approved asInvoker MCP control test target is required.")
    args.output.mkdir(parents=True, exist_ok=False)
    asyncio.run(exercise(args))
