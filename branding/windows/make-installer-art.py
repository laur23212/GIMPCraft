#!/usr/bin/env python3
"""The pictures of the Windows installer: the brush that paints while files are copied, and Wilber who jumps out.

exports: none, it writes installer/paint-000.png ... and installer/end-000.png ...
used_by: people, by hand. The result is in the repository, so that a build needs no cairo
rules:   app/gimp-updater-install.py draws everything, so that installing looks like updating.
         gimp-setup.iss knows how many pictures there are and how they follow each other: PAINT, END, LOOP, BLINK.
agent:   claude-opus-5-6 | anthropic | 2026-12-29 | created
"""

import importlib.util
import os
import sys

import cairo
from PIL import Image

sys.dont_write_bytecode = True
HERE = os.path.dirname(os.path.abspath(__file__))
SCALE = 1.6
RATE = 15                       # pictures in a second, at the end
END, LOOP, BLINK = 48, 14, 4    # until he is there, one turn of the selection, and the same with the eyes closing

spec = importlib.util.spec_from_file_location('updater', os.path.join(HERE, '..', '..', 'app', 'gimp-updater-install.py'))
updater = importlib.util.module_from_spec(spec)
spec.loader.exec_module(updater)


class Clock:
    now = 0.0

    def monotonic(self):
        return self.now


def draw(window, clock, shown, t=None, now=0.0):
    """t: seconds since it is done"""
    window.shown, window.done = shown, None if t is None else 100.0
    clock.now = now if t is None else 100.0 + t
    width, height = updater.WIDTH + updater.RULER_LEFT, updater.HEIGHT + updater.RULER_TOP
    surface = cairo.ImageSurface(cairo.FORMAT_RGB24, round(width * SCALE), round(height * SCALE))
    cr = cairo.Context(surface)
    cr.scale(surface.get_width() / width, surface.get_height() / height)
    window.draw_canvas(None, cr)
    surface.flush()
    return Image.frombuffer('RGB', (surface.get_width(), surface.get_height()), bytes(surface.get_data()), 'raw', 'BGRX',
                            surface.get_stride(), 1)


def main():
    folder = os.path.join(HERE, 'installer')
    os.makedirs(folder, exist_ok=True)
    clock = Clock()
    updater.time = clock
    window = updater.Window.__new__(updater.Window)
    window.cairo, window.start = cairo, 0.0
    window.make_strokes()
    pictures = [('paint-%03d' % i, draw(window, clock, i / 100, now=i * 0.17)) for i in range(101)]
    pictures += [('end-%03d' % i, draw(window, clock, 1.0, i / RATE)) for i in range(END)]
    turn = 2 * 7.7 / 17                                             # seconds, see draw_ants()
    start = END / RATE
    still = 3.0 + 0.24 + 0.1                                        # when his eyes are open
    for i in range(LOOP + BLINK):
        t = start + (i % LOOP) * turn / LOOP
        saved = window.draw_wilber
        when = still if i < LOOP else 3.0 + (i - LOOP + 0.5) * 0.24 / BLINK
        window.draw_wilber = lambda cr, _t: saved(cr, when)
        pictures.append(('end-%03d' % (END + i), draw(window, clock, 1.0, t)))
        window.draw_wilber = saved
    # one palette for all, else the colors flicker
    sample = Image.new('RGB', (pictures[0][1].width, pictures[0][1].height * 4))
    for row, index in enumerate((0, 60, 121, 100 + END)):
        sample.paste(pictures[index][1], (0, row * pictures[0][1].height))
    palette = sample.quantize(256, Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE)
    for name, picture in pictures:
        picture.quantize(palette=palette, dither=Image.Dither.NONE).save(os.path.join(folder, name + '.png'), optimize=True)


if __name__ == '__main__':
    main()
