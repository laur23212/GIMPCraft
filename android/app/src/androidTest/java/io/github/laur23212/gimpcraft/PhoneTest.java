/* PhoneTest.java — Uses the app on a (virtual) phone: gets a photo from another app,
 * changes it, finds an object, saves it, and looks at what was saved.
 *
 * used_by: .github/workflows/android.yml
 * agent:   claude-opus-5-6 | anthropic | 2026-12-25 | Android app | created
 */
package io.github.laur23212.gimpcraft;

import static org.junit.Assert.assertEquals;
import static org.junit.Assert.assertNotNull;
import static org.junit.Assert.assertTrue;

import android.app.Instrumentation;
import android.content.ContentResolver;
import android.content.ContentValues;
import android.content.Context;
import android.content.Intent;
import android.database.Cursor;
import android.graphics.Bitmap;
import android.graphics.BitmapFactory;
import android.net.Uri;
import android.os.SystemClock;
import android.provider.MediaStore;
import android.util.Log;

import androidx.test.ext.junit.runners.AndroidJUnit4;
import androidx.test.platform.app.InstrumentationRegistry;

import org.junit.Test;
import org.junit.runner.RunWith;

import java.io.File;
import java.io.FileOutputStream;
import java.io.InputStream;
import java.io.OutputStream;
import java.util.concurrent.CountDownLatch;
import java.util.concurrent.TimeUnit;

@RunWith(AndroidJUnit4.class)
public class PhoneTest {
    private final Instrumentation phone = InstrumentationRegistry.getInstrumentation();
    private final Context context = phone.getTargetContext();
    private MainActivity app;

    private String js(String code) throws InterruptedException {
        String[] out = new String[1];
        CountDownLatch done = new CountDownLatch(1);

        app.runOnUiThread(() -> app.page.evaluateJavascript(code, r -> {
            out[0] = r;
            done.countDown();
        }));
        assertTrue("The page answers", done.await(60, TimeUnit.SECONDS));
        return out[0];
    }

    private void until(String what, String code, int seconds) throws Exception {
        long end = SystemClock.uptimeMillis() + seconds * 1000L, start = SystemClock.uptimeMillis();

        while (!"true".equals(js("!!(" + code + ")"))) {
            if (SystemClock.uptimeMillis() > end) {
                shot("failed");
                throw new AssertionError(what + " did not happen, toast: " + js("document.getElementById('toast').textContent"));
            }
            SystemClock.sleep(150);
        }
        Log.i("PhoneTest", what + ": " + (SystemClock.uptimeMillis() - start) + " ms");
    }

    private void shot(String name) throws Exception {
        SystemClock.sleep(500);
        Bitmap b = phone.getUiAutomation().takeScreenshot();
        if (b == null) return;
        File folder = context.getExternalFilesDir("shots");
        try (OutputStream out = new FileOutputStream(new File(folder, name + ".png"))) {
            b.compress(Bitmap.CompressFormat.PNG, 100, out);
        }
    }

    @Test
    public void editsAndSavesAPhoto() throws Exception {
        ContentResolver all = context.getContentResolver();
        ContentValues v = new ContentValues();
        v.put(MediaStore.Images.Media.DISPLAY_NAME, "test-photo.jpg");
        v.put(MediaStore.Images.Media.MIME_TYPE, "image/jpeg");
        Uri photo = all.insert(MediaStore.Images.Media.EXTERNAL_CONTENT_URI, v);
        assertNotNull(photo);
        try (InputStream in = context.getAssets().open("app/pictures/6.jpg"); OutputStream out = all.openOutputStream(photo)) {
            byte[] part = new byte[65536];
            for (int n; (n = in.read(part)) > 0; ) out.write(part, 0, n);
        }

        Intent send = new Intent(Intent.ACTION_SEND).setClass(context, MainActivity.class).setType("image/jpeg").putExtra(Intent.EXTRA_STREAM, photo).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK | Intent.FLAG_GRANT_READ_URI_PERMISSION);
        app = (MainActivity) phone.startActivitySync(send);
        until("The page starts", "window.GC", 60);
        until("The photo opens", "GC.P.open && GC.P.w === 1344 && document.getElementById('busy').hidden && GC.U.thumbs.Film", 60);
        shot("1-photo");

        js("GC.go('looks', 'Looks'); GC.pick('looks', 'Golden hour').then(GC.refresh); 0");
        until("A look is calculated", "GC.P.shown > 0", 30);
        shot("2-look");

        js("GC.go('cutout', 'Choose'); GC.refresh(); GC.V.on.tap(795, 215); 0");
        until("The object finder answers", "GC.P.doc.mask && !GC.V.busy", 240);
        String area = js("(() => { const m = GC.P.doc.mask, k = m.w / GC.P.w, f = (x, y) => m.data[Math.floor(y * k) * m.w + Math.floor(x * k)] > 127; return f(795, 230) && !f(1000, 100) && !f(200, 600); })()");
        assertEquals("The panda is found, and only it", "true", area);
        shot("3-found");

        js("GC.go('cutout', 'Background'); GC.pick('cutout', 'Blur the background').then(GC.refresh); 0");
        until("The background is blurred", "GC.P.doc.bg && !GC.V.busy", 30);
        shot("4-blurred");

        js("GC.go('stick', 'Word balloons'); GC.pick('stick', 'Say').then(GC.refresh); 0");
        shot("5-balloon");
        js("document.getElementById('done').click(); 0");
        shot("6-save");
        js("document.getElementById('save').click(); 0");
        until("The photo is saved", "/saved|salvat/i.test(document.getElementById('toast').textContent)", 90);

        try (Cursor c = all.query(MediaStore.Images.Media.EXTERNAL_CONTENT_URI, new String[] {MediaStore.Images.Media._ID, MediaStore.Images.Media.RELATIVE_PATH}, MediaStore.Images.Media.DISPLAY_NAME + " LIKE 'GIMPCraft-%'", null, null)) {
            assertNotNull(c);
            assertTrue("It is in the pictures", c.moveToFirst());
            assertEquals("Pictures/GIMPCraft/", c.getString(1));
            try (InputStream in = all.openInputStream(Uri.withAppendedPath(MediaStore.Images.Media.EXTERNAL_CONTENT_URI, c.getString(0)))) {
                Bitmap b = BitmapFactory.decodeStream(in);
                assertEquals(1344, b.getWidth());
                assertEquals(756, b.getHeight());
            }
        }

        js("phoneBack(); phoneBack(); 0");
        until("Back to the start page", "!document.getElementById('home').hidden && document.querySelectorAll('#projects button').length === 1", 30);
        shot("7-start");

        /* the networks for faces and for filling holes */
        try (InputStream in = phone.getContext().getAssets().open("drawn-face.png")) {
            js("GC.open(new Blob([Uint8Array.from(atob('" + android.util.Base64.encodeToString(all(in), android.util.Base64.NO_WRAP) + "'), c => c.charCodeAt(0))], { type: 'image/png' })); 0");
        }
        until("The face opens", "GC.P.open && GC.P.w === 420 && !GC.V.busy", 60);
        js("GC.go('faces', 'Dress up'); GC.pick('faces', 'Santa').then(GC.refresh); 0");
        until("The face is found", "GC.P.faces && GC.P.faces.length === 1 && GC.P.doc.fun[0]", 120);
        until("It is shown dressed up in every way", "Object.keys(GC.U.fxThumbs).length === 47", 120);
        shot("8-hat");
        js("GC.go('portrait', 'Makeup'); GC.pick('portrait', 'Lip color').then(GC.refresh); 0");
        until("The lips get a color", "GC.P.doc.port.length === 1 && !GC.V.busy", 30);
        shot("9-lips");
        js("GC.net('fill', new Uint8Array(4 * 512 * 512)).then(r => { window.filled = r.picture ? r.picture.length : 1; }, e => { window.filled = String(e); }); 0");
        until("The network that fills holes answers", "window.filled", 300);
        String filled = js("window.filled");
        assertTrue("It draws a picture, or is not in this package: " + filled, filled.equals("786432") || filled.equals("1"));
        Log.i("PhoneTest", "Filled: " + filled);
    }

    /** Everything of an update except the last tap, which belongs to Android. */
    @Test
    public void getsNewVersions() throws Exception {
        /* a small file of a real release, and the checksum GitHub has for it */
        String url = "https://github.com/laur23212/GIMPCraft/releases/download/v1.4.0/SHA256SUMS", sum = "926bdfc3f9a87460d477ebb203188cf76cb70bf5d9d01ac4aa53a7b215143037";
        Updater updater = new Updater(context);
        File folder = new File(context.getFilesDir(), "update"), got = null;
        int[] last = {-1};

        java.net.HttpURLConnection c = (java.net.HttpURLConnection) new java.net.URL(url).openConnection();
        long size = c.getContentLengthLong();
        c.disconnect();
        got = updater.get(url, sum, size, n -> last[0] = n);
        assertEquals("All of it is there", size, got.length());
        assertEquals(100, last[0]);

        /* only a part is there, like after a lost connection */
        File part = new File(folder, sum + ".part");
        assertTrue(got.renameTo(part));
        try (java.io.RandomAccessFile f = new java.io.RandomAccessFile(part, "rw")) {
            f.setLength(size / 2);
        }
        got = updater.get(url, sum, size, n -> last[0] = n);
        assertEquals("It goes on where it stopped", size, got.length());

        refused("Damaged files", "checksum", () -> updater.get(url, sum.replace('9', '8'), size, n -> { }));
        refused("Files from somewhere else", "Not from GIMPCraft", () -> updater.get("https://example.com/a.apk", sum, size, n -> { }));
        File text = got;
        assertTrue("The file is kept only once it is asked for again", updater.get(url, sum, size, n -> { }).isFile());
        refused("What is not an app", "not this app", () -> updater.inspect(text));
        /* the same key, so it gets as far as the version */
        refused("The same version", "older", () -> updater.inspect(new File(context.getPackageCodePath())));
        updater.tidy();
        assertTrue("What is of no use is deleted", !text.exists());

        app = (MainActivity) phone.startActivitySync(new Intent(context, MainActivity.class).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK));
        until("The page starts", "window.GC", 60);
        assertEquals("The page can not use the internet", "true", js("(() => { window.reached = 0; fetch('https://api.github.com/zen').then(() => { window.reached = 1; }, () => { window.reached = 2; }); return true; })()"));
        until("It is refused", "window.reached === 2", 30);
        js("GC.New.look(true).then(f => { window.looked = f ? f.version : 'none'; }, e => { window.looked = String(e); }); 0");
        until("GitHub answers", "window.looked", 60);
        Log.i("PhoneTest", "Newest version for phones: " + js("window.looked"));
        /* Android asks about it. Not before the app has started, it tidies up then */
        File own = new File(folder, "own.apk");
        try (InputStream in = new java.io.FileInputStream(context.getPackageCodePath()); OutputStream out = new FileOutputStream(own)) {
            byte[] some = new byte[1 << 16];
            for (int n; (n = in.read(some)) > 0; ) out.write(some, 0, n);
        }
        app.runOnUiThread(() -> Updater.install(app, own));
        String shown = "";
        for (int i = 0; i < 60 && !shown.contains("packageinstaller"); i++) {
            SystemClock.sleep(500);
            try (InputStream in = new android.os.ParcelFileDescriptor.AutoCloseInputStream(phone.getUiAutomation().executeShellCommand("dumpsys activity activities"))) {
                shown = new String(all(in), "UTF-8");
            }
        }
        shot("10-install");
        assertTrue("Android asks if it may be installed", shown.contains("packageinstaller"));
        assertTrue(own.delete());
    }

    private interface Try {
        void run() throws Exception;
    }

    private static void refused(String what, String why, Try t) throws Exception {
        try {
            t.run();
        } catch (java.io.IOException e) {
            assertTrue(what + ": " + e.getMessage(), String.valueOf(e.getMessage()).contains(why));
            return;
        }
        throw new AssertionError(what + " were not refused");
    }

    private static byte[] all(InputStream in) throws java.io.IOException {
        java.io.ByteArrayOutputStream out = new java.io.ByteArrayOutputStream();
        byte[] part = new byte[65536];
        for (int n; (n = in.read(part)) > 0; ) out.write(part, 0, n);
        return out.toByteArray();
    }
}
