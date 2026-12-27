#!/usr/bin/env python3
"""Tests for design_ai.py: what a small model answers is checked before it gets on a poster.

used_by: meson.build
agent:   claude-opus-5-6 | anthropic | 2026-12-27 | created
"""

import json
import os
import sys
import unittest

sys.dont_write_bytecode = True
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import design_ai as da
import photo_sources as ps
import qwen_engine as qe

BRIEF = 'Lansare de carte: „Molii” de Ilinca Vărzaru, joi 4 martie 2027 la ora 18:00, la Muzeul de Științe. molii.ro'
GOOD = {'kicker': 'Lansare de carte', 'title': 'Molii', 'subtitle': 'de Ilinca Vărzaru',
        'when': 'Joi, 4 martie 2027, ora 18:00', 'where': 'Muzeul de Științe', 'details': 'molii.ro',
        'search': 'moth', 'kind': 'art', 'layout': 'gallery', 'palette': 'tomato', 'lettering': 'poster'}


class Model:
    """Answers one after the other, and remembers what it was asked"""

    def __init__(self, *answers):
        self.answers, self.asked = list(answers), []

    def __call__(self, messages, tools=None, schema=None, temperature=0.2):
        self.asked.append((messages, schema, temperature))
        answer = self.answers.pop(0)
        return {'content': answer if isinstance(answer, str) else json.dumps(answer, ensure_ascii=False)}


class Plan(unittest.TestCase):
    def test_a_good_answer_is_used_as_it_is(self):
        design = da.plan(Model(GOOD), BRIEF, 'poster', 'gallery')
        for field in ('kicker', 'title', 'subtitle', 'when', 'where', 'details'):
            self.assertEqual(design['words'][field], GOOD[field])
        self.assertEqual((design['layout'], design['palette'], design['search'], design['kind'], design['format']),
                         ('gallery', 'tomato', 'moth', 'art', 'poster'))

    def test_invented_facts_are_left_out(self):
        answer = dict(GOOD, when='Vineri, 12 mai 2028, ora 20:00', details='Bilete: 50 lei\nTel. 0722 123 456\n'
                      'www.altceva.com\nIlinca Vărzaru')
        words = da.plan(Model(answer), BRIEF, 'poster', 'gallery')['words']
        self.assertEqual(words['when'], '')
        self.assertEqual(words['details'], 'Ilinca Vărzaru')

    def test_empty_words_are_empty(self):
        words = da.check_words({'title': 'Jazz', 'when': 'N/A', 'where': 'none', 'subtitle': 'JAZZ'}, 'jazz')
        self.assertEqual([words[name] for name in ('when', 'where', 'subtitle')], ['', '', ''])

    def test_there_is_always_a_title(self):
        self.assertEqual(da.check_words({}, 'un afiș pentru concert, vineri')['title'], 'un afiș pentru concert')

    def test_unknown_choices_become_known_ones(self):
        design = da.plan(Model(dict(GOOD, layout='spiral', palette=7, lettering=None, kind='video', search='')),
                         BRIEF, 'poster', 'arch')
        self.assertEqual(design['layout'], 'arch')
        self.assertEqual((design['palette'], design['lettering'], design['kind']), ('tomato', 'poster', 'photo'))
        self.assertTrue(design['search'])

    def test_an_answer_with_words_around_it(self):
        design = da.plan(Model('Sure!\n```json\n%s\n```' % json.dumps(GOOD)), BRIEF, 'poster', 'gallery')
        self.assertEqual(design['words']['title'], 'Molii')

    def test_it_asks_again_once(self):
        model = Model('I cannot', GOOD)
        self.assertEqual(da.plan(model, BRIEF, 'poster', 'gallery')['words']['title'], 'Molii')
        self.assertEqual(len(model.asked), 2)
        with self.assertRaises(qe.LocalAiError):
            da.plan(Model('no', 'no'), BRIEF, 'poster', 'gallery')

    def test_surprise_does_not_repeat(self):
        seen = [entry[0] for entry in da.dl.LAYOUTS if entry[0] not in ('arch', 'collage')]
        model = Model(dict(GOOD, layout='full', occasion='other'))
        self.assertEqual(da.plan(model, 'un afiș cu lalele', 'poster', avoid=seen)['layout'], 'arch')
        self.assertEqual(model.asked[0][1]['properties']['layout']['enum'], ['arch'])

    def test_pictures_are_only_shown_when_asked_for(self):
        model = Model(GOOD, GOOD)
        da.plan(model, BRIEF, 'poster')
        self.assertIsInstance(model.asked[0][0][1]['content'], str)
        da.plan(model, BRIEF, 'poster', looks=['data:image/png;base64,AA'])
        self.assertEqual(model.asked[1][0][1]['content'][1]['type'], 'image_url')


class Occasions(unittest.TestCase):
    def test_it_is_read_from_the_request(self):
        for brief, occasion in ((BRIEF, 'book'), ('Conferință despre orașe, 3 mai', 'conference'),
                                ('concert de jazz sâmbătă', 'concert'), ('Book launch on Friday', 'book'),
                                ('Afis pentru lansarea romanului meu', 'book'), ('Recital de pian', 'concert'),
                                ('conferinta despre cărți vechi', 'conference'), ('Reducere la pantofi', 'shop'),
                                ('Felicitare pentru bunica', 'greeting'), ('Party for my husband', 'party'),
                                ('Hramul bisericii Sfântul Nicolae', 'church'), ('hramul manastirii', 'church'),
                                ('Concert de colinde la biserica din sat', 'concert'), ('Slujbă la biserică', 'church'),
                                ('Conferință duhovnicească la parohie', 'conference'), ('Pelerinaj la Putna', 'church'),
                                ('Invitație la vernisaj', 'exhibition'), ('Invitație la nuntă', 'party'),
                                ('Botezul Mariei', 'party'), ('Piesă de teatru pentru copii', 'exhibition'),
                                ('Lansare de carte la cafeneaua Tei', 'book'), ('Târg de Crăciun', 'community'),
                                ('Hristos a înviat', 'greeting'), ('Căutăm voluntari', 'community'),
                                ('Câine pierdut', None), ('A flyer about bees', None)):
            self.assertEqual(da.occasions.recognize(brief), occasion, brief)

    def test_only_templates_for_it_are_offered(self):
        model = Model(dict(GOOD, layout='full'))
        design = da.plan(model, BRIEF, 'poster')
        made = {'cover', 'label', 'margin', 'spines'}
        self.assertEqual(set(model.asked[0][1]['properties']['layout']['enum']), made)
        self.assertIn(design['layout'], made)
        self.assertEqual((design['palette'], design['lettering']), da.occasions.STYLES[design['layout']])

    def test_the_model_can_say_what_it_is_for(self):
        design = da.plan(Model(dict(GOOD, occasion='concert')), 'Seara cu Trio Vesper, la Capitol', 'poster')
        self.assertIn(design['layout'], ('sound', 'record', 'ticket', 'recital'))
        for wrong in ('wedding', ['concert'], None):
            design = da.plan(Model(dict(GOOD, occasion=wrong)), 'Seara cu Trio Vesper, la Capitol', 'poster')
            self.assertEqual(design['layout'], 'gallery')

    def test_a_season_only_when_it_is_said(self):
        def shown(occasion, brief):
            return set(da.occasions.templates(occasion, 0, (), brief))
        seasonal = {name for group, _said in da.occasions.SEASONS for name in group}
        for occasion in ('concert', 'church', 'greeting'):
            for brief in ('Concert de jazz sâmbătă', 'Hramul bisericii', 'La mulți ani, Maria!', 'Happy birthday'):
                self.assertTrue(shown(occasion, brief))
                self.assertFalse(shown(occasion, brief) & seasonal, (occasion, brief))
        self.assertIn('nativity', shown('concert', 'Concert de colinde'))
        self.assertIn('sound', shown('concert', 'Concert de colinde'))
        self.assertEqual(shown('greeting', 'Hristos a înviat! Paște fericit'), {'eggs', 'blossom', 'orchard'})
        self.assertEqual(shown('greeting', 'Crăciun fericit'), {'star', 'nativity', 'snowfall', 'village'})
        self.assertEqual(shown('greeting', 'O primăvară frumoasă'), {'blossom', 'orchard', 'daisies'})
        self.assertIn('willow', shown('church', 'Duminica Floriilor'))
        self.assertTrue(seasonal & shown('greeting', 'Crăciun fericit') and da.occasions.templates('greeting', 1, (), 'Crăciun fericit'))
        for name in seasonal:
            self.assertIn(name, {entry[0] for entry in da.occasions.TEMPLATES})

    def test_the_layout_they_chose_stays(self):
        self.assertEqual(da.plan(Model(GOOD), 'concert de jazz', 'poster', 'gallery')['layout'], 'gallery')

    def test_the_first_line_is_in_their_language(self):
        for brief, line in ((BRIEF, 'Lansare de carte'), ('A book launch for Moths', 'Book launch'),
                            ('Hramul bisericii noastre', 'Hramul bisericii'), ('nunta noastra, 5 mai', 'Invitație la nuntă'),
                            ('Slujbă la biserică', '')):
            words = da.plan(Model(dict(GOOD, kicker='')), brief, 'poster')['words']
            self.assertEqual(words['kicker'], line)

    def test_nobody_is_shown_as_a_speaker_who_is_not_one(self):
        self.assertNotIn('speakers', da.occasions.templates('conference'))
        self.assertIn('speakers', da.occasions.templates('conference', 2))
        self.assertEqual(da.occasions.templates('conference', 4), ['speakers'])
        self.assertEqual(da.occasions.templates('book', 4), [])

    def test_it_works_without_ai(self):
        design = da.without_ai(BRIEF, 'poster')
        self.assertEqual((design['words'], design['search']),
                         ({'title': 'Molii', 'kicker': 'Lansare de carte'}, 'old books'))
        self.assertEqual(da.without_ai('Câine pierdut', 'poster')['layout'], 'block')

    def test_the_title_does_not_repeat_the_line_above_it(self):
        for brief, words in (
                ('Hramul bisericii, Duminică 15 august 2027, ora 9:30', {'title': 'Hramul bisericii'}),
                ('Hramul bisericii Sfântul Nicolae', {'title': 'Sfântul Nicolae', 'kicker': 'Hramul bisericii'}),
                ('Concert la biserică', {'title': 'Concert la biserică'})):
            self.assertEqual(da.without_ai(brief, 'poster')['words'], words)

    def test_every_template_belongs_to_an_occasion(self):
        listed = [name for entry in da.occasions.OCCASIONS for name in entry[2]]
        self.assertEqual(set(listed), {entry[0] for entry in da.occasions.TEMPLATES})
        self.assertEqual(set(listed), set(da.occasions.STYLES))


class Order(unittest.TestCase):
    pictures = [ps.Picture(title=name, width=10, height=10) for name in 'abc']

    def order(self, answer):
        found = da.order_pictures(Model(answer), BRIEF, {'words': {'title': 'x'}}, self.pictures)
        return ''.join(picture['title'] for picture in found)

    def test_the_best_one_is_first(self):
        self.assertEqual(self.order({'best': 2}), 'cab')

    def test_a_wrong_answer_changes_nothing(self):
        for answer in ({'best': 9}, {'best': 'b'}, 'hm'):
            self.assertEqual(self.order(answer), 'abc')


if __name__ == '__main__':
    unittest.main()
