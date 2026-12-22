# MCP server

GIMPCraft includes a [Model Context Protocol](https://modelcontextprotocol.io) (MCP) server. An AI assistant that supports MCP, such as Claude, can use it to open, edit, inspect and export images in GIMPCraft.

## Connect an assistant

1. In GIMPCraft, choose **Tools > AI Assistant (MCP) > Connect an AI Assistant**.
2. Copy the configuration into the assistant's MCP settings. In Claude Desktop, open **Settings > Developer > Edit Config**.
3. Restart the assistant.
4. In GIMPCraft, choose **Tools > AI Assistant (MCP) > Start MCP Bridge**.

The assistant can also start GIMPCraft itself, with or without a window. Nothing else needs to be installed: the server uses only the Python that comes with GIMP.

## How it works

`assistant → gimp-mcp-server.py (stdin and stdout) → 127.0.0.1 → gimp-agent-bridge.py inside GIMP`

| File | Purpose |
|---|---|
| `gimp-agent-bridge.py` | The GIMP plug-in: the menu items, and one `op_…` method for each operation. |
| `gimp-mcp-server.py` | The program that the assistant starts. |
| `gimp_agent_mcp/server.py` | The tools. Each is a function with `@mcp.tool()`. Its type hints become the input schema. |
| `gimp_agent_mcp/mcp_stdio.py` | The MCP protocol, versions 2024-11-05 to 2026-07-28. |
| `gimp_agent_mcp/recipes/` | Ready-made jobs, such as icon sets, watermarks and sprite sheets. |

## AI Fill

`gimp_ai_fill` repaints only the current selection, with an image model that runs on the same computer. It uses the **Edit > AI Fill** plug-in (`plug-ins/python/local-ai`), where the model is chosen and downloaded once.

## Security

The bridge is off until someone starts it. It accepts connections only from the same computer, and only with the token stored in the user's GIMP configuration folder.

A connected assistant can read and write files and run Python with the user's permissions. Set `GIMP_AGENT_ALLOW_PYTHON=0` in the assistant's configuration to remove the `gimp_run_python` tool. That is not a sandbox, because other GIMP procedures can also run code.

## Tests

```sh
python3 -m pytest plug-ins/python/gimp-agent-bridge/tests     # needs no GIMP
python3 plug-ins/python/gimp-agent-bridge/tests/run-live.py <installed gimp-agent-bridge folder>
```

## Origin and licence

Adapted from [gimp-agent-mcp](https://github.com/SarutobiSasuke8/gimp-agent-mcp) 0.5.0, by SarutobiSasuke8 and contributors, under the Apache License 2.0 (see `LICENSE`), which is compatible with GIMP's GPLv3. Changed files say so at the top. `mcp_stdio.py` was written for GIMPCraft and is GPLv3 or later.

Differences from the original:

- the server does not need the `mcp` package, `uv` or a separate Python;
- it finds the GIMP it was installed with first;
- the menu is under Tools, with items to stop the bridge and to show the configuration;
- background removal with `rembg` is left out, because it needs extra Python packages and a model download.
