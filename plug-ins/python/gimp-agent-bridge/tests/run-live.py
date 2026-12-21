#!/usr/bin/env python3
"""Starts a GIMP without a window and exercises the bridge, the filters, the recipes and the export formats.

Run the copy that belongs to the GIMP you want to test, or set GIMP_AGENT_GIMP_EXE to its executable.
GIMP_AGENT_CONFIG_DIR must point to that GIMP's configuration folder.
"""

import sys
from pathlib import Path

sys.path.insert(0, sys.argv[1] if len(sys.argv) > 1 else str(Path(__file__).resolve().parent.parent))

from gimp_agent_mcp.smoke import run_smoke  # noqa: E402

sys.exit(run_smoke(mode="headless"))
