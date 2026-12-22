# Icons of the tools that GIMPCraft adds to GIMP. They go to the fallback icon
# theme, so that every icon theme has them and can still bring its own.

tool_icons = []

foreach tool : [
  'adjustment-brush',
  'art-history',
  'artboard',
  'background-eraser',
  'color-replace',
  'column-select',
  'content-move',
  'count',
  'curvature-pen',
  'frame',
  'freeform-pen',
  'history-brush',
  'magic-eraser',
  'mixer-brush',
  'note',
  'object-select',
  'patch',
  'perspective-crop',
  'red-eye',
  'remove',
  'row-select',
  'slice',
  'sponge',
  'spot-heal',
  'text-mask',
  'vertical-text',
  'vertical-text-mask',
]
  tool_icons += [
    'gimp-tool-@0@.svg'.format(tool),
    'gimp-tool-@0@-symbolic.svg'.format(tool),
  ]
endforeach

install_data(tool_icons,
  install_dir: gimpdatadir / 'icons' / 'hicolor' / 'scalable' / 'actions'
)
