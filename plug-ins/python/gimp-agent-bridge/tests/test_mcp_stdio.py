import json
import os
import subprocess
import sys
from pathlib import Path

import pytest

from gimp_agent_mcp import mcp_stdio, server
from gimp_agent_mcp.mcp_stdio import Image, MCPServer, ToolError

MODERN = {"_meta": {mcp_stdio.META_VERSION: "2026-07-28", mcp_stdio.META_CAPABILITIES: {}}}


@pytest.fixture
def small():
    mcp = MCPServer("test", "1")

    @mcp.tool()
    def add(a: int, b: float = 1.0, tags: list[str] | None = None) -> dict:
        """Add."""
        if a < 0:
            raise ToolError("a must not be negative")
        return {"sum": a + b, "tags": tags}

    @mcp.tool()
    def picture() -> Image:
        """Draw."""
        return Image(b"png")

    return mcp


def ask(mcp, method, params=None):
    return mcp.handle({"jsonrpc": "2.0", "id": 1, "method": method, "params": params or {}})


def call(mcp, name, arguments):
    return ask(mcp, "tools/call", {"name": name, "arguments": arguments})["result"]


def test_handshake_echoes_known_version_and_offers_newest_otherwise(small):
    assert ask(small, "initialize", {"protocolVersion": "2025-06-18"})["result"]["protocolVersion"] == "2025-06-18"
    assert ask(small, "initialize", {"protocolVersion": "1999-01-01"})["result"]["protocolVersion"] == "2025-11-25"


def test_notifications_get_no_answer(small):
    assert small.handle({"jsonrpc": "2.0", "method": "notifications/initialized"}) is None


def test_modern_requests_need_no_handshake(small):
    result = ask(small, "server/discover", MODERN)["result"]
    assert result["supportedVersions"] == ["2026-07-28"] and result["resultType"] == "complete"
    listed = ask(small, "tools/list", MODERN)["result"]
    assert listed["cacheScope"] == "private" and listed["ttlMs"] == 0 and len(listed["tools"]) == 2


def test_unsupported_modern_version_names_the_supported_ones(small):
    error = ask(small, "tools/list", {"_meta": {mcp_stdio.META_VERSION: "2099-01-01"}})["error"]
    assert error["code"] == -32022 and "2026-07-28" in error["data"]["supported"]


def test_schema_comes_from_type_hints(small):
    schema = ask(small, "tools/list")["result"]["tools"][0]["inputSchema"]
    assert schema["required"] == ["a"] and schema["additionalProperties"] is False
    assert schema["properties"]["tags"] == {
        "anyOf": [{"type": "array", "items": {"type": "string"}}, {"type": "null"}], "default": None}


def test_calls_convert_numbers_and_reject_bad_arguments(small):
    assert json.loads(call(small, "add", {"a": "2", "b": 3})["content"][0]["text"])["sum"] == 5
    assert json.loads(call(small, "add", {"a": 2.0})["content"][0]["text"])["sum"] == 3
    for bad in ({}, {"a": 1, "zz": 2}, {"a": "x"}, {"a": True}, {"a": 1, "tags": [1]}, {"a": -1}):
        assert call(small, "add", bad)["isError"], bad


def test_images_and_unknown_names(small):
    assert call(small, "picture", {})["content"] == [{"type": "image", "data": "cG5n", "mimeType": "image/png"}]
    assert ask(small, "tools/call", {"name": "nope"})["error"]["code"] == -32602
    assert ask(small, "nope")["error"]["code"] == -32601


def test_every_gimp_tool_has_a_description_and_schema():
    for tool in ask(server.mcp, "tools/list")["result"]["tools"]:
        assert tool["description"] and tool["inputSchema"]["type"] == "object"


def test_the_installed_script_speaks_only_json_on_stdout(tmp_path):
    script = Path(server.__file__).resolve().parent.parent / "gimp-mcp-server.py"
    lines = [
        '{"jsonrpc":"2.0","id":1,"method":"initialize","params":{"protocolVersion":"2025-06-18"}}',
        '{"jsonrpc":"2.0","method":"notifications/initialized"}',
        "not json",
        '{"jsonrpc":"2.0","id":2,"method":"tools/call","params":{"name":"gimp_help","arguments":{}}}',
    ]
    env = {**os.environ, "GIMP_AGENT_CONFIG_DIR": str(tmp_path)}
    done = subprocess.run([sys.executable, str(script)], input="\n".join(lines) + "\n", capture_output=True, text=True, env=env, timeout=30)
    replies = [json.loads(line) for line in done.stdout.splitlines()]
    assert [r["id"] for r in replies] == [1, None, 2] and done.returncode == 0
    assert "gimp_status" in replies[2]["result"]["content"][0]["text"]
