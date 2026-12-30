subdir('Default')
subdir('GIMPCraft')
subdir('System')

themes = [
  'System',
]

foreach theme : themes
  install_data(
    theme / 'gimp.css',
    install_dir: gimpdatadir / 'themes' / theme,
  )
endforeach

# The same as GIMPCraft, in other colors. They import its common.css.
foreach theme : [
    'Violet', 'Ocean', 'Forest', 'Rose', 'Sunset',
    'Graphite', 'Cherry', 'Gold', 'Midnight', 'Coffee', 'Contrast'
  ]
  install_data([
      theme / 'gimp-light.css', theme / 'gimp-gray.css', theme / 'gimp-dark.css'
    ],
    install_dir: gimpdatadir / 'themes' / theme)
endforeach
