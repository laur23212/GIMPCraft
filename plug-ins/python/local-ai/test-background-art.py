#!/usr/bin/env python3
"""Tests for background_art.py: every background fits every page, and files from others can do no harm.

used_by: meson.build
agent:   claude-opus-5-6 | anthropic | 2026-12-27 | created
"""

import copy
import json
import os
import sys
import tempfile
import unittest
import xml.dom.minidom

sys.dont_write_bytecode = True
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import background_art as art
import design_layouts as dl

PAGES = ((1004, 650), (2480, 3508), (1080, 1920), (1920, 640), (2000, 2000), (9000, 3000), (12000, 18000), (300, 200))


def points(mark):
    return [step[i:i + 2] for step in mark['path'] for i in range(1, len(step), 2)]


class Backgrounds(unittest.TestCase):
    def setUp(self):
        self.all = art.load()

    def test_every_file_is_read(self):
        files = [name for name in os.listdir(os.path.join(art.HERE, 'backgrounds')) if name.endswith('.json')]
        self.assertGreaterEqual(len(files), 11)
        self.assertEqual({name[:-5] for name in files}, {data['id'] for data in self.all})
        for data in self.all:
            for named in [data] + data['looks'] + data['layers']:
                self.assertIn('ro', named['name'], data['id'])

    def test_they_fit_every_page(self):
        for data in self.all:
            for width, height in PAGES:
                marks = art.arrange(data, width, height)
                self.assertTrue(marks, data['id'])
                xml.dom.minidom.parseString(art.to_svg(marks, width, height))
                self.assertEqual(marks[0]['kind'], 'gradient', 'the page has a color everywhere')

    def test_things_look_equally_large_on_a_card_and_on_a_wall(self):
        for data in self.all:
            small, large = art.arrange(data, 1000, 700), art.arrange(data, 10000, 7000)
            self.assertEqual(len(small), len(large), data['id'])
            for one, two in zip(small, large):
                if one['kind'] == 'path':
                    self.assertAlmostEqual(one['width'] * 10, two['width'], 3)
                    for (a, b), (c, d) in zip(points(one), points(two)):
                        self.assertAlmostEqual(a * 10, c, 1)
                        self.assertAlmostEqual(b * 10, d, 1)

    def test_a_long_page_gets_more(self):
        data = next(data for data in self.all if data['id'] == 'frost')
        self.assertGreater(len(art.arrange(data, 5000, 1000)), 1.4 * len(art.arrange(data, 1000, 1000)))

    def test_the_middle_stays_free(self):
        for name in ('frost', 'gold-snow'):
            data = next(data for data in self.all if data['id'] == name)
            for width, height in PAGES:
                x, y, w, h = art.room(data, width, height)
                for seed in range(1, 6):
                    for mark in art.arrange(data, width, height, {'seed': seed}):
                        if mark['kind'] == 'path' and data['layers'][1]['name'] == mark['name']:      # not the dust
                            for a, b in points(mark):
                                self.assertFalse(x + w * 0.2 < a < x + w * 0.8 and y + h * 0.2 < b < y + h * 0.8,
                                                 (name, width, height, seed))

    def test_nothing_falls_on_the_words(self):
        clear = [0.2, 0.1, 0.8, 0.5]
        for data in self.all:
            for mark in art.arrange(data, 2000, 3000, {'clear': clear}):
                if mark['kind'] == 'path' and any(layer['name'] == mark['name'] and layer['kind'] == 'scatter' and
                                                  layer['shapes'] == ['dot'] for layer in data['layers']):
                    for x, y in points(mark):
                        self.assertFalse(402 < x < 1598 and 302 < y < 1498, data['id'])

    def test_garlands_leave_the_words_free(self):
        clear = [0.2, 0.2, 0.8, 0.85]
        for data in self.all:
            garlands = [layer['name'] for layer in data['layers'] if layer['kind'] == 'garland']
            for width, height in PAGES if garlands else ():
                marks = [mark for mark in art.arrange(data, width, height, {'clear': clear}) if mark['name'] in garlands]
                self.assertTrue(marks, data['id'])
                for mark in marks:
                    for x, y in points(mark):
                        self.assertFalse(clear[0] * width < x < clear[2] * width and clear[1] * height < y < clear[3] * height)

    def test_the_same_settings_give_the_same(self):
        for data in self.all:
            self.assertEqual([mark.get('path') for mark in art.arrange(data, 900, 700, {'seed': 5})],
                             [mark.get('path') for mark in art.arrange(data, 900, 700, {'seed': 5})])

    def test_sliders_at_their_ends(self):
        for data in self.all:
            for name, (least, most, _usual) in art.SLIDERS.items():
                for value in (least, most):
                    self.assertTrue(art.arrange(data, 1200, 800, {name: value}))
            self.assertFalse([mark for mark in art.arrange(data, 1200, 800, {'fill': False}) if mark['kind'] == 'gradient'])

    def test_parts_of_a_piece_do_not_overlap(self):
        for data in self.all:
            for mark in art.arrange(data, 1000, 1400):
                if mark['kind'] == 'path' and not mark['width'] and not mark['holes']:
                    for piece in art.apart(mark):
                        parts = art._points(piece)
                        for i, one in enumerate(parts):
                            self.assertFalse(any(art._overlap(one, two) for two in parts[:i]), data['id'])


class Files(unittest.TestCase):
    def setUp(self):
        self.good = art.load()[0]

    def test_wrong_files_are_refused(self):
        def changed(**more):
            data = copy.deepcopy(self.good)
            data.update(more)
            return json.dumps(data)
        layer = dict(self.good['layers'][1])
        for text in ('', '[]', '{"version": 1}', changed(version=2), changed(id='../x'), changed(looks=[]), changed(name='x'),
                     changed(room='garden'), changed(sliders=['speed']), changed(layers=[]), changed(layers=[{'kind': 'garland', 'name': {'en': 'x'}, 'edge': 'top', 'reach': 9,
                                                               'things': [{'shape': 'rose', 'colors': ['nowhere']}]}]),
                     changed(layers=[dict(layer, kind='script')]), changed(layers=[dict(layer, shapes=['nothing'])]),
                     changed(layers=[dict(layer, size=[0, 0])]), changed(layers=[dict(layer, size=['a', 'b'])]),
                     changed(layers=[dict(layer, colors=['nowhere'])]), changed(layers=[dict(layer, amount=10 ** 9)]),
                     changed(layers=[{'kind': 'row', 'name': {'en': 'x'}, 'shapes': ['fir'], 'size': [1, 2], 'colors': ['page'], 'on': 'hill'}])):
            with self.assertRaises(art.BackgroundError, msg=text[:80]):
                art.read(text)
        broken = copy.deepcopy(self.good)
        broken['looks'][0]['colors']['page'] = 'red"/><script>'
        with self.assertRaises(art.BackgroundError):
            art.read(json.dumps(broken))

    def test_own_files_are_found_and_bad_ones_skipped(self):
        with tempfile.TemporaryDirectory() as folder:
            for name, text in (('a.json', json.dumps(dict(self.good, id='mine', start={'size': 1.5}))), ('b.json', '{'), ('c.txt', 'x')):
                with open(os.path.join(folder, name), 'w', encoding='utf-8') as file:
                    file.write(text)
            found = {data['id']: data for data in art.load([folder, os.path.join(folder, 'missing')])}
            self.assertIn('mine', found)
            self.assertEqual(art.settings_of(found['mine'])['size'], 1.5)
            self.assertEqual(len(found), len(art.load()) + 1)

    def test_wrong_settings_are_ignored(self):
        usual = art.settings_of(self.good)
        self.assertEqual(art.settings_of(self.good, {'size': 'big', 'seed': None, 'colors': {'page': 'x', 'other': '#000000'},
                                                     'clear': [1]}), usual)
        self.assertEqual(art.settings_of(self.good, {'size': 99})['size'], art.SLIDERS['size'][1])


class Words(unittest.TestCase):
    """Templates with a drawn background"""

    def test_the_words_have_a_free_place(self):
        words = {'kicker': 'Lansare', 'title': 'Lalele', 'subtitle': 'O istorie a florii', 'when': '', 'where': '',
                 'details': 'Cu drag, familia Marin'}
        for layout in dl.LAYOUTS:
            if layout[3]:
                continue
            for form in dl.FORMATS:
                items = dl.arrange(layout[0], form[2], form[3], words, 0, dl.PALETTES[0], dl.LETTERINGS[0],
                                   lambda text, font: len(text) * 0.55)
                scene = next(item for item in items if item['type'] == 'background')
                if layout[0] in ('herbarium', 'daisies'):
                    continue                    # the flower touches the title on purpose, the others stand on paper
                clear = scene['settings'].get('clear')
                self.assertTrue(clear, layout[0])
                for item in items[1:]:
                    if item['type'] == 'text':
                        self.assertTrue(clear[1] * form[3] < item['y'] and item['y'] + item['height'] < clear[3] * form[3])


if __name__ == '__main__':
    unittest.main()
