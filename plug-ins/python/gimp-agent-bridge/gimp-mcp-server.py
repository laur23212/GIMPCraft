#!/usr/bin/env python3
"""Starts the GIMPCraft MCP server on stdin and stdout. An AI client such as Claude runs this file."""

import os
import sys

sys.dont_write_bytecode = True  # the installation folder is often read-only
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from gimp_agent_mcp.server import run  # noqa: E402

if __name__ == "__main__":
    run()
