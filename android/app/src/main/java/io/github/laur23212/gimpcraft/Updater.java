/* Updater.java — Gets new versions of the app from its releases on GitHub.
 *
 * exports: releases(), get(), cancel(), inspect(), install(), tidy()
 * used_by: MainActivity.java
 * related: web/updates.js decides which release is newer, and asks the user.
 *          app/gimp-updater.c does the same on the desktop
 * rules:   This is the only code that uses the internet. It only reads, from the two
 *          addresses below, and never sends more than the name of the app.
 *          Nothing is installed without the checksum of GitHub, the name of this app and
 *          the same key. Android asks the user before it installs.
 *          What was downloaded stays, so that it can go on after a lost connection.
 * agent:   claude-opus-5-6 | anthropic | 2026-12-25 | Android updates | created
 */
package io.github.laur23212.gimpcraft;

import android.app.Activity;
import android.content.Context;
import android.content.Intent;
import android.content.pm.PackageInfo;
import android.content.pm.PackageManager;
import android.content.pm.Signature;
import android.net.Uri;
import android.os.Build;

import androidx.core.content.FileProvider;
import androidx.core.content.pm.PackageInfoCompat;

import java.io.ByteArrayOutputStream;
import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.net.HttpURLConnection;
import java.net.URL;
import java.nio.charset.StandardCharsets;
import java.security.MessageDigest;
import java.security.NoSuchAlgorithmException;
import java.util.Arrays;
import java.util.HashSet;
import java.util.Locale;
import java.util.function.IntConsumer;

final class Updater {
    private static final String LIST = "https://api.github.com/repos/laur23212/GIMPCraft/releases?per_page=100";
    private static final String FILES = "https://github.com/laur23212/GIMPCraft/releases/download/";
    private static final int MOST_TEXT = 8 << 20;

    private final Context context;
    private volatile boolean stop;

    Updater(Context context) {
        this.context = context;
    }

    private static HttpURLConnection open(String address, long from) throws IOException {
        HttpURLConnection c = (HttpURLConnection) new URL(address).openConnection();

        c.setConnectTimeout(15000);
        c.setReadTimeout(30000);
        c.setRequestProperty("User-Agent", "GIMPCraft-Android");
        if (from > 0) c.setRequestProperty("Range", "bytes=" + from + "-");
        return c;
    }

    /** The list of all releases, as GitHub gives it. */
    String releases() throws IOException {
        HttpURLConnection c = open(LIST, 0);

        try {
            if (c.getResponseCode() != 200) throw new IOException("GitHub answers " + c.getResponseCode());
            ByteArrayOutputStream all = new ByteArrayOutputStream();
            try (InputStream in = c.getInputStream()) {
                byte[] part = new byte[1 << 15];
                for (int n; (n = in.read(part)) > 0; ) {
                    all.write(part, 0, n);
                    if (all.size() > MOST_TEXT) throw new IOException("Too much");
                }
            }
            return new String(all.toByteArray(), StandardCharsets.UTF_8);
        } finally {
            c.disconnect();
        }
    }

    private File folder() throws IOException {
        File f = new File(context.getFilesDir(), "update");

        if (!f.isDirectory() && !f.mkdirs()) throw new IOException("No folder for the update");
        return f;
    }

    private File file(String sha256) throws IOException {
        if (!sha256.matches("[0-9a-f]{64}")) throw new IOException("Not a checksum");
        return new File(folder(), sha256 + ".apk");
    }

    private static String checksum(File file) throws IOException {
        try (InputStream in = new FileInputStream(file)) {
            MessageDigest d = MessageDigest.getInstance("SHA-256");
            byte[] part = new byte[1 << 16];
            for (int n; (n = in.read(part)) > 0; ) d.update(part, 0, n);
            StringBuilder s = new StringBuilder();
            for (byte b : d.digest()) s.append(String.format(Locale.ROOT, "%02x", b));
            return s.toString();
        } catch (NoSuchAlgorithmException e) {
            throw new IOException(e);
        }
    }

    void cancel() {
        stop = true;
    }

    /** Downloads a file of a release, or the rest of it. progress: 0 to 100 */
    File get(String address, String sha256, long size, IntConsumer progress) throws IOException {
        File done = file(sha256), part = new File(folder(), sha256 + ".part");

        if (!address.startsWith(FILES) || address.contains("..")) throw new IOException("Not from GIMPCraft");
        if (size <= 0) throw new IOException("No size");
        stop = false;
        if (done.isFile()) return done;
        File[] old = folder().listFiles();
        if (old != null) for (File f : old) if (!f.equals(part)) f.delete();
        if (part.length() > size) part.delete();
        if (folder().getUsableSpace() < size - part.length() + (64 << 20)) throw new IOException("space");

        if (part.length() < size) {
            HttpURLConnection c = open(address, part.length());
            try {
                int code = c.getResponseCode();
                if (code != 200 && code != 206) throw new IOException("GitHub answers " + code);
                long have = code == 206 ? part.length() : 0;
                try (InputStream in = c.getInputStream(); OutputStream out = new FileOutputStream(part, code == 206)) {
                    byte[] some = new byte[1 << 16];
                    int shown = -1;
                    for (int n; (n = in.read(some)) > 0; ) {
                        if (stop) throw new IOException("stopped");
                        have += n;
                        if (have > size) break;
                        out.write(some, 0, n);
                        int now = (int) (have * 100 / size);
                        if (now != shown) progress.accept(shown = now);
                    }
                }
            } finally {
                c.disconnect();
            }
        }
        if (part.length() < size) throw new IOException("connection");
        if (!checksum(part).equals(sha256)) {
            part.delete();
            throw new IOException("checksum");
        }
        if (!part.renameTo(done)) throw new IOException("Could not name the update");
        return done;
    }

    @SuppressWarnings("deprecation")
    private static Signature[] signers(PackageInfo p) {
        if (Build.VERSION.SDK_INT >= 28) return p.signingInfo == null ? null : p.signingInfo.getApkContentsSigners();
        return p.signatures;
    }

    /** Is it really a newer version of this app, with the same key? */
    @SuppressWarnings("deprecation")
    void inspect(File file) throws IOException {
        PackageManager all = context.getPackageManager();
        int flags = Build.VERSION.SDK_INT >= 28 ? PackageManager.GET_SIGNING_CERTIFICATES : PackageManager.GET_SIGNATURES;

        try {
            PackageInfo now = all.getPackageInfo(context.getPackageName(), flags), next = all.getPackageArchiveInfo(file.getPath(), flags);
            if (next == null || !now.packageName.equals(next.packageName)) throw new IOException("not this app");
            Signature[] a = signers(now), b = signers(next);
            /* some phones don't tell the key of a file, Android itself compares it anyway */
            if (a != null && b != null && b.length > 0 && !new HashSet<>(Arrays.asList(a)).equals(new HashSet<>(Arrays.asList(b)))) throw new IOException("key");
            if (PackageInfoCompat.getLongVersionCode(next) <= PackageInfoCompat.getLongVersionCode(now)) throw new IOException("older");
        } catch (PackageManager.NameNotFoundException e) {
            throw new IOException(e);
        }
    }

    /** Hands it to Android, which asks the user. */
    static void install(Activity from, File file) {
        Uri uri = FileProvider.getUriForFile(from, from.getPackageName() + ".files", file);

        from.startActivity(new Intent(Intent.ACTION_VIEW).setDataAndType(uri, "application/vnd.android.package-archive").addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION));
    }

    void install(Activity from, String sha256) throws IOException {
        File file = file(sha256);

        if (!file.isFile()) throw new IOException("Nothing was downloaded");
        inspect(file);
        install(from, file);
    }

    /** After an update its file is not needed anymore. */
    void tidy() {
        File[] all = new File(context.getFilesDir(), "update").listFiles((d, n) -> n.endsWith(".apk"));

        if (all != null) for (File f : all) {
            try {
                inspect(f);
            } catch (IOException e) {
                f.delete();
            }
        }
    }
}
