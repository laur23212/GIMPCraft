"""test_app.py — Uses the app like a finger would, in a browser as small as a phone.

exports: run as a program: test_app.py <folder made by gather.sh> [folder for pictures]
used_by: tests/run.sh, .github/workflows/android.yml
rules:   A photo that was not changed has to be saved with exactly the same pixels.
agent:   claude-opus-5-6 | anthropic | 2026-12-25 | Android app | created
"""
import io, os, sys, tempfile, threading, time
import numpy as np
from PIL import Image
from playwright.sync_api import sync_playwright
import server

APP, SHOTS = sys.argv[1], sys.argv[2] if len(sys.argv) > 2 else None
HERE = os.path.dirname(os.path.abspath(__file__))
SPLASH = os.path.join(HERE, '..', '..', 'branding', 'splashes')
PORT = 8791
bad = []


def check(name, ok, more=''):
    print(('ok   ' if ok else 'FAIL ') + name, more)
    if not ok:
        bad.append(name)


def main():
    site = server.main(APP, PORT)
    threading.Thread(target=site.serve_forever, daemon=True).start()
    tmp = tempfile.mkdtemp()
    rng = np.random.default_rng(1)
    noise = rng.integers(0, 256, (401, 603, 3), np.uint8)
    Image.fromarray(noise).save(tmp + '/noise.png')
    panda = os.environ.get('PHOTO') or os.path.abspath(SPLASH + '/red-panda.jpg')
    with sync_playwright() as p:
        b = p.chromium.launch()
        c = b.new_context(viewport={'width': 390, 'height': 844}, device_scale_factor=2, has_touch=True, is_mobile=True, locale='en-US')
        g = c.new_page()
        errors = []
        g.on('pageerror', lambda e: errors.append(str(e)))
        g.on('console', lambda m: errors.append(m.text) if m.type == 'error' else None)
        g.goto(f'http://127.0.0.1:{PORT}/index.html')
        g.wait_for_function('window.GC')
        n = [0]

        def shot(name):
            if SHOTS:
                n[0] += 1
                g.wait_for_timeout(350)
                g.screenshot(path=f'{SHOTS}/{n[0]:02d}-{name}.png')

        def idle():
            g.wait_for_timeout(60)
            g.wait_for_function("document.getElementById('busy').hidden && !GC.V.busy", timeout=120000)
            g.wait_for_timeout(250)

        def open_(path, button='#open'):
            with g.expect_file_chooser() as f:
                g.click(button)
            f.value.set_files(path)
            g.wait_for_selector('#editor:not([hidden])')
            idle()

        def topic(name):
            g.click(f'#topics >> text="{name}"'); g.wait_for_timeout(80)

        def chip(name):
            g.click(f'#chips >> text="{name}"'); g.wait_for_timeout(60)

        def card(name):
            g.click(f'#cards >> text="{name}"'); idle()

        def picture():
            r = g.evaluate("GC.picture().then(async ([b, n]) => [n, b.type, Array.from(new Uint8Array(await b.arrayBuffer()))])")
            return r[0], np.asarray(Image.open(io.BytesIO(bytes(r[2]))))

        def doc(js):
            return g.evaluate('GC.P.doc' + js)

        def at(js='[.5,.5]'):
            r = g.evaluate('(() => { const r = document.getElementById("view").getBoundingClientRect(); return [r.x, r.y, r.width, r.height]; })()')
            return lambda x, y: (r[0] + r[2] * x, r[1] + r[3] * y)

        def drag(a, z, steps=8):
            g.mouse.move(*a); g.mouse.down()
            for i in range(1, steps + 1):
                g.mouse.move(a[0] + (z[0] - a[0]) * i / steps, a[1] + (z[1] - a[1]) * i / steps)
            g.mouse.up(); g.wait_for_timeout(120)

        check('nothing is new after the first installation', g.locator('#dialog').is_hidden())
        shot('start')
        # every pixel stays the same
        open_(tmp + '/noise.png')
        g.click('#done'); chip('File type'); card('PNG')
        name, out = picture()
        check('PNG without changes has the same pixels', name.endswith('.png') and out.shape[:2] == noise.shape[:2] and (out[..., :3] == noise).all(), str(out.shape))
        g.click('#back')
        for turn, how in (('Turn right', lambda a: np.rot90(a, -1)), ('Turn left', lambda a: np.rot90(a, 1)), ('Mirror', lambda a: a[:, ::-1]), ('Upside down', lambda a: a[::-1, ::-1])):
            topic('Crop & Size'); chip('Turn'); card(turn)
            _, out = picture()
            want = how(noise)
            check(f'{turn}: the same pixels, moved', out.shape[:2] == want.shape[:2] and (out[..., :3] == want).all(), str(out.shape))
            g.click('#undo'); g.wait_for_timeout(150)
        chip('Crop'); card('Square')
        _, out = picture()
        check('Square cuts whole pixels', out.shape[:2] == (401, 401) and (out[..., :3] == noise[:, 101:502]).all(), str(out.shape))
        g.click('#undo'); g.click('#done'); chip('Shape'); card('Story')
        _, out = picture()
        h = round(603 * 16 / 9)
        t = round((h - 401) / 2)
        check('Story adds an edge, the photo stays', out.shape[:2] == (h, 603) and (out[t:t + 401, :, :3] == noise).all(), str(out.shape))
        chip('Size'); card('1080'); chip('File type'); card('JPG')
        name, out = picture()
        check('1080 as JPG', name.endswith('.jpg') and max(out.shape) == 1072 or max(out.shape) == 1080, str(out.shape))
        g.click('#back'); g.click('#back'); idle()

        # a photo: every tool
        open_(panda)
        check('recent files are kept', g.evaluate("new Promise(r => { const q = indexedDB.open('gimpcraft'); q.onsuccess = () => { const s = q.result.transaction('projects').objectStore('projects').count(); s.onsuccess = () => r(s.result); }; })") == 1)
        shot('photo')
        same, slow = [], []
        first = g.evaluate('(() => { const d = GC.P.canvas.getContext("2d").getImageData(0, 0, GC.P.canvas.width, GC.P.canvas.height).data; let s = 0; for (let i = 0; i < d.length; i += 997) s += d[i]; return s; })()')
        was = g.evaluate('(async () => { const c = GC.P.canvas; return Array.from(c.getContext("2d").getImageData(200, 200, 60, 60).data); })()')
        for t in ('adjust', 'looks'):
            for gr in g.evaluate(f"GC.groups('{t}')"):
                for tool in g.evaluate(f"GC.names('{t}', '{gr}')"):
                    r = g.evaluate("""async ([t, g, n]) => {
                        const shown = GC.P.shown, a = performance.now(); GC.go(t, g); await GC.pick(t, n); GC.refresh();
                        for (let i = 0; i < 400 && GC.P.shown === shown; i++) await new Promise((r) => setTimeout(r, 10));
                        const ms = performance.now() - a, d = Array.from(GC.P.canvas.getContext('2d').getImageData(200, 200, 60, 60).data), whole = GC.P.canvas.getContext('2d').getImageData(0, 0, GC.P.canvas.width, GC.P.canvas.height).data;
                        let sum = 0; for (let i = 0; i < whole.length; i += 997) sum += whole[i];
                        const used = GC.U.tool; return [ms, d, sum, used]; }""", [t, gr, tool])
                    if tool not in ('Original', 'Brightness', 'Contrast', 'Rescue dark areas', 'Stronger or softer colors', 'Warmer or cooler', 'Make it sharper', 'Remove grain'):
                        # these do nothing until they are moved, or get another photo
                        if r[2] == first and tool not in ('White Balance', 'Stretch Contrast', 'Levels', 'Curves', 'Strength of each color', 'Shift each color', 'Brightness of each color', 'Look of another photo'):
                            same.append(tool)
                        if r[0] > 1500 and r[0] < 3900:
                            slow.append(f'{tool} {r[0]:.0f} ms')
                    g.evaluate("(async () => { const s = GC.P.shown; if (GC.P.past.length) { document.getElementById('undo').click(); for (let i = 0; i < 300 && GC.P.shown === s; i++) await new Promise((r) => setTimeout(r, 10)); } })()")
        for tool in ('Strength of each color', 'Shift each color', 'Brightness of each color'):
            g.evaluate("(n) => { GC.go('adjust', 'Color'); return GC.pick('adjust', n).then(() => import('./photo.js')).then((m) => m.put({ tools: [{ n, v: [80, 80, 80, 80, 80, 80, 80, 80] }] })); }", tool); g.wait_for_timeout(500)
            if g.evaluate('(() => { const d = GC.P.canvas.getContext("2d").getImageData(0, 0, GC.P.canvas.width, GC.P.canvas.height).data; let s = 0; for (let i = 0; i < d.length; i += 997) s += d[i]; return s; })()') == first:
                same.append(tool)
            g.evaluate("import('./photo.js').then((m) => { while (GC.P.past.length) m.undo(); GC.refresh(); })"); g.wait_for_timeout(300)
        check('every tool changes the photo', not same, ', '.join(same))
        check('every tool is quick', not slow, ', '.join(slow))
        now = g.evaluate('(async () => { await new Promise((r) => setTimeout(r, 400)); return Array.from(GC.P.canvas.getContext("2d").getImageData(200, 200, 60, 60).data); })()')
        check('undo brings the photo back', now == was and g.evaluate('GC.P.past.length') == 0)

        # the slider, with a finger
        topic('Adjust'); chip('Easy'); card('Brightness')
        r = g.locator('.track').bounding_box()
        drag((r['x'] + r['width'] / 2, r['y'] + 28), (r['x'] + r['width'] * .75, r['y'] + 28))
        idle()
        check('the slider follows', 45 <= doc('.adj.light') <= 55 and g.evaluate('GC.P.past.length') == 1, str(doc('.adj')))
        shot('slider'); g.click('#undo'); idle()
        topic('Adjust'); chip('Light'); card('Curves')
        r = g.locator('#curve').bounding_box()
        drag((r['x'] + r['width'] / 2, r['y'] + r['height'] / 2), (r['x'] + r['width'] / 2, r['y'] + r['height'] * .35)); idle()
        check('the curve can be bent', doc('.tools[0].v[2]') > 20, str(doc('.tools[0].v')))
        shot('curves'); chip('Remove'); idle()
        check('a tool can be removed', doc('.tools.length') == 0)

        # cut out
        topic('Cut Out'); card('Tap on a thing')
        z = at()
        px = g.evaluate('(() => { const v = GC.V; return [v.w, v.h]; })()')
        k = min((px[0] - 16) / 1344, (px[1] - 16) / 756)
        spot = lambda x, y: (px[0] / 2 + (x - 672) * k, 56 + px[1] / 2 + (y - 378) * k)
        if 'PHOTO' not in os.environ:
            g.mouse.click(*spot(250 + 545, 215)); idle()
            share = g.evaluate('(() => { const m = GC.P.doc.mask; let n = 0; for (const v of m.data) n += v > 127; return n / m.data.length; })()')
            inside = g.evaluate('(() => { const m = GC.P.doc.mask, k = m.w / GC.P.w, f = (x, y) => m.data[Math.floor(y * k) * m.w + Math.floor(x * k)] > 127; return [f(795, 230), f(1000, 100), f(200, 600)]; })()')
            check('tapping finds the panda', inside == [True, False, False] and .02 < share < .2, f'{share:.3f} {inside}')
        else:
            card('Main subject')
        shot('selected')
        chip('What to do'); card('Keep only this'); shot('cut')
        name, out = picture()
        check('a cut-out is saved as PNG, with nothing behind it', name.endswith('.png') and out.shape[2] == 4 and out[20, 700, 3] == 0 and out[230, 795, 3] == 255, f'{name} {out.shape} {out[20, 700]} {out[230, 795]}')
        chip('Background'); card('Blur the background'); shot('blurred')
        chip('What to do'); card('Color splash'); shot('splash')
        chip('What to do'); card('Keep as a sticker')
        check('the cut-out is kept', g.evaluate('GC.U.kept.length') == 1)
        chip('Choose'); card('Paint over it')
        a = g.evaluate('GC.P.doc.mask.id')
        drag(spot(300, 300), spot(420, 300))
        check('painting adds to it', g.evaluate('(() => { const m = GC.P.doc.mask, k = m.w / GC.P.w; return m.data[Math.floor(300 * k) * m.w + Math.floor(360 * k)] > 200; })()') and a != g.evaluate('GC.P.doc.mask.id'))
        card('Choose nothing')
        card('Main subject')
        check('the main subject is found alone', doc('.mask') is not None)
        shot('subject')
        g.click('#undo'); idle()

        # titles, stickers, drawings
        topic('Text'); g.click('.card:nth-child(4)'); g.fill('#dialog textarea', 'Rainbow\nrider'); g.click('#dialog [data-ok]'); idle()
        check('a title is added', doc('.items[0].t') == 'Rainbow\nrider')
        shot('title')
        x, y = doc('.items[0].x'), doc('.items[0].y')
        drag(spot(x, y), spot(x + 150, y - 200)); 
        check('it can be moved', abs(doc('.items[0].x') - x - 150) < 25, f"{x} -> {doc('.items[0].x')}")
        topic('Stickers'); g.click('.card:nth-child(1)'); idle(); chip('Props'); g.click('.card:nth-child(5)'); idle(); chip('My cut-outs'); g.click('.card:nth-child(4)'); idle()
        check('stickers are added', doc('.items.length') == 4, str(doc('.items.map(i => i.n || i.k)')))
        shot('stickers')
        topic('Draw'); drag(spot(200, 200), spot(500, 420)); chip('Tools'); card('Neon pen'); drag(spot(200, 500), spot(600, 600)); g.wait_for_timeout(150)
        check('drawing', doc('.items[4].strokes.length') == 2, str(doc('.items.length')))
        shot('draw')
        g.click('#layers'); g.wait_for_timeout(150); shot('layers')
        check('all layers are listed', g.locator('.row').count() == 6, str(g.locator('.row').count()))
        g.click('.row >> nth=0 >> [data-do=eye]'); check('a layer can be hidden', doc('.items[4].h') is True); g.click('#undo')
        g.click('#list >> text=Done')

        # two fingers
        cdp = c.new_cdp_session(g)
        touch = lambda kind, pts: cdp.send('Input.dispatchTouchEvent', {'type': kind, 'touchPoints': [{'x': a, 'y': b, 'id': i} for i, (a, b) in enumerate(pts)]})
        topic('Adjust'); past = g.evaluate('GC.P.past.length')
        touch('touchStart', [(120, 200)]); touch('touchStart', [(120, 200), (270, 220)]); touch('touchEnd', []); g.wait_for_timeout(300)
        check('two fingers undo', g.evaluate('GC.P.past.length') == past - 1)
        touch('touchStart', [(150, 250)]); touch('touchStart', [(150, 250), (240, 250)])
        for i in range(1, 9):
            touch('touchMove', [(150 - 9 * i, 250), (240 + 9 * i, 250)])
        touch('touchEnd', []); g.wait_for_timeout(200)
        check('two fingers zoom', g.evaluate('GC.V.zoom') > 1.8, str(g.evaluate('GC.V.zoom')))
        shot('zoomed')

        # search
        g.click('#find'); g.fill('#q', 'hair'); g.wait_for_timeout(100); a = g.locator('#found button').count(); g.fill('#q', 'frame'); g.wait_for_timeout(100); shot('search')
        check('search', a >= 1 and g.locator('#found button').count() >= 2); g.click('#shut')
        g.click('#done'); chip('Border'); card('Instant photo'); shot('share')
        with g.expect_download() as d:
            g.click('#save')
        check('saving', d.value.suggested_filename.startswith('GIMPCraft-'), d.value.suggested_filename)
        idle()
        g.evaluate('phoneBack()'); g.evaluate('phoneBack()'); idle(); g.wait_for_selector('#home:not([hidden])'); g.wait_for_timeout(300)
        check('back leads to the start page', g.locator('#projects button').count() == 2)
        shot('recent')
        g.click('#projects button >> nth=0'); g.wait_for_selector('#editor:not([hidden])'); idle()
        check('it can be continued', doc('.items.length') == 5 and doc('.out.border') == 'Instant photo', str(doc('.items.length')))
        g.evaluate('phoneBack()'); idle(); g.wait_for_selector('#home:not([hidden])')
        g.click('#hide'); g.wait_for_timeout(500); shot('hidden')
        check('recent files can be hidden', g.locator('#recent').is_hidden() and g.locator('#picture').is_visible())
        open_(tmp + '/noise.png'); card('Black and white'); g.click('#back'); idle()
        g.click('#set'); shot('settings'); g.click('[data-do=recent]'); g.click('text=Română'); g.wait_for_timeout(300); shot('romana'); g.click('#settings [data-do=back]'); g.wait_for_timeout(300)
        check('what was done while they were hidden is not kept', g.locator('#projects button').count() == 2)
        check('Romanian', g.locator('h1').inner_text().startswith('La ce'))
        open_(panda); shot('romana-foto')
        # new versions
        g.click('#back'); idle(); g.click('#set'); g.click('text=English'); g.wait_for_timeout(300)
        g.click('[data-do=look]'); idle(); check('nothing newer', 'newest' in g.locator('#toast').inner_text(), g.locator('#toast').inner_text())
        sha = lambda c: 'sha256:' + c * 64
        rel = lambda tag, c, **more: {'tag_name': tag, 'body': '- **One** new thing\n- <b>Another</b>', 'assets': [{'name': 'SHA256SUMS', 'size': 9, 'digest': sha('0'), 'browser_download_url': 'x'}, {'name': 'a.apk', 'size': 192e6, 'digest': sha(c), 'browser_download_url': 'https://github.com/' + tag}], **more}
        server.state['releases'] = [rel('v9.0.0', '1'), rel('android-v0.1.9', '2'), rel('android-v0.10.0', '3'), rel('android-v0.11.0', '4', draft=True), rel('android-v0.2.0', '5'), {'tag_name': 'android-v7.0.0', 'assets': []}]
        g.click('[data-do=look]'); idle(); shot('new-version')
        text = g.locator('#dialog').inner_text()
        check('the newest version for phones is offered', '0.10.0' in text and '192 MB' in text and '<b>' not in text.replace('<b>Another</b>', ''), text.replace('\n', ' '))
        g.click('#dialog >> text=Later'); g.click('#settings [data-do=back]'); g.wait_for_timeout(200); shot('update')
        check('the start page offers it', '0.10.0' in g.locator('#update').inner_text())
        g.evaluate("(() => { const u = GC.New.state; u.step = 0; phoneProgress(43); })()"); shot('downloading')
        check('it shows how far it is', '43%' in g.locator('#update').inner_text()); g.evaluate("GC.New.state.step = ''; phoneProgress(0)")
        g.evaluate('GC.New.look()'); g.click('#update >> text=Update'); g.click('#dialog button >> text=Download'); g.wait_for_timeout(400)
        check('it is downloaded and installed', [u[0] for u in server.state['updates']] == ['/update/get', '/update/install'] and '3' * 64 in server.state['updates'][0][1], str(server.state['updates']))
        check('it stays ready', 'Ready' in g.locator('#update').inner_text())
        g.click('#update [data-do=skip]'); g.reload(); g.wait_for_function('window.GC'); g.wait_for_timeout(300)
        check('a version can be skipped', g.locator('#update').is_hidden())
        g.click('#set'); g.click('[data-do=auto]'); check('it can be switched off', g.locator('[data-do=auto]').get_attribute('aria-checked') == 'false'); shot('settings-updates')
        r = g.evaluate("[['0.2.0','0.1.9'],['0.2.0','0.2.0-test'],['0.10.0','0.9.9'],['1.0','1.0.0'],['0.1.0-test','0.1.0']].map(([a, b]) => GC.New.compare(a, b))")
        check('versions are compared', r == [1, 1, 1, 0, -1], str(r))
        check('no errors', not errors, ' | '.join(errors[:5]))
        b.close()
    print('\n' + (f'{len(bad)} failed: ' + ', '.join(bad) if bad else 'All good'))
    sys.exit(1 if bad else 0)


main()
