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

"""What the AI on this computer decides for "Create with AI".

exports: SEARCH_FALLBACK, plan, without_ai, order_pictures, check_words, clean_design, rules
used_by: create_ai.py, design_jobs.py, test-design-ai.py
rules:   a small model writes the words and chooses from lists, it never places anything. What it
         answers is checked: an unknown layout, a date or a name nobody gave is not used.
         No GIMP import, so that this can be tested without GIMP.
agent:   claude-opus-5-6 | anthropic | 2026-12-27 | created
"""

import json
import random
import re

import design_layouts as dl
import design_occasions as occasions
import qwen_engine

LONGEST = {'kicker': 60, 'title': 70, 'subtitle': 160, 'when': 90, 'where': 120, 'details': 420}
SEARCH_FALLBACK = 'nature'

PROMPT = """You are the copywriter and art director of a small print studio. A customer says what they need, \
and you prepare the words and the picture search for one design. Other people do the layout.

Write in the language of the customer's message.
- title: the largest words, 1 to 5 words. The real name of the event, book or shop if they gave one.
- kicker: the kind of thing it is, 1 to 4 words, for example "Book launch". May be empty.
- subtitle: at most one plain sentence with a fact that helps. May be empty.
- when, where: only what the customer wrote. Empty if they did not say it.
- details: other facts the customer wrote, such as names, prices, a phone number, one on each line. May be empty.

Never make up a name, date, hour, place, price, phone number or website. Leave the field empty instead.
Never add a prayer or a quotation from the Bible. Keep the names of saints, feasts and churches as the customer wrote them.
Write like a person: plain and concrete. No slogans such as "Discover the magic", no exclamation marks, no emojis.

search: 1 to 3 simple English words for the photo, a thing that can be seen, for example "old books" or "tulip".
kind: "photo" for photographs, "art" for paintings and old prints from museums, "space" for NASA pictures.

{choices}"""


def _table(table, position=None):
    return '\n'.join('  %s: %s' % (entry[0], entry[position] if position else entry[1]) for entry in table)


def rules():
    """The choices there are, for whatever AI fills in the design"""
    made = '\n'.join('  %s: %s' % (entry[1], ', '.join(entry[2])) for entry in occasions.OCCASIONS)
    return ('layout, choose the one that suits it:\n%s\nlayouts made for an occasion, use one of them for it:\n%s\n'
            'palette, the colors:\n%s\nlettering, the title:\n%s'
            % (_table(dl.LAYOUTS, 2), made, _table(dl.PALETTES), _table(dl.LETTERINGS)))


def _schema(layouts, ask_occasion=False):
    text = {'type': 'string'}
    properties = {name: dict(text, maxLength=LONGEST[name]) for name, _title, _hint in dl.FIELDS}
    properties.update({
        'search': dict(text, maxLength=40), 'kind': {'type': 'string', 'enum': ['photo', 'art', 'space']},
        'layout': {'type': 'string', 'enum': layouts},
        'palette': {'type': 'string', 'enum': [entry[0] for entry in dl.PALETTES]},
        'lettering': {'type': 'string', 'enum': [entry[0] for entry in dl.LETTERINGS]}})
    if ask_occasion:
        properties['occasion'] = {'type': 'string', 'enum': [entry[0] for entry in occasions.OCCASIONS] + ['other']}
    return {'type': 'object', 'properties': properties, 'required': list(properties), 'additionalProperties': False}


def _json(text):
    """The JSON object in an answer, also when the model wrote something around it"""
    start, end = text.find('{'), text.rfind('}')
    try:
        answer = json.loads(text[start:end + 1])
    except ValueError:
        answer = None
    if not isinstance(answer, dict):
        raise qwen_engine.LocalAiError('The model did not answer in the right form.')
    return answer


def check_words(answer, brief):
    """{field: text}. Without what the person never said, since it would end up on paper."""
    words = {}
    said = set(re.findall(r'\d+', brief))
    for name, _title, _hint in dl.FIELDS:
        value = answer.get(name)
        if isinstance(value, list):
            value = '\n'.join(map(str, value))
        value = re.sub(r'[ \t]+', ' ', str(value or '')).strip()
        value = re.sub(r'\n\s*\n+', '\n', value.replace('\r', ''))
        lines = []
        for line in value.split('\n'):
            line = line.strip(' -•*"“”„')
            # A number that is not in the request is an invented date, price or phone number
            if line and all(number in said for number in re.findall(r'\d+', line)):
                lines.append(line)
        value = ('\n' if name == 'details' else ' ').join(lines)
        if re.fullmatch(r'(empty|none|n/?a|null|unknown|tbd|to be announced|-+)\.?', value, re.I):
            value = ''
        if len(value) > LONGEST[name]:
            value = value[:LONGEST[name]].rsplit(' ', 1)[0]
        words[name] = value
    # An address or a website is copied, not written
    for name in ('when', 'where', 'details'):
        words[name] = '\n'.join(line for line in words[name].split('\n')
                                if not re.search(r'www\.|https?:|@|\.(com|ro|org|net|eu)\b', line, re.I)
                                or any(part.lower() in brief.lower() for part in re.findall(r'\S+\.\w+', line)))
    if not words['title']:
        words['title'] = _beginning(brief)
    # The same words twice look like a mistake
    seen = {words['title'].lower()}
    for name in ('kicker', 'subtitle', 'when', 'where'):
        if words[name].lower() in seen:
            words[name] = ''
        seen.add(words[name].lower())
    return words


def clean_design(answer, brief):
    """A design with only choices that exist"""
    def one(table, name):
        return dl.find(table, answer.get(name))[0]

    search = ' '.join(re.sub(r'[^\w\s-]', ' ', str(answer.get('search') or '')).split()[:4])
    return {'layout': one(dl.LAYOUTS, 'layout'), 'palette': one(dl.PALETTES, 'palette'),
            'lettering': one(dl.LETTERINGS, 'lettering'), 'words': check_words(answer, brief),
            'search': search or SEARCH_FALLBACK,
            'kind': answer.get('kind') if answer.get('kind') in ('photo', 'art', 'space') else 'photo'}


def plan(chat, brief, form, layout=None, own=0, avoid=(), looks=(), again=False,
         occasion=None):
    """A design for what the person wrote.

    chat:   Runner.chat
    layout: the one they chose, or None: "Surprise me"
    own:    how many pictures of their own they gave
    avoid:  layouts they have already seen
    occasion: the id in OCCASIONS that they chose, or None: it is read from brief, or the model says it
    looks:  data URLs of their pictures and references, for a model that can see
    """
    occasion = occasion or occasions.recognize(brief)
    ask = not occasion and not layout
    layouts = [layout] if layout else occasions.templates(occasion, own, avoid, brief) or _suitable(own, avoid)
    random.shuffle(layouts)
    choices = rules()
    if ask:
        choices += '\noccasion, what the design is for:\n%s\n  other: anything else' % _table(occasions.OCCASIONS)
    if layout:
        choices += '\nThe customer has already chosen the layout "%s".' % layout
    else:
        choices += '\nChoose the layout from: %s.' % ', '.join(layouts)
    request = 'The customer needs: %s\nTheir message:\n%s' % (dl.find(dl.FORMATS, form)[1], brief)
    if own:
        request += '\n\nThey gave %d picture(s) of their own, which will be used.' % own
    content = request
    if looks:
        content = [{'type': 'text', 'text': request + '\nThe pictures are attached.'}]
        content += [{'type': 'image_url', 'image_url': {'url': url}} for url in looks]
    messages = [{'role': 'system', 'content': PROMPT.replace('{choices}', choices)},
                {'role': 'user', 'content': content}]
    for attempt in range(2):
        reply = chat(messages, schema=_schema(layouts, ask), temperature=0.9 if again else 0.4)
        try:
            answer = _json(reply.get('content') or '')
            design = clean_design(answer, brief)
            break
        except qwen_engine.LocalAiError:
            if attempt:
                raise
    if design['layout'] not in layouts:
        design['layout'] = layouts[0]
    if ask:
        # The model says what it is for, and the templates made for that are better than what it chose itself
        occasion = answer.get('occasion')
        made = occasions.templates(occasion, own, avoid, brief) if isinstance(occasion, str) else []
        if made:
            design['layout'] = random.choice(made)
    suit(design, occasion, brief, colors=not again)
    design['format'] = form
    return design


def suit(design, occasion, brief, colors=True):
    """What was tried out for a template and an occasion, instead of what a small model guesses"""
    if design['layout'] in occasions.STYLES:
        palette, design['lettering'] = occasions.STYLES[design['layout']]
        if colors:
            design['palette'] = palette
    words, line = design['words'], occasions.first_line(occasion, brief)
    if line and not words.get('kicker') and line.lower() != words['title'].lower():
        words['kicker'] = line
    if design.get('search') in ('', SEARCH_FALLBACK):
        design['search'], design['kind'] = occasions.photo(occasion) or (design['search'], design.get('kind', 'photo'))


def _beginning(brief):
    """The first words, up to a comma, for a title"""
    return ' '.join(re.split(r'[,;:\n]|\. ', brief.strip())[0].split()[:6]).strip(' .')


def without_ai(brief, form, layout=None, own=0, occasion=None):
    """A design to start from when there is no AI: only what can be read from brief itself"""
    occasion = occasion or occasions.recognize(brief)
    quoted = re.search('[„“"«](.{2,60}?)[”“"»]', brief)      # most people put the name in quotation marks
    title = quoted.group(1) if quoted else _beginning(brief)
    layout = layout or random.choice(occasions.templates(occasion, own, brief=brief) or ['collage' if own > 2 else 'block'])
    design = {'format': form, 'layout': layout, 'palette': 'tomato', 'lettering': 'poster',
              'words': {'title': title}, 'search': ''}
    suit(design, occasion, brief)
    words = design['words']
    above = words.get('kicker', '')
    if above and title.casefold().startswith(above.casefold()):
        name = title[len(above):].strip()
        if name[:1].isupper():
            words['title'] = name               # "Hramul bisericii" above "Sfântul Nicolae"
        else:
            del words['kicker']
    return design


def _suitable(own, avoid):
    """Layouts for "Surprise me", in no fixed order, since a small model likes the first one"""
    names = [entry[0] for entry in dl.LAYOUTS if entry not in occasions.TEMPLATES]
    if own < 3:
        names.remove('collage')             # it needs pictures that belong together
    else:
        names = ['collage', 'full', 'gallery', 'block', 'card']
    left = [name for name in names if name not in avoid] or names
    random.shuffle(left)
    return left


def order_pictures(chat, brief, design, pictures):
    """pictures, with the one that suits the design best first. The model reads their titles."""
    if len(pictures) < 2:
        return pictures
    titles = '\n'.join('%d: %s%s' % (i, picture.get('title') or '?',
                                     {'wide': ' (wide)', 'tall': ' (tall)'}.get(picture.shape, ''))
                       for i, picture in enumerate(pictures))
    schema = {'type': 'object', 'properties': {'best': {'type': 'integer', 'minimum': 0, 'maximum': len(pictures) - 1}},
              'required': ['best'], 'additionalProperties': False}
    question = ('Which picture suits this design best? Answer with its number as JSON: {"best": number}.\n'
                'Prefer a clear subject over documents, maps, logos and signs.\n\n'
                'Design: %s\nTitle: %s\n\nPictures:\n%s' % (brief, design['words']['title'], titles))
    try:
        best = _json(chat([{'role': 'user', 'content': question}], schema=schema).get('content') or '').get('best')
    except qwen_engine.LocalAiError:
        return pictures
    if not isinstance(best, int) or not 0 <= best < len(pictures):
        return pictures
    return [pictures[best]] + pictures[:best] + pictures[best + 1:]
