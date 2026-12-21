python_plugins += {
  'name': 'local-ai',
  'srcs': [
    'local-ai/local-ai.py',
    'local-ai/qwen_engine.py',
    'local-ai/ai_fill.py',
    'local-ai/fill_engine.py',
    'local-ai/gimp_ops.py',
  ],
}

if not meson.is_cross_build() and python.found()
  test('local-ai-qwen-engine', python,
       args: files('test-qwen-engine.py'),
       suite: 'plug-ins', timeout: 120)
  test('local-ai-fill-engine', python,
       args: files('test-fill-engine.py'),
       suite: 'plug-ins', timeout: 120)
endif
