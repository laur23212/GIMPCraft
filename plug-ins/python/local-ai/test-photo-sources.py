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
