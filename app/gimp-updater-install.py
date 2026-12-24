#!/usr/bin/env python3

"""Installs a downloaded update of GIMPCraft on Linux once GIMP has quit.

Usage: install-update.py SETTINGS [--no-window]

This does for the AppImage what gimp-updater-install.ps1 does on Windows, and
shows the same window. GIMP copies this script out of itself, together with a
file of settings, and starts it right before it is gone: see gimp-updater.c. It
is run by the Python of the AppImage which is replaced. That one stays usable
until the end of this script, because only the name of its file is taken over.

Only ASCII characters here, the words shown come from the settings.
"""

import hashlib
import json
import math
import os
import random
import re
import signal
import stat
import subprocess
import sys
import threading
import time

START_TIMEOUT = 60  # seconds
CHUNK = 4 * 1024 * 1024


# ---- The window --------------------------------------------------------------
# It looks like an image window of GIMP: a canvas with rulers, and a status bar
# with the progress. A brush paints across the canvas while the update installs.
# When it is done, the paint shines, Wilber appears in it, and is selected:
# marching ants walk around him, next to Open GIMPCraft.

WIDTH, HEIGHT = 523, 188          # the canvas, without the rulers
RULER_LEFT, RULER_TOP = 15, 14
MIDDLE = (254, 94)                # where Wilber is

COLORS = ['#7A4BD8', '#2F7FE8', '#1FB6C9', '#3DBB6C', '#F5C02C', '#F28A24',
          '#E8436A']

# From app/widgets/gimpcairo-wilber.c
WILBER = '''M 509.72445,438.68864 C 501.47706,469.77945 464.95038,491.54566
431.85915,497.74874 C 438.5216,503.01688 442.87782,511.227 442.87782,520.37375 C
442.87783,536.24746 429.95607,549.0223 414.08235,549.0223 C 398.20863,549.0223
385.28688,536.24746 385.28688,520.37375 C 385.28688,511.52403 389.27666,503.61286
395.57098,498.3364 C 359.36952,495.90384 343.70976,463.95812 343.70975,463.95814 L
342.68134,509.64891 C 342.68134,514.35021 342.08391,519.96098 340.18378,528.3072 C
339.84664,527.80364 339.51399,527.33515 339.15537,526.83804 C 330.25511,514.5011
317.25269,507.81431 306.39317,508.76741 C 302.77334,509.08511 299.47017,510.33348
296.54982,512.4403 C 284.86847,520.86757 284.97665,540.94721 296.84366,557.3965 C
306.96274,571.42287 322.32232,578.25612 333.8664,574.73254 C 391.94635,615.17624
532.16931,642.41915 509.72445,438.68864 z'''
NOSE = '''M 296.55,512.44 C 284.87,520.87 284.98,540.95 296.84,557.4 C
306.96,571.42 322.32,578.26 333.87,574.73 C 344,566 346,541 339.16,526.84 C
330.26,514.5 317.25,507.81 306.39,508.77 C 302.77,509.09 299.47,510.33
296.55,512.44 z'''
SMILE = 'M 372,572 C 408,583 440,578 456,562'

# The colors are the ones of themes/GIMPCraft/gimp-gray.css
CSS = b'''
window, .body { background: #525252; color: #E0E0E0; }
decoration { border-radius: 6px 6px 0 0; border: 1px solid #383838; }
headerbar { background: #525252; color: #E0E0E0; min-height: 31px;
            padding: 0 0 0 9px; border: none; box-shadow: none;
            border-radius: 6px 6px 0 0; }
headerbar label { font-size: 13px; font-weight: normal; }
button { background: #5D5D5D; color: #E0E0E0; border: 1px solid #383838;
         border-radius: 3px; padding: 5px 18px; font-size: 13px; min-height: 0;
         box-shadow: none; text-shadow: none; }
button:hover { background: #686868; }
button.open { background: #2680EB; color: #FFFFFF; border-color: #1B62B8; }
button.open:hover { background: #3B8DEE; }
button.minimize { background: transparent; border: none; border-radius: 0;
                  padding: 0 14px; min-height: 31px; }
button.minimize:hover { background: #606060; }
.title { font-size: 18px; font-weight: 600; color: #F0F0F0; }
.status { font-size: 13px; }
.detail { font-size: 12px; color: #C4C4C4; }
.percent { font-size: 12px; }
'''


def rgb(color):
    return [int(color[i:i + 2], 16) / 255 for i in (1, 3, 5)]


def ease(now, start, length):
    """0 before start, 1 from start + length on, and fast at first in between."""
    t = max(0.0, min(1.0, (now - start) / length))
    return 1 - (1 - t) ** 3


def add_path(cr, data):
    """The absolute commands M, L, C and z of SVG are all that is needed."""
    tokens = re.findall(r'[MLCz]|-?[\d.]+', data)
    i = 0
    while i < len(tokens):
        command = tokens[i]
        count = {'M': 2, 'L': 2, 'C': 6, 'z': 0}[command]
        values = [float(v) for v in tokens[i + 1:i + 1 + count]]
        {'M': cr.move_to, 'L': cr.line_to, 'C': cr.curve_to,
         'z': cr.close_path}[command](*values)
        i += 1 + count


class Window:
    """Raises an exception if it can't be shown."""

    def __init__(self, texts, target):
        import gi
        gi.require_version('Gtk', '3.0')
        gi.require_version('Gdk', '3.0')
        gi.require_version('Pango', '1.0')
        gi.require_foreign('cairo')
        import cairo
        from gi.repository import Gdk, GLib, Gtk, Pango

        self.Pango = Pango
        self.cairo, self.Gdk, self.GLib, self.Gtk = cairo, Gdk, GLib, Gtk

        GLib.set_prgname('gimpcraft-update')
        if not Gtk.init_check([])[0]:
            raise RuntimeError('no display')

        self.texts = texts
        self.target = target
        self.finished = False
        self.failed = False
        self.action = None
        self.goal = self.shown = 0.0
        self.done = None
        self.start = self.last = time.monotonic()
        self.make_strokes()
        self.build()

    def build(self):
        Gtk, Gdk = self.Gtk, self.Gdk

        provider = Gtk.CssProvider()
        provider.load_from_data(CSS)
        Gtk.StyleContext.add_provider_for_screen(
            Gdk.Screen.get_default(), provider,
            Gtk.STYLE_PROVIDER_PRIORITY_USER)

        window = self.window = Gtk.Window(title=self.texts['Title'])
        window.set_resizable(False)
        window.set_position(Gtk.WindowPosition.CENTER)

        header = Gtk.HeaderBar()
        header.set_custom_title(Gtk.Box())
        icon = self.load_icon()
        if icon:
            window.set_icon(icon)
            small = icon.scale_simple(17, 17, 2)
            header.pack_start(Gtk.Image.new_from_pixbuf(small))
        header.pack_start(Gtk.Label(label=self.texts['Title']))
        self.minimize = self.button('\u2013', 'minimize',
                                    lambda *args: window.iconify())
        self.minimize.set_tooltip_text(self.texts['Minimize'])
        header.pack_end(self.minimize)
        window.set_titlebar(header)

        body = Gtk.Box(orientation=Gtk.Orientation.VERTICAL)
        body.get_style_context().add_class('body')
        window.add(body)

        self.canvas = Gtk.DrawingArea()
        self.canvas.set_size_request(WIDTH + RULER_LEFT, HEIGHT + RULER_TOP)
        self.canvas.connect('draw', self.draw_canvas)
        body.pack_start(self.canvas, False, False, 0)

        bar = Gtk.Box(margin_start=10, margin_end=10)
        bar.set_size_request(-1, 26)
        self.percent = self.label('0%', 'percent')
        self.percent.set_size_request(42, -1)
        bar.pack_start(self.percent, False, False, 0)
        self.track = Gtk.DrawingArea()
        self.track.connect('draw', self.draw_track)
        bar.pack_start(self.track, True, True, 0)
        body.pack_start(bar, False, False, 0)

        below = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=4,
                        margin_start=16, margin_end=16, margin_top=10,
                        margin_bottom=14)
        self.title = self.label(self.texts['Subtitle'], 'title')
        self.status = self.label(self.texts['Closing'], 'status')
        for label in (self.title, self.status):
            label.set_ellipsize(self.Pango.EllipsizeMode.END)
        self.detail = self.label('', 'detail')
        self.detail.set_line_wrap(True)
        self.detail.set_max_width_chars(60)
        for widget in (self.title, self.status, self.detail):
            below.pack_start(widget, False, False, 0)

        self.buttons = Gtk.Box(spacing=8, halign=Gtk.Align.END)
        # Room for them from the start, so that the window doesn't grow.
        self.buttons.set_size_request(-1, 30)
        self.close = self.button(self.texts['Close'], 'close-it',
                                 lambda *args: self.choose('close'))
        self.open = self.button(self.texts['Open'], 'open',
                                lambda *args: self.choose('open'))
        self.open.set_can_default(True)
        self.buttons.pack_start(self.close, False, False, 0)
        self.buttons.pack_start(self.open, False, False, 0)
        below.pack_end(self.buttons, False, False, 0)
        body.pack_start(below, True, True, 0)

        window.connect('delete-event', self.on_delete)
        window.connect('key-press-event', self.on_key)
        window.add_tick_callback(self.on_frame)
        window.show_all()
        self.close.hide()
        self.open.hide()
        self.bring_forward()

    def load_icon(self):
        try:
            from gi.repository import GdkPixbuf
            folder = os.path.join(os.environ['APPDIR'], 'usr/share/icons/hicolor/128x128/apps')
            names = sorted(n for n in os.listdir(folder) if n.startswith('org.gimp.GIMP'))
            return GdkPixbuf.Pixbuf.new_from_file(os.path.join(folder, names[0]))
        except Exception:
            return None

    def label(self, text, style):
        label = self.Gtk.Label(label=text, xalign=0.0)
        label.get_style_context().add_class(style)
        return label

    def button(self, text, style, callback):
        button = self.Gtk.Button(label=text)
        button.get_style_context().add_class(style)
        button.connect('clicked', callback)
        return button

    def choose(self, action):
        if self.finished and not self.action:
            self.action = action

    def on_delete(self, *args):
        # Closing the window in the middle of the installation would leave nobody
        # to tell how it went. Once it is over, this is the same as Close.
        if self.finished:
            self.choose('close')
        else:
            self.window.iconify()
        return True

    def on_key(self, widget, event):
        if self.finished and event.keyval == self.Gdk.KEY_Escape:
            self.choose('close')
            return True
        return False

    def bring_forward(self):
        window = self.window
        moment = self.Gdk.CURRENT_TIME
        window.deiconify()
        try:
            # Otherwise the window manager may think that something else was
            # used since, and leave it behind.
            import gi
            gi.require_version('GdkX11', '3.0')
            from gi.repository import GdkX11
            window.realize()
            moment = GdkX11.x11_get_server_time(window.get_window())
        except Exception:
            pass
        window.set_keep_above(True)
        window.present_with_time(moment)
        self.GLib.timeout_add(300, lambda: window.set_keep_above(False))

    def pump(self, seconds):
        context = self.GLib.MainContext.default()
        if seconds <= 0:
            while context.pending():
                context.iteration(False)
            return
        waiting = [True]

        def stop():
            waiting[0] = False
            return False

        self.GLib.timeout_add(int(seconds * 1000), stop)
        while waiting[0]:
            context.iteration(True)

    def set_step(self, status, detail):
        self.status.set_text(status)
        self.detail.set_text(detail)

    def show_end(self, title, status, detail, celebrate):
        """The bar full, or the reason why it is not, and the buttons."""
        self.finished = True
        self.failed = not celebrate
        if celebrate:
            self.goal = 1.0
            self.done = time.monotonic()
        else:
            self.percent.set_text('')
        self.title.set_text(title)
        self.set_step(status, detail)
        # Not hidden, or the window would become smaller.
        self.minimize.set_sensitive(False)
        self.minimize.set_opacity(0)
        self.close.show()
        self.open.show()
        # Enter opens, Esc closes; only now, not while the update installs.
        self.open.grab_default()
        self.open.grab_focus()
        self.track.queue_draw()
        self.bring_forward()

    def hide(self):
        self.window.hide()
        self.pump(0.05)

    # The animation

    def make_strokes(self):
        """The stroke is a wave which grows, made of many short lines.

        The bristles of the brush are next to each other. Each one leaves its own
        line, a bit lighter or darker and not always there, so that together they
        look like paint and not like a tube.
        """
        chance = random.Random(7)
        path = []
        length = 0.0
        for i in range(241):
            t = i / 240
            x = 34 + 434 * t
            y = (HEIGHT * 0.53 + math.sin(t * 2.5 * math.pi + 0.5) *
                 (34 + 14 * t) - 8 * t)
            if path:
                length += math.hypot(x - path[-1][0], y - path[-1][1])
            path.append((x, y, length))
        self.path, self.length = path, length

        bristles = [(0.0, 40.0, 0.0, 1.0)]
        for i in range(15):
            bristles.append((-18.5 + 37.0 * i / 14, 1.6 + chance.random() * 2.2,
                             (chance.random() - 0.5) * 0.5,
                             0.45 + chance.random() * 0.4))
        self.strokes = []
        for offset, width, shade, opacity in bristles:
            points = []
            for i, (x, y, _) in enumerate(path):
                before, after = path[max(0, i - 1)], path[min(240, i + 1)]
                dx, dy = after[0] - before[0], after[1] - before[1]
                d = math.hypot(dx, dy)
                points.append((x - dy / d * offset, y + dx / d * offset))
            paint = self.cairo.LinearGradient(20, 0, 490, 40)
            for i, color in enumerate(COLORS):
                to = 1.0 if shade > 0 else 0.0
                c = [v + (to - v) * abs(shade) for v in rgb(color)]
                paint.add_color_stop_rgba(i / 6, *c, opacity)
            lag = abs(offset) * 0.22 + chance.random() * 5
            self.strokes.append((points, width, paint, lag))

        self.drops = []
        for i, color in enumerate(COLORS + [COLORS[n] for n in (1, 4, 6, 3, 0)]):
            angle = 2 * math.pi * (i + chance.random() * 0.7) / 12
            self.drops.append((rgb(color), 1.5 + chance.random() * 3.5,
                               math.cos(angle) * (86 + chance.random() * 50),
                               math.sin(angle) * (62 + chance.random() * 18)))

    def on_frame(self, *args):
        now = time.monotonic()
        dt = min(0.05, now - self.last)
        self.last = now
        if self.shown < self.goal:
            speed = 5 if self.done is None else 7
            self.shown += (self.goal - self.shown) * min(1.0, dt * speed)
            if self.goal - self.shown < 0.0015:
                self.shown = self.goal
        if not self.failed:
            self.percent.set_text('%d%%' % math.floor(self.shown * 100 + 0.0001))
            self.canvas.queue_draw()
            self.track.queue_draw()
        return True

    def draw_track(self, widget, cr):
        width = widget.get_allocated_width()
        y = widget.get_allocated_height() / 2 - 4
        cr.set_source_rgb(*rgb('#383838'))
        cr.rectangle(0, y, width, 8)
        cr.fill()
        cr.rectangle(0, y, width * self.shown, 8)
        cr.set_source_rgb(*rgb('#C9474C' if self.failed else '#2680EB'))
        cr.fill_preserve()
        if not self.finished and self.shown > 0:
            filled = width * self.shown
            x = filled * (((time.monotonic() - self.start) / 1.8 % 1) * 2 - 1)
            shine = self.cairo.LinearGradient(x, 0, x + filled, 0)
            shine.add_color_stop_rgba(0.25, 1, 1, 1, 0)
            shine.add_color_stop_rgba(0.5, 1, 1, 1, 0.4)
            shine.add_color_stop_rgba(0.75, 1, 1, 1, 0)
            cr.set_source(shine)
            cr.fill()

    def draw_canvas(self, widget, cr):
        now = time.monotonic()
        t = -1.0 if self.done is None else now - self.done
        at = self.length * max(0.004, self.shown)
        tip = next((p for p in self.path if p[2] >= at), self.path[-1])

        cr.set_source_rgb(*rgb('#424242'))
        cr.paint()
        self.draw_rulers(cr, tip)

        cr.translate(RULER_LEFT, RULER_TOP)
        cr.rectangle(0, 0, WIDTH, HEIGHT)
        cr.clip()
        cr.set_source_rgb(*rgb('#272727'))
        cr.paint()

        # What is transparent, the way GIMP shows it
        cr.save()
        cr.rectangle(10, 10, WIDTH - 20, HEIGHT - 20)
        cr.clip()
        cr.set_source_rgb(*rgb('#9A9A9A'))
        cr.paint()
        cr.set_source_rgb(*rgb('#686868'))
        for row in range(HEIGHT // 8 + 1):
            for column in range(row % 2, WIDTH // 8 + 1, 2):
                cr.rectangle(10 + column * 8, 10 + row * 8, 8, 8)
        cr.fill()
        cr.restore()

        cr.set_line_cap(self.cairo.LINE_CAP_ROUND)
        cr.set_line_join(self.cairo.LINE_JOIN_ROUND)
        for points, width, paint, lag in self.strokes:
            cr.set_source(paint)
            cr.set_line_width(width)
            cr.set_dash([max(0.01, at - lag), 100000])
            for point in points:
                cr.line_to(*point)
            cr.stroke()
        cr.set_dash([])

        if t >= 0:
            self.draw_finale(cr, t)

        away = ease(t, 0.55, 0.6) if t >= 0 else 0.0
        if away < 1:
            turn = math.sin((now - self.start) * 2.3) * 3.5
            cr.save()
            cr.translate(tip[0] + 30 * away, tip[1] - 46 * away)
            cr.rotate(math.radians(38 + turn))
            cr.push_group()
            self.draw_brush(cr, tip)
            cr.pop_group_to_source()
            cr.paint_with_alpha(1 - away)
            cr.restore()
        return True

    def draw_rulers(self, cr, tip):
        light = rgb('#E0E0E0')
        cr.set_line_width(1)
        cr.set_source_rgba(*light, 0.4)
        for i in range(0, WIDTH, 10):
            cr.move_to(RULER_LEFT + i + 0.5, 0 if i % 50 == 0 else 10)
            cr.line_to(RULER_LEFT + i + 0.5, RULER_TOP)
        for i in range(0, HEIGHT, 10):
            cr.move_to(0 if i % 50 == 0 else 10, RULER_TOP + i + 0.5)
            cr.line_to(RULER_LEFT - 1, RULER_TOP + i + 0.5)
        cr.stroke()
        cr.set_source_rgba(*light, 0.65)
        cr.set_font_size(8)
        for i in range(0, WIDTH, 50):
            cr.move_to(RULER_LEFT + i + 3, 8)
            cr.show_text(str(i * 2))
        # These follow the brush, as they follow the pointer in GIMP.
        cr.set_source_rgb(*light)
        x, y = RULER_LEFT + tip[0], RULER_TOP + tip[1]
        cr.new_path()
        for corners in (((x - 4, 8), (x + 4, 8), (x, 14)),
                        ((8, y - 4), (8, y + 4), (14, y))):
            for corner in corners:
                cr.line_to(*corner)
            cr.close_path()
            cr.fill()

    def draw_brush(self, cr, tip):
        def metal(left, middle, right, at):
            paint = self.cairo.LinearGradient(-9, 0, 9, 0)
            for offset, color in ((0, left), (at, middle), (1, right)):
                paint.add_color_stop_rgb(offset, *rgb(color))
            return paint

        # The tip has the color which is painted.
        c = max(0.0, min(5.999, (tip[0] - 20) / 470 * 6))
        one, two = rgb(COLORS[int(c)]), rgb(COLORS[int(c) + 1])
        color = [a + (b - a) * (c - int(c)) for a, b in zip(one, two)]

        cr.set_source_rgb(*rgb('#2B2320'))
        add_path(cr, 'M 0,8 C -13,-2 -15,-16 -9,-30 L 9,-30 C 15,-16 13,-2 0,8 z')
        cr.fill()
        cr.set_source_rgb(*color)
        add_path(cr, 'M 0,8 C -13,-2 -14,-9 -13,-14 C -6,-8 6,-10 13,-15 C 14,-8 12,-1 0,8 z')
        cr.fill()
        cr.set_source(metal('#8C8C8C', '#F2F2F2', '#7A7A7A', 0.35))
        add_path(cr, 'M -9,-29 L -7.5,-56 L 7.5,-56 L 9,-29 z')
        cr.fill()
        cr.set_source(metal('#B45A12', '#FFA43C', '#A84F0C', 0.4))
        add_path(cr, 'M -7.5,-56 C -11,-84 -5,-120 -2.5,-168 L 2.5,-168 C 5,-120 11,-84 7.5,-56 z')
        cr.fill()

    def draw_finale(self, cr, t):
        # The light runs over the wet paint,
        sweep = max(0.0, min(1.0, (t - 0.75) / 1.1))
        if 0 < sweep < 1:
            x = -140 + 780 * sweep
            light = self.cairo.LinearGradient(x, 0, x + 120, 40)
            light.add_color_stop_rgba(0, 1, 1, 1, 0)
            light.add_color_stop_rgba(0.5, 1, 1, 1, 0.72 * math.sin(math.pi * sweep))
            light.add_color_stop_rgba(1, 1, 1, 1, 0)
            cr.set_source(light)
            cr.set_line_width(40)
            for point in self.strokes[0][0]:
                cr.line_to(*point)
            cr.stroke()

        # Wilber jumps out of it, with some drops of paint,
        jump = max(0.0, min(1.0, (t - 1.25) / 0.55))
        if jump <= 0:
            return
        fly = ease(t, 1.3, 0.7)
        for color, radius, x, y in self.drops:
            cr.set_source_rgba(*color, min(1.0, jump * 4))
            cr.arc(MIDDLE[0] + x * fly, MIDDLE[1] + y * fly, radius, 0, 2 * math.pi)
            cr.fill()

        back = jump - 1
        scale = max(0.01, 1 + 2.7 * back ** 3 + 1.7 * back ** 2) * 0.86
        cr.save()
        cr.translate(*MIDDLE)
        cr.scale(scale, scale)
        cr.translate(-400, -521)
        cr.push_group()
        self.draw_wilber(cr, t)
        cr.pop_group_to_source()
        cr.paint_with_alpha(min(1.0, jump * 3))

        # and is selected.
        cr.push_group()
        self.draw_ants(cr, t)
        cr.pop_group_to_source()
        cr.paint_with_alpha(ease(t, 1.95, 0.3))
        cr.restore()

    def ellipse(self, cr, x, y, width, height):
        cr.save()
        cr.translate(x + width / 2, y + height / 2)
        cr.scale(width / 2, height / 2)
        cr.new_sub_path()
        cr.arc(0, 0, 1, 0, 2 * math.pi)
        cr.restore()

    def draw_wilber(self, cr, t):
        def fill(color):
            cr.set_source_rgb(*rgb(color))
            cr.fill()

        add_path(cr, WILBER)
        fill('#837664')
        add_path(cr, NOSE)
        fill('#1A1A1A')
        self.ellipse(cr, 297, 517, 16, 19)
        fill('#CFCFCF')

        # The brush he always has in his mouth
        cr.save()
        cr.translate(450, 567)
        cr.rotate(math.radians(-62))
        add_path(cr, 'M -4,-22 L 4,-22 L 4.5,26 L -4.5,26 z')
        fill('#F28A24')
        add_path(cr, 'M -4.8,24 L 4.8,24 L 5.4,36 L -5.4,36 z')
        fill('#D8D8D8')
        add_path(cr, 'M -5.4,36 L 5.4,36 C 9,46 4,52 0,60 C -4,52 -9,46 -5.4,36 z')
        fill('#1A1A1A')
        cr.restore()

        cr.set_line_width(5)
        cr.set_source_rgb(*rgb('#1A1A1A'))
        add_path(cr, SMILE)
        cr.stroke()

        # He blinks now and then.
        blink = (t - 3.0) % 4.2
        opened = abs(blink - 0.12) / 0.12 if t > 3 and blink < 0.24 else 1.0
        cr.save()
        cr.translate(0, 521)
        cr.scale(1, max(0.08, opened))
        cr.translate(0, -521)
        for x, y, size, color in ((342, 499, 43, '#FFFFFF'),
                                  (385, 491, 58, '#FFFFFF'),
                                  (359, 513, 18, '#1A1A1A'),
                                  (405, 509, 26, '#1A1A1A'),
                                  (368, 515, 6, '#FFFFFF'),
                                  (419, 512, 8, '#FFFFFF')):
            self.ellipse(cr, x, y, size, size)
            fill(color)
        cr.restore()

    def draw_ants(self, cr, t):
        """One selection around all of Wilber, not one for each of his parts."""
        parts = [lambda: add_path(cr, WILBER), lambda: add_path(cr, NOSE),
                 lambda: self.ellipse(cr, 342, 499, 43, 43),
                 lambda: self.ellipse(cr, 385, 491, 58, 58)]
        cr.set_line_cap(self.cairo.LINE_CAP_BUTT)
        cr.set_line_width(4.8)
        for part in parts:
            part()
            cr.set_dash([])
            cr.set_source_rgb(1, 1, 1)
            cr.stroke_preserve()
            cr.set_dash([7.7, 7.7], -t * 17)
            cr.set_source_rgb(0, 0, 0)
            cr.stroke()
        cr.set_dash([])
        cr.set_operator(self.cairo.OPERATOR_CLEAR)
        for part in parts:
            part()
            cr.fill()
        cr.set_operator(self.cairo.OPERATOR_OVER)


# ---- The installation --------------------------------------------------------

def remove(path):
    try:
        os.unlink(path)
    except OSError:
        pass


def write(path, text):
    try:
        with open(path, 'w', encoding='utf-8') as file:
            file.write(text)
    except OSError:
        pass


def is_running(pid):
    try:
        with open(f'/proc/{pid}/stat', 'rb') as file:
            # The name before it can have any character in it.
            state = file.read().rpartition(b')')[2].split()[0]
        # One which has ended, but nobody has asked how, is not running.
        return state not in (b'Z', b'X')
    except (OSError, IndexError):
        return False


def clean_environment():
    """What the AppImage of this script added must not reach the new one: see
    gimp_updater_clean_environment()."""
    appdir = os.environ.get('APPDIR')
    environment = {}
    for name, value in os.environ.items():
        if name in ('APPIMAGE', 'APPDIR', 'ARGV0', 'OWD', 'GTK_MODULES',
                    'GIO_EXTRA_MODULES', 'GTK_USE_PORTAL',
                    'PYTHONDONTWRITEBYTECODE'):
            continue
        if appdir and appdir in value:
            value = ':'.join(part for part in value.split(':')
                             if part and appdir not in part)
            if not value:
                continue
        environment[name] = value
    return environment


class Installer:
    def __init__(self, settings, use_window):
        with open(settings, encoding='utf-8') as file:
            config = json.load(file)

        self.pid = config['pid']
        self.package = config['installer']
        self.sha256 = config['sha256']
        self.target = config['target']
        self.relaunch = config['relaunch']
        self.texts = config['texts']
        self.use_window = use_window

        # The version which is replaced stays next to the new one.
        self.previous = self.target + '.previous'
        self.temporary = self.target + '.update'

        # What GIMP and this script tell each other. "install-running" holds the
        # process ID of this script as long as it works, "install-window" as long
        # as its window is up: a GIMP opened meanwhile quits, and brings the
        # window forward (gimp_updater_yield_to_installer).
        work = config['workDir']
        self.marker = os.path.join(work, 'started-ok')
        self.result = os.path.join(work, 'install-result')
        self.running = os.path.join(work, 'install-running')
        self.request = os.path.join(work, 'relaunch-after-install')
        self.window_marker = os.path.join(work, 'install-window')

        self.window = None
        self.has_display = bool(os.environ.get('DISPLAY') or
                                os.environ.get('WAYLAND_DISPLAY'))
        self.step = (0.0, 0.04, 3.0, time.monotonic())

    def run(self):
        write(self.running, str(os.getpid()))
        try:
            remove(self.result)
            remove(self.window_marker)
            self.open_window()
            return self.install()
        finally:
            remove(self.running)
            remove(self.window_marker)

    def open_window(self):
        # Everything below works without the window as well.
        if not self.use_window:
            return
        try:
            self.window = Window(self.texts, self.target)
            write(self.window_marker, str(os.getpid()))
        except Exception as error:
            print('no window:', error, file=sys.stderr)
            self.window = None

    def pump(self, seconds):
        """Runs the window for a while, or only waits when there is none."""
        if not self.window:
            time.sleep(max(0, seconds))
            return
        if os.path.exists(self.request):
            # GIMP was opened meanwhile: show where the update is instead.
            remove(self.request)
            self.window.bring_forward()
        self.window.pump(seconds)

    def set_step(self, start, end, seconds, status, detail=''):
        """One stretch of the bar, which is expected to take some seconds."""
        self.step = (start, end, seconds, time.monotonic())
        if self.window:
            self.window.goal = max(self.window.goal, start)
            self.window.set_step(status, detail)

    def set_fraction(self, fraction):
        """Where there is no progress, the bar creeps so that it never looks
        stuck, and stops short of the end until the step is really over."""
        if self.window:
            start, end, seconds, since = self.step
            creep = 0.92 * (1 - math.exp((since - time.monotonic()) / seconds))
            part = max(min(fraction, 0.98), creep)
            self.window.goal = max(self.window.goal, start + (end - start) * part)

    def copy(self, source, target):
        """Returns the checksum of what was written."""
        checksum = hashlib.sha256()
        size = max(1, os.path.getsize(source))
        written = 0
        with open(source, 'rb') as old, open(target, 'wb') as new:
            while True:
                data = old.read(CHUNK)
                if not data:
                    break
                new.write(data)
                checksum.update(data)
                written += len(data)
                self.set_fraction(0.8 * written / size)
                self.pump(0)
            new.flush()

            # Takes a while on slow disks, and the window must not stop.
            errors = []

            def sync():
                try:
                    os.fsync(new.fileno())
                except OSError as error:
                    errors.append(error)

            thread = threading.Thread(target=sync)
            thread.start()
            while thread.is_alive():
                self.set_fraction(0.8)
                self.pump(0.05)
            if errors:
                raise errors[0]
        return checksum.hexdigest()

    def take_over(self, source, target):
        """Gives the file another name which it keeps after the first one is gone,
        with a copy only if the file system can't do it."""
        remove(self.temporary)
        try:
            os.link(source, self.temporary)
        except OSError:
            self.copy(source, self.temporary)
            os.chmod(self.temporary, stat.S_IMODE(os.stat(source).st_mode))
        os.replace(self.temporary, target)

    def install(self):
        texts = self.texts

        # ---- 1. GIMP closes
        self.set_step(0.0, 0.04, 3, texts['Closing'])
        while is_running(self.pid):
            self.pump(0.2)
            self.set_fraction(0)

        try:
            # ---- 2. Keep the version being replaced
            self.set_step(0.04, 0.15, 1, texts['Backup'], texts['BackupDetail'])
            self.pump(0.3)
            mode = stat.S_IMODE(os.stat(self.target).st_mode)
            self.take_over(self.target, self.previous)
            remove(self.marker)

            # ---- 3. The new file, next to the old one first: whoever starts
            # GIMPCraft meanwhile gets the one or the other, never a part.
            # It was checked when it was downloaded, but that may be days ago.
            self.set_step(0.15, 0.97, 4, texts['Installing'],
                          texts['InstallingDetail'])
            self.pump(0.3)
            if self.copy(self.package, self.temporary) != self.sha256:
                remove(self.temporary)
                remove(self.package)
                return self.fail('changed', texts['FailedChangedDetail'])
            os.chmod(self.temporary, mode | stat.S_IRUSR | stat.S_IXUSR)
            os.replace(self.temporary, self.target)
        except OSError as error:
            print(error, file=sys.stderr)
            remove(self.temporary)
            return self.fail('copy', texts['FailedCopyDetail'])

        write(self.result, 'ok')
        # The copy started from here on is the new one, not a start to hold back.
        remove(self.running)
        remove(self.package)

        # ---- 4. Done
        if self.window:
            remove(self.request)
            self.window.show_end(texts['DoneTitle'], texts['Done'],
                                 texts['DoneDetail'], True)
            action, process = self.wait_choice()
            if action != 'close':
                self.watch(process)
        elif ((self.relaunch or os.path.exists(self.request)) and
              self.has_display):
            # Without the window, GIMP is only started if that was asked for: by
            # "Restart and Update Now", or by opening GIMP meanwhile.
            remove(self.request)
            self.watch(self.start())
        return 0

    def fail(self, reason, detail):
        write(self.result, 'failed:' + reason)
        remove(self.running)
        if self.window:
            self.window.show_end(self.texts['FailedTitle'], self.texts['Failed'],
                                 detail, False)
            self.wait_choice()
        elif ((self.relaunch or os.path.exists(self.request)) and
              self.has_display):
            remove(self.request)
            self.start()
        return 1

    def start(self):
        try:
            return subprocess.Popen([self.target], env=clean_environment(),
                                    cwd=os.path.expanduser('~'),
                                    stdin=subprocess.DEVNULL,
                                    stdout=subprocess.DEVNULL,
                                    stderr=subprocess.DEVNULL,
                                    start_new_session=True)
        except OSError as error:
            print(error, file=sys.stderr)
            return None

    def find_gimp(self):
        """A GIMP which was started from the installed file, not by this script."""
        wanted = b'APPIMAGE=' + os.fsencode(self.target)
        for name in os.listdir('/proc'):
            if not name.isdigit():
                continue
            try:
                program = os.path.basename(os.readlink(f'/proc/{name}/exe'))
                if not re.match(r'gimp-\d', program):
                    continue
                with open(f'/proc/{name}/environ', 'rb') as file:
                    if wanted in file.read().split(b'\0'):
                        return int(name)
            except OSError:
                pass
        return None

    def wait_choice(self):
        """Waits for Open GIMPCraft or Close. GIMP opened some other way, from the
        menu or with an image, counts as Open."""
        process = None
        tick = 0
        while not self.window.action:
            self.pump(0.12)
            tick += 1
            if tick % 5 == 0:
                process = self.find_gimp()
                if process:
                    self.window.action = 'running'
        self.window.hide()
        if self.window.action == 'open':
            process = self.start()
        return self.window.action, process

    def watch(self, process):
        """The new copy has to say it started: it writes a file 8 seconds later. If
        it is gone without that, the previous version is put back."""
        def ended():
            if isinstance(process, int):
                return not is_running(process)
            return process is None or process.poll() is not None

        end = time.monotonic() + START_TIMEOUT
        while time.monotonic() < end:
            if os.path.exists(self.marker):
                return
            if ended():
                break
            self.pump(0.5)

        # Still running but slow to say so: leave it.
        if os.path.exists(self.marker) or not ended():
            return

        # Closed by the user right away, or because another GIMP was open already
        # and took over, or by the end of the session: that is not a crash.
        if (isinstance(process, subprocess.Popen) and
                process.returncode in (0, -signal.SIGTERM, -signal.SIGHUP,
                                       -signal.SIGINT)):
            return

        try:
            self.take_over(self.previous, self.target)
        except OSError as error:
            print(error, file=sys.stderr)
            remove(self.temporary)
            return
        write(self.result, 'rolledback')
        self.start()


if __name__ == '__main__':
    sys.exit(Installer(sys.argv[1], '--no-window' not in sys.argv[2:]).run())
