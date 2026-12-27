"""agent: claude-opus-5-6 | anthropic | 2026-12-27 | created"""
import json
import os
import stat

import pytest
from gimp_agent_mcp import connect

ENTRY = {"command": "python3", "args": ["server.py"], "env": {"GIMP_AGENT_CONFIG_DIR": "/x"}}


def assistant(tmp_path, text=None):
    path = tmp_path / "Claude" / "config.json"
    if text is not None:
        path.parent.mkdir()
        path.write_text(text, encoding="utf-8")
    return connect.Assistant("Claude", path)


def test_connect_keeps_everything_else(tmp_path):
    old = {"theme": "dark", "mcpServers": {"other": {"command": "o"}}, "name": "Ștefan"}
    claude = assistant(tmp_path, json.dumps(old))
    os.chmod(claude.path, 0o640)
    assert not claude.is_connected(ENTRY)
    claude.connect(ENTRY)
    assert claude.is_connected(ENTRY)
    new = json.loads(claude.path.read_text(encoding="utf-8"))
    assert new.pop("mcpServers") == {"other": {"command": "o"}, "gimpcraft": ENTRY}
    assert new == {"theme": "dark", "name": "Ștefan"}
    assert stat.S_IMODE(os.stat(claude.path).st_mode) == 0o640 or os.name == "nt"
    assert json.loads((claude.path.parent / "config.json.before-gimpcraft").read_text(encoding="utf-8")) == old
    assert sorted(os.listdir(claude.path.parent)) == ["config.json", "config.json.before-gimpcraft"]


@pytest.mark.parametrize("text", [None, "", "{}"])
def test_connect_without_settings(tmp_path, text):
    claude = assistant(tmp_path, text)
    claude.connect(ENTRY)
    assert claude.is_connected(ENTRY)


@pytest.mark.parametrize("text", ["{broken", "[]", '{"mcpServers": []}'])
def test_a_file_that_is_not_understood_is_not_touched(tmp_path, text):
    claude = assistant(tmp_path, text)
    with pytest.raises(ValueError):
        claude.connect(ENTRY)
    assert claude.path.read_text(encoding="utf-8") == text
    assert not claude.is_connected(ENTRY)


def test_only_what_is_installed(tmp_path, monkeypatch):
    monkeypatch.setenv("XDG_CONFIG_HOME", str(tmp_path / ".config"))
    monkeypatch.setenv("APPDATA", str(tmp_path / ".config"))
    monkeypatch.setattr(connect.sys, "platform", "linux")
    monkeypatch.setattr(connect.shutil, "which", lambda name: None)
    assert connect.assistants(tmp_path) == []
    (tmp_path / ".cursor").mkdir()
    (tmp_path / ".config" / "Claude").mkdir(parents=True)
    assert [found.name for found in connect.assistants(tmp_path)] == ["Claude", "Cursor"]


def test_the_server_of_an_appimage_is_copied(tmp_path, monkeypatch):
    folder = os.path.dirname(os.path.dirname(os.path.abspath(connect.__file__)))
    monkeypatch.setenv("APPIMAGE", "/apps/GIMPCraft.AppImage")
    monkeypatch.setenv("APPDIR", folder)
    monkeypatch.setattr(connect, "_host_python", lambda appdir: "/usr/bin/python3")
    entry = connect.server_entry(str(tmp_path))
    assert entry["command"] == "/usr/bin/python3"
    assert entry["args"] == [str(tmp_path / "mcp-server" / "gimp-mcp-server.py")]
    assert (tmp_path / "mcp-server" / "gimp_agent_mcp" / "server.py").is_file()
    monkeypatch.setattr(connect, "_host_python", lambda appdir: None)
    assert connect.server_entry(str(tmp_path))["command"] == "/apps/GIMPCraft.AppImage"


def test_the_server_of_an_installation_is_used_directly(tmp_path, monkeypatch):
    monkeypatch.delenv("APPIMAGE", raising=False)
    entry = connect.server_entry(str(tmp_path), "/opt/python3")
    assert entry["command"] == "/opt/python3" and os.path.isfile(entry["args"][0])
    assert os.listdir(tmp_path) == []
