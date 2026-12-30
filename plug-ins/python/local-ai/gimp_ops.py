#!/usr/bin/env python3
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

"""The operations the local AI may do on an image, and nothing else.

Each op_<name>(image, params) takes a dict and returns JSON-safe data. Adjustments are added as
layers, so they stay editable and follow the selection. Everything can be undone.

used_by: local-ai.py, slow_ops.py
related: slow_ops.py — what takes long. app/core/gimpimage-assistant.c — the tools of Easy Mode
rules:   A small model reads the descriptions: short, one tool for one wish, places from 0 to 1000 as it sees them.
agent:   claude-opus-5-6 | anthropic | 2026-12-30 | ask qwen | hair, clothes, background, faces, objects
"""

import gi
gi.require_version('Gimp', '3.0')
gi.require_version('Gegl', '0.4')
from gi.repository import Gimp
from gi.repository import Gegl


class OpError(Exception):
    """A message for the model, which can then correct itself."""


def number(params, name, low, high, default=None):
    value = params.get(name, default)
    if value is None:
        raise OpError('"%s" is required' % name)
    try:
        value = float(value)
    except (TypeError, ValueError):
        raise OpError('"%s" must be a number' % name)
    if not low <= value <= high:
        raise OpError('"%s" must be between %g and %g' % (name, low, high))
    return value


def choice(params, name, choices, default=None):
    value = params.get(name, default)
    if value not in choices:
        raise OpError('"%s" must be one of: %s' % (name, ', '.join(map(str, choices))))
    return value


def call(name, **arguments):
    """A procedure of GIMPCraft that is not in libgimp. Returns its first value."""
    procedure = Gimp.get_pdb().lookup_procedure(name)
    if not procedure:
        raise OpError('This version of GIMPCraft can not do this.')
    config = procedure.create_config()
    for key, value in arguments.items():
        config.set_property(key, value)
    result = procedure.run(config)
    if result.index(0) != Gimp.PDBStatusType.SUCCESS:
        raise OpError(Gimp.get_pdb().get_last_error() or 'It did not work.')
    return result.index(1) if result.length() > 1 else None


def box_of(image, params, required=True):
    """(x, y, width, height) in pixels, of a place from 0 to 1000"""
    if all(params.get(side) is None for side in BOX):
        if required:
            raise OpError('Give the box: left, top, right and bottom, from 0 to 1000')
        return None
    left, top, right, bottom = (number(params, side, 0, 1000) for side in BOX)
    if right <= left or bottom <= top:
        raise OpError('right must be more than left, and bottom more than top')
    width, height = image.get_width() / 1000, image.get_height() / 1000
    return (round(left * width), round(top * height), max(1, round((right - left) * width)),
            max(1, round((bottom - top) * height)))


def faces(image):
    """[(x, y, width, height)] from the left"""
    copy = image.duplicate()
    try:
        copy.undo_disable()
        numbers = [int(part) for part in (call('gimp-drawable-find-faces', drawable=copy.flatten()) or '').split()]
    finally:
        copy.delete()
    return [tuple(numbers[i:i + 4]) for i in range(0, len(numbers), 4)]


def _person(params):
    return round(number(params, 'person', 0, 50, 0))


def _layers(image):
    layers = image.get_selected_layers()
    if not layers:
        raise OpError('No layer is selected in the Layers dialog.')
    return layers


def _insert(image, layer, parent, position):
    """Keeps the selected layers: GIMP selects the new one, and the next change would go to it."""
    selected = image.get_selected_layers()
    image.insert_layer(layer, parent, position)
    image.set_selected_layers(selected)


def _adjust(image, kind, **settings):
    call('gimp-assistant-adjust', image=image, kind=kind, settings=';'.join(
        '%s=%.4f' % (name.replace('_', '-'), value) for name, value in settings.items() if value))


# ---- Operations -------------------------------------------------------------

def op_get_image_info(image, params):
    layers = [{'name': layer.get_name(), 'width': layer.get_width(), 'height': layer.get_height(),
               'visible': layer.get_visible(), 'opacity': round(layer.get_opacity())}
              for layer in image.get_layers()[:20]]
    selected = image.get_selected_layers()
    info = {'width': image.get_width(), 'height': image.get_height(), 'layers': layers,
            'selected_layers': [layer.get_name() for layer in selected]}
    _ok, not_empty, x1, y1, x2, y2 = Gimp.Selection.bounds(image)
    info['selection'] = {'x': x1, 'y': y1, 'width': x2 - x1, 'height': y2 - y1} if not_empty else None
    if len(selected) == 1 and not selected[0].is_group():
        means = {}
        channels = {'brightness': Gimp.HistogramChannel.VALUE}
        if selected[0].is_rgb():
            channels.update(red=Gimp.HistogramChannel.RED, green=Gimp.HistogramChannel.GREEN,
                            blue=Gimp.HistogramChannel.BLUE)
        # The histogram counts to 255 for 8-bit images and to 1 for all others.
        eight_bit = image.get_precision() in (Gimp.Precision.U8_NON_LINEAR, Gimp.Precision.U8_LINEAR,
                                              Gimp.Precision.U8_PERCEPTUAL)
        scale = 1 if eight_bit else 255
        for name, channel in channels.items():
            _ok, mean, deviation, *_rest = selected[0].histogram(channel, 0.0, 1.0)
            means[name] = round(mean * scale)
            if name == 'brightness':
                means['contrast'] = round(deviation * scale)
        info['average_0_to_255'] = means
    return info


def op_adjust_light(image, params):
    names = ('brightness', 'contrast', 'exposure', 'shadows', 'highlights')
    values = {name: number(params, name, -100, 100, 0) for name in names}
    if not any(values.values()):
        raise OpError('Give at least one of: %s' % ', '.join(names))
    _adjust(image, 'light', exposure=values['exposure'] / 50 + values['brightness'] / 70, contrast=values['contrast'] * 0.8,
            shadows=values['shadows'], highlights=values['highlights'])


def op_adjust_color(image, params):
    warmth = number(params, 'warmth', -100, 100, 0)
    saturation = number(params, 'saturation', -100, 100, 0)
    hue = number(params, 'hue', -180, 180, 0)
    if not (warmth or saturation or hue):
        raise OpError('Give at least one of: warmth, saturation, hue')
    if warmth or saturation:
        _adjust(image, 'light', temperature=warmth * 0.9, saturation=saturation)
    if hue:
        _adjust(image, 'hue', hue=hue)


def op_blur(image, params):
    radius = number(params, 'radius', 0.1, 500)
    _adjust(image, 'blur', std_dev_x=radius, std_dev_y=radius)


def op_sharpen(image, params):
    _adjust(image, 'sharpen', std_dev=max(0.8, min(4, min(image.get_width(), image.get_height()) / 1200)),
            scale=number(params, 'amount', 1, 100) / 40)


def op_reduce_noise(image, params):
    _adjust(image, 'grain', iterations=round(number(params, 'strength', 1, 100) / 12.5) or 1)


def op_vignette(image, params):
    _adjust(image, 'vignette', radius=2.0 - number(params, 'strength', 1, 100) / 100)


def op_crop(image, params):
    width, height = image.get_width(), image.get_height()
    x = round(number(params, 'x', 0, width - 1))
    y = round(number(params, 'y', 0, height - 1))
    image.crop(round(number(params, 'width', 1, width - x)),
               round(number(params, 'height', 1, height - y)), x, y)


def op_resize(image, params):
    """With only one side given, the other follows the proportions."""
    old_width, old_height = image.get_width(), image.get_height()
    if params.get('width') is None and params.get('height') is None:
        raise OpError('Give width, height or both')
    width = params.get('width') and number(params, 'width', 1, 30000)
    height = params.get('height') and number(params, 'height', 1, 30000)
    width = width or height * old_width / old_height
    height = height or width * old_height / old_width
    image.scale(max(1, round(width)), max(1, round(height)))


def op_rotate(image, params):
    image.rotate({90: Gimp.RotationType.DEGREES90, 180: Gimp.RotationType.DEGREES180,
                  270: Gimp.RotationType.DEGREES270}[choice(params, 'degrees', (90, 180, 270))])


def op_flip(image, params):
    image.flip({'horizontal': Gimp.OrientationType.HORIZONTAL, 'vertical': Gimp.OrientationType.VERTICAL}
               [choice(params, 'direction', ('horizontal', 'vertical'))])


def op_add_text(image, params):
    text = str(params.get('text') or '').strip()
    if not text:
        raise OpError('"text" is required')
    size = number(params, 'size', 4, 5000, max(12, image.get_height() // 12))
    color = Gegl.Color.new(str(params.get('color') or '#ffffff'))
    position = choice(params, 'position', POSITIONS, 'center')
    layer = Gimp.TextLayer.new(image, text, Gimp.context_get_font(), size, Gimp.Unit.pixel())
    _insert(image, layer, None, 0)
    layer.set_color(color)
    free_x, free_y = image.get_width() - layer.get_width(), image.get_height() - layer.get_height()
    margin = min(image.get_width(), image.get_height()) // 25
    x = margin if 'left' in position else free_x - margin if 'right' in position else free_x // 2
    y = margin if 'top' in position else free_y - margin if 'bottom' in position else free_y // 2
    layer.set_offsets(x, y)
    if free_x < 0:
        return {'warning': 'The text is wider than the image; use a smaller size.'}


def op_select(image, params):
    shape = choice(params, 'shape', ('all', 'none', 'invert', 'rectangle', 'ellipse'))
    if shape == 'all':
        Gimp.Selection.all(image)
    elif shape == 'none':
        Gimp.Selection.none(image)
    elif shape == 'invert':
        Gimp.Selection.invert(image)
    else:
        width, height = image.get_width(), image.get_height()
        select = image.select_rectangle if shape == 'rectangle' else image.select_ellipse
        select(Gimp.ChannelOps.REPLACE, number(params, 'x', 0, width), number(params, 'y', 0, height),
               number(params, 'width', 1, width), number(params, 'height', 1, height))


def op_select_thing(image, params):
    what = choice(params, 'what', ('subject', 'hair', 'clothes', 'object'))
    x, y, width, height = box_of(image, params) if what == 'object' else (0, 0, 0, 0)
    call('gimp-assistant-select', image=image, what=what, x=x, y=y, width=width, height=height, person=_person(params))


def op_edit_photo(image, params):
    job = choice(params, 'job', JOBS)
    if 'color' in job and not params.get('color'):
        raise OpError('"color" is required')
    color = Gegl.Color.new(str(params.get('color') or 'black'))     # libgimp can't send none
    message = call('gimp-assistant-do', image=image, job=job, color=color,
                   amount=number(params, 'strength', -200, 200, 100) / 100, person=_person(params))
    return {'ok': True, 'message': message}


def op_layer(image, params):
    action = choice(params, 'action', ('duplicate', 'show', 'hide', 'set_opacity'))
    name = params.get('name')
    layers = [image.get_layer_by_name(str(name))] if name else _layers(image)
    if layers == [None]:
        raise OpError('There is no layer called "%s"' % name)
    for layer in layers:
        if action == 'duplicate':
            _insert(image, layer.copy(), layer.get_parent(), image.get_item_position(layer))
        elif action == 'set_opacity':
            layer.set_opacity(number(params, 'opacity', 0, 100))
        else:
            layer.set_visible(action == 'show')


# ---- What the model is told -------------------------------------------------

POSITIONS = ('center', 'top', 'bottom', 'left', 'right',
             'top-left', 'top-right', 'bottom-left', 'bottom-right')


def tool(name, description, required=(), /, **properties):
    return {'type': 'function', 'function': {
        'name': name, 'description': description,
        'parameters': {'type': 'object', 'properties': properties, 'required': list(required)}}}


def _range(low, high, description=''):
    return {'type': 'number', 'minimum': low, 'maximum': high, 'description': description}


def enum(*values):
    return {'type': 'integer' if isinstance(values[0], int) else 'string', 'enum': list(values)}


BOX = {side: _range(0, 1000) for side in ('left', 'top', 'right', 'bottom')}
_PERSON = {'type': 'integer', 'description': 'counted from the left, 0 is everyone'}

# As in app/core/gimpimage-assistant.c. "color" in the name means that it needs one.
JOBS = ('hair-color', 'clothes-color', 'recolor', 'lip-color', 'smooth-skin', 'less-redness', 'less-shine',
        'less-dark-circles', 'brighter-eyes', 'whiter-teeth', 'remove-background', 'blur-background',
        'color-background', 'erase', 'erase-shadow', 'black-and-white', 'improve', 'improve-people', 'improve-landscape',
        'improve-food', 'improve-night', 'improve-old-photo', 'straighten', 'smile', 'sad', 'angry', 'surprised',
        'larger-eyes', 'face-width', 'nose-size', 'fuller-lips', 'sunglasses', 'glasses', 'santa-hat', 'party-hat',
        'cowboy-hat', 'top-hat', 'wizard-hat', 'crown', 'flower-crown', 'cat-ears', 'dog-ears', 'bunny-ears', 'reindeer',
        'pirate', 'mustache', 'beard', 'look-bright', 'look-pastel', 'look-golden', 'look-film', 'look-vintage',
        'look-moody', 'look-cinema', 'look-summer', 'look-autumn', 'look-winter', 'look-sepia', 'look-noir')

_PIXELS = {'type': 'number', 'description': 'pixels'}

TOOLS = [
    tool('get_image_info', 'Size, layers, selection and average brightness and colours of the image now.'),
    tool('edit_photo', 'Jobs for photos. Hair, clothes, faces and the background are found by themselves, nothing has to be '
          'selected before. Only "recolor", "erase" and "erase-shadow" change what is selected: use select_thing first. '
          'Jobs with "color" in the name need a color.', ['job'], job=enum(*JOBS),
          color={'type': 'string', 'description': '#rrggbb'},
          strength=_range(-200, 200, '100 is the usual, 50 is little, negative is the opposite'), person=_PERSON),
    tool('select_thing', 'Find and select the main subject, hair, clothes or an object. For an object, look at the picture '
          'and give the box around it: 0 is the left or top edge, 1000 the right or bottom edge.', ['what'],
          what=enum('subject', 'hair', 'clothes', 'object'), person=_PERSON, **BOX),
    tool('adjust_light', 'Change light. 0 is no change, 15 is slight, 30 is clear, 60 is strong.',
          brightness=_range(-100, 100), contrast=_range(-100, 100), exposure=_range(-100, 100),
          shadows=_range(-100, 100, 'positive opens dark areas'),
          highlights=_range(-100, 100, 'negative recovers bright areas')),
    tool('adjust_color', 'Change colour. 0 is no change, 15 is slight, 30 is clear, 60 is strong.',
          warmth=_range(-100, 100, 'positive is warmer (orange), negative is cooler (blue)'),
          saturation=_range(-100, 100, '-100 is black and white'), hue=_range(-180, 180, 'degrees')),
    tool('blur', 'Blur.', ['radius'], radius=_range(0.1, 500, 'pixels')),
    tool('sharpen', 'Sharpen. 25 is normal.', ['amount'], amount=_range(1, 100)),
    tool('reduce_noise', 'Remove grain.', ['strength'], strength=_range(1, 100)),
    tool('vignette', 'Darken the corners.', ['strength'], strength=_range(1, 100)),
    tool('crop', 'Crop the image. x and y are the top left corner.', ['x', 'y', 'width', 'height'],
          x=_PIXELS, y=_PIXELS, width=_PIXELS, height=_PIXELS),
    tool('resize', 'Scale the image. Give one side to keep the proportions.', width=_PIXELS, height=_PIXELS),
    tool('rotate', 'Rotate the image clockwise.', ['degrees'], degrees=enum(90, 180, 270)),
    tool('flip', 'Mirror the image.', ['direction'], direction=enum('horizontal', 'vertical')),
    tool('add_text', 'Add a text layer.', ['text'], text={'type': 'string'},
          size={'type': 'number', 'description': 'letter height in pixels'},
          color={'type': 'string', 'description': '#rrggbb'}, position=enum(*POSITIONS)),
    tool('select', 'Set the selection to a shape, or to none. Adjustments, blur and sharpen then change only that area.', ['shape'],
          shape=enum('all', 'none', 'invert', 'rectangle', 'ellipse'),
          x=_PIXELS, y=_PIXELS, width=_PIXELS, height=_PIXELS),
    tool('layer', 'Duplicate, show, hide or fade a layer. Without a name: the selected layers.', ['action'],
          action=enum('duplicate', 'show', 'hide', 'set_opacity'), name={'type': 'string'},
          opacity=_range(0, 100)),
]

OPS = {entry['function']['name']: globals()['op_' + entry['function']['name']] for entry in TOOLS}
READ_ONLY = {'get_image_info'}


def run(image, name, params):
    """Runs one operation. Returns (worked, JSON-safe result)."""
    if name not in OPS:
        return False, {'error': 'There is no tool called "%s"' % name}
    if not isinstance(params, dict):
        return False, {'error': 'The arguments must be a JSON object'}
    try:
        return True, OPS[name](image, params) or {'ok': True}
    except OpError as error:
        return False, {'error': str(error)}
    except Exception as error:                  # GIMP refused it: the model can try another way
        return False, {'error': '%s: %s' % (type(error).__name__, error)}
