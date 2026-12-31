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

"""Free pictures from the internet, for "Free pictures" and "Create with AI".

exports: KINDS, ALL_KINDS, Picture, search, fetch, fetch_small, credit, in_english, KEYED, read_keys, save_key
used_by: picture_window.py, create_ai.py, design_jobs.py, test-photo-sources.py
rules:   only pictures that may be used without a fee and without naming anybody: CC0, public domain, icons under
         MIT, Apache or ISC, and Pixabay, which is only asked if the person has put in their own free key.
         No key of anybody is in here: DEMO_KEY and api2demo are the ones these sites publish for everybody.
         Only the search words are sent, never the person's pictures or their text.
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
import unicodedata
import urllib.error
import urllib.parse
import urllib.request

KINDS = ('photo', 'art', 'space')               # for designs
ALL_KINDS = KINDS + ('texture', 'icon')

USER_AGENT = 'GIMPCraft (image editor)'
TIMEOUT_SECONDS = 20
MAX_BYTES = 80 * 1000 * 1000
CACHE_SECONDS = 7 * 24 * 3600
SMALLEST = 900              # shorter side in pixels, less is blurred on paper

# A picture is only downloaded from here, whoever asks for it.
HOSTS = ('upload.wikimedia.org', 'thumb.wikimedia.org', 'images.metmuseum.org',
         'openaccess-cdn.clevelandart.org', 'images-assets.nasa.gov', 'ids.si.edu', 'cdn.polyhaven.com',
         'dl.polyhaven.org', 'api.iconify.design', 'pixabay.com', 'cdn.pixabay.com', 'archive.org',
         'api.europeana.eu')
# The museums in Europeana with good pictures that answer. The others are left out.
EUROPEANA_HOSTS = ('sammlungenonline.albertina.at', 'iip-thumb.smk.dk', 'architekturmuseum.ub.tu-berlin.de',
                   'pub.raa.se', 'lh3.googleusercontent.com', 'lh3.ggpht.com', 'lh4.ggpht.com', 'lh5.ggpht.com',
                   'lh6.ggpht.com')

COMMONS = 'https://commons.wikimedia.org/w/api.php?'
OPENVERSE = 'https://api.openverse.org/v1/images/?'
MET = 'https://collectionapi.metmuseum.org/public/collection/v1'
CLEVELAND = 'https://openaccess-api.clevelandart.org/api/artworks/?'
NASA = 'https://images-api.nasa.gov/search?'
SMITHSONIAN = 'https://api.si.edu/openaccess/api/v1.0/search?'
POLY_HAVEN = 'https://api.polyhaven.com'
ICONIFY = 'https://api.iconify.design'
PIXABAY = 'https://pixabay.com/api/?'
EUROPEANA = 'https://api.europeana.eu/record/v2/search.json?'
ARCHIVE = 'https://archive.org'

KEYED = ('pixabay', 'smithsonian', 'europeana')     # takes the person's own key. Only Pixabay needs one.
PIXABAY_LANGUAGES = ('cs', 'da', 'de', 'en', 'es', 'fr', 'id', 'it', 'hu', 'nl', 'no', 'pl', 'pt', 'ro', 'sk', 'fi',
                     'sv', 'tr', 'vi', 'th', 'bg', 'ru', 'el', 'ja', 'ko', 'zh')
# Colorful ones first. All of them can be used without naming anybody.
ICON_SETS = ('noto', 'fluent-emoji-flat', 'flat-color-icons', 'ph', 'tabler', 'mdi', 'lucide', 'maki')
FREE_ICONS = ('MIT', 'Apache-2.0', 'ISC', 'CC0-1.0')
ICON_SIZE = 1024

# What people look for in Romanian. Most collections only know English.
ROMANIAN = dict(pair.split('=') for pair in (
    'biserica=church,manastire=monastery,catedrala=cathedral,altar=altar,cruce=cross,icoana=icon,sfant=saint,sfinti=saints,'
    'inger=angel,ingeri=angels,maica domnului=virgin mary,iisus=jesus christ,hristos=jesus christ,preot=priest,'
    'lumanare=candle,lumanari=candles,clopot=bell,clopote=bells,botez=baptism,nunta=wedding,mireasa=bride,verighete=wedding rings,'
    'craciun=christmas,brad=christmas tree,brazi=fir trees,paste=easter,oua=eggs,oua rosii=red eggs,oua de paste=easter eggs,'
    'cozonac=sweet bread,salcie=willow,floare=flower,flori=flowers,trandafir=rose,trandafiri=roses,lalele=tulips,'
    'ghiocei=snowdrops,margarete=daisies,maci=poppies,floarea soarelui=sunflower,crin=lily,crini=lilies,buchet=bouquet,'
    'copac=tree,copaci=trees,padure=forest,frunze=leaves,iarba=grass,camp=field,gradina=garden,munte=mountain,munti=mountains,'
    'mare=sea,plaja=beach,rau=river,lac=lake,cascada=waterfall,cer=sky,nori=clouds,soare=sun,luna=moon,stele=stars,'
    'rasarit=sunrise,apus=sunset,ploaie=rain,zapada=snow,fulgi=snowflakes,iarna=winter,primavara=spring,vara=summer,toamna=autumn,'
    'oras=city,sat=village,casa=house,case=houses,strada=street,drum=road,pod=bridge,castel=castle,scoala=school,'
    'biblioteca=library,carte=book,carti=books,muzeu=museum,teatru=theatre,scena=stage,concert=concert,muzica=music,'
    'chitara=guitar,pian=piano,vioara=violin,cor=choir,dans=dance,cafea=coffee,ceai=tea,paine=bread,grau=wheat,vin=wine,'
    'struguri=grapes,fructe=fruit,mere=apples,legume=vegetables,miere=honey,albine=bees,albina=bee,mancare=food,prajitura=cake,'
    'tort=cake,placinta=pie,copil=child,copii=children,familie=family,mama=mother,tata=father,oameni=people,bunici=grandparents,'
    'prieteni=friends,maini=hands,caine=dog,pisica=cat,pasare=bird,pasari=birds,porumbel=dove,cal=horse,cai=horses,oaie=sheep,'
    'miel=lamb,fluture=butterfly,fluturi=butterflies,peste=fish,masina=car,bicicleta=bicycle,tren=train,avion=airplane,'
    'corabie=ship,barca=boat,fotbal=football,sport=sport,inima=heart,cadou=gift,baloane=balloons,artificii=fireworks,'
    'hartie=paper,lemn=wood,piatra=stone,caramida=brick,zid=wall,marmura=marble,metal=metal,panza=fabric,piele=leather,nisip=sand,'
    'ceramica=pottery,olarit=pottery,covor=carpet,traditional=folk,harta=map,telefon=phone,plic=envelope,ceas=clock,'
    'pamant=earth,planeta=planet,planete=planets,galaxie=galaxy,nebuloasa=nebula,racheta=rocket,astronaut=astronaut,'
    'alb=white,rosu=red,albastru=blue,verde=green,galben=yellow,negru=black,auriu=golden,vechi=old,veche=old,'
    'ortodoxa=orthodox,ortodox=orthodox,bizantin=byzantine,bizantina=byzantine,la=,de=,din=,cu=,si=,in=,pe=').split(','))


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


def _plain(text):
    """Small letters without accents"""
    text = unicodedata.normalize('NFD', text.lower())
    return ''.join(letter for letter in text if not unicodedata.combining(letter))


def in_english(words, language):
    """The words for a collection that only knows English. What is not in the list stays."""
    if language != 'ro':
        return words
    whole = ROMANIAN.get(_plain(words))
    if whole:
        return whole

    def one(word):
        plain = _plain(word)
        if plain in ROMANIAN:
            return ROMANIAN[plain]
        # With an article or in another form: muntele, florile, bisericii
        for stem in (plain[:-1], plain[:-2], plain[:-3]):
            for ending in ('', 'a', 'e'):
                if len(stem) > 3 and ROMANIAN.get(stem + ending):
                    return ROMANIAN[stem + ending]
        return word
    return ' '.join(filter(None, map(one, words.split()))) or words


def read_keys(folder):
    """{name in KEYED: the person's own key}, only those that are there"""
    keys = {}
    for name in KEYED:
        try:
            with open(os.path.join(folder, name + '-key'), encoding='utf-8') as file:
                keys[name] = file.read().strip()
        except OSError:
            pass
    return {name: key for name, key in keys.items() if key}


def save_key(folder, name, key):
    """'' forgets it"""
    path = os.path.join(folder, name + '-key')
    if key:
        os.makedirs(folder, exist_ok=True)
        with open(os.open(path, os.O_WRONLY | os.O_CREAT | os.O_TRUNC, 0o600), 'w', encoding='utf-8') as file:
            file.write(key)
    elif os.path.exists(path):
        os.remove(path)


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
        'iiextmetadatafilter': 'Artist|LicenseShortName|Categories|ImageDescription'})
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
        about = ' '.join(_clean((meta.get(name) or {}).get('value'), 2000) for name in ('Categories', 'ImageDescription'))
        if ANIMALS_TOGETHER.search(about):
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
        # The title of two dogs can be harmless when the photo is not
        if NOT_FOR_ALL.search(' '.join(str(tag.get('name') or '') for tag in item.get('tags') or [])):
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


def _smithsonian(words, count, key=''):
    # DEMO_KEY is for everybody. It allows a few questions an hour, then the other museums answer alone.
    query = SMITHSONIAN + urllib.parse.urlencode({
        'api_key': key or 'DEMO_KEY', 'rows': min(count, 12),
        'q': '%s AND online_media_type:"Images" AND media_usage:"CC0"' % words})
    found = []
    for item in (_get_json(query).get('response') or {}).get('rows') or []:
        about = (item.get('content') or {}).get('descriptiveNonRepeating') or {}
        media = next((one for one in (about.get('online_media') or {}).get('media') or []
                      if (one.get('usage') or {}).get('access') == 'CC0' and one.get('thumbnail')), None)
        large = next((one['url'] for one in (media or {}).get('resources') or []
                      if one.get('label') == 'High-resolution JPEG'), '')
        if not large:
            continue
        found.append(Picture(
            id='smithsonian:%s' % item.get('id'), title=_clean(item.get('title')), creator='', source='Smithsonian',
            page=about.get('record_link') or '', thumb=media['thumbnail'] + '&max=500', url=large, width=0, height=0))
    return found


def _europeana(words, count, key=''):
    """Museums and libraries of Europe. It understands their languages, so it gets the words as they were typed."""
    query = EUROPEANA + urllib.parse.urlencode([
        ('wskey', key or 'api2demo'), ('rows', 3 * count), ('profile', 'rich'), ('media', 'true'), ('query', words),
        ('qf', 'TYPE:IMAGE'), ('qf', 'IMAGE_SIZE:extra_large'),
        ('qf', 'RIGHTS:(*publicdomain/mark* OR *publicdomain/zero*)')])
    found = []
    for item in _get_json(query).get('items') or []:
        def first(name):
            return str((item.get(name) or [''])[0])
        url = first('edmIsShownBy')
        address = urllib.parse.urlsplit(url)
        if address.scheme != 'https' or address.hostname not in EUROPEANA_HOSTS or not first('edmPreview') or \
           not re.search(r'/publicdomain/(mark|zero)/', first('rights')):
            continue
        creator = first('dcCreator')
        found.append(Picture(
            id='europeana:%s' % item.get('id'), title=_clean(first('title')),
            creator='' if re.match(r'http|\d|unb|unknown|anonym', creator, re.I) else _clean(creator, 40), source=_clean(first('dataProvider'), 40),
            page='https://www.europeana.eu/item%s' % item.get('id'), thumb=first('edmPreview'), url=url,
            width=0, height=0))
    return found[:count]


def _archive(words, count):
    """The Internet Archive. Anybody can put things there under any license, so only the works of two museums are
    asked for: Cleveland's under CC0, and those of The Met that are too old for a copyright."""
    query = '%s/advancedsearch.php?%s' % (ARCHIVE, urllib.parse.urlencode([
        ('q', '(%s) AND mediatype:image AND (collection:clevelandart OR collection:metropolitanmuseumofart-gallery)' % words),
        ('rows', 2 * count), ('output', 'json')] +
        [('fl[]', field) for field in ('identifier', 'title', 'creator', 'date', 'licenseurl')]))
    found = []
    for item in (_get_json(query).get('response') or {}).get('docs') or []:
        name = str(item.get('identifier') or '')
        years = [int(year) for year in re.findall(r'(?<!\d)\d{4}(?!\d)', str(item.get('date') or ''))]
        if '/publicdomain/zero/' not in str(item.get('licenseurl')) and not (years and max(years) < 1900):
            continue
        creator = item.get('creator') or ''
        name = urllib.parse.quote(name)
        found.append(Picture(
            id='archive:' + name, title=_clean(item.get('title')), source='Internet Archive',
            creator=_clean(re.sub(r'\s*\(.*', '', creator if isinstance(creator, str) else creator[0]), 40),
            page='%s/details/%s' % (ARCHIVE, name), thumb='%s/services/img/%s' % (ARCHIVE, name), url='',
            files='%s/metadata/%s/files' % (ARCHIVE, name), width=0, height=0))
    return found[:count]


def _whole(picture):
    """The address of the picture in full size, where the search does not tell it"""
    files = picture.get('files', '')
    if files.startswith(POLY_HAVEN + '/files/'):
        return _get_json(files)['Diffuse']['4k']['jpg']['url']
    if files.startswith(ARCHIVE + '/metadata/'):
        pictures = [file for file in _get_json(files)['result'] if file.get('format') in ('JPEG', 'PNG') and
                    not file['name'].startswith('__') and int(file.get('size') or 0) < MAX_BYTES]
        best = max(pictures, key=lambda file: int(file.get('size') or 0))
        return '%s/download/%s/%s' % (ARCHIVE, files.split('/')[4], urllib.parse.quote(best['name']))
    return ''


def _poly_haven(words, count):
    """Surfaces like paper, wood and stone. The list has all of them, it is searched here."""
    wanted, ranked = words.lower().split(), []
    for name, item in _get_json(POLY_HAVEN + '/assets?t=textures').items():
        title, tags = item.get('name', name), item.get('tags', []) + item.get('categories', [])
        about = ' '.join([title] + tags).lower()
        if all(word in about for word in wanted):
            exact = sum(word in tags or word in title.lower().split() for word in wanted)
            ranked.append((exact, item.get('download_count', 0), name, item))
    ranked.sort(key=lambda entry: entry[:3], reverse=True)
    return [Picture(id='polyhaven:%s' % name, title=_clean(item.get('name', name)),
                    creator=_clean(', '.join(item.get('authors') or {}), 40), source='Poly Haven',
                    page='https://polyhaven.com/a/' + name, width=4096, height=4096,
                    thumb='https://cdn.polyhaven.com/asset_img/thumbs/%s.png?width=300&height=300' % name,
                    url='', files='%s/files/%s' % (POLY_HAVEN, name))
            for _exact, _downloads, name, item in ranked[:count]]


def _iconify(words, count):
    """Drawings with sharp edges in every size"""
    reply = _get_json('%s/search?%s' % (ICONIFY, urllib.parse.urlencode({
        'query': words, 'limit': max(32, 2 * count), 'prefixes': ','.join(ICON_SETS)})))
    sets, found = reply.get('collections') or {}, []
    icons = [icon.partition(':') for icon in reply.get('icons') or []]
    icons.sort(key=lambda icon: ICON_SETS.index(icon[0]) if icon[0] in ICON_SETS else 99)
    for prefix, _colon, name in icons:
        about = sets.get(prefix) or {}
        if prefix not in ICON_SETS or (about.get('license') or {}).get('spdx') not in FREE_ICONS:
            continue
        address = '%s/%s/%s.svg?height=' % (ICONIFY, prefix, urllib.parse.quote(name))
        found.append(Picture(id='iconify:%s:%s' % (prefix, name), title=name.replace('-', ' ').capitalize(),
                             creator='', source=_clean(about.get('name'), 40), width=ICON_SIZE, height=ICON_SIZE,
                             page='https://icon-sets.iconify.design/%s/' % prefix,
                             thumb=address + '256', url=address + str(ICON_SIZE)))
    return found[:count]


def _pixabay(words, count, key, language):
    query = PIXABAY + urllib.parse.urlencode({
        'key': key, 'q': words[:100], 'lang': language if language in PIXABAY_LANGUAGES else 'en',
        'image_type': 'photo', 'safesearch': 'true', 'per_page': max(3, count)})
    found = []
    for item in _get_json(query).get('hits') or []:
        width, height = int(item.get('imageWidth') or 0), int(item.get('imageHeight') or 0)
        if not item.get('largeImageURL') or not item.get('webformatURL') or not width or not height:
            continue
        scale = min(1, 1280 / max(width, height))           # this is what they give to programs
        found.append(Picture(
            id='pixabay:%s' % item.get('id'), title=_clean(item.get('tags')).capitalize(),
            creator=_clean(item.get('user'), 40), source='Pixabay', page=item.get('pageURL') or '',
            thumb=item['webformatURL'], url=item['largeImageURL'],
            width=round(width * scale), height=round(height * scale)))
    return found


def _sources(kind, words, count, keys, typed):
    """What to ask, best first. typed: the words before they were made English"""
    if kind == 'art':
        return [lambda: _cleveland(words, count), lambda: _met(words, min(count, 12)),
                lambda: _smithsonian(words, count, keys.get('smithsonian', '')),
                lambda: _europeana(words if words == typed else '(%s) OR (%s)' % (typed, words), count,
                                   keys.get('europeana', '')), lambda: _archive(words, count)]
    if kind == 'texture':
        return [lambda: _poly_haven(words, count)]
    if kind == 'icon':
        return [lambda: _iconify(words, count)]
    if kind == 'space':
        return [lambda: _nasa(words, count)]
    # The last two are only asked if Commons has nothing or is busy, which happens.
    # Photographers gave Unsplash pictures to Commons as CC0. They are the best there.
    return [lambda: _commons(words + ' unsplash', count), lambda: _commons(words, count),
            lambda: _openverse(words, count), lambda: _cleveland(words, count)]


# ---- Searching --------------------------------------------------------------

# The websites have such pictures between flowers and saints, also when they are asked to leave them out.
NOT_FOR_ALL = re.compile(r"\b(nudes?|nudity|naked|nackte?r?|akt|nue?s?|desnud[oa]s?|erotic\w*|topless|breasts?|bathers?|"
                         r"odalisques?|venus|leda|danae|susanna|genitals?|penis|vulva|sex|sexual\w*|porn\w*|corpses?|"
                         r"beheading|decapitat\w*|mating|copulat\w*|coitus|intercourse|humping)\b", re.I)


# In a long description the words above can mean anything, these cannot
ANIMALS_TOGETHER = re.compile(r"\b(mating|copulat\w*|coitus|humping|sexual\w*|porn\w*)\b", re.I)


def _is_good(picture):
    if not picture['id'].startswith('nasa:') and NOT_FOR_ALL.search(picture['title']):
        return False
    sides = [side for side in (picture.get('width'), picture.get('height')) if side]
    if picture['source'] == 'Pixabay':          # never more than 1280 pixels, but good photos
        return min(sides) >= 640
    # Very long ones are scans of strips and panoramas
    return not sides or (min(sides) >= SMALLEST and max(sides) <= 3 * min(sides))


def _mixed(lists):
    """One of each source in turn, so that no source hides another one. The Internet Archive has works that the
    museums give too: those are shown once."""
    found, seen = [], set()
    titles = {picture['title'].lower() for pictures in lists for picture in pictures if not picture['id'].startswith('archive:')}
    lists = [[picture for picture in pictures if not picture['id'].startswith('archive:') or
              picture['title'].lower() not in titles] for pictures in lists]
    for position in range(max(map(len, lists), default=0)):
        for pictures in lists:
            if position < len(pictures) and pictures[position]['id'] not in seen:
                seen.add(pictures[position]['id'])
                found.append(pictures[position])
    return found


def search(words, kind='photo', count=12, cache=None, keys=None, language='', museums=True):
    """[Picture], best first. SourceError if nobody could be asked. keys: see read_keys.
    language: that of the words, if a person has typed them. museums: may help out if there is no photo"""
    words = re.sub(r'[^\w\s\'-]', ' ', words, flags=re.UNICODE)
    words = ' '.join(words.split()[:6])
    kind = kind if kind in ALL_KINDS else 'photo'
    keys = keys or {}
    if not words:
        return []
    path = cache and os.path.join(cache, 'search-%s.json' % hashlib.sha256(
        ('%s %s %d %s %s %d 5' % (kind, words.lower(), count, language, ' '.join(sorted(keys)), museums)).encode()).hexdigest()[:20])
    if path and os.path.isfile(path) and time.time() - os.path.getmtime(path) < CACHE_SECONDS:
        try:
            with open(path, encoding='utf-8') as file:
                return [Picture(item) for item in json.load(file)]
        except (OSError, ValueError):
            pass

    lists, problem, best = [], None, 0
    sources = _sources(kind, in_english(words, language), max(count, 20), keys, words)
    if kind == 'photo':
        sources = sources if museums else sources[:-1]
        if keys.get('pixabay'):
            try:
                lists.append([picture for picture in _pixabay(words, max(count, 20), keys['pixabay'], language) if _is_good(picture)])
            except (OSError, ValueError, KeyError, TypeError) as error:
                problem = error
    if kind == 'art':                       # each is another server, so they can all be asked at once
        with concurrent.futures.ThreadPoolExecutor(len(sources)) as pool:
            answers = [pool.submit(source) for source in sources]
        sources = [answer.result for answer in answers]
    for position, source in enumerate(sources):
        if position == 1:
            best = len(lists)               # Pixabay and the photographers of Unsplash
        if kind == 'photo' and position > 1 and any(lists):
            break
        try:
            lists.append([picture for picture in source() if _is_good(picture)])
        except (SourceError, OSError, ValueError, KeyError, TypeError) as error:
            problem = error
        if kind == 'photo' and sum(map(len, lists)) >= count:
            break                           # one question less for a busy server
    if not lists or kind == 'photo' and problem and not any(lists):     # "nothing found" might not be true
        raise SourceError(str(problem))
    if kind == 'photo' and best:            # what others have comes after the good ones, not between them
        first = _mixed(lists[:best])
        lists = [first + [picture for pictures in lists[best:] for picture in pictures]]
    found = _mixed(lists)[:count]
    if path and found and not problem:                  # else the next try can find more
        os.makedirs(cache, exist_ok=True)
        with open(path, 'w', encoding='utf-8') as file:
            json.dump(found, file)
    return found


_locks = {}


def fetch_small(pictures, folder, done=None):
    """Gets the small pictures, a few at a time: more would be too many questions for Wikimedia.
    done(picture) is called on another thread. Returns those that are there, with their path as "small"."""
    def one(picture):
        try:
            picture['small'] = fetch(picture, folder)
        except SourceError:
            picture['small'] = None
        if done:
            done(picture)
    with concurrent.futures.ThreadPoolExecutor(4) as pool:
        list(pool.map(one, pictures))
    return [picture for picture in pictures if picture['small']]


def fetch(picture, folder, size='thumb'):
    """The path of the downloaded picture. size is "thumb" or "url"."""
    url = picture.get(size) or picture.get('url') or ''
    if size == 'url' and picture.get('files'):
        try:
            url = _whole(picture)
        except (OSError, ValueError, KeyError, TypeError) as error:
            raise SourceError('The picture could not be downloaded.') from error
    address = urllib.parse.urlsplit(url)
    if address.scheme != 'https' or address.hostname not in HOSTS + EUROPEANA_HOSTS:
        raise SourceError('Pictures are not downloaded from there: %s' % address.hostname)
    extension = os.path.splitext(address.path)[1].lower()
    path = os.path.join(folder, hashlib.sha256(url.encode()).hexdigest()[:24] +
                        (extension if extension in ('.jpg', '.jpeg', '.png', '.svg') else '.jpg'))
    with _locks.setdefault(path, threading.Lock()):
        if not os.path.isfile(path):
            os.makedirs(folder, exist_ok=True)
            try:
                data = _get(url)
            except urllib.error.HTTPError as error:
                raise SourceError('The picture could not be downloaded (%d).' % error.code) from error
            except OSError as error:
                raise SourceError('The picture could not be downloaded.') from error
            drawing = address.hostname == 'api.iconify.design' and data[:4] == b'<svg'
            if data[:3] != b'\xff\xd8\xff' and data[:4] != b'\x89PNG' and not drawing:
                raise SourceError('This is not a picture.')
            with open(path + '.part', 'wb') as file:
                file.write(data)
            os.replace(path + '.part', path)
    return path
