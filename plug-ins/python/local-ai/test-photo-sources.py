#!/usr/bin/env python3
"""Tests for photo_sources.py, with answers like those of the real servers. Uses no network.

used_by: meson.build
agent:   claude-opus-5-6 | anthropic | 2026-12-27 | created
"""

import json
import os
import sys
import tempfile
import unittest

sys.dont_write_bytecode = True
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import photo_sources as ps

THUMB = 'https://thumb.wikimedia.org/wikipedia/commons/thumb/a/a4/%s/500px-%s?utm_source=x'


def commons_page(number, name, license='CC0', width=6000, height=4000, mime='image/jpeg'):
    return {'pageid': number, 'index': number, 'title': 'File:%s' % name, 'imageinfo': [{
        'width': width, 'height': height, 'mime': mime, 'thumburl': THUMB % (name, name),
        'url': 'https://upload.wikimedia.org/wikipedia/commons/a/a4/%s' % name, 'descriptionurl': 'https://page',
        'extmetadata': {'LicenseShortName': {'value': license}, 'Artist': {'value': '<a href="x">Ana &amp; Dan</a>'}}}]}


def commons(*pages):
    return {'query': {'pages': {str(page['pageid']): page for page in pages}}}


BUSY = {'error': {'code': 'cirrussearch-too-busy-error', 'info': 'Search is currently too busy.'}}


class Sources(unittest.TestCase):
    def setUp(self):
        self.asked, self.replies = [], {}
        self.saved = ps._get, ps.time.sleep
        ps._get = self.get
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.folder = folder.name

    def tearDown(self):
        ps._get = self.saved[0]

    def get(self, url, limit=0):
        self.asked.append(url)
        for part, reply in self.replies.items():
            if part in url:
                if isinstance(reply, list):
                    reply = reply.pop(0)
                if isinstance(reply, Exception):
                    raise reply
                return reply if isinstance(reply, bytes) else json.dumps(reply).encode()
        raise OSError('offline')

    def test_pictures_that_are_not_for_all_are_left_out(self):
        self.replies = {'commons.wikimedia.org': commons(
            commons_page(1, 'Nude with Flowering Branch.jpg'), commons_page(2, 'Flowers in Danube valley.jpg'),
            commons_page(3, 'The Birth of Venus.jpg'), commons_page(4, 'Sussex flowers.jpg'))}
        self.assertEqual([picture['title'] for picture in ps.search('flowers', 'photo', 2)],
                         ['Flowers in Danube valley', 'Sussex flowers'])

    def test_the_best_photos_come_first(self):
        good, others = (commons(*[commons_page(10 * n + i, '%s %d.jpg' % (name, i)) for i in range(3)])
                        for n, name in ((1, 'Good'), (2, 'Other')))
        self.replies = {'unsplash': good, 'commons.wikimedia.org': others}
        self.assertEqual([picture['title'].split()[0] for picture in ps.search('sea', 'photo', 6)], ['Good'] * 3 + ['Other'] * 3)

    def test_commons_only_gives_free_pictures(self):
        self.replies = {'commons.wikimedia.org': commons(
            commons_page(1, 'Lake_(Unsplash).jpg'), commons_page(2, 'By.jpg', 'CC BY-SA 4.0'),
            commons_page(3, 'Old.jpg', 'Public domain'), commons_page(4, 'Scan.tif', mime='image/tiff'),
            commons_page(5, 'Strip.jpg', width=9000, height=1000))}
        found = ps.search('lake', 'photo', 12)
        self.assertEqual([picture['id'] for picture in found], ['commons:1', 'commons:3'])
        self.assertEqual(ps.credit(found[0]), 'Ana & Dan, Wikimedia Commons')
        self.assertTrue(found[0]['url'].endswith('/3840px-Lake_(Unsplash).jpg'))
        self.assertNotIn('utm', found[0]['thumb'])

    def test_a_small_original_is_used_itself(self):
        self.replies = {'commons.wikimedia.org': commons(commons_page(1, 'a.jpg', width=1800, height=1200))}
        self.assertIn('upload.wikimedia.org', ps.search('a')[0]['url'])

    def test_when_commons_is_busy_another_server_is_asked(self):
        ps.time.sleep, sleep = lambda seconds: None, ps.time.sleep
        self.addCleanup(setattr, ps.time, 'sleep', sleep)
        original = ps._commons
        ps._commons = lambda words, count: original(words, count, wait=lambda seconds: None)
        self.addCleanup(setattr, ps, '_commons', original)
        self.replies = {'commons.wikimedia.org': BUSY, 'openverse': {'results': [
            {'id': 'x', 'title': 'File:Boat (Unsplash).jpg', 'width': 4513, 'height': 3009, 'license': 'cc0',
             'url': 'https://upload.wikimedia.org/wikipedia/commons/9/93/Boat_%28Unsplash%29.jpg', 'creator': 'Luca'},
            {'id': 'y', 'title': 'Other', 'width': 4513, 'height': 3009, 'license': 'by',
             'url': 'https://upload.wikimedia.org/wikipedia/commons/9/93/Other.jpg'}]}}
        found = ps.search('boat')
        self.assertEqual([picture['title'] for picture in found], ['Boat'])
        self.assertEqual(found[0]['url'], 'https://thumb.wikimedia.org/wikipedia/commons/thumb/9/93/'
                                          'Boat_%28Unsplash%29.jpg/3840px-Boat_%28Unsplash%29.jpg')

    def test_nothing_that_is_not_for_children(self):
        dogs = commons_page(1, 'Two dogs')
        dogs['imageinfo'][0]['extmetadata']['Categories'] = {'value': 'Labrador Retriever|Dogs mating'}
        address = 'https://upload.wikimedia.org/wikipedia/commons/9/93/%s.jpg'
        self.replies = {'commons': commons(dogs, commons_page(2, 'A dog'), commons_page(3, 'Mating dogs')),
                        'openverse': {'results': []}}
        self.assertEqual([picture['title'] for picture in ps.search('dog', museums=False)], ['A dog'])
        self.replies = {'commons': {'query': {}}, 'openverse': {'results': [
            {'id': name, 'title': name, 'width': 4000, 'height': 3000, 'license': 'cc0', 'url': address % name,
             'tags': [{'name': tag}]} for name, tag in (('Dogs', 'copulation'), ('Puppy', 'grass'))]}}
        self.assertEqual([picture['title'] for picture in ps.search('dogs', museums=False)], ['Puppy'])

    def test_museums_take_turns(self):
        self.replies = {
            'clevelandart': {'data': [
                {'id': n, 'title': 'C%d' % n, 'share_license_status': 'CC0', 'creators': [{'description': 'Homer (US)'}],
                 'images': {'web': {'url': 'https://openaccess-cdn.clevelandart.org/w.jpg'},
                            'print': {'url': 'https://openaccess-cdn.clevelandart.org/p.jpg', 'width': '3400',
                                      'height': '2600'}}} for n in (1, 2)]},
            '/objects/7': {'title': 'Met', 'isPublicDomain': True, 'artistDisplayName': 'Hollar',
                           'primaryImage': 'https://images.metmuseum.org/a b.jpg',
                           'primaryImageSmall': 'https://images.metmuseum.org/s.jpg'},
            '/objects/8': {'title': 'Not free', 'isPublicDomain': False},
            '/search': {'objectIDs': [7, 8]}}
        found = ps.search('moth', 'art')
        self.assertEqual([picture['title'] for picture in found], ['C1', 'Met', 'C2'])
        self.assertEqual(found[1]['url'], 'https://images.metmuseum.org/a%20b.jpg')
        self.assertEqual(ps.credit(found[0]), 'Homer, Cleveland Museum of Art')

    def test_one_source_is_enough(self):
        self.replies = {'clevelandart': OSError('down'), '/search': {'objectIDs': []}}
        self.assertEqual(ps.search('moth', 'art'), [])
        self.replies = {}
        with self.assertRaises(ps.SourceError):
            ps.search('moth', 'art')

    def test_nasa_without_pictures_of_others(self):
        def item(number, **more):
            return {'data': [dict({'nasa_id': 'n%d' % number, 'title': 'T'}, **more)], 'links': [
                {'rel': 'preview', 'href': 'http://images-assets.nasa.gov/image/n/n~thumb.jpg'},
                {'rel': 'alternate', 'href': 'https://images-assets.nasa.gov/image/n/n~large.jpg', 'width': 1920,
                 'height': 1200}]}
        self.replies = {'images-api.nasa.gov': {'collection': {'items': [
            item(1), item(2, description='Copyright: someone')]}}}
        found = ps.search('nebula', 'space')
        self.assertEqual([picture['id'] for picture in found], ['nasa:n1'])
        self.assertTrue(found[0]['url'].endswith('~large.jpg') and found[0]['thumb'].startswith('https:'))

    def test_romanian_words(self):
        for words, meant in (('biserică', 'church'), ('Flori', 'flowers'), ('ouă roșii', 'red eggs'), ('muntele', 'mountain'),
                             ('biserici ortodoxe', 'church orthodox'), ('cana de cafea', 'cana coffee'), ('xyz', 'xyz'),
                             ('de', 'de')):
            self.assertEqual(ps.in_english(words, 'ro'), meant)
        self.assertEqual(ps.in_english('mere', 'en'), 'mere')

    def test_museums_only_help_out_if_they_may(self):
        self.replies = {'commons': {'query': {}}, 'openverse': {'results': []},
                        'cleveland': {'data': [{'id': 1, 'title': 'Pot', 'share_license_status': 'CC0', 'images': {
                            'web': {'url': 'https://openaccess-cdn.clevelandart.org/a.jpg'}}}]}}
        self.assertEqual(len(ps.search('coffee')), 1)
        self.assertEqual(ps.search('coffee', museums=False), [])
        self.replies['openverse'] = OSError('busy')
        self.assertRaises(ps.SourceError, ps.search, 'coffee', museums=False)

    def test_pixabay_is_asked_first_and_only_with_a_key(self):
        self.replies = {'commons': commons(commons_page(1, 'A')), 'openverse': {'results': []}, 'pixabay': {'hits': [
            {'id': 7, 'tags': 'cafea, masa', 'user': 'Ana', 'imageWidth': 5000, 'imageHeight': 2500,
             'largeImageURL': 'https://pixabay.com/get/a.jpg', 'webformatURL': 'https://cdn.pixabay.com/a.jpg'}]}}
        self.assertEqual([one['source'] for one in ps.search('cafea', museums=False)], ['Wikimedia Commons'])
        found = ps.search('cafea', museums=False, keys={'pixabay': 'abc'}, language='ro')
        self.assertEqual((found[0]['source'], found[0]['width'], found[0]['height']), ('Pixabay', 1280, 640))
        asked = next(url for url in self.asked if 'pixabay' in url)
        self.assertIn('q=cafea', asked)
        self.assertIn('lang=ro', asked)
        self.assertTrue(any('coffee' in url for url in self.asked if 'commons' in url))

    def test_icons_with_a_free_license(self):
        self.replies = {'iconify': {'icons': ['mdi:church', 'noto:church', 'maki:x'], 'collections': {
            'mdi': {'name': 'MDI', 'license': {'spdx': 'Apache-2.0'}}, 'noto': {'name': 'Noto', 'license': {'spdx': 'MIT'}},
            'maki': {'name': 'Maki', 'license': {'spdx': 'CC-BY-4.0'}}}}}
        self.assertEqual([one['id'] for one in ps.search('church', 'icon')], ['iconify:noto:church', 'iconify:mdi:church'])

    def test_textures(self):
        self.replies = {'polyhaven': {'oak': {'name': 'Oak Wood', 'tags': ['wood'], 'download_count': 5},
                                      'pine': {'name': 'Pine', 'tags': ['wood'], 'download_count': 9},
                                      'brick': {'name': 'Brick', 'tags': []}}}
        found = ps.search('lemn', 'texture', language='ro')
        self.assertEqual([one['id'] for one in found], ['polyhaven:pine', 'polyhaven:oak'])

    def test_the_key_is_only_for_its_owner(self):
        folder = os.path.join(self.folder, 'new')
        self.assertEqual(ps.read_keys(folder), {})
        ps.save_key(folder, 'pixabay', 'abc')
        self.assertEqual(ps.read_keys(folder), {'pixabay': 'abc'})
        if os.name == 'posix':
            self.assertEqual(os.stat(os.path.join(folder, 'pixabay-key')).st_mode & 0o777, 0o600)
        ps.save_key(folder, 'pixabay', '')
        self.assertEqual(ps.read_keys(folder), {})

    def test_the_internet_archive_only_gives_what_is_free(self):
        self.replies = {'advancedsearch': {'response': {'docs': [
            {'identifier': 'a', 'title': 'Rose', 'licenseurl': 'http://creativecommons.org/publicdomain/zero/1.0/'},
            {'identifier': 'b', 'title': 'Tulip', 'date': 'ca. 1874'}, {'identifier': 'c', 'title': 'New', 'date': '1890-1931'},
            {'identifier': 'd', 'title': 'Who knows'}]}},
            'metadata/a/files': {'result': [
                {'name': '__ia_thumb.jpg', 'format': 'JPEG', 'size': '900'}, {'name': 'a full.jpg', 'format': 'JPEG', 'size': '800'}]},
            'download/a/a%20full.jpg': b'\xff\xd8\xff.'}
        found = ps._archive('flowers', 10)
        self.assertEqual([one['id'] for one in found], ['archive:a', 'archive:b'])
        with open(ps.fetch(found[0], self.folder, 'url'), 'rb') as file:
            self.assertEqual(file.read(), b'\xff\xd8\xff.')

    def test_europeana_with_the_words_as_typed(self):
        def item(number, url, rights='http://creativecommons.org/publicdomain/mark/1.0/'):
            return {'id': '/1/%d' % number, 'title': ['T%d' % number], 'rights': [rights], 'edmIsShownBy': [url],
                    'edmPreview': ['https://api.europeana.eu/thumbnail/v2/url.json?uri=x'], 'dataProvider': ['SMK']}
        self.replies = {'europeana': {'items': [
            item(1, 'https://iip-thumb.smk.dk/a.jpg'), item(2, 'http://192.168.0.1/a.jpg'),
            item(3, 'https://iip-thumb.smk.dk/b.jpg', 'http://rightsstatements.org/vocab/InC/1.0/')]}}
        found = ps.search('flori', 'art', keys={'europeana': 'mine'}, language='ro')
        self.assertEqual([one['id'] for one in found], ['europeana:/1/1'])
        asked = next(url for url in self.asked if 'europeana' in url)
        self.assertIn('wskey=mine', asked)
        self.assertIn('flori', asked)
        self.assertFalse(any('mine' in url for url in self.asked if 'europeana' not in url))

    def test_the_same_question_is_asked_once(self):
        self.replies = {'commons.wikimedia.org': commons(commons_page(1, 'a.jpg'))}
        first = ps.search('Lake', cache=self.folder)
        count = len(self.asked)
        self.assertEqual(ps.search('lake', cache=self.folder), first)
        self.assertEqual(len(self.asked), count)

    def test_fetch(self):
        self.replies = {'upload.wikimedia.org': b'\xff\xd8\xff rest'}
        picture = ps.Picture(url='https://upload.wikimedia.org/a.jpg', thumb='')
        path = ps.fetch(picture, self.folder, 'url')
        self.assertEqual(ps.fetch(picture, self.folder, 'url'), path)
        self.assertEqual(len(self.asked), 1)

    def test_fetch_only_from_known_servers(self):
        for url in ('http://upload.wikimedia.org/a.jpg', 'https://example.com/a.jpg', 'file:///etc/passwd',
                    'https://upload.wikimedia.org.example.com/a.jpg', 'https://127.0.0.1/a.jpg'):
            with self.assertRaises(ps.SourceError):
                ps.fetch(ps.Picture(url=url), self.folder, 'url')
        self.assertEqual(self.asked, [])

    def test_a_page_is_not_a_picture(self):
        self.replies = {'upload.wikimedia.org': b'<html>'}
        with self.assertRaises(ps.SourceError):
            ps.fetch(ps.Picture(url='https://upload.wikimedia.org/a.jpg'), self.folder, 'url')
        self.assertEqual(os.listdir(self.folder), [])


if __name__ == '__main__':
    unittest.main()
