#!/usr/bin/env python3
"""Tests for design_layouts.py: words stay on the page and never run over each other.

used_by: meson.build
agent:   claude-opus-5-6 | anthropic | 2026-12-27 | created
"""

import os
import sys
import unittest

sys.dont_write_bytecode = True
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import design_layouts as dl
import design_page

FULL = {'kicker': 'Lansare de carte', 'title': 'Partea dinspre vânt',
        'subtitle': 'Un roman despre întoarcerea acasă, de Irina Solcanu',
        'when': 'Vineri, 12 martie 2027, ora 18:30', 'where': 'Biblioteca Județeană, Sala de lectură',
        'details': 'Horia Nemeș, critic literar\nDelia Runcan, traducătoare\nIntrare liberă',
        'credit': 'Winslow Homer, Cleveland Museum of Art'}
LONG = {'kicker': 'Conferință națională de comunicări științifice, ediția a douăsprezecea',
        'title': 'Etnomuzicologia între tradiție și contemporaneitate: arhive, voci și instrumente',
        'subtitle': 'O întâlnire despre muzicile satului românesc, despre cei care le-au cules și despre ce '
                    'mai rămâne din ele astăzi, în orașe și peste hotare',
        'when': 'Joi, 14 octombrie 2027, de la ora 9:00 până la ora 18:30',
        'where': 'Aula Magna a Bibliotecii Centrale Universitare, Strada Independenței nr. 14, etajul 2',
        'details': '\n'.join('Profesor doctor Numele Prenumele %d, Universitatea din oraș' % i for i in range(7)),
        'credit': 'Numele fotografului, Wikimedia Commons'}
BRIEF = {'kicker': 'Lansare', 'title': 'Lalele', 'subtitle': 'O istorie a florii', 'when': 'Joi, 4 martie',
         'where': 'Biblioteca', 'details': 'Intrare liberă', 'credit': 'The Met'}
SHORT = {'title': 'Jazz'}
WORD = {'title': 'Supercalifragilisticexpialidocious', 'when': 'Mâine'}


def measure(text, font):
    return len(text) * (0.42 if font.startswith('Bebas') else 0.66)     # wider than the real ones


class Layouts(unittest.TestCase):
    def each(self):
        for layout in dl.LAYOUTS:
            for form in dl.FORMATS:
                for name, words in (('full', FULL), ('brief', BRIEF), ('long', LONG), ('short', SHORT), ('word', WORD)):
                    for lettering in dl.LETTERINGS:
                        for count in (0, 1, 3, 5):
                            items = dl.arrange(layout[0], form[2], form[3], words, count, dl.PALETTES[0],
                                               lettering, measure)
                            yield (layout[0], form[0], name, lettering[0], count), form, words, items

    def test_every_layout_with_every_kind_of_words(self):
        for one in self.each():                 # laid out once for all checks, that is the slow part
            self.words_stay_on_the_page_and_apart(*one)
            self.words_do_not_run_over_pictures(*one)
            self.a_usual_text_is_shown_complete(*one)
            self.small_words_can_be_read(*one)

    def words_stay_on_the_page_and_apart(self, where, form, _words, items):
        texts = [item for item in items if item['type'] == 'text' and item['text'].strip()]
        boxes = []
        for item in texts:
            shift = {'left': 0, 'center': item['width'] / 2, 'right': item['width']}[item['align']]
            box = (item['x'] - shift, item['y'], item['x'] - shift + item['width'], item['y'] + item['height'])
            self.assertGreaterEqual(box[0], -1, where + (item['name'],))
            self.assertGreaterEqual(box[1], -1, where + (item['name'],))
            self.assertLessEqual(box[2], form[2] + 1, where + (item['name'],))
            self.assertLessEqual(box[3], form[3] + 1, where + (item['name'],))
            boxes.append((item['name'], box))
        for i, (one, a) in enumerate(boxes):
            for other, b in boxes[i + 1:]:
                apart = a[2] <= b[0] + 1 or b[2] <= a[0] + 1 or a[3] <= b[1] + 1 or b[3] <= a[1] + 1
                self.assertTrue(apart, where + (one, other))

    def words_do_not_run_over_pictures(self, where, _form, _words, items):
        if where[0] in ('full', 'tint', 'label', 'burst'):
            return
        if not dl.find(dl.LAYOUTS, where[0])[3]:
            return                        # a drawn one, see test-background-art.py
        pictures = [item for item in items if item['type'] == 'picture']
        self.assertTrue(pictures, where)
        for picture in pictures:
            self.assertGreater(min(picture['width'], picture['height']), 0, where)
            for item in items:
                if item['type'] != 'text' or not item['text'].strip():
                    continue
                left = item['x'] - {'left': 0, 'center': item['width'] / 2, 'right': item['width']}[item['align']]
                apart = (left + item['width'] <= picture['x'] + 1 or left >= picture['x'] + picture['width'] - 1 or
                         item['y'] + item['height'] <= picture['y'] + 1 or
                         item['y'] >= picture['y'] + picture['height'] - 1)
                self.assertTrue(apart, where + (item['name'],))

    def a_usual_text_is_shown_complete(self, where, _form, words, items):
        if where[2] not in ('full', 'brief'):
            return
        shown = ' '.join(item['text'] for item in items if item['type'] == 'text')
        shown = ' '.join(shown.split()).lower()
        for field, text in words.items():
            self.assertIn(' '.join(text.split()).lower(), shown, where + (field,))

    def small_words_can_be_read(self, where, form, _words, items):
        for item in items:
            if item['type'] == 'text' and item['name'] in ('When', 'Where') and where[2] == 'full':
                self.assertGreaterEqual(item['size'], min(form[2:4]) * 0.013, where + (item['name'],))


class Colors(unittest.TestCase):
    def test_another_hue_is_as_light_as_before(self):
        for palette in dl.PALETTES:
            for angle in range(-180, 181, 30):
                page, ink = design_page.turned(palette[2], angle), design_page.turned(palette[3], angle)
                self.assertGreaterEqual(dl.contrast(ink, page), 6, (palette[0], angle))
        self.assertEqual(design_page.turned('#ffffff', 90), '#ffffff')
        self.assertEqual(design_page.turned('#3a7bd5', 0), '#3a7bd5')

    def test_palettes_can_be_read(self):
        for _id, name, page, ink, accent, block, on_block in dl.PALETTES:
            self.assertGreaterEqual(dl.contrast(ink, page), 7, name)
            self.assertGreaterEqual(dl.contrast(accent, page), 4.5, name)
            self.assertGreaterEqual(dl.contrast(on_block, block), 4.5, name)

    def test_palette_of_a_reference_can_be_read(self):
        for colors in ([(0.6, '#808080'), (0.4, '#8a8a8a')], [(0.5, '#e33b2e'), (0.3, '#f0e6d2'), (0.2, '#1b1b1b')],
                       [(1.0, '#ffffff')], [(0.7, '#20180f'), (0.3, '#ffcc00')], [(0.6, '#3a7bd5'), (0.4, '#00d2ff')]):
            _id, _name, page, ink, accent, block, on_block = dl.palette_from_colors(colors)
            self.assertGreaterEqual(dl.contrast(ink, page), 7, colors)
            self.assertGreaterEqual(dl.contrast(accent, page), 4.5, colors)
            self.assertGreaterEqual(dl.contrast(on_block, block), 4.5, colors)
        self.assertIsNone(dl.palette_from_colors([]))


def inside(point, line):
    x, y = point
    found = False
    for (a, b), (c, d) in zip(line, line[1:] + line[:1]):
        if (b > y) != (d > y) and x < (c - a) * (y - b) / (d - b) + a:
            found = not found
    return found


class Contrast(unittest.TestCase):
    """What is under the words, in every combination of colors"""

    def test_words_can_be_read_on_what_is_under_them(self):
        for template in dl.occasions.TEMPLATES:
            for form in dl.FORMATS:
                for palette in dl.PALETTES:
                    items = dl.arrange(template[0], form[2], form[3], FULL, 3, palette, dl.LETTERINGS[1], measure)
                    for number, item in enumerate(items):
                        if item['type'] == 'text' and item['text'].strip():
                            self.check(item, items[:number], (template[0], form[0], palette[0], item['name']))

    def check(self, item, below, where):
        left = item['x'] - {'left': 0, 'center': item['width'] / 2, 'right': item['width']}[item['align']]
        for part in (0.02, 0.5, 0.98):
            for point in ((left + item['width'] * part, item['y'] + 1),
                          (left + item['width'] * part, item['y'] + item['height'] - 1)):
                for under in reversed(below):
                    if under['type'] in ('text', 'tint') or not (
                            under['x'] <= point[0] <= under['x'] + under['width'] and
                            under['y'] <= point[1] <= under['y'] + under['height']):
                        continue
                    if under['type'] == 'ellipse':
                        a, b = under['width'] / 2, under['height'] / 2
                        if ((point[0] - under['x'] - a) / a) ** 2 + ((point[1] - under['y'] - b) / b) ** 2 > 1:
                            continue
                    lines = under.get('outlines')
                    if lines and not any(inside(point, line) for line in lines):
                        continue
                    self.assertNotEqual(under['type'], 'picture', where)
                    self.assertGreaterEqual(dl.contrast(item['color'], under['color']), 3 if item['name'] in (
                        'Title', 'Picture credit') else 4.4, where)
                    break


class Accents(unittest.TestCase):
    def test_an_accent_does_not_touch_the_line_above(self):
        for layout in dl.LAYOUTS:
            for title, letters in (('Întoarcerea', 'book'), ('Între', 'modern'), ('Înapoi acasă', 'poster')):
                items = dl.arrange(layout[0], 2480, 3508, dict(FULL, title=title), 1, dl.PALETTES[0],
                                   dl.find(dl.LETTERINGS, letters), measure)
                texts = {item['name']: item for item in items if item['type'] == 'text'}
                kicker, big = texts['Kicker'], texts['Title']
                if kicker['y'] < big['y'] and kicker['x'] < big['x'] + big['width']:
                    self.assertLess(kicker['y'] + kicker['height'], big['y'] - dl.ACCENTS.get(big['font'], 0.23) * big['size'], (layout[0], title))


if __name__ == '__main__':
    unittest.main()
