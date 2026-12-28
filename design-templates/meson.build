# Ready-made designs for File > New from Template, and the fonts that they
# and the title styles of Easy Mode use.
# make-templates.py draws them. To add one by hand, save an XCF file and a small
# PNG preview with the same name, and list it here.

design_templates = {
  'instagram-post': [ 'new-product', 'quote', 'summer-sale' ],
  'poster':         [ 'business-day', 'cooking-workshop', 'flea-market',
                      'health-forum', 'leadership-workshop', 'live-music',
                      'marketing-conference', 'online-conference', 'open-day',
                      'open-school', 'photography-workshop', 'wellness-day' ],
  'sign':           [ 'wifi-cafe', 'wifi-classic', 'wifi-night' ],
  'story':          [ 'new-video', 'opening', 'questions' ],
  'thumbnail':      [ 'comparison', 'travel', 'tutorial' ],
}

foreach category, names : design_templates
  files_to_install = []
  foreach name : names
    files_to_install += [ category / name + '.xcf', category / name + '.png' ]
  endforeach
  install_data(files_to_install,
               install_dir: gimpdatadir / 'design-templates' / category)
endforeach

install_data(
  'fonts/Bangers-LICENSE.txt',
  'fonts/Bangers-Regular.ttf',
  'fonts/BebasNeue-LICENSE.txt',
  'fonts/BebasNeue-Regular.otf',
  'fonts/Coiny-LICENSE.txt',
  'fonts/Coiny-Regular.ttf',
  'fonts/EBGaramond-LICENSE.txt',
  'fonts/EBGaramond-Medium.ttf',
  'fonts/KaushanScript-LICENSE.txt',
  'fonts/KaushanScript-Regular.ttf',
  'fonts/Montserrat-Black.otf',
  'fonts/Montserrat-Bold.otf',
  'fonts/Montserrat-LICENSE.txt',
  'fonts/Montserrat-Medium.otf',
  'fonts/Sigmar-LICENSE.txt',
  'fonts/Sigmar-Regular.ttf',
  install_dir: gimpdatadir / 'fonts',
)
