# What is drawn and not painted, as elements of the panel. make-more-templates.py reads this file, it does not run alone.
"""exports: the functions marked with @design. Each writes SVG files into the folder PHOTOS/drawn
used_by: make-more-templates.py, with ONLY=drawn-elements
related: make-elements.py makes the pictures of them
agent:   claude-opus-5-6 | anthropic | 2027-01-01 | elements | created
"""


def _drawn(name, w, h, draw, seed=5):
    a = Art(w, h, seed, 0)
    draw(a)
    folder = os.path.join(os.environ['PHOTOS'], 'drawn')
    os.makedirs(folder, exist_ok=True)
    with open(os.path.join(folder, name + '.svg'), 'w') as f:
        f.write(a.svg())


@design
def drawn_elements():
    w, h = MARK
    _drawn('aida-cloth', w, h, lambda a: cloth(a, w, h), 4)
    for name, (red, black, rows), shift in (('stitch-chain', chain(), 0), ('stitch-butterflies', butterflies(), 0), ('stitch-vine', vine(), .5), ('stitch-hearts', hearts_folk(), 0)):
        _drawn(name, w, h, lambda a: (crosses(a, red, THREAD_RED, w, 90, shift), crosses(a, black, THREAD_BLACK, w, 90, shift)))
    red, black = folk_band(12)
    _drawn('stitch-band', w, 480, lambda a: (crosses(a, red, THREAD_RED, w, 20), crosses(a, black, THREAD_BLACK, w, 20)))
    for key, pattern, _ in HEARTS:
        def one(a):
            clipped(a, heart_shape(300, 330, 260), lambda: pattern(a, 300, 330, 260))
            a.path(heart_shape(300, 330, 260), 'none', '#3a2f2c', 3, .5)
        _drawn('heart-' + key, 600, 680, one)
    gold = '#b99a3f'
    _drawn('gold-arch', 1000, 1600, lambda a: a.path(arch(12, 12, 976, 1576), 'none', gold, 12))
    _drawn('church-outline', 400, 480, lambda a: church_icon(a, 200, 300, 160, '#3a3434', 12))
    _drawn('glasses-outline', 400, 480, lambda a: glasses_icon(a, 200, 250, 150, '#3a3434', 12))
    _drawn('heart-with-rays', 420, 200, lambda a: (a.path(heart_path(210, 100, 62), 'none', '#e0606c', 12), [stroke(a, [(210 + s * u, 100 + v), (210 + s * (u + 56), 100 + v * 1.9)], '#e0606c', 11) for s in (-1, 1) for v, u in ((-44, 100), (0, 116), (40, 96))]))
    _drawn('heart-line', 800, 140, lambda a: (a.path(heart_path(400, 64, 52), 'none', '#c98a2e', 9), [stroke(a, [(400 + s * 86, 66), (400 + s * 210, 40), (400 + s * 330, 78), (400 + s * 380, 48)], '#c98a2e', 8) for s in (-1, 1)]))

    def leaves(a):
        for s in (-1, 1):
            stroke(a, [(400 + s * 70, 80), (400 + s * 380, 80)], gold, 7)
            a.leaf(400 + s * 12, 92, -90 + s * 52, 70, gold, .44, 0, half=False)
        a.leaf(400, 96, -90, 80, gold, .5, 0, half=False)
    _drawn('gold-line', 800, 120, leaves)
