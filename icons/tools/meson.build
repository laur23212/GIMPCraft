# Icons of the tools that GIMPCraft adds to GIMP. They go to the fallback icon
# theme, so that every icon theme has them and can still bring its own.

tool_icons = []

foreach tool : [
  'background-eraser',
  'color-replace',
  'content-move',
  'history-brush',
  'magic-eraser',
  'patch',
  'red-eye',
  'remove',
  'sponge',
  'spot-heal',
]
  tool_icons += [
    'gimp-tool-@0@.svg'.format(tool),
    'gimp-tool-@0@-symbolic.svg'.format(tool),
  ]
endforeach

install_data(tool_icons,
  install_dir: gimpdatadir / 'icons' / 'hicolor' / 'scalable' / 'actions'
)
