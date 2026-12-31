#!/usr/bin/env python3
"""Cuts the mouths of the Faces page out of the pictures they were drawn in.

exports: none
used_by: by hand: make-mouths.py FOLDER_WITH_THE_PICTURES. The results are kept here.
rules:   OUTLINES are in pixels of the picture: around the lips, clockwise from the left corner.
         The corners of the mouth come to CORNER and 1 - CORNER of the width; print() tells the lines for the table in
         app/core/gimpimage-mouth.c.
         The skin around the lips stays out. Only its shadows are kept, as black that lets fur shine through.
agent:   claude-opus-5-6 | anthropic | 2026-12-31 | instant mouths | created
"""

import os
import sys

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

CORNER = 0.15           # GIMP_MOUTH_CORNER
WIDTH = 720

# name: (picture, index of the right corner in the outline, outline)
OUTLINES = {
    'smile': ('smile-1.png', 10, [
        (84, 212), (148, 187), (242, 160), (316, 145), (352, 140), (390, 148), (428, 140), (465, 144), (539, 158),
        (633, 188), (686, 212), (667, 242), (627, 303), (566, 363), (485, 407), (391, 421), (296, 407), (215, 370),
        (148, 316), (106, 262)]),
    'grin': ('grin-1.png', 11, [
        (86, 212), (150, 172), (205, 142), (262, 123), (330, 114), (388, 121), (445, 114), (520, 124), (585, 148),
        (640, 180), (662, 196), (682, 212), (668, 250), (640, 300), (603, 352), (555, 402), (500, 440), (445, 461),
        (385, 467), (325, 461), (265, 441), (212, 402), (165, 350), (130, 292), (105, 248)]),
    'laugh': ('laugh-1.png', 11, [
        (163, 228), (205, 168), (250, 128), (300, 101), (350, 91), (383, 94), (420, 91), (465, 99), (515, 121),
        (562, 162), (588, 196), (606, 228), (590, 285), (560, 342), (525, 398), (480, 450), (430, 476), (385, 482),
        (340, 476), (295, 451), (250, 398), (212, 342), (182, 285)]),
    'tongue': ('tongue-1.png', 10, [
        (130, 163), (180, 132), (235, 105), (300, 89), (350, 85), (385, 89), (420, 85), (465, 90), (525, 105),
        (590, 132), (638, 161), (620, 205), (592, 262), (560, 322), (528, 368), (506, 392), (490, 430), (468, 462),
        (430, 483), (385, 489), (340, 483), (306, 462), (280, 420), (262, 388), (235, 362), (205, 318), (175, 262),
        (150, 208)]),
    'gap': ('gap-1.png', 10, [
        (104, 229), (160, 216), (230, 197), (300, 180), (345, 174), (385, 181), (425, 174), (470, 179), (540, 194),
        (610, 210), (663, 220), (640, 262), (605, 315), (560, 363), (500, 400), (440, 414), (385, 418), (330, 414),
        (265, 397), (210, 360), (165, 313), (130, 266)]),
    'gold': ('gold-1.png', 12, [
        (85, 212), (130, 181), (195, 150), (265, 131), (330, 121), (362, 120), (388, 128), (415, 120), (450, 121),
        (515, 131), (590, 152), (645, 182), (683, 210), (660, 255), (625, 308), (580, 357), (530, 393), (470, 418),
        (385, 428), (305, 418), (240, 395), (185, 357), (140, 308), (105, 255)]),
    'kiss': ('kiss-1.png', 14, [
        (152, 281), (168, 235), (195, 190), (235, 146), (285, 107), (325, 92), (355, 99), (387, 116), (418, 99),
        (448, 92), (490, 104), (540, 141), (580, 186), (602, 235), (628, 271), (618, 305), (593, 348), (550, 388),
        (490, 418), (440, 430), (385, 433), (330, 428), (270, 410), (215, 376), (175, 333)]),
    'smirk': ('smirk-1.png', 12, [
        (100, 227), (140, 241), (185, 246), (240, 226), (310, 205), (350, 201), (383, 205), (415, 201), (455, 204),
        (520, 223), (575, 241), (620, 239), (652, 230), (625, 251), (590, 272), (563, 310), (520, 353), (460, 383),
        (385, 392), (315, 383), (250, 353), (203, 305), (170, 275), (130, 250)]),
}

# these lips are narrower than a mouth is
NARROW = {'kiss': 1.55}


def smooth(points, corners, steps=16):
    """A round line through the points. It is sharp at the corners."""
    result, n = [], len(points)
    for i in range(n):
        a, b, c, d = (np.array(points[j % n], float) for j in (i - 1, i, i + 1, i + 2))
        if i in corners:
            a = b
        if (i + 1) % n in corners:
            d = c
        for t in np.arange(steps) / steps:
            result.append(tuple(0.5 * (2 * b + (c - a) * t + (2 * a - 5 * b + 4 * c - d) * t * t
                                       + (3 * b - a - 3 * c + d) * t ** 3)))
    return result


def blurred(values, radius):
    image = Image.fromarray(np.uint8(np.clip(values, 0, 1) * 255))
    return np.asarray(image.filter(ImageFilter.GaussianBlur(radius)), float) / 255


def cut(path, right, outline, narrow=1):
    picture = Image.open(path).convert('RGB')
    width, height = picture.size
    left, end = outline[0], outline[right]
    mouth = end[0] - left[0]

    big = Image.new('L', (width * 4, height * 4))
    ImageDraw.Draw(big).polygon([(x * 4, y * 4) for x, y in smooth(outline, (0, right))], fill=255)
    hard = np.asarray(big.resize((width, height), Image.LANCZOS), float) / 255
    # soft inwards, so that no skin comes along
    lips = np.clip(blurred(hard, 3.2) * 2 - 1, 0, 1)
    lips = lips * lips * (3 - 2 * lips)

    pixels = np.asarray(picture, float) / 255
    light = pixels @ (0.3, 0.59, 0.11)
    near = blurred(hard, mouth * 0.035)
    ring = (hard < 0.05) & (near > 0.02)
    skin = np.percentile(light[ring], 80)
    folds = np.clip(1 - blurred(light, 2) / skin, 0, 0.75) * np.clip(near * 2.6, 0, 1)
    below = np.roll(blurred(hard, mouth * 0.028), round(mouth * 0.018), 0) * 0.42
    shadow = blurred(np.maximum(folds, below) * (1 - hard) + below * hard, 1.5)

    # it ends before the picture does
    ys = [y for _x, y in outline]
    top, bottom = round(min(ys) - mouth * 0.07), round(max(ys) + mouth * 0.09)
    rows = np.arange(height)
    ends = np.minimum(rows - max(top, 0), min(bottom, height) - 1 - rows) / (mouth * 0.035)
    shadow = shadow * np.clip(ends, 0, 1)[:, None]

    alpha = lips + shadow * (1 - lips)
    color = np.where(alpha[..., None] > 0, pixels * (lips / np.maximum(alpha, 1e-4))[..., None], 0)
    result = Image.fromarray(np.uint8(np.dstack([np.clip(color, 0, 1), np.clip(alpha, 0, 1)]) * 255 + 0.5))

    # the mouth that it is put on is as wide as this one, or wider
    margin = mouth * ((narrow / (1 - 2 * CORNER)) - 1) / 2
    box = (round(left[0] - margin), top, round(end[0] + margin), bottom)
    page = Image.new('RGBA', (box[2] - box[0], box[3] - box[1]))
    page.paste(result, (-box[0], -box[1]))
    line = ((left[1] + end[1]) / 2 - top) / (bottom - top)
    return page.resize((WIDTH, round(WIDTH * page.height / page.width)), Image.LANCZOS), line


def main():
    here = os.path.dirname(os.path.abspath(__file__))
    for name, (file, right, outline) in OUTLINES.items():
        path = os.path.join(sys.argv[1], file)
        if not os.path.exists(path):            # its result stays as it is
            print(name, 'is not there')
            continue
        if '--check' in sys.argv:
            picture = Image.open(path).convert('RGB')
            ImageDraw.Draw(picture).line(smooth(outline, (0, right)) + [outline[0]], fill=(0, 90, 255), width=2)
            picture.save(os.path.join(sys.argv[1], '%s.check.jpg' % name))
            continue
        page, line = cut(path, right, outline, NARROW.get(name, 1))
        page.save(os.path.join(here, name + '.png'), optimize=True)
        print('%s %.3f' % (name, line))


if __name__ == '__main__':
    main()
