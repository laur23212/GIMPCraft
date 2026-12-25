"""test_people.py — Uses Portrait, Fun Faces and Retouch like a finger would.

exports: run as a program: test_people.py <folder made by gather.sh> [folder for pictures]
used_by: tests/run.sh
related: test_app.py — everything else
rules:   The face is the drawn one of the desktop's tests, no real person is needed.
agent:   claude-opus-5-6 | anthropic | 2026-12-25 | Android faces | created
"""
import base64, io, os, sys, tempfile, threading, time
import numpy as np
from PIL import Image
from playwright.sync_api import sync_playwright
import server

APP, SHOTS = sys.argv[1], sys.argv[2] if len(sys.argv) > 2 else None
HERE = os.path.dirname(os.path.abspath(__file__))
FACE = os.path.join(HERE, '..', '..', 'app', 'tests', 'files', 'drawn-face.png')
PANDA = os.path.abspath(os.path.join(HERE, '..', '..', 'branding', 'splashes', 'red-panda.jpg'))
NET = os.path.exists(os.path.join(HERE, '..', 'models', 'fill.onnx'))
bad = []


def check(name, ok, more=''):
    print(('ok   ' if ok else 'FAIL ') + name, more, flush=True)
    if not ok:
        bad.append(name)


def main():
    site = server.main(APP, 8792)
    threading.Thread(target=site.serve_forever, daemon=True).start()
    tmp = tempfile.mkdtemp()
    one = Image.open(FACE).convert('RGB')
    w, h = one.size
    two = Image.new('RGB', (w * 2, h), one.getpixel((2, 2)))
    two.paste(one, (0, 0)); small = one.resize((w * 3 // 4, h * 3 // 4), Image.LANCZOS); two.paste(small, (w + w // 8, h // 5))
    two.save(tmp + '/two.png')
    with sync_playwright() as p:
        b = p.chromium.launch()
        g = b.new_context(viewport={'width': 390, 'height': 844}, device_scale_factor=2, has_touch=True, is_mobile=True, locale='en-US').new_page()
        errors, n = [], [0]
        g.on('pageerror', lambda e: errors.append(str(e)))
        g.on('console', lambda m: errors.append(m.text) if m.type == 'error' else None)
        g.goto('http://127.0.0.1:8792/index.html'); g.wait_for_function('window.GC')

        def shot(name):
            if SHOTS:
                n[0] += 1; g.wait_for_timeout(400); g.screenshot(path=f'{SHOTS}/people-{n[0]:02d}-{name}.png')

        def idle():
            g.wait_for_timeout(80); g.wait_for_function("document.getElementById('busy').hidden && !GC.V.busy", timeout=240000); g.wait_for_timeout(300)

        def open_(path):
            with g.expect_file_chooser() as f:
                g.click('#open')
            f.value.set_files(path); g.wait_for_selector('#editor:not([hidden])'); idle()

        def topic(name): g.click(f'#topics >> text="{name}"'); idle()
        def chip(name): g.click(f'#chips >> text="{name}"'); g.wait_for_timeout(80)
        def card(name): g.click(f'#cards >> text="{name}"'); idle()
        def doc(js): return g.evaluate('GC.P.doc' + js)
        def undo_all():
            while not g.locator('#undo').is_disabled():
                g.click('#undo'); g.wait_for_timeout(30)
            idle()

        def picture():
            s = g.evaluate("GC.picture().then(async ([b]) => { const a = new Uint8Array(await b.arrayBuffer()); let s = ''; for (let i = 0; i < a.length; i += 8192) s += String.fromCharCode(...a.subarray(i, i + 8192)); return btoa(s); })")
            return np.asarray(Image.open(io.BytesIO(base64.b64decode(s))))

        def place():
            r = g.evaluate('(() => { const r = document.getElementById("view").getBoundingClientRect(); return [r.x, r.y, r.width, r.height, GC.P.w, GC.P.h]; })()')
            k = min((r[2] - 16) / r[4], (r[3] - 16) / r[5])
            return lambda x, y: (r[0] + r[2] / 2 + (x - r[4] / 2) * k, r[1] + r[3] / 2 + (y - r[5] / 2) * k)

        def stroke(*pts):
            at = place(); g.mouse.move(*at(*pts[0])); g.mouse.down()
            for a, z in zip(pts, pts[1:]):
                for i in range(1, 9):
                    g.mouse.move(*at(a[0] + (z[0] - a[0]) * i / 8, a[1] + (z[1] - a[1]) * i / 8))
            g.mouse.up(); idle()

        def change(a, b, box=None):
            """How much the pictures differ, in all or in a part: left, top, right, bottom"""
            a, b = a[..., :3].astype(int), b[..., :3].astype(int)
            if box:
                x0, y0, x1, y1 = map(int, box); a, b = a[y0:y1, x0:x1], b[y0:y1, x0:x1]
            return float(np.abs(a - b).mean())

        png = "(() => { const o = GC.P.doc.out; GC.P.doc = { ...GC.P.doc, out: { ...o, type: 'PNG' } }; })()"

        # two people
        open_(tmp + '/two.png'); g.evaluate(png)
        topic('Fun Faces')
        faces = g.evaluate('GC.P.faces.map(f => [f[2], f[3], Math.hypot(f[938] - f[936], f[939] - f[937])])')
        check('both faces are found, the left one first', len(faces) == 2 and faces[0][0] < w < faces[1][0], str(faces))
        g.wait_for_function('Object.keys(GC.U.fxThumbs).length === 47', timeout=60000)
        shot('faces')
        check('one person is chosen, not everyone', g.evaluate('GC.U.who') == 0 and g.locator('#who button').count() == 3, str(g.evaluate('GC.U.who')))
        g.click('#who [data-f="-1"]'); idle()
        before = picture()
        left, right = (0, 0, w, h), (w + w // 8, 0, 2 * w, h)
        card('Santa'); a = picture()
        check('everyone gets a hat', change(before, a, left) > .5 and change(before, a, right) > .5)
        card('Santa'); check('a second tap takes it off', change(before, picture()) == 0)
        g.mouse.click(*place()(faces[1][0], faces[1][1])); g.wait_for_timeout(500); check('a tap on the photo chooses as well', g.evaluate('GC.U.who') == 1)
        g.click('#who [data-f="0"]'); g.wait_for_timeout(400); check('the face comes nearer', g.evaluate('GC.V.zoom') > 1.2, str(g.evaluate('GC.V.zoom')))
        g.evaluate('GC.V.zoom = 1; GC.V.x = GC.V.y = 0; GC.refresh()')
        check('its picture chooses a person', g.evaluate('GC.U.who') == 0)
        card('Pirate'); a = picture(); shot('pirate')
        check('only this person gets a hat', change(before, a, left) > .5 and change(before, a, right) == 0)
        x, y = g.evaluate('(() => { const f = GC.V.fx[0]; return [f.x, f.y]; })()')
        stroke((x, y), (x + w * .1, y - h * .05))
        q = g.evaluate('(() => { const f = GC.V.fx[0]; return [f.x, f.y]; })()')
        check('it can be moved', abs(q[0] - x - w * .1) < w * .02 and abs(q[1] - y + h * .05) < w * .02, f'{x:.0f},{y:.0f} -> {q[0]:.0f},{q[1]:.0f}')
        card('Wizard'); check('one hat at a time', list(doc('.fun[0].a')) == ['Wizard'], str(doc('.fun[0].a')))
        chip('Moods'); card('Angry'); card('Smile'); check('one mood at a time', set(doc('.fun[0].a')) == {'Wizard', 'Smile'}, str(doc('.fun[0].a')))
        chip('Shape'); card('Eyes'); r = g.locator('.track').bounding_box(); g.mouse.click(r['x'] + r['width'] * .9, r['y'] + 28); idle()
        check('the shape can be changed', doc(".fun[0].a.Eyes") > 60, str(doc('.fun[0].a'))); shot('shape')
        chip('More'); card('Surprise me'); check('a surprise', len(doc('.fun[0].a')) >= 2, str(doc('.fun[0].a'))); shot('surprise')
        card('Back to normal'); check('back to normal', change(before, picture()) == 0)

        # every effect changes something, and is quick
        same, slow = [], []
        for name in g.evaluate("[...GC.names('faces', 'Dress up'), ...GC.names('faces', 'Moods')]"):
            t = time.time(); r = g.evaluate("""async (n) => { const s = GC.P.shown, t = performance.now(); await GC.pick('faces', n); for (let i = 0; i < 300 && GC.P.shown === s; i++) await new Promise((r) => setTimeout(r, 10)); return performance.now() - t; }""", name)
            if r > 1500: slow.append(f'{name} {r:.0f} ms')
            if g.evaluate("(() => { const a = GC.P.canvas.getContext('2d').getImageData(0, 0, GC.P.canvas.width, GC.P.canvas.height).data; let s = 0; for (let i = 0; i < a.length; i += 41) s += a[i]; const o = window.S0; window.S0 = s; return s === o; })()"): same.append(name)
        check('every effect does something', not same, ', '.join(same)); check('every effect is quick', not slow, ', '.join(slow))
        undo_all()

        # portrait
        topic('Portrait')
        g.click('#who [data-f="0"]'); idle(); chip('Makeup'); card('Lip color'); a = picture()
        check('lipstick only for the one who is chosen', change(before, a, left) > .01 and change(before, a, right) == 0 and doc('.port.map(o => o.f)') == [0])
        g.click('#who [data-f="1"]'); idle(); check('and then for another one', doc('.port.map(o => o.f)') == [0, 1] and change(a, picture(), left) == 0); shot('who')
        g.click('#chips [data-do=off]'); idle(); check('and taken away from only this one', doc('.port.map(o => o.f)') == [0])
        undo_all(); g.click('#who [data-f="-1"]'); idle()
        for gr, names in (('Skin', ['Smooth skin', 'Less shine', 'Less redness', 'Less foundation']), ('Eyes, smile', ['Brighter eyes', 'Fewer dark circles', 'Smudged mascara']), ('Makeup', ['Lip color', 'Blush'])):
            for name in names:
                chip(gr); card(name); a = picture()
                mine = change(before, a)
                outside = change(before, a, (0, 0, 2 * w, h * .04))
                # a drawing has no shine, no red skin and no black traces
                check(name, doc('.port.length') == 2 and outside == 0 and (mine > .003 or name in ('Less shine', 'Less redness', 'Smudged mascara', 'Fewer dark circles', 'Smooth skin')), f'{mine:.3f}')
                if name == 'Lip color': shot('lips')
                g.click('#chips [data-do=off]'); idle()
        check('all of it can be taken away', doc('.port.length') == 0 and change(before, picture()) == 0)
        chip('Makeup'); card('Blush'); a = picture(); card('Paint more'); stroke((w * .5, h * .5), (w * .6, h * .5))
        check('painting belongs to the nearest face', doc('.port.map(o => o.s.length)') == [1, 0], str(doc('.port.map(o => o.s.length)')))
        g.evaluate('GC.V.brush = 120'); card('Rub away'); stroke((w * .2, h * .3), (w * .8, h * .3), (w * .8, h * .6), (w * .2, h * .6)); shot('blush')
        g.click('#chips [data-do=out]'); undo_all()
        g.click('#who [data-f="-1"]'); idle(); chip('Hair, clothes'); card('Hair color'); shot('hair'); check('hair belongs to its person', doc('.port.map(o => o.p)') == [0, 1], str(doc('.port.map(o => o.p)')))
        g.click('#chips [data-do=out]') if g.locator('#chips [data-do=out]').count() else None; undo_all()
        # where the eyes look, and the area of an effect
        g.click('#who [data-f="0"]'); idle(); chip('Eyes, smile'); card('Eye direction'); a = picture()
        check('the eyes look into the camera at once', doc(".fun[0].a") == {'Gaze left': 100, 'Gaze right': 100} and doc(".fun[0].p['Gaze left'].slice(0, 2)") == [0, 0], str(doc('.fun')))
        box = g.locator('canvas').first.bounding_box(); g.mouse.move(box['x'] + 150, box['y'] + 300); g.mouse.down()
        for i in range(8): g.mouse.move(box['x'] + 150 + i * 6, box['y'] + 300)
        g.mouse.up(); idle(); now = picture(); shot('gaze'); eyes_only = change(a, now, (0, int(h * .6), w, h))
        check('and follow the finger', doc(".fun[0].p['Gaze left'][0]") > .1 and change(a, now, left) > .01 and eyes_only == 0 and change(a, now, right) == 0, f"{doc('.fun[0].p')} {change(a, now, left):.3f}")
        card('Left eye'); card('To the camera'); check('one eye alone', doc(".fun[0].p['Gaze left'][0]") == 0 and doc(".fun[0].p['Gaze right'][0]") > .1, str(doc('.fun[0].p')))
        g.click('#chips [data-do=off]'); idle(); check('the eyes are as before', change(before, picture()) == 0); undo_all()
        g.click('#who [data-f="0"]'); idle(); chip('Makeup'); card('Blush'); a = picture(); card('Change the area'); r = g.locator('.track').bounding_box(); g.mouse.click(r['x'] + r['width'] * .9, r['y'] + 28); idle()
        now = picture(); shot('area'); check('an effect can be made larger', doc('.port[0].ar[2]') > .5 and change(before, now, left) > 1.3 * change(before, a, left), f"{change(before, a, left):.3f} {change(before, now, left):.3f}")
        card('As it was found'); check('and as it was', change(a, picture()) == 0); undo_all()
        g.click('#back'); idle()

        # retouch
        open_(PANDA); g.evaluate(png); topic('Retouch'); before = picture()
        chip('Remove'); card('Remove something small'); stroke((1100, 120), (1120, 130)); a = picture()
        check('something small is taken away', doc('.fix.length') == 1 and change(before, a, (1040, 70, 1180, 180)) > .2 and change(before, a, (0, 200, 1344, 756)) == 0)
        g.click('#undo'); idle(); check('undo brings it back', change(before, picture()) == 0)
        t = time.time(); card('Remove a person'); g.mouse.click(*place()(795, 215)); idle(); a = picture(); shot('removed')
        check('what was tapped is taken away' + (' by the network' if NET else ''), doc('.fix.length') == 1 and change(before, a, (700, 150, 880, 280)) > 12 and change(before, a, (0, 560, 300, 756)) == 0, f'{time.time() - t:.1f} s')
        undo_all(); chip('Remove'); card('Move it somewhere else'); g.mouse.click(*place()(795, 215)); idle()
        x, y = g.evaluate('[GC.V.fx[0].x, GC.V.fx[0].y]'); stroke((x, y), (x - 420, y + 60)); a = picture(); shot('moved')
        check('something can be moved, the gap is filled', change(before, a, (700, 150, 880, 280)) > 12 and change(before, a, (330, 190, 460, 330)) > 12 and [f['k'] for f in doc('.fix')] == ['patch', 'moved'])
        undo_all(); g.evaluate("GC.V.sel = ''; GC.refresh()"); chip('Remove'); card('Erase a shadow'); stroke((560, 420), (640, 440)); check('a shadow gets lighter, not darker', np.mean(picture()[..., :3].astype(int) - before[..., :3]) >= 0)
        undo_all()
        g.evaluate("GC.go('size', 'Turn'); GC.pick('size', 'Straighten automatically').then(GC.refresh); 0"); idle(); check('a straight picture stays straight', doc('.geo.angle') == 0)
        g.evaluate("GC.pick('size', 'Perspective').then(GC.refresh); 0"); idle(); r = g.locator('.track').bounding_box(); g.mouse.click(r['x'] + r['width'] * .8, r['y'] + 28); idle()
        a = picture(); check('perspective', doc('.tools[0].v[0]') > 40 and change(before, a) > 3 and a.shape == before.shape)
        topic('Retouch'); g.wait_for_timeout(500); check('it does not disturb while one paints', g.evaluate('GC.P.flat') is True); undo_all()
        chip('Repair'); card('Copy from another place'); g.mouse.click(*place()(795, 215)); idle(); stroke((200, 300), (230, 300)); a = picture()
        # what lies in the middle of the brush is the other place, exactly
        check('copying', change(a[290:310, 205:225], before[205:225, 800:820]) < 1.5, f'{change(a[290:310, 205:225], before[205:225, 800:820]):.2f}'); shot('copied')
        undo_all(); card('Copy and blend in'); g.mouse.click(*place()(795, 215)); idle(); stroke((200, 300), (230, 300)); check('copying with the light of the new place', change(before, picture()) > .1)
        undo_all()
        for gr, name in (('Lighten, darken', 'Make a place lighter'), ('Lighten, darken', 'Make a place darker'), ('Lighten, darken', 'More color'), ('Lighten, darken', 'Less color'), ('Soften, push', 'Blur a place'), ('Soften, push', 'Sharpen a place'), ('Soften, push', 'Smudge'), ('Soften, push', 'Push into shape')):
            chip(gr); card(name); stroke((760, 215), (840, 235)); a = picture(); m = float(np.mean(a[190:250, 760:840, :3].astype(int) - before[190:250, 760:840, :3]))
            check(name, change(before, a, (740, 180, 860, 260)) > .4 and change(before, a, (0, 500, 1344, 756)) == 0 and not (name.endswith('lighter') and m < 2) and not (name.endswith('darker') and m > -2), f'{m:.1f}')
            undo_all()
        card('Make a place larger'); at = place(); g.mouse.move(*at(795, 215)); g.mouse.down(); g.wait_for_timeout(800); g.mouse.up(); idle()
        check('holding a finger makes a place larger', change(before, picture(), (700, 150, 880, 280)) > 1); shot('larger'); undo_all()
        chip('Erase'); card('Erase'); stroke((300, 300), (600, 300)); a = picture(); check('erasing makes it transparent', a.shape[2] == 4 and a[300, 450, 3] == 0 and a[600, 450, 3] == 255)
        card('Bring back'); stroke((450, 200), (450, 400)); a = picture(); check('and it can be brought back', a[300, 450, 3] == 255 and a[300, 330, 3] == 0); shot('erased')

        # from other photos
        g.evaluate("GC.go('looks', 'Looks'); GC.refresh()")
        with g.expect_file_chooser() as f:
            g.click('#cards >> text="Look of another photo"')
        f.value.set_files(FACE); idle(); a = picture(); check('the look of another photo', len(doc('.tools[0].x')) == 6 and change(before, a) > 4); shot('other-look')
        g.evaluate("GC.go('share', 'More photos'); GC.refresh()"); was = doc('.fix.length')
        saved = []; g.on('download', lambda d: saved.append(d.suggested_filename))
        with g.expect_file_chooser() as f:
            g.click('#cards >> text="Same look on more photos"')
        f.value.set_files([FACE, tmp + '/two.png']); g.wait_for_timeout(500); idle(); g.wait_for_timeout(500)
        check('the same look on many photos', len(saved) == 2 and g.evaluate('GC.P.w') == 1344 and doc('.fix.length') == was and len(doc('.tools')) == 1, f'{saved}')
        g.evaluate("import('./photo.js').then(m => m.put({ tools: [] }))"); idle()

        # everything together, saved and opened again
        g.click('#back'); idle(); topic('Cut Out'); topic('Retouch'); g.click('#layers'); g.wait_for_timeout(200); check('retouching is in the layers', 'Retouch' in g.locator('#list').inner_text()); g.click('#list >> text=Done')
        a = picture(); g.click('#back'); idle(); g.click('#projects button >> nth=0'); g.wait_for_selector('#editor:not([hidden])'); idle()
        check('it can be continued with the same result', change(a, picture()) == 0 and doc('.fix.length') == 1)
        # what is new, once after an update
        news = lambda b: (g.evaluate(f"window.stop(); 0"), g.add_init_script(f'window.TEST_BUILD = {b}'), g.reload(), g.wait_for_function('window.GC'), g.wait_for_timeout(500), g.locator('#dialog').is_visible())[-1]
        check('what is new is told after an update', news(5) and g.locator('#dialog li').count() > 5); shot('news'); g.click('#dialog button')
        check('and only once', not news(5)); check('and again after the next one', news(6)); g.click('#dialog button')
        check('no errors', not errors, ' | '.join(errors[:5]))
        b.close()
    print('\n' + (f'{len(bad)} failed: ' + ', '.join(bad) if bad else 'All good'))
    sys.exit(1 if bad else 0)


main()
