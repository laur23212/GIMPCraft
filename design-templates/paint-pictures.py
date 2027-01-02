#!/usr/bin/env python3
# Paints the watercolor pictures of the templates, and the painted stickers of the panel "Elements".
"""exports: nothing, it is a program:   python3 paint-pictures.py FOLDER [name ...]      without names: all
used_by: whoever changes a picture. make-more-watercolor.py places them, with PHOTOS set to FOLDER
related: watercolor.py, flora.py, props.py, fauna.py, honors.py, scholar.py, cradle.py, goods.py, classroom.py, farmyard.py. make-stickers.py makes the stickers from them
rules:   every thing is a picture of its own, so that people can move it, change it and use it somewhere else
agent:   claude-opus-5-6 | anthropic | 2027-01-01 | watercolor templates | created
"""

import math
import os
import re
import sys
import zlib
from concurrent.futures import ProcessPoolExecutor

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from botanica import dark, light, mix, polar
from watercolor import Paint, blob, petal, ring, spline
from flora import *
from flora import _along
from props import *
from fauna import *
import classroom
import cradle
import farmyard
import goods
import honors
import scholar

PICTURES = {}


def picture(w, h, trim=True):
    def keep(function):
        PICTURES[function.__name__.replace('_', '-')] = (w, h, trim, function)
        return function
    return keep


def make(name, w, h, trim=True):
    """The same, for pictures of which there are several: make('x', 1, 1)(lambda a: ...)"""
    def keep(function):
        PICTURES[name] = (w, h, trim, function)
    return keep


GREEN, SAGE, OLIVE, DEEP = '#7f9f72', '#a9bda4', '#9aa468', '#4f7560'


# ---- washes: paint that runs in from the edges of a page ----

def border_wash(a, color, reach=.13, second=None, around=False):
    """Like in the corners of a school card: wet paint at the top and at the sides. around: at all four sides"""
    w, h = a.w, a.h
    second = second or mix(color, '#ffffff', .4)
    for tone, k, soft, o in ((second, 1.5, 26, .5), (color, 1.0, 7, .55), (color, .6, 16, .6)):
        for n in range(26):
            side = n % 4
            t = a.r.random()
            r = w * reach * k * a.r.uniform(.7, 1.3)
            down = 1 if around else .5
            x, y = ((t * w, 0), (0, t * h * down), (w, t * h * down), (t * w, h if around else a.r.choice((0, h))))[side]
            a.cloudlet(blob(a.r, x, y, r * 1.4, r, .2, 9), tone, soft, o * .4, .5)


for _name, _c in (('rose', '#f3a6ab'), ('yellow', '#f7d873'), ('blue', '#9fcdf0'), ('lilac', '#c3aee6'), ('mint', '#a6d9c4'), ('peach', '#f8c19c'), ('sand', '#e2cba4'), ('teal', '#8fcbd0')):
    make('wash-' + _name, 600, 1800, False)(lambda a, c=_c: border_wash(a, c))
    # in the shape of a page, as an element
    make('page-' + _name, 1000, 1400, False)(lambda a, c=_c: border_wash(a, c, around=True))


def paper_wash(a, colors, n=16, size=.34, o=.3, edges=True):
    """Large pale clouds of color on a card"""
    for i in range(n):
        x, y = a.r.random() * a.w, a.r.random() * a.h
        if edges and .22 < x / a.w < .78 and .16 < y / a.h < .84:
            continue
        a.cloudlet(blob(a.r, x, y, a.w * size * a.r.uniform(.5, 1), a.w * size * a.r.uniform(.35, .8), .22, 9), colors[i % len(colors)], a.w * .03, o, .6)


for _name, _colors in (('cream', ('#f0e2c6', '#f4ead6', '#eadbc0')), ('pink', ('#fbd9dc', '#fbe6e4', '#f8cfd4')), ('sage', ('#dfe7da', '#e9efe5', '#d3ded0')),
                       ('beige', ('#f0dcc6', '#f6e8d9', '#e8cfb4')), ('ice', ('#d7e6f0', '#e6eff5', '#c9dcea')), ('rust', ('#f4dccb', '#f7e8da', '#efcfb8')), ('blush', ('#fde4d6', '#fdf0e4', '#fbd8cf'))):
    make('paper-' + _name, 1000, 1400, False)(lambda a, c=_colors: paper_wash(a, c, 34, .4, .42))


# ---- books and cups ----

make('books-rose', 560, 300)(lambda a: books(a, 275, 290, 500, ['#3f78b8', '#f0b23c', '#35a08a', '#e86f80'], 54))
make('books-green', 560, 300)(lambda a: books(a, 275, 290, 490, ['#6a58a8', '#4b8fc4', '#5fa464', '#f0a63a'], 54))
make('books-purple', 560, 300)(lambda a: books(a, 275, 290, 480, ['#3f8fc0', '#7a62b4', '#a884cc', '#d873a4'], 54))
make('books-navy', 560, 260)(lambda a: books(a, 275, 250, 500, ['#8a5a3c', '#3f6f8f', '#2f4a6c'], 58))
make('books-autumn', 560, 300)(lambda a: books(a, 275, 290, 480, ['#7a4a30', '#c9803a', '#7f8f4a', '#b5483a'], 54))
make('cup-of-pencils', 300, 360)(lambda a: pencil_cup(a, 125, 350, 176, 180))
make('pencils-in-mesh', 260, 380)(lambda a: mesh_cup(a, 130, 370, 176, 190))
make('globe', 330, 420)(lambda a: globe(a, 150, 410, 126))
make('open-book', 560, 260)(lambda a: open_book(a, 280, 240, 500))
make('apple', 220, 260)(lambda a: apple(a, 110, 150, 92))
make('pencil', 420, 90)(lambda a: pencil(a, 210, 45, 390, 40, turn=3))
make('round-glasses', 330, 150)(lambda a: glasses(a, 165, 80, 108, turn=-6))
make('smiling-sun', 300, 300)(lambda a: smiling_sun(a, 150, 150, 92))
make('paper-plane', 420, 200)(lambda a: paper_plane(a, 330, 90, 74))
make('mug-heart', 300, 360)(lambda a: (steam(a, 125, 180, 96, '#c9b2dc', True), mug(a, 125, 345, 176, 160, saucer=False)))
make('mug-moustache', 300, 360)(lambda a: (steam(a, 125, 170, 110, '#b9b0a8'), mug(a, 125, 345, 180, 168, '#3f6f8f', sign='#fff3df', kind='moustache')))


@picture(520, 360)
def two_mugs(a):
    steam(a, 170, 160, 96, '#e8a0a4', True)
    steam(a, 350, 160, 96, '#e8a0a4', True)
    mug(a, 160, 345, 170, 160, '#f3b0a6', kind='smile', drink='#8a5a3c')
    b = Paint(300, 360, 5)
    mug(b, 110, 345, 170, 160, '#8fcabc', kind='smile', drink='#8a5a3c')
    b.rgb, b.a = b.rgb[:, ::-1].copy(), b.a[:, ::-1].copy()
    a.over(b, 190, 0)


@picture(420, 420)
def daisies_bunch(a):
    for d, l in ((-120, 130), (-60, 120), (-160, 120), (-24, 110), (150, 90), (30, 90), (-90, 140), (100, 80)):
        inked_leaf(a, 210, 220, d, l, '#7fae62', .36)
    for x, y, s in ((290, 130, 46), (120, 150, 62), (220, 90, 40), (300, 250, 54), (190, 250, 78)):
        daisy(a, x, y, s)


@picture(330, 640)
def lavender_bunch(a):
    for i in range(7):
        x = 165 + (i - 3) * 20
        top = 165 + (i - 3) * 46
        lavender(a, [(x * .3 + 115, 630), (x, 420), (top, 60 + abs(i - 3) * 46)], '#a08cd0', 17, 15, '#7f9f6c')
    for k in (-1, 1):
        for y in (520, 430, 560):
            leaf(a, 165 + k * 10, y, -90 + k * 38, 120, '#8fae7c', .18)


@picture(480, 620)
def jug_of_tulips(a):
    for x, y, t, d in ((120, 190, '#f08a94', -108), (240, 120, '#f6c24f', -90), (360, 190, '#e8707f', -72), (180, 210, '#f7a873', -98), (305, 220, '#f4b6c0', -80)):
        a.line([(240, 420), ((240 + x) / 2 + (x - 240) * .2, 330), (x, y)], 9, '#8fae5f', 1, False)
        tulip(a, x, y + 4, 54, t, d)
    for d, l in ((-140, 190), (-40, 190), (-115, 170), (-66, 180)):
        leaf(a, 240, 410, d, l, '#86ad68', .26, .1)
    hp = spline([(330, 420), (430, 410), (430, 540), (338, 560)], False)
    a.line(hp, 30, INK, .9, False, False)
    a.line(hp, 23, '#cfe3ee', 1, False, False)
    p = spline([(150, 370), (240, 380), (330, 370), (318, 430), (352, 520), (320, 605), (240, 612), (160, 605), (128, 520), (162, 430)])
    form(a, p, '#cfe3ee', w=2.6, shade='#7f9fbf', volume=.8)
    for y in (470, 560):
        a.line([(136, y), (240, y + 12), (344, y)], 5, '#6f93c0', .8, False, inside=p)
    heart(a, 240, 515, 30, '#e8707f', None)


@picture(460, 400)
def yarn(a):
    for x, y, s, c in ((140, 240, 100, '#e58a9a'), (310, 265, 84, '#8fb8c9'), (225, 130, 78, '#f0c46a')):
        p = ring(x, y, s)
        form(a, p, c, volume=.9)
        for k in range(9):
            o = (k - 4) * s * .2
            t = 35 if k % 2 else -50
            q = [(x + (u * math.cos(math.radians(t)) - v * math.sin(math.radians(t))), y + (u * math.sin(math.radians(t)) + v * math.cos(math.radians(t)))) for u, v in ((-s, o - s * .1), (0, o + s * .22), (s, o - s * .1))]
            a.line(q, 3, dark(c, .32), .6, False, inside=p)
            a.line([(u + 3, v + 5) for u, v in q], 3, light(c, .55), .6, False, inside=p)
    for x0, y0, x1, y1 in ((60, 30, 250, 290), (400, 40, 200, 300)):
        a.line([(x0, y0), (x1, y1)], 12, INK, .9, False, False)
        a.line([(x0, y0), (x1, y1)], 8, '#d9b07a', 1, False, False)
        form(a, ring(x0, y0, 13), '#c0603f')
    a.line([(380, 320), (420, 370), (330, 385), (250, 360), (160, 384), (70, 368)], 5, '#6f98aa', .95, False)


@picture(260, 260)
def football(a):
    p = ring(130, 130, 112)
    form(a, p, '#fdfbf6', w=3, volume=.9, shade='#9aa3b0')
    def penta(x, y, s, d):
        return [polar(x, y, d + k * 72, s) for k in range(5)]
    a.wash(penta(130, 130, 38, -90), '#3a3f4a', volume=.4)
    for k in range(5):
        d = -90 + k * 72
        q = polar(130, 130, d, 98)
        a.wash(penta(*q, 36, d + 180), '#3a3f4a', volume=.4, inside=p)
        a.line([polar(130, 130, d, 38), polar(130, 130, d, 66)], 3, '#3a3f4a', .9, False)
        for s in (-1, 1):
            a.line([polar(*q, d + 180 + s * 72, 34), polar(130, 130, d + s * 36, 84)], 3, '#3a3f4a', .9, False, inside=p)
    a.outline(p, 3, INK, .9)


@picture(560, 560)
def two_teddies(a):
    teddy_sitting(a, 170, 540, 158, '#dcb483', '#e58a9a')
    teddy_sitting(a, 390, 540, 158, '#c99468', '#8fb8a4')
    heart(a, 282, 70, 34, '#e8707f', None)


@picture(560, 700)
def bouquet(a):
    for x, y in ((60, 250), (500, 240), (170, 90), (400, 80), (280, 40), (90, 390), (470, 390)):
        branch(a, [(280, 480), ((280 + x) / 2, (480 + y) / 2 - 20), (x, y)], '#86a47c', 74, 7, .4)
    for x, y in ((130, 150), (440, 150)):
        babys_breath(a, [(280, 440), ((280 + x) / 2, 300), (x, y)], size=9)
    for x in (-40, -20, 0, 20, 40):
        a.line([(280 + x * .4, 430), (280 - x * .9, 690)], 8, '#86a468', 1, False)
    peony(a, 170, 250, 104, '#f5b5ae', '#d9707a')
    rose(a, 390, 240, 98, '#fbe3d0', '#e0a070')
    rose(a, 180, 400, 84, '#e88f96', '#b8455a')
    peony(a, 385, 395, 92, '#f9cdb8', '#e08a70')
    rose(a, 282, 320, 108, '#f2a0a6', '#c0506a')
    blossom(a, 280, 175, 46, '#fdf3ec', heart='#c98a5a')
    bow(a, 280, 520, 84, '#f3c7c9', 1.3)


# ---- animals with a feast each ----

def sparkler(a, x, y, d, l):
    q = polar(x, y, d, l)
    a.line([(x, y), q], 3, '#6a5a50', .9, False)
    a.glow(*q, l * .8, '#ffe48a', .75)
    for i in range(54):
        e = a.r.uniform(0, 360)
        r = l * a.r.uniform(.2, .62)
        a.line([polar(*q, e, l * .05), polar(*q, e, r)], 2, a.r.choice(('#f7c53f', '#fff3b8', '#f0a030')), .9, 'end')
        if i % 3 == 0:
            a.wash(ring(*polar(*q, e, r * 1.1), 2.6), '#f7c53f', volume=0)


FEAST = dict(
    mouse=dict(fur='#a99488', belly='#e8ddd2', coat='#d8342c', cuff='#fbfaf6', boots='#a5683c', nose='#d98a8a', hat=True),
    fox=dict(fur='#d9783a', belly='#fbf1e4', coat='#3f7f9a', cuff='#f4e6cf', boots='#7a4a30'),
    squirrel=dict(fur='#c0703e', belly='#fbeedd', coat='#e59aa6', cuff='#fdf6ee', boots='#7f9f5c'),
    rabbit=dict(fur='#dcc9b4', belly='#fffaf2', coat='#8fb6cf', cuff='#fdf6e6'),
    bear=dict(fur='#b98250', belly='#f3e0c4', coat='#f4c24a', cuff='#ffffff'),
    hedgehog=dict(fur='#e3c49c', belly='#f6e6cc', coat='#e0a23a', cuff='#f4e6cf', boots='#b5483a'),
    traveler=dict(fur='#b9a698', belly='#efe6dc', coat='#6f9f6c', cuff='#f6efdc', boots='#8a5a3a', nose='#d98a8a', hat=True))


@picture(700, 1130)
def christmas_mouse(a):
    def held(t, far, near, front):
        if front:
            sparkler(a, far[0] + 10, far[1] - 30, -84, 150)
            sparkler(a, near[0] + 26, near[1] - 14, -58, 120)
    dressed(a, 'mouse', 300, 1110, 440, FEAST['mouse'], wear=lambda t: (coat(a, t, '#d8342c', '#fbfaf6'), scarf(a, t, '#fbfaf6', tail=False)), hat=lambda h: santa_hat(a, h), held=held)


@picture(740, 1130)
def winter_fox(a):
    def held(t, far, near, front):
        if front:
            x, y = far[0] + 14, far[1] - 10
            a.line([(x, y), (x, y + 60)], 4, '#5a4a3a', 1, False)
            a.glow(x, y + 130, 130, '#ffdf8a', .7)
            a.wash(quad((x - 34, y + 76), (x + 34, y + 76), (x + 40, y + 180), (x - 40, y + 180)), '#ffe9a8', '#e0a040', '#fffbe6', volume=.7, opacity=.9)
            a.wash(petal(x, y + 168, -90, 64, 26, .8), '#f59a2e', '#d8602a', '#fff0a0', volume=.6)
            for u in (-38, 0, 38):
                a.line([(x + u * .9, y + 76), (x + u, y + 180)], 5, '#5a4a3a', 1, False)
            for v, w in ((66, 40), (180, 46)):
                a.wash(quad((x - w, y + v), (x + w, y + v), (x + w, y + v + 12), (x - w, y + v + 12)), '#5a4a3a', volume=.5)
            a.wash([(x - 40, y + 68), (x, y + 38), (x + 40, y + 68)], '#5a4a3a', volume=.5)
    look = FEAST['fox']
    dressed(a, 'fox', 360, 1110, 440, look, arms=((.44, -.02, .66, -.1), (.3, .12, .44, .2)), wear=lambda t: (coat(a, t, look['coat'], '#fbfaf6'), scarf(a, t, '#d8453c', '#fff4dc')), held=held)


@picture(1120, 1120)
def white_dove(a):
    dove(a, 530, 800, 370)


def olive_ring(a, x, y, r, size=84):
    """Two olive branches that meet at the top, with white flowers"""
    for side in (-1, 1):
        branch(a, [polar(x, y, 90 + side * t, r) for t in (10, 50, 95, 140, 174)], '#8fa070', size, 17, .25, 40, '#857c52', 5, pairs=True, shrink=.7)
        for i, t in enumerate(range(26, 170, 16)):
            d = 90 + side * t
            q = polar(x, y, d, r + (26 if i % 2 else -26))
            a.line([polar(x, y, d - side * 4, r), q], 2, '#857c52', .8, False)
            e = ring(*q, 11, 15, d)
            a.wash(e, '#6f7a45', '#3f4a26', '#c5cf92', volume=.9, edge=.5)
    for side in (-1, 1):
        for t in (34, 76, 120, 160):
            blossom(a, *polar(x, y, 90 + side * t, r + a.r.uniform(-8, 8)), 40, '#fffdf8', heart='#c9b26a')


@picture(1100, 1100)
def olive_wreath(a):
    olive_ring(a, 550, 550, 440)


@picture(1100, 1100)
def dove_wreath(a):
    olive_ring(a, 550, 550, 440)
    dove(a, 565, 625, 215)


@picture(720, 1130)
def spring_squirrel(a):
    def held(t, far, near, front):
        if not front:
            x, y = near[0] + 24, near[1] - 6
            for i, (u, v) in enumerate(((-70, -150), (-24, -190), (30, -196), (80, -158), (4, -140))):
                a.line([(x, y + 60), (x + u * .5, y + v * .5), (x + u, y + v)], 5, '#7fa45f', 1, 'end')
                q = polar(x + u, y + v, 60 if u > 0 else 120, 16)
                for k in (-34, 0, 34):
                    a.wash(petal(*q, 90 + k, 46, 24, .4), '#fdfdfa', '#b4c0b0', volume=.6, edge=.7)
                a.wash(ring(*q, 9, 7), '#86ab62', volume=.6)
            for d in (-125, -60, -95):
                leaf(a, x, y + 40, d, 150, '#8fb56c', .16)
            a.line([(x - 12, y + 30), (x + 14, y + 90), (x + 2, y + 130)], 4, '#d8342c', 1, False)
            a.line([(x + 6, y + 30), (x - 6, y + 90), (x + 22, y + 126)], 4, '#fbf6ee', 1, False)
            for q, c in (((x + 2, y + 138), '#d8342c'), ((x + 24, y + 134), '#fdfaf4')):
                a.wash(ring(*q, 12), c, volume=.8)
    look = FEAST['squirrel']
    dressed(a, 'squirrel', 380, 1110, 430, look, arms=((.36, .0, .5, .1), (.24, .08, .36, .12)), wear=lambda t: coat(a, t, look['coat'], long=False), held=held)


@picture(700, 1180)
def easter_rabbit(a):
    def held(t, far, near, front):
        if front:
            x, y = near[0] + 40, near[1] + 150
            a.line([(x - 96, y), (x - 70, y - 120), (x, y - 156), (x + 70, y - 120), (x + 96, y)], 13, '#a8743c', 1, False)
            a.line([(x - 96, y), (x - 70, y - 120), (x, y - 156), (x + 70, y - 120), (x + 96, y)], 6, '#dcae6c', 1, False)
            for i, (u, v, c) in enumerate(((-58, -14, '#c8242c'), (56, -14, '#c8242c'), (-22, -34, '#d8342c'), (26, -34, '#b81e28'), (2, -10, '#e04438'))):
                e = ring(x + u, y + v, 29, 37, u * .2)
                a.wash(e, c, dark(c, .4), light(c, .5), volume=.95, edge=.5)
                for k in range(6):
                    a.wash(petal(x + u, y + v - 4, k * 60, 13, 6, .4), '#fff3d8', volume=0, edge=0, inside=e)
            p = quad((x - 108, y), (x + 108, y), (x + 82, y + 106), (x - 82, y + 106))
            a.wash(p, '#d2a05c', dark('#d2a05c', .4), light('#d2a05c', .4), volume=.8, edge=.5)
            for j in range(5):
                for i in range(9):
                    u = x - 104 + i * 24 + (12 if j % 2 else 0)
                    a.line([(u, y + 13 + j * 20), (u + 11, y + 6 + j * 20), (u + 22, y + 13 + j * 20)], 5, '#8f5f2c' if (i + j) % 2 else '#f0cd94', .7, False, inside=p)
            a.outline(p, 2, '#6a4420', .7)
            a.wash(quad((x - 114, y - 8), (x + 114, y - 8), (x + 112, y + 12), (x - 112, y + 12)), '#c08c48', volume=.7, edge=.6)
    look = FEAST['rabbit']
    def wear(t):
        coat(a, t, look['coat'], long=False)
        bow(a, *t(.06, -.36), 70, '#f2b04a', .5)
    dressed(a, 'rabbit', 290, 1160, 420, look, arms=((.34, .06, .46, .16), (.2, .1, .3, .14)), wear=wear, held=held)


@picture(700, 1130)
def summer_bear(a):
    def held(t, far, near, front):
        if front:
            x, y = far[0] + 16, far[1] - 20
            a.wash([(x - 36, y - 60), (x + 36, y - 60), (x + 4, y + 56)], '#e0a860', '#a86a30', volume=.7)
            for k in range(-3, 4):
                a.line([(x + k * 12, y - 58), (x + k * 2, y + 40)], 2, '#a86a30', .6, False)
            for u, v, c in ((-22, -84, '#f6a9b8'), (24, -84, '#fff1cf'), (0, -124, '#a9d9c0')):
                a.wash(blob(a.r, x + u, y + v, 36, 33, .05), c, volume=.9, edge=.5)
            a.wash(ring(x + 4, y - 160, 12), '#d8342c', volume=.9)
    look = FEAST['bear']
    def wear(t):
        p = t.blob((-.27, -.36), (0, -.42), (.24, -.36), (.35, -.1), (.36, .3), (.05, .36), (-.38, .3), (-.36, -.1))
        a.wash(p, '#fdfaf2', '#b8c4d0', volume=.9, edge=.5)
        for v in (-.26, -.13, 0, .13, .25):
            a.line(t.all((-.42, v - .02), (0, v + .05), (.42, v - .02)), t.s * .05, '#4f93c4', .9, False, inside=p)
        a.outline(p, 2, '#5a6a7a', .6)
        q = t.blob((-.38, .3), (0, .36), (.37, .3), (.38, .54), (.06, .56), (.0, .5), (-.04, .56), (-.4, .54))
        a.wash(q, '#e8604c', '#a83a30', volume=.8, edge=.6)
        a.outline(q, 2, '#7a2a24', .6)
    def hat(h):
        a.wash(h.blob((-1.14, -.36), (-.5, -.66), (.3, -.62), (1.0, -.22), (1.06, -.08), (.3, -.4), (-.5, -.44), (-1.1, -.22)), '#ecc878', '#b98a3c', volume=.6, edge=.6)
        p = h.blob((-.7, -.52), (-.62, -1.06), (-.1, -1.24), (.44, -1.08), (.62, -.46), (0, -.6))
        a.wash(p, '#f2d28a', '#b98a3c', volume=.9, edge=.6)
        for v in range(5):
            a.line(h.all((-.68, -.6 - v * .13), (0, -.68 - v * .13), (.6, -.56 - v * .13)), 2, '#b98a3c', .5, False, inside=p)
        a.line(h.all((-.68, -.56), (0, -.66), (.6, -.52)), h.s * .13, '#d8453c', .95, False, inside=p)
    look = {**look, 'coat': '#fdfaf2', 'cuff': '#4f93c4'}
    dressed(a, 'bear', 300, 1110, 430, look, arms=((.42, -.04, .6, -.16), (.16, .1, .2, .26)), wear=wear, hat=hat, held=held)


@picture(740, 1130)
def autumn_hedgehog(a):
    def behind(t):
        pass
    def held(t, far, near, front):
        if not front:
            return
        x, y = far
        top = (x - 70, y - 560)
        a.line([(x + 16, y + 110), (x + 8, y), top], 9, '#7a4a30', 1, False)
        a.line([(x + 16, y + 100), (x + 22, y + 142), (x - 10, y + 150), (x - 16, y + 124)], 9, '#7a4a30', 1, False)
        cx, cy = top
        cy += 20
        w = 300
        dome = [polar(cx, cy + 170, 180 + i * 6, w) for i in range(31)]
        low = []
        for i in range(5):
            x1, x0 = cx + w - i * w * .4, cx + w - (i + 1) * w * .4
            low += [(x1 + (x0 - x1) * k / 8, cy + 170 - 34 * math.sin(math.pi * k / 8)) for k in range(8)]
        p = dome + low
        a.wash(p, '#c8452f', dark('#c8452f', .45), light('#c8452f', .5), volume=.9, edge=.5)
        for i in range(1, 5):
            u = cx - w + i * w * .4
            a.line([(cx, cy - 130), ((cx + u) / 2 + (u - cx) * .22, cy - 30), (u, cy + 168)], 3, dark('#c8452f', .5), .7, False, inside=p)
        a.outline(p, 2.4, '#6a241c', .7)
        for _ in range(16):
            q = (cx + a.r.uniform(-.8, .8) * w, cy + a.r.uniform(-60, 150))
            a.wash(ring(*q, 9), '#f6d9a8', volume=.1, inside=p)
    look = FEAST['hedgehog']
    dressed(a, 'hedgehog', 330, 1110, 350, look, arms=((.4, -.04, .5, -.2), (.3, .12, .4, .2)), wear=lambda t: (coat(a, t, look['coat']), scarf(a, t, '#7f9a5c', '#f4e6cf')), held=held, behind=behind)


@picture(760, 1130)
def holiday_mouse(a):
    look = FEAST['traveler']
    def behind(t):
        p = t.blob((-.3, -.36), (-.56, -.36), (-.72, -.1), (-.72, .3), (-.5, .42), (-.28, .36))
        a.wash(p, '#d8803c', dark('#d8803c', .45), light('#d8803c', .5), volume=.9, edge=.6)
        a.outline(p, 2, '#6a3a1c', .7)
        q = t.blob((-.66, .06), (-.44, .04), (-.42, .3), (-.66, .3))
        a.wash(q, '#e89a54', '#a85a24', volume=.5, edge=.6)
        r = t.blob((-.7, -.56), (-.34, -.56), (-.34, -.38), (-.7, -.38))
        a.wash(r, '#5f9fb8', '#2f6078', volume=.9, edge=.6)
    def held(t, far, near, front):
        if front:
            x, y = near[0] + 60, near[1] - 20
            p = quad((x - 90, y - 64), (x + 100, y - 84), (x + 108, y + 52), (x - 80, y + 72))
            a.wash(p, '#f7ecce', '#c9b07a', volume=.3, edge=.7)
            for u in (-28, 36):
                a.line([(x + u, y - 72), (x + u + 8, y + 62)], 2, '#b99a5a', .8, False)
            a.line([(x - 60, y + 30), (x - 20, y - 10), (x + 20, y + 20), (x + 70, y - 40)], 5, '#d8453c', .9, False)
            a.wash(blob(a.r, x - 40, y - 26, 26, 18), '#9cc48a', volume=.2, edge=.6)
            a.wash(blob(a.r, x + 66, y + 14, 24, 20), '#8fc0d8', volume=.2, edge=.6)
            for d in (45, 135):
                a.line([polar(x + 70, y - 40, d, 12), polar(x + 70, y - 40, d + 180, 12)], 5, '#d8453c', 1, False)
    def hat(h):
        a.wash(h.blob((-1.1, -.3), (-.5, -.62), (.3, -.56), (.96, -.2), (1.02, -.06), (.3, -.34), (-.5, -.38), (-1.06, -.16)), '#c9a878', '#8a6438', volume=.6, edge=.6)
        p = h.blob((-.66, -.46), (-.58, -1.0), (-.1, -1.1), (.4, -1.02), (.58, -.4), (0, -.54))
        a.wash(p, '#d2b184', '#8a6438', volume=.9, edge=.6)
        a.line(h.all((-.64, -.5), (0, -.6), (.57, -.46)), h.s * .12, '#7a4a30', .95, False, inside=p)
    def wear(t):
        coat(a, t, look['coat'], long=False)
        a.line(t.all((-.2, -.38), (-.26, -.1), (-.3, .2)), t.s * .06, '#a85a24', 1, False)
        scarf(a, t, '#f0c04a', tail=False)
    dressed(a, 'mouse', 370, 1110, 430, look, arms=((.4, .0, .62, .02), (.24, .1, .4, .12)), wear=wear, hat=hat, held=held, behind=behind)


# ---- where they stand ----

def tree(a, x, y, tall, color='#a89a8c', w=16, leaves=None, opacity=.7):
    a.line([(x, y), (x + a.r.uniform(-8, 8), y - tall * .5), (x + a.r.uniform(-12, 12), y - tall)], w, color, opacity, 'end')
    for i in range(7):
        v = .36 + i * .09
        s = a.r.choice((-1, 1)) if i else 1
        q = (x, y - tall * v)
        e = polar(*q, -90 + s * a.r.uniform(28, 52), tall * (.34 - .03 * i))
        a.line([q, polar(*polar(*q, -90 + s * 50, tall * .1), 0, 0), e], w * .42, color, opacity, 'end')
        if leaves:
            for _ in range(9):
                u = a.r.random()
                a.wash(blob(a.r, q[0] + (e[0] - q[0]) * u + a.r.uniform(-26, 26), q[1] + (e[1] - q[1]) * u + a.r.uniform(-26, 26), a.r.uniform(8, 20), rough=.2), a.r.choice(leaves), volume=.3, edge=.5, opacity=.75)


def sky(a, top, low, y=1):
    import numpy as np
    from botanica import rgb
    t = np.linspace(0, 1, a.H, dtype=np.float32)[:, None, None] / y
    c = np.array(rgb(top), np.float32) + (np.array(rgb(low), np.float32) - np.array(rgb(top), np.float32)) * np.clip(t, 0, 1)
    a.rgb[:] = c
    a.a[:] = 1
    a.rgb = np.clip(a.rgb * (1 + a.cloud[..., None] * .045 + a.tooth[..., None] * .012), 0, 255)


def ground(a, points, color, shade=None, **more):
    a.wash(spline(points, False) + [(a.w + 30, a.h + 30), (-30, a.h + 30)], color, shade or dark(color, .25), volume=.5, edge=.5, cloudy=.6, depth=40, **more)


def snowfall(a, n=90, color='#ffffff'):
    for _ in range(n):
        a.glow(a.r.random() * a.w, a.r.random() * a.h, a.r.uniform(3, 11), color, .95)


def pine(a, x, y, tall, color='#5f8a7c', snow=True, opacity=.9):
    for i in range(6):
        t = i / 6
        w = tall * (.34 - .26 * t)
        v = y - tall * (.08 + t * .78)
        p = spline([(x, v - tall * .24), (x + w * .5, v - tall * .05), (x + w, v), (x + w * .4, v + tall * .02), (x, v + tall * .035), (x - w * .4, v + tall * .02), (x - w, v), (x - w * .5, v - tall * .05)], tension=.36)
        a.wash(p, mix(color, '#ffffff', .08 * i), dark(color, .4), volume=.7, edge=.5, opacity=opacity)
        if snow:
            a.wash(spline([(x, v - tall * .24), (x + w * .36, v - tall * .07), (x + w * .7, v - tall * .02), (x + w * .1, v - tall * .06), (x - w * .3, v - tall * .02), (x - w * .7, v - tall * .02), (x - w * .36, v - tall * .07)], tension=.36), '#fbfdff', '#c4d6e4', volume=.4, opacity=.9)


@picture(600, 1800, False)
def scene_christmas(a):
    sky(a, '#dce9ee', '#fdfcf8', .8)
    a.glow(420, 260, 420, '#ffe58a', .9)
    a.glow(440, 230, 200, '#fff6cf', .8)
    for x, y, t, w in ((60, 1180, 900, 20), (150, 1130, 760, 13), (235, 1120, 700, 10), (330, 1100, 620, 8), (520, 1150, 760, 15), (440, 1110, 640, 9)):
        tree(a, x, y, t, '#a9a29a', w, opacity=.6)
    ground(a, [(-30, 1140), (160, 1100), (360, 1130), (630, 1080)], '#eef4f8', '#b9cbd9')
    ground(a, [(-30, 1350), (200, 1300), (420, 1340), (630, 1290)], '#f7fafc', '#c0d0dd')
    ground(a, [(-30, 1560), (240, 1620), (630, 1540)], '#fdfeff', '#c4d2de')
    a.cloudlet(blob(a.r, 320, 1690, 260, 34), '#a9bccb', 12, .6)
    snowfall(a, 70)


@picture(600, 1800, False)
def scene_winter(a):
    sky(a, '#8fb4d4', '#e9f1f7', .7)
    a.glow(460, 230, 220, '#fffdf0', .9)
    ground(a, [(-30, 1010), (140, 900), (330, 980), (630, 860)], '#cfe0ec', '#9fb9cf')
    for x, y, t in ((70, 1180, 420), (540, 1170, 480), (190, 1130, 300), (440, 1120, 280)):
        pine(a, x, y, t, '#6f9a94')
    ground(a, [(-30, 1180), (200, 1120), (420, 1180), (630, 1120)], '#eaf2f8', '#b3c8d9')
    ground(a, [(-30, 1500), (240, 1560), (630, 1480)], '#fbfdff', '#bccfdf')
    a.cloudlet(blob(a.r, 320, 1690, 260, 34), '#9fb6ca', 12, .6)
    snowfall(a, 130)


def meadow_flowers(a, y0, y1, colors, n=40, size=17):
    for i in range(n):
        x, y = a.r.random() * a.w, y0 + (y1 - y0) * (i / n)
        k = size * (.6 + .6 * i / n)
        a.line([(x, y + k * 3), (x + a.r.uniform(-6, 6), y)], 2.4, '#7fa45f', .9, False)
        c = a.r.choice(colors)
        if a.r.random() < .5:
            blossom(a, x, y, k, c, heart='#b98a3a')
        else:
            cosmos(a, x, y, k, c, petals=9)


@picture(600, 1800, False)
def scene_spring(a):
    sky(a, '#cfe8f2', '#fdfbee', .8)
    for x, y, s in ((120, 420, 110), (500, 560, 90)):
        cloud(a, x, y, s, '#eef4f6', .8)
    ground(a, [(-30, 1180), (180, 1100), (400, 1170), (630, 1090)], '#c6dc9a', '#8fb36c')
    tree(a, 70, 1260, 760, '#8a6f5a', 26, ('#f6c3cc', '#fbdfe2', '#f2a8b6'), 1)
    grass(a, 10, 1272, 124, 50, '#9dc46c', 110)
    ground(a, [(-30, 1400), (240, 1340), (630, 1420)], '#a9cf7c', '#6f9f54')
    grass(a, 0, 1480, 600, 70, '#8fba62', 320)
    ground(a, [(-30, 1600), (240, 1640), (630, 1590)], '#b6d488', '#7fa85c')
    meadow_flowers(a, 1400, 1560, ('#fdf6ee', '#f7d35a', '#c7a8e0', '#fbd3dc'), 26, 15)
    grass(a, 0, 1800, 600, 110, '#86b35a', 300)


@picture(600, 1800, False)
def scene_easter(a):
    sky(a, '#fbe3d8', '#fffaf0', .8)
    a.glow(470, 300, 300, '#fff0b8', .9)
    # a village church on the hill, with its cross
    ground(a, [(-30, 1120), (180, 1010), (380, 1090), (630, 1000)], '#cfe0a4', '#9aba78')
    x, y = 470, 1040
    a.wash(quad((x - 70, y), (x - 70, y - 90), (x + 70, y - 90), (x + 70, y)), '#fdf9ef', '#cdbfa4', volume=.5)
    a.wash([(x - 86, y - 88), (x - 50, y - 130), (x + 50, y - 130), (x + 86, y - 88)], '#a8563c', volume=.6)
    a.wash(quad((x - 26, y - 128), (x - 26, y - 210), (x + 26, y - 210), (x + 26, y - 128)), '#fdf9ef', '#cdbfa4', volume=.5)
    a.wash(spline([(x - 34, y - 208), (x - 24, y - 250), (x, y - 280), (x + 24, y - 250), (x + 34, y - 208)], tension=.4), '#a8563c', volume=.8)
    a.line([(x, y - 276), (x, y - 326)], 5, '#b98a2e', 1, False)
    a.line([(x - 13, y - 308), (x + 13, y - 308)], 5, '#b98a2e', 1, False)
    for u in (-44, 44):
        a.wash(petal(x + u, y - 24, -90, 44, 22, .2), '#8fa8b8', volume=.3)
    a.wash(petal(x, y, -90, 62, 38, .2), '#8a5a3a', volume=.3)
    for i in range(7):
        blossom_twig(a, [(-20, 250 + i * 50), (90 + i * 8, 250 + i * 64), (190 - i * 9, 300 + i * 76)], ['#fbe0e0', '#ffffff', '#f6c6cc'], 24, 8, '#8a6f5a', 7)
    ground(a, [(-30, 1360), (240, 1310), (630, 1380)], '#b2d486', '#78a65a')
    grass(a, 0, 1470, 600, 70, '#8fba62', 320)
    ground(a, [(-30, 1610), (240, 1650), (630, 1600)], '#bcd890', '#86ae62')
    meadow_flowers(a, 1400, 1580, ('#fdf6ee', '#f7d35a', '#f2a8b6', '#d8453c'), 26, 15)
    grass(a, 0, 1800, 600, 110, '#86b35a', 300)


@picture(600, 1800, False)
def scene_summer(a):
    sky(a, '#9fd8ec', '#f2fbf6', .62)
    a.glow(130, 420, 240, '#fff2a8', .95)
    a.wash(ring(130, 420, 76), '#fbd04f', '#f3a83a', '#fff3b0', volume=.5)
    for x, y, s in ((470, 560, 110), (80, 720, 80)):
        cloud(a, x, y, s, '#ffffff', .9)
    a.wash(quad((-20, 1010), (620, 1010), (620, 1330), (-20, 1330)), '#6fc0cf', '#3a93ae', '#c8eef0', volume=.3, cloudy=.7, edge=.2)
    for i in range(24):
        x, y = a.r.random() * 560, 1030 + i * 11
        a.line([(x, y), (x + 40, y - 5), (x + 84, y)], 4, '#e6f8f8', .7)
    a.wash([(430, 1016), (560, 1016), (536, 1046), (454, 1046)], '#c8503c', volume=.5)
    a.wash([(490, 1010), (490, 870), (570, 1000)], '#fffaf0', '#cfd8dc', volume=.5)
    a.wash([(482, 1008), (482, 890), (428, 1000)], '#f6e3c8', '#cdb89a', volume=.5)
    a.wash(spline([(-30, 1290), (140, 1268), (330, 1300), (630, 1262), (630, 1320), (330, 1352), (140, 1322), (-30, 1340)]), '#fbffff', volume=.3, opacity=.9)
    ground(a, [(-30, 1330), (180, 1316), (380, 1346), (630, 1306)], '#f4dfae', '#d3b072')
    a.splash(300, 1600, 320, '#d3b072', 120, 3)
    for x, y, s in ((90, 1690, 34), (520, 1450, 26)):
        star(a, x, y, s, '#ee8a5c', 15)
    a.cloudlet(blob(a.r, 320, 1690, 230, 30), '#c9a468', 12, .7)


@picture(600, 1800, False)
def scene_mountains(a):
    sky(a, '#bfe0ee', '#fdf8e6', .7)
    for x, y, s in ((430, 470, 120), (110, 620, 90)):
        cloud(a, x, y, s, '#ffffff', .9)
    for pts, c in (([(-60, 1120), (110, 700), (230, 900), (330, 760), (520, 1120)], '#a9bccb'), ([(200, 1120), (430, 650), (660, 1100)], '#8fa7ba')):
        p = quad(*pts)
        a.wash(p, c, dark(c, .35), light(c, .5), volume=.6, cloudy=.6)
    for x, y, s in ((110, 700, 60), (330, 760, 40), (430, 650, 74)):
        a.wash([(x, y + 4), (x + s, y + s * 1.9), (x + s * .4, y + s * 1.5), (x, y + s * 2), (x - s * .36, y + s * 1.44), (x - s * .8, y + s * 1.8)], '#fdfeff', '#b9cbd9', volume=.4)
    ground(a, [(-30, 1110), (180, 1020), (400, 1100), (630, 1010)], '#a9c98a', '#6f9a62')
    for x, y, t in ((60, 1200, 240), (130, 1220, 190), (560, 1190, 280), (480, 1220, 200)):
        pine(a, x, y, t, '#5f8f6c', False)
    ground(a, [(-30, 1240), (200, 1200), (420, 1260), (630, 1190)], '#bfd88f', '#86a95e')
    a.wash(spline([(330, 1240), (260, 1330), (400, 1450), (200, 1640), (120, 1830), (520, 1830), (470, 1640), (560, 1450), (330, 1330), (370, 1240)]), '#f0dfb6', '#c9ac74', volume=.3, cloudy=.5)
    meadow_flowers(a, 1330, 1580, ('#fdf6ee', '#f7d35a', '#8fa8e0'), 14, 14)
    grass(a, 0, 1800, 600, 90, '#8fb562', 240)


@picture(600, 1800, False)
def scene_autumn(a):
    sky(a, '#f6e3bd', '#fdf7e8', .8)
    leaves = ('#e0913a', '#c8502f', '#eec04f', '#b5762f')
    for x, y, t, w in ((70, 1220, 860, 26), (530, 1200, 820, 22), (200, 1160, 560, 12), (400, 1150, 520, 11)):
        tree(a, x, y, t, '#8a6a52', w, leaves, .9 if w > 20 else .6)
    ground(a, [(-30, 1210), (200, 1160), (420, 1220), (630, 1150)], '#e8c88a', '#b98f4c')
    ground(a, [(-30, 1480), (240, 1530), (630, 1460)], '#eed29a', '#c49a56')
    for i in range(70):
        leaf(a, a.r.random() * 600, 1240 + a.r.random() ** .8 * 560, a.r.uniform(0, 360), a.r.uniform(24, 46), a.r.choice(leaves), .5, .08, .6)
    for i in range(16):
        leaf(a, a.r.random() * 600, 300 + a.r.random() * 800, a.r.uniform(0, 360), a.r.uniform(20, 36), a.r.choice(leaves), .5, .08, .6)
    a.cloudlet(blob(a.r, 320, 1690, 250, 30), '#a87a3c', 12, .6)


# ---- flowers alone and in bunches ----

@picture(600, 1300)
def tulips_tall(a):
    a.cloudlet(blob(a.r, 500, 1080, 160, 240), '#eab06a', 40, .55)
    a.cloudlet(blob(a.r, 200, 620, 200, 260), '#f2e29a', 50, .5)
    tulip_leaf(a, [(250, 1320), (210, 1000), (270, 640)], 86, '#7fa270')
    a.line([(290, 1320), (130, 900), (128, 620), (262, 408)], 25, '#a4b85c', 1, False)
    a.line([(286, 1320), (122, 900), (121, 622), (255, 412)], 8, '#dbe39a', .7, False)
    tulip(a, 262, 410, 176, '#eab0b8', -66, .5)
    tulip_leaf(a, [(410, 1330), (390, 1060), (480, 860), (560, 520)], 150, '#6f9a78')
    a.line([(330, 1320), (300, 1140), (230, 980)], 30, '#b9c86a', 1, False)
    tulip(a, 220, 1000, 205, '#eba6b2', -97, .8)
    tulip_leaf(a, [(360, 1330), (440, 1120), (590, 820)], 170, '#84aa86')
    tulip_leaf(a, [(330, 1330), (170, 1150), (10, 1040)], 130, '#8fb06a')
    tulip_leaf(a, [(300, 1330), (160, 1240), (-20, 1190)], 120, '#c9d884')


@picture(600, 1250)
def lavender_tall(a):
    for i in range(15):
        x = 300 + (i - 7) * 13
        top = 300 + (i - 7) * 42 + a.r.uniform(-14, 14)
        lavender(a, [(x, 1240), ((x * 2 + top) / 3, 760), (top, 60 + abs(i - 7) * 40 + a.r.uniform(0, 120))], a.r.choice(('#9a84cc', '#b09ad8', '#8470bb')), 17, 20, '#8ba578')
    for i in range(12):
        leaf(a, 300 + (i - 6) * 12, 1180 - i * 16, -90 + (i - 5.5) * 11, 300, '#9db58c', .07, .1)
    bow(a, 300, 1030, 90, '#f0dcc0', 1.5)


@picture(1060, 820)
def magnolia_corner(a):
    """For the left upper corner of a page"""
    wood = '#8a6a5a'
    a.line([(-20, 560), (160, 500), (300, 380)], 20, wood, 1, 'end', end=.5)
    a.line([(250, 380), (480, 440), (620, 380), (760, 330), (900, 250)], 19, wood, 1, 'end', end=.3)
    a.line([(600, 390), (700, 280), (760, 150)], 11, wood, 1, 'end')
    for x, y, d, l in ((700, 270, -60, 190), (740, 190, -110, 170), (760, 150, -80, 200), (660, 330, -130, 170), (540, 420, 64, 210), (480, 420, 110, 240), (420, 430, 78, 230), (800, 310, 40, 130), (330, 440, 120, 250)):
        leaf(a, x, y, d, l, a.r.choice(('#a3b184', '#8fa578', '#b9bd8c')), .36, a.r.uniform(-.1, .1), second='#d9b98a')
    for x, y, d, l in ((520, 180, -150, 260), (560, 120, -100, 200)):
        leaf(a, x, y, d, l, '#cbd6bd', .4, .05, opacity=.6)
    magnolia_bud(a, 850, 275, -14, 220, '#e9a9b6')
    magnolia(a, 250, 230, 290, '#efbcc4', 14)


@picture(560, 760)
def magnolia_foot(a):
    """For the right lower corner"""
    for x, y, d, l in ((330, 420, -104, 260), (350, 330, -70, 220), (320, 260, -120, 190), (380, 420, -40, 230), (300, 480, -150, 200)):
        leaf(a, x, y, d, l, a.r.choice(('#a3b184', '#8fa578', '#b9bd8c')), .34, a.r.uniform(-.1, .1), second='#d9c98a')
    a.line([(560, 560), (420, 470), (350, 340), (330, 180)], 10, '#8a6a5a', 1, 'end')
    leaf(a, 200, 700, 176, 200, '#a3b184', .4)
    magnolia(a, 400, 640, 220, '#efbcc4', 30)


def arrangement(a, x, y, k, flowers, greens, extras=(), spread=1.0, turn=0):
    """A bunch around x, y. flowers: (kind, dx, dy, size, color, heart). greens: (dx, dy, length, color, kind)"""
    def at(u, v):
        c, s = math.cos(math.radians(turn)), math.sin(math.radians(turn))
        return x + (u * c - v * s) * k * spread, y + (u * s + v * c) * k * spread
    for u, v, l, color, kind in greens:
        q = at(u, v)
        mid = ((x + q[0]) / 2 + (q[1] - y) * .12, (y + q[1]) / 2 - (q[0] - x) * .12)
        p = [(x, y), mid, q]
        if kind == 'eucalyptus':
            eucalyptus(a, p, color, l * k, 9)
        elif kind == 'fern':
            fern(a, p, color, l * k, 15)
        elif kind == 'lavender':
            lavender(a, p, color, l * k, 14)
        elif kind == 'breath':
            babys_breath(a, p, color, l * k, 17)
        elif kind == 'berries':
            berries(a, p, color, l * k, 10)
        elif kind == 'pampas':
            pampas(a, p, color, l * k, 170)
        elif kind == 'twig':
            blossom_twig(a, p, color, l * k, 8)
        else:
            branch(a, p, color, l * k, 7, .42)
    for kind, u, v, s, color, heart_ in flowers:
        q = at(u, v)
        if kind == 'rose':
            rose(a, *q, s * k, color, heart_)
        elif kind == 'rose-open':
            rose(a, *q, s * k, color, heart_, stamens=True)
        elif kind == 'peony':
            peony(a, *q, s * k, color, heart_)
        elif kind == 'blossom':
            blossom(a, *q, s * k, color, heart=heart_)
        elif kind == 'cosmos':
            cosmos(a, *q, s * k, color, heart_)
        elif kind == 'orchid':
            orchid(a, *q, s * k, color, a.r.uniform(-20, 20))
        elif kind == 'magnolia':
            magnolia(a, *q, s * k, color)
        elif kind == 'anemone':
            cosmos(a, *q, s * k, color, heart_, petals=7, deep=mix(color, heart_, .3))


CREAM = ('#fbf1dd', '#d9a85a')
WHITE = ('#fdfaf3', '#d8c08a')
PEACH = ('#f9cdb0', '#e08a62')
BLUSH = ('#f7c9c6', '#d9787f')


@picture(640, 560)
def peonies_top(a):
    arrangement(a, 190, 190, 1, [('blossom', 250, 20, 30, *WHITE), ('blossom', 200, 110, 26, *WHITE), ('peony', 90, -40, 130, *BLUSH), ('rose', -60, 80, 110, *CREAM), ('blossom', 60, 120, 40, *WHITE), ('rose', -90, -90, 90, *BLUSH)],
                [(420, -60, 60, GREEN, 'leaf'), (380, 130, 54, SAGE, 'eucalyptus'), (130, 330, 60, GREEN, 'leaf'), (-60, 320, 50, SAGE, 'leaf'), (300, 220, 9, '#fbf6ec', 'breath'), (200, 300, 9, '#fbf6ec', 'breath'), (400, 40, 9, '#fbf6ec', 'breath')])


@picture(660, 900)
def peonies_foot(a):
    arrangement(a, 300, 620, 1, [('blossom', -170, -120, 34, *WHITE), ('blossom', 210, -130, 34, *WHITE), ('blossom', 130, -210, 28, *WHITE), ('blossom', -60, -210, 26, *WHITE), ('rose', 190, 20, 92, *BLUSH), ('peony', -90, 20, 190, *BLUSH), ('rose', 130, 150, 120, *CREAM), ('blossom', 250, 130, 40, *WHITE)],
                [(-240, -330, 64, GREEN, 'leaf'), (-120, -420, 16, '#a892cc', 'lavender'), (40, -460, 16, '#a892cc', 'lavender'), (150, -420, 16, '#a892cc', 'lavender'), (260, -340, 60, SAGE, 'eucalyptus'), (300, -180, 56, GREEN, 'leaf'), (-270, 180, 60, GREEN, 'leaf'), (-60, -330, 9, '#fbf6ec', 'breath'), (200, -300, 9, '#fbf6ec', 'breath'), (-200, -220, 9, '#fbf6ec', 'breath')])


@picture(880, 620)
def champagne_left(a):
    arrangement(a, 420, 360, 1, [('rose', -70, -40, 128, '#fbe9d2', '#dba66a'), ('rose', 90, 90, 134, '#fdf1de', '#dfb478'), ('blossom', -150, 90, 46, *WHITE), ('blossom', 210, -20, 30, *WHITE)],
                [(-330, -60, 70, '#97a67c', 'leaf'), (-230, -230, 66, '#a9b48c', 'leaf'), (-60, -280, 60, '#97a67c', 'leaf'), (330, 60, 64, '#97a67c', 'leaf'), (290, -130, 9, '#fbf6ec', 'breath'), (210, -190, 9, '#fbf6ec', 'breath'), (-300, 130, 62, '#a9b48c', 'leaf'), (-120, 210, 50, '#97a67c', 'leaf'), (-260, 40, 9, '#fbf6ec', 'breath')])


@picture(880, 620)
def champagne_right(a):
    arrangement(a, 430, 360, 1, [('anemone', -90, 60, 116, '#fdfaf3', '#dca94a'), ('anemone', 90, -10, 124, '#fdfaf3', '#dca94a'), ('blossom', -10, -120, 46, *WHITE), ('blossom', 220, 60, 36, *WHITE)],
                [(330, -40, 70, '#97a67c', 'leaf'), (240, -230, 66, '#a9b48c', 'leaf'), (60, -290, 9, '#fbf6ec', 'breath'), (-120, -260, 60, '#97a67c', 'leaf'), (-330, 60, 64, '#97a67c', 'leaf'), (310, 130, 60, '#a9b48c', 'leaf'), (130, 200, 52, '#97a67c', 'leaf'), (170, -260, 9, '#fbf6ec', 'breath'), (-250, -100, 9, '#fbf6ec', 'breath')])


make('champagne-glass-left', 520, 900)(lambda a: flute(a, 130, 850, 800, 13))
make('champagne-glass-right', 520, 900)(lambda a: flute(a, 390, 850, 800, -13))
make('champagne-bubbles', 460, 260)(lambda a: bubbles(a, 230, 250, 420, 240, 34, 15))


# ---- a new house ----

make('little-house', 900, 940)(lambda a: house(a, 450, 920, 800))
make('fence', 260, 210)(lambda a: fence(a, 8, 200, 240, 180, 4))
make('grass', 1300, 190)(lambda a: (a.wash(spline([(30, 150), (400, 128), (900, 130), (1270, 150), (900, 176), (400, 178)]), '#b4c98a', '#86a262', volume=.3, cloudy=.6), grass(a, 20, 160, 1260, 110, '#8fae6c', 900)))
make('gold-sparkle', 220, 220)(lambda a: sparkle(a, 110, 110, 104))


@picture(560, 1000)
def young_tree(a):
    bark = '#a08468'
    a.line([(300, 990), (290, 700), (310, 420), (270, 200)], 15, bark, 1, 'end', end=.3)
    for p in ([(292, 760), (180, 620), (90, 420)], [(300, 640), (400, 500), (470, 330)], [(304, 520), (200, 380), (160, 190)], [(308, 440), (390, 300), (400, 130)], [(296, 830), (200, 760), (60, 690)], [(296, 700), (420, 620), (520, 540)], [(280, 260), (250, 140), (270, 40)]):
        branch(a, p, '#a3b574', 58, 9, .44, 44, bark, 7)


@picture(440, 960)
def dry_twig(a):
    for p in ([(220, 950), (200, 640), (240, 300), (220, 60)], [(210, 760), (120, 620), (60, 440)], [(214, 620), (330, 480), (390, 300)], [(222, 820), (330, 730), (410, 600)]):
        branch(a, p, '#cfae94', 96, 7, .44, 46, '#a98a72', 7, second='#e9d5c0')


# ---- wedding, one for each season ----

@picture(1100, 900)
def spring_corner(a):
    for p in ([(-20, 620), (200, 430), (420, 250), (700, 130)], [(-20, 300), (240, 260), (520, 320), (860, 260)], [(100, 520), (200, 620), (260, 800)], [(300, 340), (460, 440), (640, 460)], [(-20, 160), (260, 90), (540, 60)], [(420, 290), (720, 210), (1040, 90)]):
        blossom_twig(a, p, ['#fbd9dd', '#f6bcc6', '#fff4f0', '#f9cbd2'], 46, 11, '#8a6f62', 9, leaves='#a9c28f')
    for x, y, s in ((150, 200, 104), (330, 130, 84), (110, 400, 90), (300, 330, 76)):
        blossom(a, x, y, s, a.r.choice(('#fbd9dd', '#f9cbd2')))


@picture(1100, 900)
def summer_corner(a):
    arrangement(a, 260, 240, 1.25, [('peony', -60, -40, 150, *PEACH), ('rose', 150, -60, 120, '#fdeed8', '#e0b070'), ('peony', 20, 160, 124, '#fbdcc4', '#e59a72'), ('cosmos', 260, 50, 62, '#cdbce8', '#e0a53f'), ('blossom', 170, 130, 50, *WHITE), ('cosmos', -130, 170, 66, '#b9a6de', '#e0a53f')],
                [(560, -60, 70, GREEN, 'leaf'), (500, 120, 62, SAGE, 'eucalyptus'), (360, 250, 18, '#9a84cc', 'lavender'), (260, 330, 18, '#9a84cc', 'lavender'), (100, 420, 66, GREEN, 'leaf'), (-60, 440, 56, SAGE, 'leaf'), (430, -140, 10, '#fbf6ec', 'breath'), (460, 200, 10, '#fbf6ec', 'breath')])


@picture(1100, 900)
def autumn_corner(a):
    rust, wine, honey = ('#d9825a', '#9a4428'), ('#a8434a', '#6a1f2c'), ('#efc07a', '#b9742e')
    arrangement(a, 260, 240, 1.25, [('rose', -60, -40, 150, *rust), ('peony', 150, -50, 124, *honey), ('rose', 20, 160, 124, *wine), ('cosmos', 262, 50, 62, '#f3dcc0', '#8a5a2c'), ('blossom', 170, 130, 50, '#f4c9a4', '#8a4a2c'), ('cosmos', -130, 180, 66, '#e0a070', '#6a3a24')],
                [(560, -70, 70, '#b98a4c', 'leaf'), (500, 120, 62, '#9aa07c', 'eucalyptus'), (340, 290, 12, '#b5382f', 'berries'), (100, 430, 64, '#a8643c', 'fern'), (-60, 440, 62, '#c9904c', 'leaf'), (430, 210, 60, '#a8643c', 'fern'), (230, 380, 64, '#d8b48c', 'pampas'), (520, 20, 64, '#d8b48c', 'pampas')])


@picture(1100, 900)
def winter_corner(a):
    for p in ([(150, 150), (400, 110), (640, 60)], [(150, 200), (420, 240), (700, 190)], [(150, 250), (330, 400), (560, 430)], [(120, 260), (180, 470), (160, 680)], [(80, 260), (60, 480), (20, 640)], [(160, 260), (280, 500), (330, 640)]):
        a.line(p, 7, '#6a5a4c', 1, 'end')
        for i, (x, y, d) in enumerate(_along(p)):
            if i > 3:
                for s in (-1, 1):
                    for _ in range(2):
                        a.line([(x, y), polar(x, y, d + s * a.r.uniform(28, 62), a.r.uniform(38, 66))], 3.2, a.r.choice(('#7f9f9a', '#5f8480', '#a4bcb8', '#d6e4e8')), .9, 'end')
    for p in ([(200, 200), (480, 330), (620, 320)], [(160, 220), (250, 420), (260, 560)], [(200, 120), (420, 60), (540, 20)]):
        berries(a, p, '#c04850', 13, 9, '#7a6450')
    arrangement(a, 210, 200, 1.1, [('rose', -50, -30, 150, '#fbfaf6', '#c9cfd8'), ('rose', 150, -40, 116, '#eef3f7', '#a9bccb'), ('rose', 10, 160, 112, '#fdfcf9', '#cfc9bb'), ('blossom', 170, 90, 48, '#ffffff', '#8fa8b8'), ('blossom', -110, 150, 44, '#ffffff', '#8fa8b8')],
                [(430, 60, 54, '#b9cdd0', 'eucalyptus'), (60, 400, 54, '#b9cdd0', 'eucalyptus')])


def turned(name, source):
    """The same turned over, for the other corner"""
    w, h, _, function = PICTURES[source]
    def draw(a):
        b = Paint(w, h, 77)
        function(b)
        a.rgb, a.a = b.rgb[::-1, ::-1].copy(), b.a[::-1, ::-1].copy()
    make(name, w, h)(draw)


# ---- boho: twigs and pampas grass ----

@picture(1000, 1000)
def boho_wreath(a):
    twig_ring(a, 520, 520, 370, '#9c7355', -118, 128, 6, 9)
    palm(a, 300, 300, -150, 290, '#f3ebe0', 12, 100)
    palm(a, 360, 270, -66, 260, '#efe4d6', 10, 80)
    for p in ([(300, 320), (290, 180), (330, 40)], [(330, 300), (430, 170), (470, 50)], [(260, 380), (130, 330), (30, 250)], [(230, 560), (110, 620), (30, 700)]):
        pampas(a, p, a.r.choice(('#d8b48c', '#e6cba8', '#c99a70')), 76, 190)
    for p, c in (([(300, 330), (370, 200), (400, 90)], '#8c5038'), ([(240, 480), (140, 470), (40, 420)], '#a06a48'), ([(260, 620), (220, 740), (230, 860)], '#8c5038'), ([(240, 600), (130, 740), (110, 800)], '#a06a48')):
        fern(a, p, c, 62, 14, .18)
    for p in ([(240, 420), (120, 400), (20, 350)], [(330, 320), (450, 260), (540, 250)], [(260, 700), (330, 800), (390, 830)]):
        branch(a, p, '#b9cbb4', 66, 6, .44)
    for x, y, s in ((330, 740, 46), (300, 660, 56), (250, 590, 62), (330, 560, 58), (240, 500, 70), (330, 460, 70), (260, 410, 66), (290, 320, 82), (370, 370, 62)):
        orchid(a, x, y, s, '#fbf8f2', a.r.uniform(-30, 30), '#e6c9a0')
    cosmos(a, 200, 360, 74, '#b9805c', '#4a2c20', petals=8)
    cosmos(a, 420, 270, 84, '#e6b184', '#5a3826', petals=8)


@picture(820, 820)
def boho_foot(a):
    """For the right lower corner"""
    for p in ([(620, 760), (660, 420), (720, 60)], [(660, 740), (740, 520), (800, 240)], [(600, 780), (380, 760), (80, 740)], [(640, 720), (600, 420), (650, 200)]):
        pampas(a, p, a.r.choice(('#d8b48c', '#c99a70', '#e6cba8')), 96, 240)
    for p in ([(560, 760), (460, 640), (420, 520)], [(700, 760), (780, 640), (815, 560)], [(560, 800), (360, 800), (240, 790)]):
        branch(a, p, '#b9cbb4', 74, 6, .44)
    a.line([(600, 780), (520, 560), (420, 360), (360, 210)], 5, '#6a4a3a', 1, 'end')
    for x, y, s in ((360, 230, 54), (440, 330, 60), (430, 440, 66), (540, 500, 76), (480, 590, 72), (620, 600, 84), (540, 700, 84), (680, 710, 80), (420, 720, 62)):
        orchid(a, x, y, s, '#fbf8f2', a.r.uniform(-30, 30), '#e6c9a0')


# ---- welcome signs ----

@picture(1250, 820)
def white_roses_corner(a):
    dark_, mid = '#3f6352', '#7d9160'
    arrangement(a, 440, 220, 1.0, [('blossom', -10, -190, 60, *WHITE), ('blossom', 160, -150, 56, *WHITE), ('blossom', 330, -40, 50, *WHITE), ('blossom', 310, 70, 46, *WHITE), ('blossom', 440, 40, 42, *WHITE), ('blossom', 210, 110, 40, *WHITE), ('rose-open', -250, 110, 104, '#fbf0d6', '#d9b050'), ('rose-open', -50, 10, 168, '#fdf6e4', '#dcb65a'), ('rose-open', 200, -30, 130, '#fbf0d0', '#d9b050')],
                [(-380, -130, 104, dark_, 'leaf'), (-300, 260, 100, dark_, 'leaf'), (-180, 380, 108, mid, 'leaf'), (-60, 380, 90, dark_, 'leaf'), (470, -130, 104, mid, 'leaf'), (560, 20, 80, dark_, 'leaf'), (360, 330, 112, dark_, 'leaf'), (620, 120, 60, '#b4c2b0', 'eucalyptus'), (-420, 60, 90, mid, 'leaf'), (30, 280, 17, '#c9c24a', 'berries'), (150, 300, 15, '#dccf66', 'berries'), (640, 210, 11, '#fbf6ec', 'breath'), (-120, 260, 15, '#c9c24a', 'berries')])


@picture(620, 1050)
def white_roses_side(a):
    """For the right edge and its lower corner"""
    for p, c in (([(600, 560), (480, 480), (330, 430)], '#3f6352'), ([(600, 700), (440, 720), (280, 690)], '#3f6352'), ([(560, 1040), (420, 900), (250, 860)], '#7d9160'), ([(600, 900), (460, 800), (400, 660)], '#3f6352')):
        branch(a, p, c, 150, 5, .48, 48)
    eucalyptus(a, [(300, 1040), (200, 940), (120, 800)], '#a9bda4', 40, 8)
    babys_breath(a, [(600, 260), (470, 150), (330, 90)], size=14)
    for x, y, s in ((560, 120, 60), (470, 180, 54), (570, 230, 62), (520, 620, 40), (560, 930, 52)):
        blossom(a, x, y, s, '#fbf3dc', heart='#d9a85a')


@picture(900, 840)
def peach_foot(a):
    arrangement(a, 360, 490, 1.1, [('blossom', -250, -170, 54, *WHITE), ('blossom', -150, -210, 50, *WHITE), ('blossom', -200, -90, 46, *WHITE), ('blossom', -60, -130, 60, *WHITE), ('rose-open', -190, 50, 92, '#fdf8ec', '#d9c06a'), ('peony', 20, 10, 150, *PEACH), ('rose-open', -90, 180, 110, '#fdf9f0', '#d9c06a'), ('rose', 190, 170, 96, '#f0cfc2', '#c98a78'), ('blossom', 180, 40, 40, *WHITE)],
                [(-330, -40, 84, '#7f9a68', 'leaf'), (-230, -330, 80, '#b9c9b0', 'leaf'), (-60, -350, 84, '#b9c9b0', 'leaf'), (100, -300, 80, '#9ab084', 'leaf'), (380, 110, 90, '#8faa78', 'leaf'), (400, 190, 70, '#b9c9b0', 'leaf'), (330, -60, 11, '#f4dccb', 'breath'), (-310, 170, 11, '#f4dccb', 'breath'), (260, -130, 74, '#9ab084', 'leaf'), (40, 290, 60, '#8faa78', 'leaf')])


turned('peach-top', 'peach-foot')


# ---- an arch of wild flowers ----

WILD = ('#e58a8c', '#d8506a', '#f0a45a', '#b98ad0', '#7f8fd8', '#f3c64f', '#fdf6ee', '#c98a5a', '#f4b9c0')


@picture(1500, 2100, False)
def wild_arch(a):
    """Flowers around a page, its middle stays free"""
    def stalk(x0, y0, x1, y1, kind):
        p = [(x0, y0), ((x0 + x1) / 2 + a.r.uniform(-34, 34), (y0 + y1) / 2), (x1, y1)]
        d = math.degrees(math.atan2(y1 - p[1][1], x1 - p[1][0]))
        green = a.r.choice(('#8fa578', '#7f9a68', '#a9b48c', '#9a9a6c'))
        if kind in ('leaf', 'rust'):
            branch(a, p, green if kind == 'leaf' else '#c9975c', 54, 10, .44)
        elif kind == 'lavender':
            lavender(a, p, '#9a84cc', 17, 17)
        elif kind == 'berries':
            berries(a, p, '#d9b23c', 11, 12)
        elif kind == 'breath':
            babys_breath(a, p, size=11)
        else:
            a.line(p, 5, green, .9, 'end')
            for t in (18, 32):
                q = _along(p)[t]
                leaf(a, q[0], q[1], q[2] + a.r.choice((-46, 46)), 74, green, .3, .08)
            s = a.r.uniform(78, 132)
            c = a.r.choice(WILD)
            if kind == 'cosmos':
                cosmos(a, x1, y1, s, c, petals=a.r.choice((7, 8, 9)), squash=a.r.uniform(.7, 1))
            elif kind == 'blossom':
                blossom(a, x1, y1, s, c, heart=dark(c, .5), squash=a.r.uniform(.75, 1))
            elif kind == 'pansy':
                pansy(a, x1, y1, s * .9, a.r.choice((('#8f7cc4', '#f0c64e', '#5b3a8a'), ('#c8506a', '#f6d3a0', '#7a2440'), ('#f3c64f', '#fbe9b0', '#9a5a24'))))
            else:
                tulip(a, x1, y1, s * .62, c, d)
    kinds = ('cosmos', 'leaf', 'blossom', 'lavender', 'pansy', 'rust', 'cosmos', 'breath', 'tulip', 'berries', 'blossom')
    n = 0
    for side in (0, 1):
        for y in range(2260, 120, -84):
            x = a.r.uniform(30, 170) if n % 3 else a.r.uniform(180, 290)
            x0 = x + a.r.uniform(-40, 40)
            stalk(1500 - x0 if side else x0, y + 250, 1500 - x if side else x, y - 60, kinds[n % 11])
            n += 1
    for x in range(190, 1340, 82):
        stalk(x + a.r.uniform(-50, 50), 2170, x, a.r.uniform(1800, 1980), kinds[n % 11])
        n += 1
        mid = abs(x - 750) / 750
        stalk(x + a.r.uniform(-40, 40), -60, x, 110 + 190 * mid ** 1.6 + a.r.uniform(-20, 20), kinds[(n + 4) % 11])
    for x, y in ((150, 190), (1350, 190)):
        stalk(x, -40, x + a.r.uniform(-30, 30), y, 'cosmos')


# ---- christenings ----

@picture(720, 940)
def balloons_bunch(a):
    colors = ('#e2c3a0', '#f1e3d8', '#7f8f72', '#d2a67a', '#f6ece4', '#8d9c80', '#e9d2b4')
    end = (400, 930)
    for x, y, s, c in ((240, 90, 84, colors[2]), (540, 300, 120, colors[2]), (90, 210, 150, colors[0]), (350, 110, 100, colors[3]), (520, 440, 84, colors[5]), (100, 470, 120, colors[1]), (330, 250, 148, colors[4]), (300, 540, 136, colors[3]), (440, 420, 74, colors[0]), (200, 410, 78, colors[6]), (190, 560, 66, colors[2])):
        balloon(a, x, y, s, c, end=end if y > 350 else None)


make('teddy-hanging', 460, 760)(lambda a: teddy_hanging(a, 70, 60, 270))
make('teddy-sitting', 520, 660)(lambda a: teddy_sitting(a, 260, 640, 270, '#e0ba8c', '#c98f6a'))
make('teddy-sleeping', 620, 420)(lambda a: teddy_sleeping(a, 310, 390, 240))
make('teddy-pilot', 980, 660)(lambda a: teddy_pilot(a, 500, 420, 330))
make('elephant-sitting', 900, 860)(lambda a: elephant_sitting(a, 450, 830, 390))
make('cloud-rose', 420, 260)(lambda a: cloud(a, 210, 140, 190, '#f4dfd9'))
make('cloud-sage', 560, 330)(lambda a: cloud(a, 280, 180, 250, '#dfe6da', .85, edge=.3))
make('bunting-sage', 560, 300)(lambda a: bunting(a, 10, 20, 540, 40, 60, ['#dfe8d2', '#f2f3e4', '#e6ecd9', '#a9bd98'], 5, 130, dots='#8fa57c'))
make('gold-star', 120, 120)(lambda a: star(a, 60, 62, 54))
make('gold-dust', 700, 900)(lambda a: gold_dust(a, 0, 0, 700, 900, 420, 5, lambda x, y: (abs(x - 350) > 235 or abs(y - 450) > 390) and a.r.random() < .7))
make('pink-balloon', 180, 480)(lambda a: balloon(a, 90, 110, 82, '#f0a4ac', 250, .1))


@picture(1000, 860, False)
def photo_of_a_teddy(a):
    """Stands where people put the photo of their child"""
    sky(a, '#e9ded2', '#f8f1e8', .9)
    a.glow(300, 200, 420, '#fffaf0', .8)
    for x, y, s in ((140, 130, 34), (330, 70, 20), (850, 120, 30), (700, 60, 18), (900, 300, 20)):
        star(a, x, y, s)
    b = Paint(1000, 860, 9)
    teddy_sleeping(b, 500, 640, 400)
    a.over(b, 0, 0)
    p = spline([(-40, 620), (160, 590), (380, 640), (620, 640), (840, 590), (1040, 620)], False) + [(1040, 900), (-40, 900)]
    a.wash(p, '#c3d0bd', '#7f9a82', '#eef3ea', volume=.8, edge=.4, cloudy=.6)
    for y in (680, 740, 800):
        for x in range(30 + (y // 60 % 2) * 50, 1000, 100):
            heart(a, x, y, 13, '#f6efe4', None)


@picture(660, 620)
def leaf_wreath(a):
    """Of twigs and sage leaves, open below"""
    twig_ring(a, 330, 340, 236, '#b9986c', 150, 390, 6, 5, .03)
    for side in (-1, 1):
        for t0, t1, r in ((78, 20, 250), (54, -6, 262), (100, 44, 238), (34, -34, 250)):
            p = [polar(330, 340, -90 + side * (150 - t0 - (t1 - t0) * k / 3), r + k * 6) for k in range(4)]
            branch(a, p, a.r.choice(('#9db094', '#b4c3aa', '#8ba083')), 66, 7, .44, 44)


@picture(760, 420)
def soft_cloud(a):
    cloud(a, 380, 240, 330, '#e6ece1', .95, edge=.25)
    cloud(a, 210, 290, 180, '#eff3eb', .95, edge=.2)
    cloud(a, 560, 290, 190, '#eff3eb', .95, edge=.2)


@picture(800, 860)
def heart_balloons(a):
    end = (590, 690)
    c = ('#f6e8e4', '#f9efec', '#f3e0dc')
    for x, y, s, t, k in ((560, 130, 118, 6, 0), (250, 190, 138, -8, 1), (740, 250, 120, 12, 2), (480, 240, 132, 2, 1), (170, 430, 118, -16, 0)):
        heart_balloon(a, x, y, s, c[k], end, t)
    for d in (78, 90, 100, 112):
        a.line([end, polar(*end, d, 150)], 1.6, '#b9908a', .8)
    bow(a, *end, 84, '#f4e0dc', 1.4)


make('heart-balloon', 300, 620)(lambda a: heart_balloon(a, 150, 140, 128, '#f8ece9', (140, 600), 4))


@picture(1160, 470)
def pink_flowers_sides(a):
    """Left and right of something that sits in the middle"""
    for s in (-1, 1):
        x = 580 + s * 130
        for dx, dy, l in ((200, 20, 250), (110, -250, 230), (60, -60, 250)):
            d = math.degrees(math.atan2(dy, s * dx))
            leaf(a, x, 390, d, l, '#c5c9bd', .4, s * .06, opacity=.95)
        for q in ((300, -190), (380, -60), (240, -270)):
            p = [(x, 390), (x + s * q[0] * .5, 390 + q[1] * .7), (x + s * q[0], 390 + q[1])]
            blossom_twig(a, p, ['#f9c9c6', '#f6b4b4'], 27, 5, '#b9a89c', 5)
        blossom(a, x + s * 270, 230, 92, '#f9cfca', heart='#d9807c')


@picture(520, 560)
def pink_flowers_corner(a):
    """For the left lower corner"""
    for d, l in ((-20, 260), (-62, 230), (-96, 200)):
        leaf(a, 60, 500, d, l, '#c5c9bd', .42, .05)
    for p in ([(60, 480), (120, 250), (90, 60)], [(80, 480), (230, 330), (330, 170)], [(90, 500), (280, 450), (440, 430)]):
        blossom_twig(a, p, ['#f9c9c6', '#f6b4b4'], 28, 6, '#b9a89c', 5)
    blossom(a, 200, 330, 110, '#f9cfca', heart='#d9807c')
    blossom(a, 70, 250, 70, '#f6bcb8', heart='#d9807c')


make('fairy-pink', 760, 760)(lambda a: fairy(a, 370, 330, 300, '#f0a3ad', '#c08a55', arms=((-.34, -.1, -.5, -.02), (.36, -.24, .6, -.42)), legs=((-.3, .62, -.62, .92), (.24, .64, .44, 1.02))))
make('fairy-lilac', 800, 760)(lambda a: fairy(a, 430, 330, 300, '#d6cdf0', '#6b4632', cut='wind', look=-.5, closed=True, turn=-8, arms=((-.3, -.2, -.14, -.5), (.34, -.1, .52, .04)), legs=((-.06, .64, -.2, 1.04), (.12, .66, .0, 1.1)), skin_='#d9a27e'))
make('fairy-gold', 720, 760)(lambda a: fairy(a, 360, 330, 300, '#f0d08a', '#5a4336', cut='bob', turn=4, look=.5, arms=((-.26, -.06, -.34, .2), (.28, -.06, .36, .2)), legs=((-.1, .64, -.1, 1.08), (.1, .64, .12, 1.08)), skin_='#e6b48f', flowers=('#ffffff', '#f6e3b0')))
make('fairy-coral', 760, 760)(lambda a: fairy(a, 360, 330, 300, '#ee8f92', '#4f3a30', cut='bob', look=-.4, closed=True, turn=-4, arms=((-.34, -.06, -.58, .0), (.34, -.2, .5, -.46)), legs=((-.14, .64, -.18, 1.06), (.16, .62, .26, 1.02)), skin_='#cf9a78', flowers=('#ffffff', '#ffffff')))
make('butterfly', 320, 320)(lambda a: butterfly(a, 160, 165, 140))


@picture(620, 720)
def large_lilac_flower(a):
    a.line([(300, 320), (260, 520), (290, 710)], 9, '#4f6f5c', 1, False)
    leaf(a, 270, 560, 200, 200, '#5f8268', .36)
    leaf(a, 276, 620, -20, 220, '#5f8268', .36)
    blossom(a, 300, 290, 270, '#d8cbe8', 10, heart='#8f7ab4', center='#e0a53f', notch=.14)


@picture(620, 760)
def large_pink_flower(a):
    a.line([(310, 320), (350, 540), (330, 750)], 9, '#4f6f5c', 1, False)
    leaf(a, 346, 560, -24, 230, '#5f8268', .36)
    blossom(a, 310, 290, 274, '#f6a9ae', 30, heart='#c0505c', center='#e0a53f', notch=.12)


@picture(560, 480)
def large_white_flower(a):
    blossom(a, 280, 240, 222, '#f4f4f0', 0, heart='#b8576a', center='#c0506a', notch=.06)


@picture(1500, 560)
def fairy_meadow(a):
    """Small flowers along the foot of a page"""
    for p, c in (([(120, 560), (90, 380), (130, 200)], SAGE), ([(620, 560), (640, 330), (560, 180)], '#8fae8c'), ([(760, 560), (820, 350), (900, 240)], DEEP), ([(1330, 560), (1420, 400), (1480, 260)], DEEP)):
        branch(a, p, c, 110, 6, .44)
    for x, y, s in ((400, 330, 60), (500, 260, 66), (520, 410, 44), (300, 430, 40)):
        a.line([(x, y), (x * .7 + 130, 560)], 5, '#6f9468', 1, False)
        blossom(a, x, y, s, '#a9bdf0', heart='#5a6fb8', center='#f0c04a')
    for x, y in ((690, 470),):
        form(a, quad((x - 15, y), (x + 15, y), (x + 19, y + 90), (x - 19, y + 90)), '#f3e6d4', None)
        form(a, spline([(x - 60, y + 6), (x - 44, y - 50), (x, y - 82), (x + 44, y - 50), (x + 60, y + 6), (x, y + 18)]), '#c8605c', '#7a2f30', 1.6)
        for u, v, r in ((-22, -24, 9), (14, -44, 8), (28, -12, 9), (-2, -6, 6)):
            a.wash(ring(x + u, y + v, r), '#fff3ea', volume=.1)
    a.line([(830, 420), (850, 560)], 5, '#6f9468', 1, False)
    blossom(a, 826, 410, 74, '#f8f6f0', heart='#b8576a')
    for x, y, d in ((1000, 300, -110), (1130, 250, -80), (1230, 360, -60), (1040, 430, -100)):
        a.line([(1130, 560), (x * .6 + 440, 460), (x, y)], 5, '#6f9468', 1, 'end')
        tulip(a, x, y, 50, '#ef8f96', d)
    berries(a, [(880, 560), (960, 420), (930, 200)], '#e06a72', 12, 10)


@picture(760, 760)
def flower_corner_top(a):
    """A branch with a flower and leaves, for the left upper corner"""
    a.line([(20, 740), (120, 480), (330, 260), (470, 160)], 9, '#4f7a5c', 1, 'end', end=.5)
    for x, y, d, l in ((110, 500, -150, 170), (190, 380, 10, 200), (80, 590, 20, 190), (250, 330, -120, 150), (60, 650, -170, 130)):
        leaf(a, x, y, d, l, a.r.choice(('#6f9a78', '#4f7f62')), .36, .06)
    peony(a, 480, 130, 110, '#ee8f92', '#c04858', stamens=False)


def blossom_tree(a):
    """Stands at the left edge and bends over the page"""
    bark = '#b3a08e'
    a.line([(110, 2090), (120, 1700), (100, 1300), (40, 900)], 46, bark, 1, 'end', end=.3)
    a.line([(118, 1680), (200, 1450), (260, 1240)], 26, bark, 1, 'end', end=.3)
    a.line([(20, 760), (80, 480), (210, 290), (430, 150), (680, 80)], 40, bark, 1, 'end', end=.16)
    colors = ['#f6c3bf', '#f9d8cf', '#f3b0b2', '#f8dcc0']
    for p in ([(108, 1400), (30, 1260), (20, 1100)], [(160, 1560), (280, 1440), (350, 1260)], [(250, 1260), (330, 1120), (320, 960)], [(230, 1340), (400, 1330), (470, 1230)], [(90, 1240), (150, 1080), (130, 920)], [(190, 1480), (330, 1560), (420, 1520)],
              [(130, 380), (240, 450), (360, 430)], [(210, 290), (330, 330), (480, 290)], [(300, 220), (360, 110), (470, 40)], [(430, 150), (560, 190), (700, 170)], [(90, 460), (30, 330), (50, 160)], [(160, 340), (150, 190), (210, 60)], [(60, 560), (170, 620), (220, 740)]):
        blossom_twig(a, p, colors, 36, 9, bark, 9, leaves='#c3dcc9')
    for x, y, s in ((180, 1230, 66), (330, 980, 60), (60, 1120, 50), (90, 210, 76), (290, 150, 70), (400, 1290, 54), (380, 420, 46)):
        blossom(a, x, y, s, a.r.choice(colors))


make('blossom-tree-left', 740, 2100, False)(blossom_tree)


@picture(740, 2100, False)
def blossom_tree_right(a):
    b = Paint(740, 2100, 31)
    blossom_tree(b)
    a.rgb, a.a = b.rgb[:, ::-1].copy(), b.a[:, ::-1].copy()


@picture(900, 860)
def blossom_wreath(a):
    """Blossom around a picture, more of it below"""
    colors = ['#f6c3bf', '#f9d8cf', '#f3b0b2', '#fbe3da']
    twig_ring(a, 450, 420, 350, '#cbb59c', -70, 250, 3, 3.5, .02)
    for d0, d1 in ((20, 80), (70, 120), (110, 170), (160, 215), (-40, 20), (205, 240), (-62, -34)):
        p = [polar(450, 420, d0 + (d1 - d0) * k / 3, 350 + k * 12) for k in range(4)]
        blossom_twig(a, p, colors, 28, 8, '#b9a48c', 4, leaves='#c3dcc9')
    for d, s, r in ((38, 84, 350), (58, 66, 372), (22, 58, 372), (138, 80, 350), (120, 54, 372), (48, 50, 300), (154, 46, 384)):
        blossom(a, *polar(450, 420, d, r), s, a.r.choice(colors))


# ---- music, and other things to dare ----

INDIGO = '#1f6f94'


def splashes(a, color, places):
    for x, y, rx, ry in places:
        p = blob(a.r, x, y, rx, ry, .34, 21)
        a.wash(p, light(color, .3), dark(color, .35), light(color, .8), volume=.3, edge=1, cloudy=1.3, depth=rx * .4, opacity=.82)
        for _ in range(4):
            d, k = a.r.uniform(0, 360), a.r.uniform(.2, .6)
            q = blob(a.r, x + math.cos(math.radians(d)) * rx * k, y + math.sin(math.radians(d)) * ry * k, rx * a.r.uniform(.25, .5), ry * a.r.uniform(.25, .5), .4, 15)
            a.wash(q, color, dark(color, .5), light(color, .3), volume=.2, edge=.5, cloudy=1.1, inside=p, opacity=.75, soft=max(3, rx * .05))
        a.splash(x, y, max(rx, ry) * 1.5, color, 5, 7)


@picture(640, 700)
def music_strings(a):
    """The neck of a guitar, in wet blue paint"""
    import numpy as np
    splashes(a, INDIGO, ((110, 440, 130, 190), (540, 300, 130, 230), (560, 110, 90, 70)))
    def y(x, k):
        return 300 - x * .3 + k * 62
    for k in range(6):
        a.line([(-10, y(-10, k)), (650, y(650, k))], 3.4, '#eef7fa', .95, False, False)
        a.line([(-10, y(-10, k) + 3), (650, y(650, k) + 3)], 2, '#1b4a66', .8, False, False)
    for x in (60, 196, 420, 540):
        a.line([(x, y(x, 0)), (x + 30, y(x, 5))], 3.4, '#eef7fa', .95, False, False)
        a.line([(x + 3, y(x, 0)), (x + 33, y(x, 5))], 1.8, '#1b4a66', .7, False, False)
    for v in (2, 3.4):
        a.wash(ring(30, y(30, v), 10), '#f4fafc', volume=.2)


@picture(460, 1000)
def treble_clef(a):
    ink = '#173a55'
    p = [(160, 800), (120, 830), (110, 880), (160, 920), (230, 890), (250, 800), (246, 640), (232, 440), (214, 260), (222, 130), (270, 40), (312, 90), (290, 210), (210, 330), (110, 440), (60, 560), (100, 680), (220, 730), (340, 690), (370, 580), (310, 490), (220, 490), (160, 560), (190, 630), (240, 640)]
    a.line(p, 15, ink, 1, True, end=.4)
    a.wash(ring(150, 850, 38, 34), ink, volume=.8)


def note(a, x, y, s, two=False, color='#1f5a6c'):
    for u in ((0, s * .9) if two else (0,)):
        a.wash(ring(x + u, y, s * .3, s * .22, -20), color, volume=.7)
        a.line([(x + u + s * .26, y - s * .06), (x + u + s * .3, y - s * 1.2)], s * .08, color, 1, False)
    if two:
        a.wash(quad((x + s * .26, y - s * 1.24), (x + s * 1.22, y - s * 1.24), (x + s * 1.2, y - s * 1.0), (x + s * .26, y - s * 1.0)), color, volume=.4)
    else:
        a.wash(spline([(x + s * .28, y - s * 1.2), (x + s * .5, y - s * .9), (x + s * .84, y - s * .66), (x + s * .76, y - s * .3), (x + s * .62, y - s * .62), (x + s * .3, y - s * .84)]), color, volume=.4)


make('music-note', 160, 220)(lambda a: note(a, 44, 170, 120))
make('music-notes', 220, 220)(lambda a: note(a, 50, 170, 118, True))


@picture(600, 420, False)
def piano_keys(a):
    splashes(a, INDIGO, ((120, 90, 200, 90), (500, 60, 150, 110), (310, 190, 300, 60)))
    a.wash(quad((-10, 190), (610, 190), (610, 430), (-10, 430)), '#fdfefe', '#c9dce4', volume=.2, edge=.3)
    for i in range(1, 8):
        a.line([(i * 80 - 20, 190), (i * 80 - 20, 420)], 3, '#1b4a66', .8, False)
    for i in (0, 1, 2, 4, 5, 7):
        x = i * 80 + 36
        a.wash(quad((x, 190), (x + 48, 190), (x + 48, 420), (x, 420)), INDIGO, dark(INDIGO, .55), light(INDIGO, .4), volume=.7, cloudy=.9)


make('blue-splash', 420, 420)(lambda a: splashes(a, INDIGO, ((150, 180, 110, 130), (300, 110, 70, 40), (290, 320, 54, 34))))


@picture(600, 900, False)
def quote_mountain(a):
    c = '#4f8f8a'
    for pts, k in (([(-40, 620), (120, 300), (230, 430), (360, 160), (520, 420), (660, 300), (660, 620)], .5), ([(-40, 760), (160, 520), (300, 640), (450, 470), (660, 720)], .2)):
        p = quad(*pts)
        a.wash(p, light(c, k), dark(c, .2), '#ffffff', volume=.7, cloudy=1, edge=.8, depth=60)
    a.wash([(360, 162), (430, 290), (390, 264), (360, 310), (330, 262), (290, 296)], '#ffffff', '#c4dadd', volume=.3)
    splashes(a, '#3f7f72', ((140, 850, 260, 110), (480, 860, 240, 100)))
    for x, y, t in ((80, 830, 230), (170, 850, 170), (520, 840, 250), (430, 860, 160), (580, 860, 180)):
        pine(a, x, y, t, '#2f6a5c', False)
    p = [(300, 900), (240, 800), (330, 720), (270, 640), (340, 560), (330, 430), (366, 300), (360, 176)]
    for i, (x, y, d) in enumerate(_along(p)):
        if i % 2 == 0:
            a.wash(ring(x, y, 5), '#d8603c', volume=.3)
    a.line([(360, 170), (360, 96)], 5, '#6a4a3a', 1, False)
    a.wash([(362, 98), (424, 118), (362, 140)], '#d8453c', volume=.5)


@picture(600, 1000, False)
def quote_lighthouse(a):
    splashes(a, '#3f7fae', ((120, 900, 220, 120), (420, 930, 260, 110), (300, 840, 200, 60)))
    a.glow(330, 250, 300, '#ffe79a', .9)
    for s in (-1, 1):
        a.wash([(330, 236), (330 + s * 420, 90), (330 + s * 420, 330), (330, 262)], '#fff0b4', volume=0, edge=0, opacity=.6, soft=6)
    ground_ = blob(a.r, 330, 870, 220, 76, .18, 11)
    p = quad((276, 320), (384, 320), (416, 840), (244, 840))
    a.wash(p, '#fdfaf3', '#b9b0a4', volume=.9, edge=.6)
    for k in range(3):
        v = 380 + k * 170
        t, u = (v - 320) / 520 * 32, (v + 84 - 320) / 520 * 32
        a.wash(quad((276 - t, v), (384 + t, v), (384 + u, v + 84), (276 - u, v + 84)), '#d8453c', '#8f2a28', volume=.9, edge=.5)
    a.wash(quad((256, 300), (404, 300), (404, 322), (256, 322)), '#3a4a5a', volume=.6)
    a.wash(quad((290, 210), (370, 210), (370, 300), (290, 300)), '#fff0b0', '#e0a84a', volume=.5)
    for x in (290, 330, 370):
        a.line([(x, 206), (x, 302)], 5, '#3a4a5a', 1, False)
    a.wash([(272, 212), (330, 146), (388, 212)], '#d8453c', '#8f2a28', volume=.8)
    a.wash(petal(330, 838, -90, 70, 46, .2), '#6a4a3a', volume=.5)
    a.wash(ground_, '#8a8f8a', '#4f5a5c', '#d8dcd6', volume=.9, cloudy=.8)
    for x, y in ((90, 330), (150, 420), (520, 420)):
        a.line([(x - 26, y - 8), (x - 12, y - 14), (x, y), (x + 12, y - 14), (x + 26, y - 8)], 4, '#4f6a80', .9, False)


# ---- one of each, to make arrangements of one's own ----

SINGLE = {
    'one-peony': (400, 400, lambda a: peony(a, 200, 200, 180, *BLUSH)),
    'one-peach-peony': (400, 400, lambda a: peony(a, 200, 200, 180, *PEACH)),
    'one-rose': (400, 400, lambda a: rose(a, 200, 200, 180, '#e88f96', '#b8455a')),
    'one-cream-rose': (400, 400, lambda a: rose(a, 200, 200, 180, *CREAM)),
    'one-white-rose': (400, 400, lambda a: rose(a, 200, 200, 180, '#fdf6e4', '#dcb65a', stamens=True)),
    'one-wine-rose': (400, 400, lambda a: rose(a, 200, 200, 180, '#a8434a', '#6a1f2c')),
    'one-magnolia': (520, 520, lambda a: magnolia(a, 260, 260, 240, '#efbcc4', 14)),
    'one-tulip': (380, 800, lambda a: (a.line([(190, 785), (170, 550), (184, 300)], 15, '#8fae5f', 1, False), tulip_leaf(a, [(190, 785), (120, 590), (70, 400)], 64), tulip_leaf(a, [(190, 785), (250, 630), (310, 490)], 56), tulip(a, 184, 302, 132, '#eba6b2', -88))),
    'one-blossom': (360, 360, lambda a: blossom(a, 180, 180, 160, '#f6bcc6')),
    'one-cosmos': (360, 360, lambda a: cosmos(a, 180, 180, 160, '#cdbce8')),
    'one-anemone': (360, 360, lambda a: cosmos(a, 180, 180, 160, '#fdfaf3', '#dca94a', petals=7)),
    'one-orange-flower': (360, 360, lambda a: cosmos(a, 180, 180, 160, '#f0a45a', '#8a4a24', petals=8)),
    'one-blue-flower': (320, 320, lambda a: blossom(a, 160, 160, 140, '#a9bdf0', heart='#5a6fb8', center='#f0c04a')),
    'one-pansy': (360, 360, lambda a: pansy(a, 180, 180, 150)),
    'one-orchid': (360, 360, lambda a: orchid(a, 180, 180, 150)),
    'green-branch': (740, 560, lambda a: branch(a, [(60, 440), (310, 350), (630, 120)], '#86a47c', 120, 10, .42)),
    'dark-branch': (740, 560, lambda a: branch(a, [(60, 440), (310, 350), (630, 120)], '#3f6352', 140, 8, .46)),
    'eucalyptus-branch': (740, 560, lambda a: eucalyptus(a, [(60, 450), (310, 350), (640, 120)], '#a9bda4', 74, 11)),
    'lavender-sprig': (240, 660, lambda a: lavender(a, [(120, 650), (110, 400), (134, 40)], '#9a84cc', 27, 15)),
    'babys-breath': (460, 560, lambda a: babys_breath(a, [(220, 550), (210, 320), (260, 50)], size=19)),
    'berries-branch': (520, 480, lambda a: berries(a, [(30, 450), (220, 300), (480, 60)], '#c04850', 23, 10)),
    'pampas-grass': (440, 840, lambda a: pampas(a, [(200, 830), (190, 480), (260, 60)], '#d8b48c', 150, 300)),
    'brown-fern': (440, 560, lambda a: fern(a, [(40, 540), (180, 330), (390, 40)], '#a06a48', 130, 16)),
    'dried-palm': (560, 480, lambda a: palm(a, 280, 450, -90, 410, '#efe4d6', 13, 120)),
    'flowering-twig': (740, 560, lambda a: blossom_twig(a, [(60, 450), (300, 330), (630, 130)], ['#fbd9dd', '#f6bcc6'], 52, 9, '#8a6f62', 8, leaves='#a9c28f')),
    'twig-ring': (900, 900, lambda a: twig_ring(a, 450, 450, 390, '#9c7355', -118, 242, 6, 9)),
    'sage-balloon': (260, 720, lambda a: balloon(a, 130, 150, 120, '#7f8f72', 400)),
    'cream-balloon': (260, 720, lambda a: balloon(a, 130, 150, 120, '#f1e3d8', 400)),
    'caramel-balloon': (260, 720, lambda a: balloon(a, 130, 150, 120, '#d2a67a', 400)),
    'sage-bow': (520, 440, lambda a: bow(a, 260, 150, 190, '#8a9a7c', 1.2)),
    'pink-satin-bow': (520, 440, lambda a: bow(a, 260, 150, 190, '#f3c0c4', 1.2)),
    'white-cloud': (640, 420, lambda a: cloud(a, 320, 240, 235, '#dfe9f2')),
    'snowy-pine': (420, 660, lambda a: pine(a, 210, 620, 590)),
    'one-daisy': (320, 320, lambda a: daisy(a, 160, 160, 140)),
}
for _name, (_w, _h, _draw) in SINGLE.items():
    make(_name, _w, _h)(_draw)


turned('spring-foot', 'spring-corner')
turned('summer-foot', 'summer-corner')
turned('autumn-foot', 'autumn-corner')
turned('winter-foot', 'winter-corner')


def paint(job):
    name, folder = job
    w, h, trim, function = PICTURES[name]
    try:
        # what belongs to an edge of the page is cut there
        edge = not trim or re.search('-(corner|foot|top|side)$|^(balloons-bunch|fairy-meadow|tulips-tall|music-strings|gold-dust|boho-foot)', name)
        a = Paint(w, h, zlib.crc32(name.encode()) % 1000, margin=0 if edge else 170 if name in ('christmas-mouse', 'winter-fox') else 70)
        function(a)
        sides = [n for n, v in (('left', a.a[:, 0]), ('right', a.a[:, -1]), ('top', a.a[0]), ('foot', a.a[-1])) if float(v.max()) > .2] if trim and not edge else []
        picture_ = a.save(os.path.join(folder, 'paint', name + '.png'), trim)
        if name.startswith(('scene-', 'quote-')):
            # as an element it has to fill large pages
            a.image(2).save(os.path.join(folder, 'paint', name + '-large.png'))
        return '%s %dx%d%s' % (name, *picture_.size, ' CUT ' + ' '.join(sides) if sides else '')
    except Exception as error:
        import traceback
        return 'FAILED %s: %r\n%s' % (name, error, traceback.format_exc()[-500:])


# ---- for diplomas ----

make('graduation-cap', 900, 620)(lambda a: honors.cap(a, 430, 230, 400))
make('graduation-cap-red', 900, 620)(lambda a: honors.cap(a, 430, 230, 400, '#8c2f3c', '#f0cf7a'))
for _name, _tones, _ribbon in (('gold', honors.GOLD, '#c8333c'), ('silver', honors.SILVER, '#2f5fa8'), ('bronze', honors.BRONZE, '#3f7a56')):
    make(_name + '-medal', 720, 900)(lambda a, t=_tones, c=_ribbon: honors.medal(a, 360, 610, 250, t, c))
make('gold-cup', 800, 860)(lambda a: honors.cup(a, 400, 840, 400))
make('blue-rosette', 620, 900)(lambda a: honors.rosette(a, 310, 300, 280))
make('red-rosette', 620, 900)(lambda a: honors.rosette(a, 310, 300, 280, '#bf3340'))
make('green-rosette', 620, 900)(lambda a: honors.rosette(a, 310, 300, 280, '#3f7f5f'))
make('red-wax-seal', 420, 420)(lambda a: honors.wax_seal(a, 210, 205, 180, sign='laurel'))
make('blue-wax-seal', 420, 420)(lambda a: honors.wax_seal(a, 210, 205, 180, '#2c4a7c'))
make('gold-laurels', 1000, 1000)(lambda a: honors.laurels(a, 500, 470, 390))
make('green-laurels', 1000, 1000)(lambda a: honors.laurels(a, 500, 470, 390, ('#7f9f6a', '#40603c', '#d8e6bd')))
make('diploma-scroll', 900, 560)(lambda a: honors.scroll(a, 450, 280, 400))
make('little-rocket', 760, 900)(lambda a: honors.rocket(a, 400, 400, 360))
make('ringed-planet', 760, 500)(lambda a: honors.ringed_planet(a, 380, 250, 190))
make('chess-king', 400, 860)(lambda a: honors.chess_king(a, 200, 840, 405))
make('chess-knight', 480, 800)(lambda a: honors.chess_knight(a, 250, 780, 420, '#d9b98c'))
make('chef-hat', 760, 720)(lambda a: honors.chef_hat(a, 380, 680, 380))
make('whisk', 360, 860)(lambda a: honors.whisk(a, 180, 440, 400))
make('tent-and-fire', 1200, 640)(lambda a: honors.tent(a, 680, 590, 400))
make('paint-palette', 940, 900)(lambda a: honors.palette(a, 450, 530, 400))
make('abc-blocks', 860, 820)(lambda a: honors.abc_blocks(a, 400, 790, 350))
make('deck-chair', 1100, 980)(lambda a: honors.deck_chair(a, 480, 920, 400))
make('paw-print', 420, 420)(lambda a: honors.paw(a, 210, 190, 190))


@picture(620, 560)
def paw_prints(a):
    """Of somebody who walks by"""
    for x, y, d in ((90, 460, 58), (210, 320, 40), (350, 330, 52), (460, 180, 34), (560, 90, 44)):
        honors.paw(a, x, y, 58, '#8a6a52', d)


@picture(900, 1100)
def teddy_graduate(a):
    teddy_sitting(a, 450, 1070, 400, ribbon='#2f5fa8')
    honors.cap(a, 450, 245, 270, turn=-5)


@picture(900, 1000)
def brave_teddy(a):
    teddy_sitting(a, 450, 970, 420, '#d9a672', ribbon='#5fa89a')
    honors.plaster(a, 575, 215, 74)


@picture(1100, 1000)
def prize_wreath(a):
    """What the best in the class get in Romania: a wreath of garden flowers for the head"""
    x, y, r = 550, 500, 390
    branch(a, [polar(x, y, d, r) for d in range(92, 449, 17)], '#7f9f72', 78, 44, .36, 42, '#7c8f63', 8, pairs=True, shrink=.95)
    k = ('#f2a0ae', '#fbf3e4', '#e8736f', '#f6c65a', '#a9bdf0', '#f8d2d8')
    for i in range(20):
        d, q = i * 18 + 4, a.r.uniform(-20, 20)
        u, v = polar(x, y, d, r + q)
        if i % 4 == 0:
            rose(a, u, v, 74, k[(i // 4) % 3], stamens=False)
        elif i % 4 == 2:
            peony(a, u, v, 66, k[(i // 4 + 1) % 3])
        else:
            blossom(a, u, v, 50, k[3 + i % 3], heart='#b4762f')
    for i in range(18):
        u, v = polar(x, y, i * 20 + 11, r + (58 if i % 2 else -56))
        blossom(a, u, v, 21, '#fffaf0', heart='#d8a33a')


def parchment(a):
    """A whole page of it"""
    w, h = a.w, a.h
    a.wash([(-20, -20), (w + 20, -20), (w + 20, h + 20), (-20, h + 20)], '#f3e3bf', '#d3b078', '#fbf2da', volume=0, edge=0, cloudy=.5, grain=.16)
    for i in range(46):
        side, t = i % 4, a.r.random()
        x, y = ((t * w, 0), (w, t * h), (t * w, h), (0, t * h))[side]
        a.cloudlet(blob(a.r, x, y, w * a.r.uniform(.08, .2), w * a.r.uniform(.05, .11), .25, 9), '#b98a4c', w * .03, .3, .6)
    for _ in range(26):
        a.cloudlet(blob(a.r, a.r.uniform(0, w), a.r.uniform(0, h), a.r.uniform(4, 26), rough=.2), '#c79a5c', 5, .22, .6)


make('old-parchment', 1000, 1400, False)(parchment)
make('old-parchment-wide', 1700, 1202, False)(parchment)

# for the university
make('owl-on-books', 900, 1120)(lambda a: scholar.owl(a, 450, 1090, 410))
make('quill-and-ink', 760, 960)(lambda a: scholar.quill(a, 370, 930, 450))
make('microscope', 720, 980)(lambda a: scholar.microscope(a, 350, 950, 440))
make('justice-scales', 1100, 860)(lambda a: scholar.scales(a, 550, 840, 420))
make('stethoscope', 760, 1060)(lambda a: scholar.stethoscope(a, 380, 570, 370))
make('old-university', 1500, 1080)(lambda a: scholar.university(a, 750, 1050, 360))
make('laboratory-glass', 1100, 880)(lambda a: scholar.flasks(a, 520, 850, 400))
make('dna-strand', 400, 1100)(lambda a: scholar.dna(a, 200, 550, 510))
make('blue-crest', 760, 900)(lambda a: scholar.crest(a, 380, 430, 410))
make('burgundy-crest', 760, 900)(lambda a: scholar.crest(a, 380, 430, 410, '#7c2036'))
make('golden-torch', 520, 1060)(lambda a: scholar.torch(a, 260, 1040, 400))
make('drafting-compass', 620, 960)(lambda a: scholar.compass(a, 310, 940, 450))
make('doctor-cap', 900, 660)(lambda a: scholar.doctor_cap(a, 450, 250, 400))
make('microphone', 900, 900)(lambda a: scholar.microphone(a, 450, 450, 420))
make('theatre-masks', 1000, 800)(lambda a: scholar.masks(a, 480, 380, 460))
make('old-camera', 900, 640)(lambda a: scholar.camera(a, 450, 330, 410))
make('milk-tooth', 680, 760)(lambda a: scholar.tooth(a, 340, 370, 380))

# for a baby
make('stork-pink', 1100, 1000)(lambda a: cradle.stork(a, 690, 960, 330))
make('stork-blue', 1100, 1000)(lambda a: cradle.stork(a, 690, 960, 330, '#a9c7de'))
make('baby-in-pink', 620, 900)(lambda a: cradle.swaddled(a, 310, 450, 420))
make('baby-in-blue', 620, 900)(lambda a: cradle.swaddled(a, 310, 450, 420, '#a9c7de'))
make('pram-blue', 1000, 920)(lambda a: cradle.pram(a, 430, 890, 400))
make('pram-pink', 1000, 920)(lambda a: cradle.pram(a, 430, 890, 400, '#f0aeb6'))
make('pram-sage', 1000, 920)(lambda a: cradle.pram(a, 430, 890, 400, '#a3b598'))
make('pacifier-coral', 760, 860)(lambda a: cradle.pacifier(a, 370, 420, 360))
make('pacifier-blue', 760, 860)(lambda a: cradle.pacifier(a, 370, 420, 360, '#9cc3dc'))
make('baby-bottle', 480, 960)(lambda a: cradle.bottle(a, 240, 480, 440))
make('onesie-pink', 900, 860)(lambda a: cradle.onesie(a, 450, 430, 420))
make('onesie-blue', 900, 860)(lambda a: cradle.onesie(a, 450, 430, 420, '#a9c7de', 'star'))
make('onesie-striped', 900, 860)(lambda a: cradle.onesie(a, 450, 430, 420, '#b5c4a4', 'stripes'))
make('bootees-blue', 900, 800)(lambda a: cradle.bootees(a, 400, 770, 460))
make('bootees-pink', 900, 800)(lambda a: cradle.bootees(a, 400, 770, 460, '#f2b6bd'))
make('baby-rattle', 760, 860)(lambda a: cradle.rattle(a, 360, 420, 380))
make('footprints-pink', 760, 720)(lambda a: cradle.footprints(a, 380, 340, 350))
make('footprints-blue', 760, 720)(lambda a: cradle.footprints(a, 380, 340, 350, '#8fb4d4'))
make('crib-mobile', 1000, 900)(lambda a: cradle.mobile(a, 500, 10, 440))
make('rubber-duck', 900, 800)(lambda a: cradle.duck(a, 460, 760, 370))
make('bear-on-the-moon', 1000, 960)(lambda a: cradle.moon_bear(a, 480, 480, 440))
make('baby-washing-line', 1500, 420)(lambda a: cradle.washing_line(a, 750, 40, 720))
make('rocking-horse', 1000, 920)(lambda a: cradle.rocking_horse(a, 500, 880, 400))
make('first-haircut', 1060, 860)(lambda a: cradle.curl_and_scissors(a, 460, 420, 420))
make('dinosaur', 1100, 1000)(lambda a: cradle.dinosaur(a, 470, 960, 390))

# to celebrate, for a new home, and for a shop
make('birthday-cake', 1000, 1000)(lambda a: goods.cake(a, 500, 950, 460))
make('chocolate-cake', 1000, 1000)(lambda a: goods.cake(a, 500, 950, 460, '#9a6242', '#5a3322', '#e9a53a', 3, plate='#e9dcc6'))
make('white-gold-cake', 900, 1240)(lambda a: goods.cake(a, 450, 1200, 420, '#fbf7ee', '#dcb25c', '#e8c77c', 1, 3, '#e9dcc6'))
make('cupcake-candle', 720, 1000)(lambda a: goods.cupcake(a, 360, 960, 400))
make('gift-coral', 900, 920)(lambda a: goods.gift_box(a, 450, 880, 440))
make('gift-blue', 900, 920)(lambda a: goods.gift_box(a, 450, 880, 440, '#5f8fb4', '#f6d9a0'))
make('wine-and-glass', 900, 1120)(lambda a: goods.wine(a, 390, 1080, 510))
make('balloons-black-gold', 900, 1300)(lambda a: goods.balloon_bunch(a, 450, 1160, 410))
make('balloons-pink', 900, 1300)(lambda a: goods.balloon_bunch(a, 450, 1160, 410, ('#f2a9b6', '#fbe3e4', '#e8909f', '#f8cdb9', '#f6c0c6'), '#e8909f'))
make('balloons-blue', 900, 1300)(lambda a: goods.balloon_bunch(a, 450, 1160, 410, ('#9cc0de', '#e3eef6', '#7ba6cc', '#f3ecd8', '#b9d3e8'), '#7ba6cc'))
make('balloons-rainbow', 900, 1300)(lambda a: goods.balloon_bunch(a, 450, 1160, 410, ('#ee6b5f', '#f7c548', '#5fb39a', '#5f97d4', '#b583cf'), '#f7c548'))
make('house-key', 1000, 960)(lambda a: goods.house_key(a, 500, 460, 430))
make('moving-box', 1100, 1040)(lambda a: goods.moving_box(a, 550, 1000, 410))
make('monstera', 1100, 1240)(lambda a: goods.monstera(a, 550, 1200, 430))
make('cactus', 700, 1000)(lambda a: goods.cactus(a, 350, 960, 460))
make('armchair', 1000, 920)(lambda a: goods.armchair(a, 500, 890, 450))
make('floor-lamp', 760, 1160)(lambda a: goods.floor_lamp(a, 380, 1120, 530))
make('front-door', 1100, 1000)(lambda a: goods.front_door(a, 550, 970, 400))
make('place-setting', 1000, 900)(lambda a: goods.place_setting(a, 500, 450, 440))
make('perfume-bottle', 760, 1000)(lambda a: goods.perfume(a, 380, 950, 460))
make('cream-jar', 1000, 800)(lambda a: goods.cream_jar(a, 500, 700, 450))
make('serum-bottle', 560, 1100)(lambda a: goods.serum(a, 280, 1050, 510))
make('headphones', 1000, 920)(lambda a: goods.headphones(a, 500, 480, 450))
make('honey-jar', 1100, 1000)(lambda a: goods.honey_jar(a, 460, 950, 450))
make('coffee-bag', 1000, 1120)(lambda a: goods.coffee_bag(a, 500, 1010, 480))
make('candle-jar', 1100, 1240)(lambda a: goods.candle_jar(a, 550, 1140, 480))
make('wrist-watch', 760, 1100)(lambda a: goods.watch(a, 370, 550, 520))
make('smartphone', 820, 1120)(lambda a: goods.phone(a, 400, 550, 490))
make('chocolate-bar', 860, 1140)(lambda a: goods.chocolate(a, 420, 560, 490))
make('juice-bottle', 900, 1100)(lambda a: goods.juice(a, 380, 1050, 530))
make('handbag', 1000, 920)(lambda a: goods.handbag(a, 500, 870, 460))


# for the nursery, the school and the desk of a student
make('backpack', 1000, 1140)(lambda a: classroom.backpack(a, 500, 1090, 490))
make('school-bus', 1400, 900)(lambda a: classroom.school_bus(a, 680, 850, 520))
make('blackboard', 1500, 1040)(lambda a: classroom.blackboard(a, 750, 510, 470))
make('hand-bell', 1000, 1000)(lambda a: classroom.hand_bell(a, 500, 540, 400))
make('ruler-and-square', 1100, 1000)(lambda a: classroom.rulers(a, 540, 500, 470))
make('stacking-rings', 760, 1000)(lambda a: classroom.stacking_rings(a, 380, 960, 500))
make('toy-train', 1500, 860)(lambda a: classroom.toy_train(a, 750, 810, 430))
make('little-chick', 900, 1000)(lambda a: classroom.chick(a, 450, 950, 480))
make('handprints', 1100, 1000)(lambda a: classroom.handprints(a, 520, 500, 440))
make('crayons', 900, 1000)(lambda a: classroom.crayons(a, 450, 960, 500))
make('soap-bottle', 1000, 1000)(lambda a: classroom.soap(a, 500, 950, 470))
make('little-bed', 1100, 800)(lambda a: classroom.cot(a, 550, 760, 470))
make('magnifying-glass', 1000, 1000)(lambda a: classroom.magnifier(a, 470, 470, 470))
make('light-bulb', 1100, 1160)(lambda a: classroom.light_bulb(a, 550, 600, 480))
make('telescope', 1100, 1100)(lambda a: classroom.telescope(a, 470, 1060, 430))
make('spiral-notebook', 1000, 1060)(lambda a: classroom.notebook(a, 490, 530, 470))
make('laptop', 1200, 760)(lambda a: classroom.laptop(a, 600, 710, 470))
make('school-house', 1500, 1060)(lambda a: classroom.school_house(a, 750, 1010, 410))
make('lunch-plate', 900, 900)(lambda a: classroom.lunch_plate(a, 440, 440, 490))
make('alarm-clock', 900, 1000)(lambda a: classroom.alarm_clock(a, 450, 960, 470))
make('calculator', 820, 1060)(lambda a: classroom.calculator(a, 410, 530, 470))
make('paint-box', 1100, 1000)(lambda a: classroom.paint_box(a, 550, 400, 490))


# animals of a farm and of the sea, food, and things of a trade
make('cow-head', 1000, 1000)(lambda a: farmyard.cow(a, 500, 520, 370))
make('pig-head', 900, 900)(lambda a: farmyard.pig(a, 450, 480, 410))
make('sheep-head', 1000, 900)(lambda a: farmyard.sheep(a, 500, 500, 430))
make('white-hen', 1100, 1000)(lambda a: farmyard.hen(a, 480, 950, 460))
make('dog-head', 900, 900)(lambda a: farmyard.dog(a, 450, 440, 420))
make('cat-head', 900, 900)(lambda a: farmyard.cat(a, 450, 480, 430))
make('blue-whale', 1400, 860)(lambda a: farmyard.whale(a, 600, 500, 400))
make('octopus', 1000, 1000)(lambda a: farmyard.octopus(a, 500, 480, 410))
make('orange-fish', 1000, 760)(lambda a: farmyard.fish(a, 460, 390, 410))
make('pink-fish', 1000, 760)(lambda a: farmyard.fish(a, 460, 390, 410, '#ee8fa0', '#fff6e6'))
make('painted-bee', 900, 800)(lambda a: farmyard.bee(a, 440, 470, 400))
make('caterpillar', 1500, 640)(lambda a: farmyard.caterpillar(a, 760, 600, 360))
make('pizza', 1100, 1100)(lambda a: farmyard.pizza(a, 530, 560, 480))
make('ice-cream', 700, 1200)(lambda a: farmyard.ice_cream(a, 350, 1180, 400))
make('jar-of-zacusca', 800, 960)(lambda a: farmyard.jar(a, 400, 920, 500))
make('jar-of-jam', 800, 960)(lambda a: farmyard.jar(a, 400, 920, 500, '#a8243c', '#5f8f6a'))
make('jar-of-pickles', 800, 960)(lambda a: farmyard.jar(a, 400, 920, 500, '#8fa63c', '#3f6fa8'))
make('grapes', 900, 1000)(lambda a: farmyard.grapes(a, 440, 520, 430))
make('red-eggs', 1100, 900)(lambda a: farmyard.red_eggs(a, 550, 850, 460))
make('suitcase', 1000, 820)(lambda a: farmyard.suitcase(a, 500, 770, 460))
make('bicycle', 1200, 880)(lambda a: farmyard.bicycle(a, 560, 840, 440))
make('little-robot', 1000, 1120)(lambda a: farmyard.robot(a, 480, 1080, 450))
make('violin', 1000, 1100)(lambda a: farmyard.violin(a, 500, 570, 380))
make('wheat-sheaf', 1000, 1200)(lambda a: farmyard.wheat(a, 500, 1160, 470))
make('sealed-envelope', 1100, 800)(lambda a: farmyard.envelope(a, 550, 400, 490))
make('piggy-bank', 1060, 900)(lambda a: farmyard.piggy_bank(a, 500, 850, 430))
make('watering-can', 1060, 1040)(lambda a: farmyard.watering_can(a, 540, 1000, 430))
make('cleaning-bucket', 1000, 1100)(lambda a: farmyard.bucket(a, 480, 1060, 410))
make('scissors-and-comb', 1000, 1040)(lambda a: farmyard.scissors_and_comb(a, 480, 480, 440))
make('fishing-rod', 1000, 960)(lambda a: farmyard.fishing_rod(a, 480, 480, 440))
make('firefly-lantern', 1000, 1240)(lambda a: farmyard.lantern(a, 500, 1140, 440))
make('christmas-tree', 900, 1200)(lambda a: farmyard.fir_tree(a, 450, 1160, 480))
make('black-belt', 1000, 800)(lambda a: farmyard.belt(a, 500, 300, 440))

if __name__ == '__main__':
    folder = sys.argv[1]
    os.makedirs(os.path.join(folder, 'paint'), exist_ok=True)
    names = sys.argv[2:] or sorted(PICTURES)
    with ProcessPoolExecutor(7) as pool:
        for line in pool.map(paint, [(name, folder) for name in names]):
            if 'FAILED' in line or 'CUT' in line or len(names) < 12:
                print(line)
    print(len(names), 'pictures')
