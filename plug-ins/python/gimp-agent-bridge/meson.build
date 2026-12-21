# The MCP server and the plug-in through which it controls GIMP. See README.md.
gimp_agent_bridge_dir = gimpplugindir / 'plug-ins' / 'gimp-agent-bridge'

install_data(
  'gimp-agent-bridge.py',
  'gimp-mcp-server.py',
  install_dir: gimp_agent_bridge_dir,
  install_mode: 'rwxr-xr-x',
)
install_data('LICENSE', install_dir: gimp_agent_bridge_dir)
install_subdir('gimp_agent_mcp',
  install_dir: gimp_agent_bridge_dir,
  exclude_directories: [ '__pycache__', 'recipes/__pycache__' ],
)
