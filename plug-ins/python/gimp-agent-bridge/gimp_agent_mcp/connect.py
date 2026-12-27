"""Connects AI assistants on this computer to GIMPCraft, by adding it to their list of MCP servers.

exports: server_entry, configuration, Assistant, assistants
used_by: gimp-agent-bridge.py, ../../local-ai/create_ai.py, tests/test_connect.py
rules:   only on a click of the person. The settings of another program are theirs: everything else
         in the file stays as it is, the old file is kept, and a file that cannot be read is not touched.
agent:   claude-opus-5-6 | anthropic | 2026-12-27 | created
"""

from __future__ import annotations

import json
import os
import shutil
import subprocess
import sys
from pathlib import Path

NAME = "gimpcraft"
SERVER = "gimp-mcp-server.py"


def _host_python(appdir: str) -> str | None:
    """A Python of the system, since the one of an AppImage is only there while GIMPCraft runs."""
    for folder in os.environ.get("PATH", "").split(os.pathsep) + ["/usr/bin", "/usr/local/bin"]:
        candidate = os.path.join(folder, "python3")
        if folder and not candidate.startswith(appdir) and os.access(candidate, os.X_OK):
            try:
                clean = {k: v for k, v in os.environ.items() if k not in ("LD_PRELOAD", "LD_LIBRARY_PATH", "PYTHONHOME", "PYTHONPATH")}
                check = [candidate, "-c", "import sys; sys.exit(sys.version_info < (3, 10))"]
                if subprocess.run(check, env=clean, timeout=10, capture_output=True).returncode == 0:
                    return candidate
            except (OSError, subprocess.SubprocessError):
                continue
    return None


def server_entry(config_dir: str, python: str | None = None) -> dict:
    """What an assistant needs to start the server that belongs to this GIMPCraft."""
    folder = Path(__file__).resolve().parent.parent
    server, command, before = str(folder / SERVER), python or sys.executable, []
    appimage, appdir = os.environ.get("APPIMAGE"), os.environ.get("APPDIR")
    if appimage and appdir and server.startswith(os.path.realpath(appdir)):
        # The files of an AppImage are in another folder every time it starts, so the server gets a copy.
        copy = Path(config_dir) / "mcp-server"
        ignore = shutil.ignore_patterns("__pycache__")
        shutil.copytree(folder / "gimp_agent_mcp", copy / "gimp_agent_mcp", ignore=ignore, dirs_exist_ok=True)
        shutil.copyfile(folder / SERVER, copy / SERVER)
        server = str(copy / SERVER)
        command = _host_python(os.path.realpath(appdir))
        if command is None:
            command, before = appimage, ["--install-update"]  # AppRun: runs its own Python
    return {"command": command, "args": [*before, server], "env": {"GIMP_AGENT_CONFIG_DIR": config_dir}}


def configuration(entry: dict) -> str:
    """The text to paste for an assistant that is not in the list."""
    return json.dumps({"mcpServers": {NAME: entry}}, indent=2, ensure_ascii=False)


class Assistant:
    """A program with a JSON file that has "mcpServers"."""

    def __init__(self, name: str, path: Path):
        self.name, self.path = name, path

    def _read(self) -> dict:
        if not self.path.is_file() or not self.path.read_text(encoding="utf-8-sig").strip():
            return {}
        settings = json.loads(self.path.read_text(encoding="utf-8-sig"))
        if not isinstance(settings, dict) or not isinstance(settings.get("mcpServers", {}), dict):
            raise ValueError(f"{self.path} is not what was expected")
        return settings

    def is_connected(self, entry: dict) -> bool:
        try:
            return self._read().get("mcpServers", {}).get(NAME) == entry
        except (OSError, ValueError):
            return False

    def connect(self, entry: dict) -> None:
        """OSError or ValueError if the file could not be read or written. Then nothing has changed."""
        settings = self._read()
        settings.setdefault("mcpServers", {})[NAME] = entry
        path = Path(os.path.realpath(self.path))  # it can be a link to where someone keeps their settings
        path.parent.mkdir(parents=True, exist_ok=True)
        new = path.with_name(path.name + ".gimpcraft-new")
        try:
            new.touch(mode=0o600)
            new.write_text(json.dumps(settings, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
            if path.is_file():
                shutil.copymode(path, new)
                shutil.copy2(path, path.with_name(path.name + ".before-gimpcraft"))
            os.replace(new, path)
        finally:
            new.unlink(missing_ok=True)


class ClaudeCode(Assistant):
    """Has a command of its own for this, and writes its file all the time."""

    def __init__(self, program: str, path: Path):
        super().__init__("Claude Code", path)
        self.program = program

    def is_connected(self, entry: dict) -> bool:
        try:
            found = self._read().get("mcpServers", {}).get(NAME) or {}
        except (OSError, ValueError):
            return False
        return all(found.get(key) == value for key, value in entry.items())

    def connect(self, entry: dict) -> None:
        def run(*arguments):
            return subprocess.run([self.program, "mcp", *arguments], capture_output=True, text=True, timeout=60)

        try:
            run("remove", "--scope", "user", NAME)  # an older one, add does not replace it
            result = run("add-json", "--scope", "user", NAME, json.dumps({"type": "stdio", **entry}))
        except subprocess.SubprocessError as error:
            raise OSError(str(error)) from error
        if result.returncode:
            raise OSError((result.stderr or result.stdout).strip()[:300])


def assistants(home: Path | None = None) -> list[Assistant]:
    """The ones that are on this computer."""
    home = home or Path.home()
    if sys.platform == "win32":
        settings = Path(os.environ.get("APPDATA") or home / "AppData" / "Roaming")
    elif sys.platform == "darwin":
        settings = home / "Library" / "Application Support"
    else:
        settings = Path(os.environ.get("XDG_CONFIG_HOME") or home / ".config")
    found: list[Assistant] = []
    if (settings / "Claude").is_dir():
        found.append(Assistant("Claude", settings / "Claude" / "claude_desktop_config.json"))
    program = shutil.which("claude")
    if program:
        found.append(ClaudeCode(program, home / ".claude.json"))
    for name, folder, file in (
        ("Cursor", ".cursor", "mcp.json"),
        ("Windsurf", ".codeium/windsurf", "mcp_config.json"),
        ("Gemini CLI", ".gemini", "settings.json"),
        ("LM Studio", ".lmstudio", "mcp.json"),
    ):
        if (home / folder).is_dir():
            found.append(Assistant(name, home / folder / file))
    return found
