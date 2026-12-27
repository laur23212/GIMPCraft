#   This program is free software: you can redistribute it and/or modify
#   it under the terms of the GNU General Public License as published by
#   the Free Software Foundation; either version 3 of the License, or
#   (at your option) any later version.
#
#   This program is distributed in the hope that it will be useful,
#   but WITHOUT ANY WARRANTY; without even the implied warranty of
#   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
#   GNU General Public License for more details.
#
#   You should have received a copy of the GNU General Public License
#   along with this program.  If not, see <https://www.gnu.org/licenses/>.

"""Free pictures from the internet, for "Create with AI".

exports: KINDS, Picture, search, fetch, credit
used_by: create_ai.py, design_jobs.py, test-photo-sources.py
rules:   only pictures that need no permission and no fee: CC0 or public domain. Nobody needs an
         account. Only the search words are sent, never the person's pictures or their text.
         No GIMP import, so that this can be tested without GIMP.
agent:   claude-opus-5-6 | anthropic | 2026-12-27 | created
"""

import concurrent.futures
import hashlib
import html
import json
import os
import re
import threading
import time
import urllib.error
import urllib.parse
import urllib.request

KINDS = ('photo', 'art', 'space')

USER_AGENT = 'GIMPCraft (image editor)'
TIMEOUT_SECONDS = 20
MAX_BYTES = 80 * 1000 * 1000
CACHE_SECONDS = 7 * 24 * 3600
SMALLEST = 900              # shorter side in pixels, less is blurred on paper

# A picture is only downloaded from here, whoever asks for it.
HOSTS = ('upload.wikimedia.org', 'thumb.wikimedia.org', 'images.metmuseum.org',
         'openaccess-cdn.clevelandart.org', 'images-assets.nasa.gov')

COMMONS = 'https://commons.wikimedia.org/w/api.php?'
OPENVERSE = 'https://api.openverse.org/v1/images/?'
MET = 'https://collectionapi.metmuseum.org/public/collection/v1'
CLEVELAND = 'https://openaccess-api.clevelandart.org/api/artworks/?'
NASA = 'https://images-api.nasa.gov/search?'


class SourceError(Exception):
    """No source answered."""


class Picture(dict):
    """id, title, creator, source, page, thumb, url, width, height (0 when it is not known)"""

    @property
    def shape(self):
        width, height = self.get('width') or 0, self.get('height') or 0
        if not width or not height:
            return 'unknown'
        return 'wide' if width > height * 1.15 else 'tall' if height > width * 1.15 else 'square'


def credit(picture):
    """The line on the design. Not required for these pictures, but right."""
    names = [picture.get('creator'), picture.get('source')]
    return ', '.join(name for name in names if name)


def _get(url, limit=MAX_BYTES):
    request = urllib.request.Request(url, headers={'User-Agent': USER_AGENT})
    with urllib.request.urlopen(request, timeout=TIMEOUT_SECONDS) as reply:
        data = reply.read(limit + 1)
    if len(data) > limit:
        raise OSError('The file is too large.')
    return data


def _get_json(url):
    return json.loads(_get(url, 20 * 1000 * 1000))


def _clean(text, longest=90):
    text = html.unescape(re.sub(r'<[^>]*>', ' ', str(text or '')))
    text = re.sub(r'\s+', ' ', text).strip()
    return text if len(text) <= longest else text[:longest].rsplit(' ', 1)[0] + '…'


# ---- The sources ------------------------------------------------------------

def _commons(words, count, wait=time.sleep):
    """Wikimedia Commons, only files that are free of any condition."""
    query = COMMONS + urllib.parse.urlencode({
        'action': 'query', 'format': 'json', 'generator': 'search', 'gsrnamespace': 6, 'gsrlimit': count,
        'gsrsearch': words + ' filetype:bitmap haslicense:unrestricted filew:>1600',
        'prop': 'imageinfo', 'iiprop': 'url|size|mime|extmetadata', 'iiurlwidth': 500,
        'iiextmetadatafilter': 'Artist|LicenseShortName'})
    for attempt in range(2):
        reply = _get_json(query)
        if 'error' not in reply:
            break
        wait(1.5)                           # "Search is currently too busy", usually for a moment
    else:
        raise SourceError(reply['error'].get('info', ''))
    pages = sorted(reply.get('query', {}).get('pages', {}).values(), key=lambda page: page.get('index', 0))
    found = []
    for page in pages:
        info = (page.get('imageinfo') or [{}])[0]
        meta = info.get('extmetadata') or {}
        # It is what the file page says that counts, not only what the search found
        license = _clean((meta.get('LicenseShortName') or {}).get('value')).lower()
        if info.get('mime') not in ('image/jpeg', 'image/png') or not info.get('thumburl') or \
           not (license.startswith('cc0') or license.startswith('public domain') or license.startswith('pd')):
            continue
        title = re.sub(r'\.\w+$', '', page.get('title', '').partition(':')[2])
        creator = _clean((meta.get('Artist') or {}).get('value'), 40)
        found.append(Picture(
            id='commons:%s' % page.get('pageid'), title=_clean(re.sub(r'\s*\((Unsplash|\d+)\)', '', title)),
            creator='' if re.match(r'unknown|see |http', creator, re.I) else creator, source='Wikimedia Commons',
            page=info.get('descriptionurl', ''), thumb=info['thumburl'].partition('?')[0],
            url=_commons_size(info), width=info.get('width', 0), height=info.get('height', 0)))
    return found


def _commons_size(info, longest=3840):
    """Not the original, which can be 100 MB, but one of the widths Wikimedia keeps ready."""
    thumb, width = info['thumburl'].partition('?')[0], info.get('width', 0)
    for size in (3840, 1920):
        if size <= longest and size < width:
            resized = re.sub(r'/\d+px-', '/%dpx-' % size, thumb)
            if resized != thumb:
                return resized
    return info['url'].partition('?')[0]


def _openverse(words, count):
    """The same free files, found by another server. It allows few questions a day without an account."""
    query = OPENVERSE + urllib.parse.urlencode({
        'q': words, 'license': 'cc0,pdm', 'source': 'wikimedia', 'size': 'large', 'mature': 'false',
        'page_size': min(count, 20)})
    found = []
    for item in _get_json(query).get('results') or []:
        match = re.match(r'https://upload\.wikimedia\.org/wikipedia/commons/(\w/\w\w)/([^/?]+\.(?:jpe?g|png))$',
                         item.get('url') or '', re.I)
        if not match or item.get('license') not in ('cc0', 'pdm'):
            continue
        width = int(item.get('width') or 0)
        info = {'width': width, 'url': item['url'],
                'thumburl': 'https://thumb.wikimedia.org/wikipedia/commons/thumb/%s/%s/500px-%s'
                            % (match.group(1), match.group(2), match.group(2))}
        found.append(Picture(
            id='openverse:%s' % item.get('id'),
            title=_clean(re.sub(r'^File:|\.\w{3,4}$|\s*\((Unsplash|\d+)\)', '', _clean(item.get('title')))),
            creator=_clean(item.get('creator'), 40), source='Wikimedia Commons',
            page=item.get('foreign_landing_url') or '', thumb=info['thumburl'], url=_commons_size(info),
            width=width, height=int(item.get('height') or 0)))
    return found


def _met(words, count):
    ids = _get_json('%s.1/search?%s' % (MET, urllib.parse.urlencode({
        'hasImages': 'true', 'isPublicDomain': 'true', 'limit': count, 'q': words}))).get('objectIDs') or []

    def one(number):
        try:
            item = _get_json('%s/objects/%d' % (MET, number))
        except (OSError, ValueError):
            return None
        if not item.get('isPublicDomain') or not item.get('primaryImage') or not item.get('primaryImageSmall'):
            return None
        size = {'width': 0, 'height': 0}
        return Picture(id='met:%d' % number, title=_clean(item.get('title')),
                       creator=_clean(item.get('artistDisplayName'), 40), source='The Met',
                       page=item.get('objectURL', ''), thumb=_quoted(item['primaryImageSmall']),
                       url=_quoted(item['primaryImage']), **size)

    with concurrent.futures.ThreadPoolExecutor(4) as pool:
        return [picture for picture in pool.map(one, ids[:count]) if picture]


def _quoted(url):
    return urllib.parse.quote(url, safe=':/%?&=')


def _cleveland(words, count):
    query = CLEVELAND + urllib.parse.urlencode({'q': words, 'has_image': 1, 'cc0': 1, 'limit': count})
    found = []
    for item in _get_json(query).get('data') or []:
        images = item.get('images') or {}
        small, large = images.get('web') or {}, images.get('print') or images.get('web') or {}
        if item.get('share_license_status') != 'CC0' or not small.get('url') or not large.get('url'):
            continue
        creators = item.get('creators') or [{}]
        found.append(Picture(
            id='cleveland:%s' % item.get('id'), title=_clean(item.get('title')),
            creator=_clean(re.sub(r'\s*\(.*', '', creators[0].get('description') or ''), 40),
            source='Cleveland Museum of Art', page=item.get('url', ''), thumb=small['url'], url=large['url'],
            width=int(large.get('width') or 0), height=int(large.get('height') or 0)))
    return found


def _nasa(words, count):
    query = NASA + urllib.parse.urlencode({'media_type': 'image', 'page_size': count, 'q': words})
    found = []
    for item in (_get_json(query).get('collection') or {}).get('items') or []:
        data, links = (item.get('data') or [{}])[0], item.get('links') or []
        thumb = next((link['href'] for link in links if link.get('rel') == 'preview'), '')
        # Partners of NASA keep their rights
        if not thumb or 'copyright' in (data.get('description') or '').lower() or data.get('secondary_creator'):
            continue
        sizes = [link for link in links if re.search(r'~(large|medium|orig)\.jpe?g$', link.get('href', ''), re.I)]
        best = max(sizes, key=lambda link: '~large' in link['href'], default={'href': thumb})
        found.append(Picture(
            id='nasa:%s' % data.get('nasa_id'), title=_clean(data.get('title')), creator='', source='NASA',
            page='https://images.nasa.gov/details/%s' % urllib.parse.quote(str(data.get('nasa_id'))),
            thumb=_quoted(thumb.replace('http://', 'https://')),
            url=_quoted(best['href'].replace('http://', 'https://')),
            width=int(best.get('width') or 0), height=int(best.get('height') or 0)))
    return found


def _sources(kind, words, count):
    """What to ask, best first."""
    if kind == 'art':
        return [lambda: _cleveland(words, count), lambda: _met(words, min(count, 12))]
    if kind == 'space':
        return [lambda: _nasa(words, count)]
    # The last two are only asked if Commons has nothing or is busy, which happens.
    # Photographers gave Unsplash pictures to Commons as CC0. They are the best there.
    return [lambda: _commons(words + ' unsplash', count), lambda: _commons(words, count),
            lambda: _openverse(words, count), lambda: _cleveland(words, count)]


# ---- Searching --------------------------------------------------------------

def _is_good(picture):
    sides = [side for side in (picture.get('width'), picture.get('height')) if side]
    # Very long ones are scans of strips and panoramas
    return not sides or (min(sides) >= SMALLEST and max(sides) <= 3 * min(sides))


def _mixed(lists):
    """One of each source in turn, so that no source hides another one."""
    found, seen = [], set()
    for position in range(max(map(len, lists), default=0)):
        for pictures in lists:
            if position < len(pictures) and pictures[position]['id'] not in seen:
                seen.add(pictures[position]['id'])
                found.append(pictures[position])
    return found


def search(words, kind='photo', count=12, cache=None):
    """[Picture], best first. SourceError if nobody could be asked."""
    words = re.sub(r'[^\w\s\'-]', ' ', words, flags=re.UNICODE)
    words = ' '.join(words.split()[:6])
    kind = kind if kind in KINDS else 'photo'
    if not words:
        return []
    path = cache and os.path.join(cache, 'search-%s.json' % hashlib.sha256(
        ('%s %s %d' % (kind, words.lower(), count)).encode()).hexdigest()[:20])
    if path and os.path.isfile(path) and time.time() - os.path.getmtime(path) < CACHE_SECONDS:
        try:
            with open(path, encoding='utf-8') as file:
                return [Picture(item) for item in json.load(file)]
        except (OSError, ValueError):
            pass

    lists, problem = [], None
    for position, source in enumerate(_sources(kind, words, max(count, 20))):
        if kind == 'photo' and position > 1 and any(lists):
            break
        try:
            lists.append([picture for picture in source() if _is_good(picture)])
        except (SourceError, OSError, ValueError, KeyError, TypeError) as error:
            problem = error
        if kind == 'photo' and sum(map(len, lists)) >= count:
            break                           # one question less for a busy server
    if not lists:
        raise SourceError(str(problem))
    found = _mixed(lists)[:count]
    if path and found:
        os.makedirs(cache, exist_ok=True)
        with open(path, 'w', encoding='utf-8') as file:
            json.dump(found, file)
    return found


_locks = {}


def fetch(picture, folder, size='thumb'):
    """The path of the downloaded picture. size is "thumb" or "url"."""
    url = picture.get(size) or picture.get('url') or ''
    address = urllib.parse.urlsplit(url)
    if address.scheme != 'https' or address.hostname not in HOSTS:
        raise SourceError('Pictures are not downloaded from there: %s' % address.hostname)
    extension = os.path.splitext(address.path)[1].lower()
    path = os.path.join(folder, hashlib.sha256(url.encode()).hexdigest()[:24] +
                        (extension if extension in ('.jpg', '.jpeg', '.png') else '.jpg'))
    with _locks.setdefault(path, threading.Lock()):
        if not os.path.isfile(path):
            os.makedirs(folder, exist_ok=True)
            try:
                data = _get(url)
            except urllib.error.HTTPError as error:
                raise SourceError('The picture could not be downloaded (%d).' % error.code) from error
            except OSError as error:
                raise SourceError('The picture could not be downloaded.') from error
            if data[:3] != b'\xff\xd8\xff' and data[:4] != b'\x89PNG':
                raise SourceError('This is not a picture.')
            with open(path + '.part', 'wb') as file:
                file.write(data)
            os.replace(path + '.part', path)
    return path
