# Turns the photos of this folder into what a printer with one or two colors would make of them: halftone
# dots, hard shadows, flat colors. make-more-collages.py puts the results into designs. Small pictures get sharp
# this way, and the files small. Run it with a Python that has numpy and OpenCV:  python3 make-prints.py
"""exports: prints/*.png
used_by: make-more-collages.py
agent:   claude-opus-5-6 | anthropic | 2026-12-30 | more templates | created
"""

import os

import cv2
import numpy as np

here = os.path.dirname(os.path.abspath(__file__))
os.makedirs(os.path.join(here, 'prints'), exist_ok=True)


def read(name, crop, width):
    """crop: x, y, w, h as parts of the picture"""
    image = cv2.imread(os.path.join(here, name))
    h, w = image.shape[:2]
    x, y, cw, ch = crop
    image = image[int(y * h):int((y + ch) * h), int(x * w):int((x + cw) * w)]
    return cv2.resize(image, (width, round(width * image.shape[0] / image.shape[1])), interpolation=cv2.INTER_LANCZOS4)


def gray(image, low=2, high=98, gamma=1.0):
    g = cv2.cvtColor(image, cv2.COLOR_BGR2GRAY).astype(np.float32)
    a, b = np.percentile(g, (low, high))
    return np.clip((g - a) / (b - a), 0, 1) ** gamma


def save(name, alpha, color=(0, 0, 0)):
    out = np.zeros(alpha.shape + (4,), np.uint8)
    out[..., :3] = color
    out[..., 3] = np.clip(alpha * 255, 0, 255)
    cv2.imwrite(os.path.join(here, 'prints', name + '.png'), out, [cv2.IMWRITE_PNG_COMPRESSION, 9])


def halftone(g, step, angle=45):
    """How much ink there is, as dots that touch each other in the shadows."""
    h, w = g.shape
    t = np.radians(angle)
    y, x = np.mgrid[0:h, 0:w].astype(np.float32)
    u, v = (x * np.cos(t) + y * np.sin(t)) / step, (-x * np.sin(t) + y * np.cos(t)) / step
    screen = (np.cos(2 * np.pi * u) + np.cos(2 * np.pi * v)) / 4 + .5
    soft = cv2.GaussianBlur(g, (0, 0), step * .3)
    return np.clip((screen - soft) * step * .55 + .5, 0, 1)


# the eyes of a cat
save('cat-eyes', halftone(gray(read('cat.jpg', (0.02, .16, .86, .44), 1900), 1, 97, .9), 13))

# hands in the air: black people, nothing behind them
g = gray(cv2.GaussianBlur(read('concert.jpg', (.475, .1, .525, .9), 1754), (0, 0), 4), 1, 99)
h, w = g.shape
fall = np.linspace(0, 1, h)[:, None]
people = np.clip((.27 + .22 * fall - g) * 9 + .5, 0, 1)
save('crowd', people)

# a street full of umbrellas, in dots
save('umbrellas', halftone(gray(read('umbrellas.jpg', (0, .02, 1, .98), 1754), 2, 96, .85), 11))

# an espresso from above, cut out and in a few flat colors
image = cv2.imread(os.path.join(here, 'espresso.jpg'))
h, w = image.shape[:2]
mask = np.full((h, w), cv2.GC_BGD, np.uint8)
cv2.ellipse(mask, (279, 228), (212, 178), 0, 0, 360, cv2.GC_PR_FGD, -1)
cv2.ellipse(mask, (290, 110), (126, 98), 0, 0, 360, cv2.GC_PR_FGD, -1)
cv2.line(mask, (380, 120), (412, 66), cv2.GC_PR_FGD, 22)
cv2.ellipse(mask, (279, 232), (186, 150), 0, 0, 360, cv2.GC_FGD, -1)
cv2.ellipse(mask, (290, 112), (110, 84), 0, 0, 360, cv2.GC_FGD, -1)
cv2.grabCut(image, mask, None, np.zeros((1, 65)), np.zeros((1, 65)), 6, cv2.GC_INIT_WITH_MASK)
alpha = ((mask == 1) | (mask == 3)).astype(np.uint8)
# not the shadow on the table
room = np.zeros_like(alpha)
cv2.ellipse(room, (279, 226), (209, 166), 0, 0, 360, 1, -1)
cv2.ellipse(room, (290, 110), (126, 98), 0, 0, 360, 1, -1)
cv2.line(room, (380, 120), (412, 66), 1, 22)
alpha &= room
n, parts, stats, _ = cv2.connectedComponentsWithStats(alpha)
alpha = (parts == 1 + np.argmax(stats[1:, 4])).astype(np.uint8) * 255
size = (1400, round(1400 * h / w))
big = cv2.resize(image, size, interpolation=cv2.INTER_CUBIC)
for _ in range(3):
    big = cv2.bilateralFilter(big, 13, 34, 13)
alpha = cv2.GaussianBlur(cv2.resize(alpha, size, interpolation=cv2.INTER_CUBIC), (0, 0), 6).astype(np.float32) / 255
alpha = np.clip((alpha - .5) * 7 + .5, 0, 1)
data = big[alpha > .5].astype(np.float32)
cv2.setRNGSeed(4)
_, _, colors = cv2.kmeans(data[::23], 16, None, (3, 40, .5), 3, cv2.KMEANS_PP_CENTERS)
d = ((big.reshape(-1, 1, 3).astype(np.float32) - colors[None]) ** 2).sum(2).argmin(1)
flat = cv2.medianBlur(colors[d].reshape(big.shape).astype(np.uint8), 7)
out = np.dstack([flat, (alpha * 255).astype(np.uint8)])
ys, xs = np.where(alpha > .02)
cv2.imwrite(os.path.join(here, 'prints', 'espresso.png'), out[ys.min():ys.max() + 1, xs.min():xs.max() + 1], [cv2.IMWRITE_PNG_COMPRESSION, 9])
