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


"""Arranges a design that is open again, with one more speaker or one day less.

exports: Design, FIELDS_OF, person, part
used_by: design_extras.py, easy_edit.py, templates.py
rules:   design_builder.build() leaves notes on the image and its layers. What people have changed since then is read from
         the layers: words, colors, letters and pictures stay. Only places come from the layout again.
         Layers without a note were added by hand, they are not touched.
         Everything is one step for Undo.
agent:   claude-opus-5-6 | anthropic | 2026-12-29 | created
"""

import gi
gi.require_version('Gimp', '3.0')
from gi.repository import Gimp, GLib

import design_builder
import design_extras
import design_layouts as dl
import easy_edit

def _(message): return GLib.dgettext(None, message)

FIELDS_OF = {'Kicker': 'kicker', 'Title': 'title', 'Subtitle': 'subtitle', 'When': 'when', 'Where': 'where',
             'Details': 'details', 'Picture credit': 'credit'}
PEOPLE, PLAN = ('Name', 'Role'), ('Day', 'Place', 'Programme')


def person():
    return [_("Speaker name"), _("Subject, university")]


def part(number):
    return [_("Day %d") % (number + 1), _("Room or address"), _("10:00 Opening\n11:00 First talk\n13:00 Lunch")]


def _most(values):
    return max(values, key=values.count)


class _Map:
    """What became of the colors or the letters of the template"""

    def __init__(self):
        self.by_name, self.everywhere = {}, {}

    def add(self, name, first, now):
        if first:
            self.by_name.setdefault((name, first), []).append(now)
            self.everywhere.setdefault(first, []).append(now)

    def get(self, name, first):
        return _most(self.by_name.get((name, first)) or self.everywhere.get(first) or [first])


class Design:
    """What is known about an open design. Use Design.of(image), it is None for other images."""

    @classmethod
    def of(cls, image):
        note = easy_edit._note(image, design_builder.DESIGN)
        return cls(image, note) if note and dl.find(dl.LAYOUTS, note.get('layout'))[0] == note.get('layout') else None

    def __init__(self, image, note):
        self.image, self.note = image, note
        self.fewest, self.most, self.first, self.most_parts = dl.holds(note['layout'])
        self.count = note['pictures']
        self._read()

    def _read(self):
        said = {name: [] for name in list(FIELDS_OF) + list(PEOPLE + PLAN)}
        self.colors, self.letters = _Map(), _Map()
        for layer in easy_edit._all(self.image.get_layers()):
            if layer.is_text_layer():
                note = easy_edit._note(layer, design_builder.TEXT)
                if note and note.get('name') in said:
                    said[note['name']].append((note.get('person'), layer.get_offsets()[2], easy_edit.written(layer)))
                    self.colors.add(note['name'], note.get('color'), easy_edit._hex(layer.get_color()))
                    self.letters.add(note['name'], note.get('font'), layer.get_font().get_name())
            elif layer.is_vector_layer():
                note = easy_edit._note(layer, design_builder.COLOR)
                if note:
                    self.colors.add(note['name'], note['first'], easy_edit._hex(layer.get_fill_color()))
        self.frames = {}
        for frame in easy_edit.frames(self.image):
            note = easy_edit._note(frame, design_builder.PLACE)
            if note:
                self.frames[note['number']] = frame
                for first, name in zip(note.get('tint') or (), ('shadows', 'highlights')):
                    effect = next((one for one in frame.get_filters() if one.get_operation_name() == easy_edit.TINT), None)
                    if effect:
                        self.colors.add('One color', first, easy_edit._hex(effect.get_config().get_property(name)))
        # A text that is not there was deleted, unless the template draws it in another way
        kept, drawn = self.note.get('words') or {}, self.note.get('drawn') or []
        self.words = {}
        for name, field in FIELDS_OF.items():
            lines = [text for _number, _y, text in sorted(said[name], key=lambda line: line[1]) if text.strip()]
            self.words[field] = ('\n' if name == 'Details' else ' ').join(lines) if name in drawn else kept.get(field) or ''
        people = self.count - self.first if self.first is not None else 0
        self.people = self._lines(said, PEOPLE, people)
        self.plan = self._lines(said, PLAN, len(kept.get('plan') or ()))

    @staticmethod
    def _lines(said, names, count):
        found = {name: {number: text for number, _y, text in said[name]} for name in names}
        return [[found[name].get(number, '') for name in names] for number in range(count)]

    # ---- More and less -------------------------------------------------------

    @property
    def missing(self):
        """The fields that say nothing now, but have a place in this template"""
        items = self._items(dict(self._words(), **{field: 'x' for field in FIELDS_OF.values()}))
        there = {FIELDS_OF.get(item['name']) for item in items if item['type'] == 'text'}
        return [field[0] for field in dl.FIELDS if field[0] in there and not self.words[field[0]].strip()]

    @property
    def more_pictures(self):
        return self.count < self.most

    @property
    def less_pictures(self):
        return self.count > max(self.fewest, (self.first or 0))

    @property
    def more_parts(self):
        return len(self.plan) < self.most_parts

    def add_picture(self):
        """Another person, or just a picture where the template has no names"""
        if self.first is not None:
            self.people.append(person())
        self.arrange(self.count + 1, {number: number for number in range(self.count)})

    def remove_picture(self, number):
        if self.first is not None:
            del self.people[number - self.first]
        left = [old for old in range(self.count) if old != number]
        self.arrange(self.count - 1, dict(enumerate(left)))

    def add_part(self):
        self.plan.append(part(len(self.plan)))
        self.arrange()

    def remove_part(self, number):
        del self.plan[number]
        self.arrange()

    def add_field(self, field, text):
        self.words[field] = text
        self.arrange()

    def swap(self, one, other):
        """Two people, or two pictures, change places"""
        if self.first is not None:
            a, b = one - self.first, other - self.first
            self.people[a], self.people[b] = self.people[b], self.people[a]
        places = {number: number for number in range(self.count)}
        places[one], places[other] = other, one
        self.arrange(places=places)

    # ---- The page ------------------------------------------------------------

    def _words(self, code=False):
        return dict(self.words, people=self.people, plan=self.plan, code=code)

    @property
    def can_place_code(self):
        return any(item['type'] == 'space' for item in self._items(self._words(True)))

    def _items(self, words, count=None):
        return dl.arrange(self.note['layout'], self.image.get_width(), self.image.get_height(), words,
                          self.count if count is None else count, self.note['palette'],
                          dl.find(dl.LETTERINGS, self.note['lettering']), design_builder.measure)

    def _own_look(self, items):
        """Colors and letters as they are now"""
        for item in items:
            if 'color' in item:
                item['first'], item['color'] = item['color'], self.colors.get(item['name'], item['color'])
            if item['type'] == 'tint':
                item['first_dark'], item['first_light'] = item['dark'], item['light']
                item['dark'], item['light'] = (self.colors.get('One color', item[name]) for name in ('dark', 'light'))
            if item['type'] == 'text':
                item['first_font'], item['font'] = item['font'], self.letters.get(item['name'], item['font'])
        return items

    def arrange(self, count=None, places=None, code=False):
        """places: {number of a picture: the number that it had}
        code: a QR code comes now. Returns the place for it, if the layout has one."""
        image, count = self.image, self.count if count is None else count
        places = {number: number for number in range(count)} if places is None else places
        words = self._words(code or bool(design_extras.codes(image)))
        items = self._own_look(self._items(words, count))
        with easy_edit._Step(image):
            Gimp.context_push()
            Gimp.context_set_defaults()
            Gimp.Selection.none(image)
            image.freeze_layers()
            try:
                self._build(items, places)
            finally:
                image.thaw_layers()
                Gimp.context_pop()
            self.count = count
            self.note.update(pictures=count, words=words,
                             drawn=sorted(set(self.note.get('drawn') or ()) | {item['name'] for item in items if item['type'] == 'text'}))
            design_builder.write_note(image, design_builder.DESIGN, self.note)
            space = next((item for item in items if item['type'] == 'space'), None)
            design_extras.make_room(image, space)
        self._read()
        return space

    def _build(self, items, places):
        image, pictures = self.image, {}
        for new, old in places.items():
            picture = easy_edit.Picture(self.frames[old]) if old in self.frames else None
            if picture and picture.layer:
                pictures[new] = picture.layer.copy(), picture.layer.get_name(), picture.place()
        whole = [layer for layer in image.get_layers() if layer.get_parasite(design_builder.BACKGROUND)]
        built, above, below = [], [], []
        for layer in image.get_layers():                    # from the top
            if layer.get_parasite(design_builder.BUILT) and layer not in whole:
                built.append(layer)
            elif layer not in whole:
                (below if built else above).append(layer)
        # Between the layers of the design is still above most of it
        last = max((image.get_item_position(layer) for layer in built), default=0)
        above += [layer for layer in below if image.get_item_position(layer) < last]
        for layer in built:
            image.remove_layer(layer)
        if whole:                                           # somebody chose a background, or the template has one
            items = [item for number, item in enumerate(items) if item['type'] != 'background' and not (
                number == 0 and item['type'] == 'rect' and item['name'] == 'Background')]
        builder = design_builder.Builder(image.get_width(), image.get_height(), [], image=image)
        builder.draw(items)
        for layer in reversed(above):
            image.reorder_item(layer, None, 0)
        for frame in easy_edit.frames(image):
            note = easy_edit._note(frame, design_builder.PLACE)
            if note and note['number'] in pictures:
                layer, name, place = pictures[note['number']]
                picture = easy_edit.Picture(frame)
                try:
                    picture.adopt(layer, *place)
                    picture.layer.set_name(name)
                finally:
                    picture.close()
        image.set_selected_layers(image.get_layers()[-1:])      # the background, it shows no handles over the new page
