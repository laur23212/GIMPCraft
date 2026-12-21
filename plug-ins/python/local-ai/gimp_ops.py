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
filters on the selected layers, so they stay editable in the Layers dialog and follow the
selection. Everything can be undone.
"""

import gi
gi.require_version('Gimp', '3.0')
gi.require_version('Gegl', '0.4')
from gi.repository import Gimp
from gi.repository import Gegl


class OpError(Exception):
    """A message for the model, which can then correct itself."""


def _number(params, name, low, high, default=None):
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


def _choice(params, name, choices, default=None):
    value = params.get(name, default)
    if value not in choices:
        raise OpError('"%s" must be one of: %s' % (name, ', '.join(map(str, choices))))
    return value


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


def _filter(image, operation, **settings):
    for layer in _layers(image):
        drawable_filter = Gimp.DrawableFilter.new(layer, operation, '')
        config = drawable_filter.get_config()
        for name, value in settings.items():
            config.set_property(name.replace('_', '-'), value)
        layer.append_filter(drawable_filter)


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
    values = {name: _number(params, name, -100, 100, 0) for name in names}
    if not any(values.values()):
        raise OpError('Give at least one of: %s' % ', '.join(names))
    if values['exposure']:
        _filter(image, 'gegl:exposure', exposure=values['exposure'] / 50)
    if values['brightness'] or values['contrast']:
        # Levels, because it can work on perceived brightness: "gimp:brightness-contrast" works on
        # linear light here, where a contrast of 40 already turns a normal photo black.
        contrast = values['contrast'] / 100
        _filter(image, 'gimp:levels', trc=Gimp.TRCType.PERCEPTUAL, gamma=2 ** (values['brightness'] / 60),
                low_input=max(0, contrast) * 0.3, high_input=1 - max(0, contrast) * 0.3,
                low_output=max(0, -contrast) * 0.4, high_output=1 - max(0, -contrast) * 0.4)
    if values['shadows'] or values['highlights']:
        _filter(image, 'gegl:shadows-highlights', shadows=values['shadows'],
                highlights=values['highlights'])


def op_adjust_color(image, params):
    warmth = _number(params, 'warmth', -100, 100, 0)
    saturation = _number(params, 'saturation', -100, 100, 0)
    hue = _number(params, 'hue', -180, 180, 0)
    if not (warmth or saturation or hue):
        raise OpError('Give at least one of: warmth, saturation, hue')
    if warmth:
        _filter(image, 'gegl:color-temperature', original_temperature=6500.0 - warmth * 25)
    if saturation or hue:
        _filter(image, 'gimp:hue-saturation', saturation=saturation / 100, hue=hue / 180)


def op_auto_levels(image, params):
    for layer in _layers(image):
        layer.levels_stretch()


def op_blur(image, params):
    radius = _number(params, 'radius', 0.1, 500)
    _filter(image, 'gegl:gaussian-blur', std_dev_x=radius, std_dev_y=radius)


def op_sharpen(image, params):
    _filter(image, 'gegl:unsharp-mask', std_dev=2.0, scale=_number(params, 'amount', 1, 100) / 50)


def op_reduce_noise(image, params):
    _filter(image, 'gegl:noise-reduction', iterations=round(_number(params, 'strength', 1, 100) / 12.5) or 1)


def op_vignette(image, params):
    _filter(image, 'gegl:vignette', radius=2.0 - _number(params, 'strength', 1, 100) / 100,
            color=Gegl.Color.new('black'))


def op_crop(image, params):
    width, height = image.get_width(), image.get_height()
    x = round(_number(params, 'x', 0, width - 1))
    y = round(_number(params, 'y', 0, height - 1))
    image.crop(round(_number(params, 'width', 1, width - x)),
               round(_number(params, 'height', 1, height - y)), x, y)


def op_resize(image, params):
    """With only one side given, the other follows the proportions."""
    old_width, old_height = image.get_width(), image.get_height()
    if params.get('width') is None and params.get('height') is None:
        raise OpError('Give width, height or both')
    width = params.get('width') and _number(params, 'width', 1, 30000)
    height = params.get('height') and _number(params, 'height', 1, 30000)
    width = width or height * old_width / old_height
    height = height or width * old_height / old_width
    image.scale(max(1, round(width)), max(1, round(height)))


def op_rotate(image, params):
    image.rotate({90: Gimp.RotationType.DEGREES90, 180: Gimp.RotationType.DEGREES180,
                  270: Gimp.RotationType.DEGREES270}[_choice(params, 'degrees', (90, 180, 270))])


def op_flip(image, params):
    image.flip({'horizontal': Gimp.OrientationType.HORIZONTAL, 'vertical': Gimp.OrientationType.VERTICAL}
               [_choice(params, 'direction', ('horizontal', 'vertical'))])


def op_add_text(image, params):
    text = str(params.get('text') or '').strip()
    if not text:
        raise OpError('"text" is required')
    size = _number(params, 'size', 4, 5000, max(12, image.get_height() // 12))
    color = Gegl.Color.new(str(params.get('color') or '#ffffff'))
    position = _choice(params, 'position', POSITIONS, 'center')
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
    shape = _choice(params, 'shape', ('all', 'none', 'invert', 'rectangle', 'ellipse'))
    if shape == 'all':
        Gimp.Selection.all(image)
    elif shape == 'none':
        Gimp.Selection.none(image)
    elif shape == 'invert':
        Gimp.Selection.invert(image)
    else:
        width, height = image.get_width(), image.get_height()
        select = image.select_rectangle if shape == 'rectangle' else image.select_ellipse
        select(Gimp.ChannelOps.REPLACE, _number(params, 'x', 0, width), _number(params, 'y', 0, height),
               _number(params, 'width', 1, width), _number(params, 'height', 1, height))


def op_layer(image, params):
    action = _choice(params, 'action', ('duplicate', 'show', 'hide', 'set_opacity'))
    name = params.get('name')
    layers = [image.get_layer_by_name(str(name))] if name else _layers(image)
    if layers == [None]:
        raise OpError('There is no layer called "%s"' % name)
    for layer in layers:
        if action == 'duplicate':
            _insert(image, layer.copy(), layer.get_parent(), image.get_item_position(layer))
        elif action == 'set_opacity':
            layer.set_opacity(_number(params, 'opacity', 0, 100))
        else:
            layer.set_visible(action == 'show')


# ---- What the model is told -------------------------------------------------

POSITIONS = ('center', 'top', 'bottom', 'left', 'right',
             'top-left', 'top-right', 'bottom-left', 'bottom-right')


def _tool(name, description, required=(), /, **properties):
    return {'type': 'function', 'function': {
        'name': name, 'description': description,
        'parameters': {'type': 'object', 'properties': properties, 'required': list(required)}}}


def _range(low, high, description=''):
    return {'type': 'number', 'minimum': low, 'maximum': high, 'description': description}


def _enum(*values):
    return {'type': 'integer' if isinstance(values[0], int) else 'string', 'enum': list(values)}


_PIXELS = {'type': 'number', 'description': 'pixels'}

TOOLS = [
    _tool('get_image_info', 'Size, layers, selection and average brightness and colours of the image now.'),
    _tool('adjust_light', 'Change light. 0 is no change, 15 is slight, 30 is clear, 60 is strong.',
          brightness=_range(-100, 100), contrast=_range(-100, 100), exposure=_range(-100, 100),
          shadows=_range(-100, 100, 'positive opens dark areas'),
          highlights=_range(-100, 100, 'negative recovers bright areas')),
    _tool('adjust_color', 'Change colour. 0 is no change, 15 is slight, 30 is clear, 60 is strong.',
          warmth=_range(-100, 100, 'positive is warmer (orange), negative is cooler (blue)'),
          saturation=_range(-100, 100, '-100 is black and white'), hue=_range(-180, 180, 'degrees')),
    _tool('auto_levels', 'Automatic levels: fixes a flat or tinted photo.'),
    _tool('blur', 'Blur.', ['radius'], radius=_range(0.1, 500, 'pixels')),
    _tool('sharpen', 'Sharpen. 25 is normal.', ['amount'], amount=_range(1, 100)),
    _tool('reduce_noise', 'Remove grain.', ['strength'], strength=_range(1, 100)),
    _tool('vignette', 'Darken the corners.', ['strength'], strength=_range(1, 100)),
    _tool('crop', 'Crop the image. x and y are the top left corner.', ['x', 'y', 'width', 'height'],
          x=_PIXELS, y=_PIXELS, width=_PIXELS, height=_PIXELS),
    _tool('resize', 'Scale the image. Give one side to keep the proportions.', width=_PIXELS, height=_PIXELS),
    _tool('rotate', 'Rotate the image clockwise.', ['degrees'], degrees=_enum(90, 180, 270)),
    _tool('flip', 'Mirror the image.', ['direction'], direction=_enum('horizontal', 'vertical')),
    _tool('add_text', 'Add a text layer.', ['text'], text={'type': 'string'},
          size={'type': 'number', 'description': 'letter height in pixels'},
          color={'type': 'string', 'description': '#rrggbb'}, position=_enum(*POSITIONS)),
    _tool('select', 'Set the selection. Adjustments, blur and sharpen then change only that area.', ['shape'],
          shape=_enum('all', 'none', 'invert', 'rectangle', 'ellipse'),
          x=_PIXELS, y=_PIXELS, width=_PIXELS, height=_PIXELS),
    _tool('layer', 'Duplicate, show, hide or fade a layer. Without a name: the selected layers.', ['action'],
          action=_enum('duplicate', 'show', 'hide', 'set_opacity'), name={'type': 'string'},
          opacity=_range(0, 100)),
]

OPS = {tool['function']['name']: globals()['op_' + tool['function']['name']] for tool in TOOLS}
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
