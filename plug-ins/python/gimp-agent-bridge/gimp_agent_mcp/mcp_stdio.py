# GIMPCraft: a small MCP server over stdio that needs only the Python standard library.
#
# This program is free software: you can redistribute it and/or modify
# it under the terms of the GNU General Public License as published by
# the Free Software Foundation; either version 3 of the License, or
# (at your option) any later version.
#
# This program is distributed in the hope that it will be useful,
# but WITHOUT ANY WARRANTY; without even the implied warranty of
# MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
# GNU General Public License for more details.
#
# You should have received a copy of the GNU General Public License
# along with this program.  If not, see <https://www.gnu.org/licenses/>.
"""The part of the Model Context Protocol that GIMPCraft needs: tools, prompts and resources over stdio.

It replaces the ``mcp`` package, so the server runs on the Python bundled with
GIMP and nobody has to install Python packages. Two protocol eras are served:

- up to 2025-11-25, a client opens with an ``initialize`` handshake;
- from 2026-07-28, every request carries its protocol version in ``_meta`` and
  a client may ask ``server/discover`` first.

Requests are answered one at a time, in order. GIMP runs one edit at a time anyway.
"""

from __future__ import annotations

import base64
import inspect
import json
import sys
import traceback
import types
import typing
from typing import Any, Callable

LEGACY_VERSIONS = ("2025-11-25", "2025-06-18", "2025-03-26", "2024-11-05")
MODERN_VERSIONS = ("2026-07-28",)

META_VERSION = "io.modelcontextprotocol/protocolVersion"
META_CAPABILITIES = "io.modelcontextprotocol/clientCapabilities"
META_SERVER_INFO = "io.modelcontextprotocol/serverInfo"

PARSE_ERROR = -32700
INVALID_REQUEST = -32600
METHOD_NOT_FOUND = -32601
INVALID_PARAMS = -32602
INTERNAL_ERROR = -32603
UNSUPPORTED_VERSION = -32022

CACHEABLE = {"server/discover", "tools/list", "prompts/list", "resources/list", "resources/templates/list", "resources/read"}


class ToolError(Exception):
    """A tool failed in a way the model should read and react to."""


class ProtocolError(Exception):
    def __init__(self, code: int, message: str, data: Any = None):
        super().__init__(message)
        self.code = code
        self.data = data


class Image:
    """An image returned by a tool, with a text if there is something to say about it."""

    def __init__(self, data: bytes, format: str = "png", text: str = ""):
        self.data = data
        self.text = text
        self.mime_type = f"image/{format}"

    def to_content(self) -> dict[str, Any]:
        return {"type": "image", "data": base64.b64encode(self.data).decode("ascii"), "mimeType": self.mime_type}


# --------------------------------------------------------------------------- type hints to JSON Schema

_SCALARS = {str: "string", int: "integer", float: "number", bool: "boolean"}


def _schema_for(hint: Any) -> dict[str, Any]:
    if hint is Any or hint is inspect.Parameter.empty:
        return {}
    if hint in _SCALARS:
        return {"type": _SCALARS[hint]}
    origin, args = typing.get_origin(hint), typing.get_args(hint)
    if origin in (types.UnionType, typing.Union):
        return {"anyOf": [{"type": "null"} if a is type(None) else _schema_for(a) for a in args]}
    if hint is list or origin is list:
        return {"type": "array", "items": _schema_for(args[0])} if args else {"type": "array"}
    if hint is dict or origin is dict:
        return {"type": "object"}
    raise TypeError(f"no JSON Schema for {hint!r}")


def _input_schema(fn: Callable[..., Any]) -> dict[str, Any]:
    hints = typing.get_type_hints(fn)
    properties: dict[str, Any] = {}
    required = []
    for name, param in inspect.signature(fn).parameters.items():
        schema = _schema_for(hints.get(name, Any))
        if param.default is inspect.Parameter.empty:
            required.append(name)
        else:
            schema["default"] = param.default
        properties[name] = schema
    out: dict[str, Any] = {"type": "object", "properties": properties, "additionalProperties": False}
    if required:
        out["required"] = required
    return out


def _matches(value: Any, schema: dict[str, Any]) -> bool:
    kind = schema.get("type")
    if kind is None:
        return True
    if kind == "null":
        return value is None
    if kind == "boolean":
        return isinstance(value, bool)
    if kind == "integer":
        return isinstance(value, int) and not isinstance(value, bool)
    if kind == "number":
        return isinstance(value, (int, float)) and not isinstance(value, bool)
    if kind == "string":
        return isinstance(value, str)
    if kind == "array":
        return isinstance(value, list) and all(_matches(v, schema.get("items", {})) for v in value)
    return isinstance(value, dict)


def _convert(name: str, value: Any, schema: dict[str, Any]) -> Any:
    """Check a value against its schema. Models often send 3.0 or "3" for an integer, so accept those."""
    options = schema.get("anyOf", [schema])
    if any(_matches(value, option) for option in options):
        return value
    kinds = [option.get("type") for option in options]
    if "integer" in kinds and isinstance(value, float) and value.is_integer():
        return int(value)
    if isinstance(value, str):
        for kind, parse in (("integer", int), ("number", float)):
            if kind in kinds:
                try:
                    return parse(value)
                except ValueError:
                    pass
        if "boolean" in kinds and value.lower() in ("true", "false"):
            return value.lower() == "true"
        if "array" in kinds or "object" in kinds:
            try:
                parsed = json.loads(value)
            except ValueError:
                parsed = None
            if parsed is not None and any(_matches(parsed, option) for option in options):
                return parsed
    raise ToolError(f"argument {name!r} must be {' or '.join(str(k) for k in kinds)}, not {value!r:.80}")


# --------------------------------------------------------------------------- the server


class _Tool:
    def __init__(self, fn: Callable[..., Any]):
        self.fn = fn
        self.name = fn.__name__
        self.description = inspect.getdoc(fn) or ""
        self.input_schema = _input_schema(fn)

    def call(self, arguments: dict[str, Any]) -> Any:
        properties = self.input_schema["properties"]
        unknown = sorted(set(arguments) - set(properties))
        if unknown:
            raise ToolError(f"unknown argument(s) {', '.join(unknown)}; valid: {', '.join(properties) or 'none'}")
        missing = [n for n in self.input_schema.get("required", []) if n not in arguments]
        if missing:
            raise ToolError(f"missing argument(s): {', '.join(missing)}")
        return self.fn(**{n: _convert(n, v, properties[n]) for n, v in arguments.items()})


class MCPServer:
    def __init__(self, name: str, version: str, instructions: str = ""):
        self.info = {"name": name, "version": version}
        self.instructions = instructions
        self.tools: dict[str, _Tool] = {}
        self.prompts: dict[str, Callable[[], str]] = {}
        self.resources: dict[str, Callable[[], str]] = {}
        self._methods: dict[str, Callable[[dict[str, Any]], dict[str, Any]]] = {
            "tools/list": self._tools_list,
            "tools/call": self._tools_call,
            "prompts/list": self._prompts_list,
            "prompts/get": self._prompts_get,
            "resources/list": self._resources_list,
            "resources/templates/list": lambda _params: {"resourceTemplates": []},
            "resources/read": self._resources_read,
        }

    # -- registration --------------------------------------------------------------

    def tool(self) -> Callable[[Callable[..., Any]], Callable[..., Any]]:
        def register(fn):
            self.tools[fn.__name__] = _Tool(fn)
            return fn

        return register

    def prompt(self) -> Callable[[Callable[[], str]], Callable[[], str]]:
        def register(fn):
            self.prompts[fn.__name__] = fn
            return fn

        return register

    def resource(self, uri: str) -> Callable[[Callable[[], str]], Callable[[], str]]:
        def register(fn):
            self.resources[uri] = fn
            return fn

        return register

    # -- methods -------------------------------------------------------------------

    def _capabilities(self) -> dict[str, Any]:
        return {"tools": {}, "prompts": {}, "resources": {}}

    def _tools_list(self, _params):
        return {
            "tools": [
                {"name": t.name, "description": t.description, "inputSchema": t.input_schema} for t in self.tools.values()
            ]
        }

    def _tools_call(self, params):
        tool = self.tools.get(params.get("name"))
        if tool is None:
            raise ProtocolError(INVALID_PARAMS, f"unknown tool {params.get('name')!r}")
        arguments = params.get("arguments")
        if arguments is None:
            arguments = {}
        if not isinstance(arguments, dict):
            raise ProtocolError(INVALID_PARAMS, "arguments must be an object")
        try:
            value = tool.call(arguments)
        except ToolError as exc:
            return {"content": [{"type": "text", "text": str(exc)}], "isError": True}
        except Exception as exc:
            traceback.print_exc(file=sys.stderr)
            return {"content": [{"type": "text", "text": f"{type(exc).__name__}: {exc}"}], "isError": True}
        if isinstance(value, Image):
            content = value.to_content()
        elif isinstance(value, str):
            content = {"type": "text", "text": value}
        else:
            content = {"type": "text", "text": json.dumps(value, ensure_ascii=False, indent=1)}
        contents = [content]
        if isinstance(value, Image) and value.text:
            contents.append({"type": "text", "text": value.text})
        return {"content": contents, "isError": False}

    def _prompts_list(self, _params):
        return {"prompts": [{"name": n, "description": inspect.getdoc(f) or ""} for n, f in self.prompts.items()]}

    def _prompts_get(self, params):
        fn = self.prompts.get(params.get("name"))
        if fn is None:
            raise ProtocolError(INVALID_PARAMS, f"unknown prompt {params.get('name')!r}")
        return {"messages": [{"role": "user", "content": {"type": "text", "text": fn()}}]}

    def _resources_list(self, _params):
        return {"resources": [{"uri": u, "name": f.__name__, "mimeType": "application/json"} for u, f in self.resources.items()]}

    def _resources_read(self, params):
        uri = params.get("uri")
        fn = self.resources.get(uri)
        if fn is None:
            raise ProtocolError(INVALID_PARAMS, f"unknown resource {uri!r}")
        return {"contents": [{"uri": uri, "mimeType": "application/json", "text": fn()}]}

    # -- dispatch ------------------------------------------------------------------

    def _initialize(self, params):
        wanted = params.get("protocolVersion")
        return {
            "protocolVersion": wanted if wanted in LEGACY_VERSIONS else LEGACY_VERSIONS[0],
            "capabilities": self._capabilities(),
            "serverInfo": self.info,
            "instructions": self.instructions,
        }

    def _modern(self, method, params, meta):
        version = meta[META_VERSION]
        if version not in MODERN_VERSIONS:
            raise ProtocolError(
                UNSUPPORTED_VERSION,
                "Unsupported protocol version",
                {"supported": [*MODERN_VERSIONS, *LEGACY_VERSIONS], "requested": version},
            )
        if not isinstance(meta.get(META_CAPABILITIES), dict):
            raise ProtocolError(INVALID_PARAMS, f"_meta must contain {META_CAPABILITIES}")
        if method == "server/discover":
            result = {
                "supportedVersions": list(MODERN_VERSIONS),
                "capabilities": self._capabilities(),
                "instructions": self.instructions,
            }
        else:
            result = self._run(method, params)
        result["resultType"] = "complete"
        result["_meta"] = {META_SERVER_INFO: self.info}
        if method in CACHEABLE:
            result.update(ttlMs=0, cacheScope="private")
        return result

    def _run(self, method, params):
        handler = self._methods.get(method)
        if handler is None:
            raise ProtocolError(METHOD_NOT_FOUND, f"unknown method {method!r}")
        return handler(params)

    def handle(self, message: Any) -> dict[str, Any] | None:
        """Answer one JSON-RPC message. Notifications and stray responses return None."""
        if not isinstance(message, dict) or not isinstance(message.get("method"), str):
            if isinstance(message, dict) and ("result" in message or "error" in message):
                return None
            return _error(None, INVALID_REQUEST, "not a JSON-RPC request")
        if "id" not in message:
            return None
        method, params = message["method"], message.get("params")
        if params is None:
            params = {}
        try:
            if not isinstance(params, dict):
                raise ProtocolError(INVALID_PARAMS, "params must be an object")
            meta = params.get("_meta")
            if isinstance(meta, dict) and META_VERSION in meta:
                result = self._modern(method, params, meta)
            elif method == "initialize":
                result = self._initialize(params)
            elif method == "ping":
                result = {}
            else:
                result = self._run(method, params)
        except ProtocolError as exc:
            return _error(message["id"], exc.code, str(exc), exc.data)
        except Exception as exc:
            traceback.print_exc(file=sys.stderr)
            return _error(message["id"], INTERNAL_ERROR, f"{type(exc).__name__}: {exc}")
        return {"jsonrpc": "2.0", "id": message["id"], "result": result}

    def run(self) -> None:
        """Serve stdin and stdout until the client closes stdin."""
        reader, writer = sys.stdin.buffer, sys.stdout.buffer
        # Anything printed by accident must not end up between protocol messages.
        sys.stdout = sys.stderr
        for line in reader:
            if not line.strip():
                continue
            try:
                message = json.loads(line)
            except ValueError as exc:
                response = _error(None, PARSE_ERROR, f"invalid JSON: {exc}")
            else:
                response = self.handle(message)
            if response is None:
                continue
            try:
                writer.write(json.dumps(response, ensure_ascii=False, separators=(",", ":")).encode("utf-8", "replace") + b"\n")
                writer.flush()
            except BrokenPipeError:
                return


def _error(req_id: Any, code: int, message: str, data: Any = None) -> dict[str, Any]:
    error: dict[str, Any] = {"code": code, "message": message}
    if data is not None:
        error["data"] = data
    return {"jsonrpc": "2.0", "id": req_id, "error": error}
