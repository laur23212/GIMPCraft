# Draws many more templates: for videos, posts, stories, posters, cards, work and school.
# Run it like make-templates.py, with MAKE_TEMPLATES set to the path of this file. ONLY=a,b draws only these.
#
# Before, hundreds of templates that people made were looked at, to learn what makes them good: one
# large word that fills the page, two typefaces that disagree, a picture which goes over the letters, small lines
# of text as a quiet frame, a few signs around, and never more than four colors. None of them was copied, every
# drawing, text and layout here is our own.
"""exports: the files of the lists at the end of make-more-*.py
used_by: nobody, the results are committed
related: more-page.py, things.py, scenes.py, botanica.py, meson.build, ready_designs.py, app/widgets/gimpdesigns.c
agent:   claude-opus-5-6 | anthropic | 2026-12-30 | more templates | created
"""

import os

_folder = os.path.dirname(os.path.abspath(os.environ['MAKE_TEMPLATES']))
with open(os.path.join(_folder, 'more-page.py')) as _f:
    exec(_f.read())

DRAWN = []


def design(function):
    """The name of the function is the name of the file."""
    DRAWN.append((function.__name__.replace('_', '-'), function))
    return function


for _part in ('screens', 'prints', 'collages', 'photos', 'garden', 'papers', 'weddings', 'moments',
              'covers', 'office', 'tickets', 'bookmarks', 'online', 'home', 'effects', 'stitches', 'watercolor', 'diplomas', 'academic', 'conferences', 'seating', 'birthdays', 'products', 'babies', 'nursery', 'school', 'campus', 'feasts', 'trades', 'culture', 'feeds', 'desk', 'lessons', 'elements'):
    _path = os.path.join(_folder, 'make-more-%s.py' % _part)
    if os.path.exists(_path):
        with open(_path) as _f:
            exec(_f.read())

for _name, _make in DRAWN:
    if only(_name):
        _make()
        print('drawn', _name)
