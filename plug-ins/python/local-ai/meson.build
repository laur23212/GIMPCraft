python_plugins += {
  'name': 'local-ai',
  'srcs': [
    'local-ai/local-ai.py',
    'local-ai/qwen_engine.py',
    'local-ai/ai_fill.py',
    'local-ai/ai_reimagine.py',
    'local-ai/ai_smile.py',
    'local-ai/background_art.py',
    'local-ai/background_window.py',
    'local-ai/create_ai.py',
    'local-ai/design_again.py',
    'local-ai/design_ai.py',
    'local-ai/design_builder.py',
    'local-ai/design_church.py',
    'local-ai/design_culture.py',
    'local-ai/design_extras.py',
    'local-ai/design_family.py',
    'local-ai/design_jobs.py',
    'local-ai/design_layouts.py',
    'local-ai/design_occasions.py',
    'local-ai/design_page.py',
    'local-ai/design_scenes.py',
    'local-ai/design_shapes.py',
    'local-ai/design_trade.py',
    'local-ai/design_university.py',
    'local-ai/easy_edit.py',
    'local-ai/fill_engine.py',
    'local-ai/gimp_ops.py',
    'local-ai/local_downloads.py',
    'local-ai/match_light.py',
    'local-ai/photo_sources.py',
    'local-ai/picture_search.py',
    'local-ai/picture_window.py',
    'local-ai/qr_code.py',
    'local-ai/ready_designs.py',
    'local-ai/save_template.py',
    'local-ai/slow_ops.py',
    'local-ai/storage.py',
    'local-ai/storage_window.py',
    'local-ai/template_package.py',
    'local-ai/template_store.py',
    'local-ai/templates.py',
    'local-ai/window_parts.py',
  ],
}

# The pictures of the layouts in "Create with AI"
install_subdir('layouts', install_dir: gimpplugindir / 'plug-ins' / 'local-ai')

# The backgrounds, one JSON file for each
install_subdir('backgrounds', install_dir: gimpplugindir / 'plug-ins' / 'local-ai')

if not meson.is_cross_build() and python.found()
  test('local-ai-qwen-engine', python,
       args: files('test-qwen-engine.py'),
       suite: 'plug-ins', timeout: 120)
  test('local-ai-fill-engine', python,
       args: files('test-fill-engine.py'),
       suite: 'plug-ins', timeout: 120)
  test('local-ai-match-light', python,
       args: files('test-match-light.py'),
       suite: 'plug-ins', timeout: 120)
  test('local-ai-downloads', python,
       args: files('test-local-downloads.py'),
       suite: 'plug-ins', timeout: 120)
  test('local-ai-template-store', python,
       args: files('test-template-store.py'),
       suite: 'plug-ins', timeout: 120)
  test('local-ai-template-package', python,
       args: files('test-template-package.py'),
       suite: 'plug-ins', timeout: 120)
  test('local-ai-assistant-jobs', python,
       args: files('test-assistant-jobs.py'),
       suite: 'plug-ins', timeout: 120)
  test('local-ai-design-ai', python,
       args: files('test-design-ai.py'),
       suite: 'plug-ins', timeout: 120)
  foreach part : ['Layouts', 'People', 'Colors', 'Contrast', 'Accents']
    test('local-ai-design-layouts-' + part.to_lower(), python,
         args: [files('test-design-layouts.py'), part],
         suite: 'plug-ins', timeout: 400)
  endforeach
  test('local-ai-background-art', python,
       args: files('test-background-art.py'),
       suite: 'plug-ins', timeout: 120)
  test('local-ai-qr-code', python,
       args: files('test-qr-code.py'),
       suite: 'plug-ins', timeout: 120)
  test('local-ai-photo-sources', python,
       args: files('test-photo-sources.py'),
       suite: 'plug-ins', timeout: 120)
endif
