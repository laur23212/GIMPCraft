# Ready-made designs for File > New from Template, and the fonts that they
# and the title styles of Easy Mode use.
# make-templates.py and the other scripts next to it draw them. The gallery only
# shows those in the list of app/dialogs/template-gallery-dialog.c. To add one by hand, save an XCF file and a small
# PNG preview with the same name, and list it here.

design_templates = {
  'business':       [ 'business-card', 'for-sale', 'price-list' ],
  'card':           [ 'birthday-invitation', 'christmas-card', 'save-the-date',
                      'thank-you', 'wedding-invitation', 'wedding-menu',
                      'wedding-thank-you' ],
  'collage':        [ 'before-and-after', 'four-photos', 'love-story',
                      'photo-wall',
                      'six-photos', 'two-photos' ],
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
  'fonts/CaveatBrush-LICENSE.txt',
  'fonts/CaveatBrush-Regular.ttf',
  'fonts/Coiny-LICENSE.txt',
  'fonts/Coiny-Regular.ttf',
  'fonts/EBGaramond-LICENSE.txt',
  'fonts/EBGaramond-Medium.ttf',
  'fonts/InterDisplay-Black.otf',
  'fonts/InterDisplay-LICENSE.txt',
  'fonts/KaushanScript-LICENSE.txt',
  'fonts/KaushanScript-Regular.ttf',
  'fonts/Montserrat-Black.otf',
  'fonts/Montserrat-Bold.otf',
  'fonts/Montserrat-LICENSE.txt',
  'fonts/Montserrat-Medium.otf',
  'fonts/NotoSerifDisplay-LICENSE.txt',
  'fonts/NotoSerifDisplay-Light.ttf',
  'fonts/NotoSerifDisplay-SemiBold.ttf',
  'fonts/NotoSerifDisplay-SemiBoldItalic.ttf',
  'fonts/RammettoOne-LICENSE.txt',
  'fonts/RammettoOne-Regular.ttf',
  'fonts/Shrikhand-LICENSE.txt',
  'fonts/Shrikhand-Regular.ttf',
  'fonts/Sigmar-LICENSE.txt',
  'fonts/Sigmar-Regular.ttf',
  install_dir: gimpdatadir / 'fonts',
)
