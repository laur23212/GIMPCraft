#!/usr/bin/env python3
"""generate-themes.py — Makes the calm color themes from the gray of GIMPCraft.

exports: none
used_by: by hand. Writes themes/{Graphite,Cherry,Gold,Midnight,Coffee,Contrast}
rules:   run it again after a color is added to themes/GIMPCraft/gimp-*.css
agent:   claude-opus-5-6 | anthropic | 2026-12-30 | themes for all layouts | created
"""

import pathlib
import re

THEMES = pathlib.Path (__file__).resolve ().parent.parent / 'themes'

NEUTRAL = (1.0, 1.0, 1.0)

# tint of gray and dark, tint of light, accent, both ends of the Studio header
LOOKS = {
  'Graphite': (NEUTRAL, NEUTRAL, (112, 112, 112), (74, 78, 84), (44, 46, 50)),
  'Cherry':   (NEUTRAL, NEUTRAL, (201, 42, 58), (176, 34, 60), (112, 20, 40)),
  'Gold':     (NEUTRAL, NEUTRAL, (150, 104, 12), (142, 98, 16), (74, 56, 30)),
  'Midnight': ((0.74, 0.90, 1.32), (0.95, 0.98, 1.05), (72, 104, 232),
               (44, 70, 160), (20, 28, 66)),
  'Coffee':   ((1.14, 0.98, 0.87), (1.05, 1.0, 0.93), (166, 98, 48),
               (150, 92, 52), (78, 50, 36)),
  'Contrast': (NEUTRAL, NEUTRAL, (0, 96, 220), (0, 0, 0), (0, 0, 0)),
}

# only what is not simply the gray of GIMPCraft
CONTRAST = {
  'dark': {
    'fg-color': 255, 'bg-color': 16, 'border-color': 130,
    'dimmed-fg-color': 232, 'disabled-fg-color': 150,
    'disabled-button-color': 150, 'hover-color': 58, 'widget-bg-color': 30,
    'selected-color': (0, 74, 170), 'extreme-bg-color': 0,
    'extreme-selected-color': (0, 74, 170), 'strong-border-color': 120,
    'stronger-border-color': 150, 'edge-border-color': 120,
    'scrollbar-slider-color': 190, 'scrollbar-trough-color': 30,
    'panel-tabs-color': 0, 'canvas-surround-color': 0,
    'tool-active-bg-color': 255, 'tool-active-fg-color': 0, 'field-bg-color': 0 },
  'light': {
    'fg-color': 0, 'bg-color': 255, 'border-color': 90, 'dimmed-fg-color': 30,
    'disabled-fg-color': 110, 'disabled-button-color': 110, 'hover-color': 214,
    'widget-bg-color': 244, 'selected-color': (170, 205, 255),
    'extreme-bg-color': 255, 'extreme-selected-color': (170, 205, 255),
    'strong-border-color': 100, 'stronger-border-color': 80,
    'edge-border-color': 100, 'scrollbar-slider-color': 80,
    'scrollbar-trough-color': 225, 'panel-tabs-color': 236,
    'canvas-surround-color': 200, 'tool-active-bg-color': 0,
    'tool-active-fg-color': 255, 'field-bg-color': 255 },
}
CONTRAST['gray'] = CONTRAST['dark'] | {
    'bg-color': 44, 'widget-bg-color': 58, 'hover-color': 84,
    'extreme-bg-color': 34, 'field-bg-color': 24, 'panel-tabs-color': 26,
    'canvas-surround-color': 20, 'scrollbar-trough-color': 50 }

WORDS = { 'light': 'Light', 'gray': 'Gray', 'dark': 'Dark' }


def mix (a, b, part):
  return tuple (x + (y - x) * part for x, y in zip (a, b))


def main ():
  for name, (tint, light_tint, accent, start, end) in LOOKS.items ():
    (THEMES / name).mkdir (exist_ok=True)

    for scheme in WORDS:
      base  = (THEMES / 'GIMPCraft' / f'gimp-{scheme}.css').read_text ()
      lines = [f'/* {WORDS[scheme]} variant, made by tools/generate-themes.py. */',
               '']

      for key, space, r, g, b, alpha in re.findall (
          r'@define-color (\S+)( +)rgba?\((\d+),(\d+),(\d+)(?:,([\d.]+))?\);', base):
        color = tuple (map (int, (r, g, b)))

        if key == 'accent-color':
          color = accent
        elif key == 'header-start-color':
          color = start
        elif key == 'header-end-color':
          color = end
        elif name == 'Contrast' and key in CONTRAST[scheme]:
          color = CONTRAST[scheme][key]
          if isinstance (color, int):
            color = (color,) * 3
        else:
          # letters only get a touch of the tint
          t = light_tint if scheme == 'light' else tint
          if 'fg-color' in key or key == 'tool-active-bg-color':
            t = mix (NEUTRAL, t, 0.2)
          color = tuple (x * y for x, y in zip (color, t))
          if 'selected' in key and name != 'Graphite':
            color = mix (color, accent, 0.28)

        color = ','.join (str (min (255, max (0, round (x)))) for x in color)
        color = f'rgba({color},{alpha})' if alpha else f'rgb({color})'
        lines.append (f'@define-color {key}{space}{color};')

      common = 'common-light.css' if scheme == 'light' else 'common-dark.css'
      lines += ['', f'@import url("../Default/{common}");',
                '@import url("../GIMPCraft/common.css");', '']
      (THEMES / name / f'gimp-{scheme}.css').write_text ('\n'.join (lines))


if __name__ == '__main__':
  main ()
