#!/usr/bin/env python3
"""Tests that Qwen is told about the tools that there are. Needs neither GIMP nor a model."""

import ast
import os
import re
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
CORE = os.path.join(HERE, '..', '..', '..', 'app', 'core', 'gimpimage-assistant.c')
CHAT = os.path.join(HERE, '..', '..', '..', 'app', 'display', 'gimpaichat.c')


def read(path):
    with open(path, encoding='utf-8') as file:
        return file.read()


def constant(name, file):
    for node in ast.parse(read(os.path.join(HERE, file))).body:
        if isinstance(node, ast.Assign) and getattr(node.targets[0], 'id', '') == name:
            return node.value
    raise KeyError(name)


class Jobs(unittest.TestCase):
    def test_same_jobs(self):
        jobs = ast.literal_eval(constant('JOBS', 'gimp_ops.py'))
        self.assertEqual(len(jobs), len(set(jobs)))
        self.assertEqual(set(jobs), set(re.findall(r'{ "([a-z-]+)", +JOB_', read(CORE))))

    def test_everything_has_a_name(self):
        done = {key.value for key in constant('DONE', 'local-ai.py').keys}
        tools = set(re.findall(r"^    (?:gimp_ops\.)?tool\('(\w+)'", read(os.path.join(HERE, 'gimp_ops.py')) +
                               read(os.path.join(HERE, 'slow_ops.py')), re.M))
        self.assertGreater(len(tools), 15)
        self.assertEqual(done, tools - {'get_image_info'})
        jobs = {key.value for key in constant('DONE_JOBS', 'local-ai.py').keys}
        self.assertLessEqual(jobs, set(ast.literal_eval(constant('JOBS', 'gimp_ops.py'))))

    def test_button_and_window_use_the_same_names(self):
        button = read(CHAT)
        for name in ('PROC_NAME', 'SHOW_PROC_NAME', 'HIDE_PROC_NAME', 'READY_FILE', 'FEATURES_PROC_NAME'):
            self.assertIn('"%s"' % constant(name, 'local-ai.py').value, button)


if __name__ == '__main__':
    unittest.main()
