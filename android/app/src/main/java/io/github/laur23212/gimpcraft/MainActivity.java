/* MainActivity.java — The window of the app: shows ../web, and does what only the phone
 * can do: choose a photo, take one, save, send, find objects and faces.
 *
 * exports: Phone (for web/phone.js)
 * used_by: AndroidManifest.xml
 * rules:   The page only comes from the app itself, and can not use the internet. Only
 *          Updater.java does, to get new versions.
 *          Answers go through phoneAnswer (id, error, value), never block the page.
 *          Files in the cache are deleted when the app starts.
 * agent:   claude-opus-5-6 | anthropic | 2026-12-25 | Android app | created
 */
package io.github.laur23212.gimpcraft;

import android.Manifest;
import android.annotation.SuppressLint;
import android.app.Activity;
import android.content.ActivityNotFoundException;
import android.content.ClipData;
import android.content.ContentResolver;
import android.content.ContentValues;
import android.content.Intent;
import android.content.pm.PackageManager;
import android.graphics.Color;
import android.media.MediaScannerConnection;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.os.Environment;
import android.provider.MediaStore;
import android.util.Base64;
import android.util.Log;
import android.view.View;
import android.webkit.JavascriptInterface;
import android.webkit.RenderProcessGoneDetail;
import android.webkit.ValueCallback;
import android.webkit.WebChromeClient;
import android.webkit.WebResourceRequest;
import android.webkit.WebResourceResponse;
import android.webkit.WebSettings;
import android.webkit.WebView;
import android.webkit.WebViewClient;
import android.window.OnBackInvokedDispatcher;

import androidx.core.content.FileProvider;
import androidx.core.graphics.Insets;
import androidx.core.view.ViewCompat;
import androidx.core.view.WindowInsetsCompat;
import androidx.webkit.WebViewAssetLoader;

import org.json.JSONObject;

import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;

public class MainActivity extends Activity {
    static final String PAGE = "https://appassets.androidplatform.net/app/index.html";
    private static final String TAG = "GIMPCraft";
    private static final int CHOOSE = 1, CAMERA = 2, STORAGE = 3;

    /* one after the other, in this order */
    private final ExecutorService worker = Executors.newSingleThreadExecutor();
    /* downloads take long, nothing else should wait for them */
    private final ExecutorService loader = Executors.newSingleThreadExecutor();
    private Updater updater;
    WebView page;
    private ObjectFinder finder;
    private Networks networks;
    private ValueCallback<Uri[]> chosen;
    private File taken;
    private Uri given;
    private boolean ready;
    private Runnable afterPermission;

    private interface Job {
        String run() throws Exception;
    }

    @Override
    protected void onCreate(Bundle state) {
        super.onCreate(state);
        clean(shared());
        updater = new Updater(getApplicationContext());
        loader.execute(updater::tidy);

        page = new WebView(this);
        page.setBackgroundColor(Color.parseColor("#0B1118"));
        page.setOverScrollMode(View.OVER_SCROLL_NEVER);
        setContentView(page);
        /* not under the bars of the phone, and above the keyboard */
        ViewCompat.setOnApplyWindowInsetsListener((View) page.getParent(), (v, insets) -> {
            Insets i = insets.getInsets(WindowInsetsCompat.Type.systemBars() | WindowInsetsCompat.Type.displayCutout() | WindowInsetsCompat.Type.ime());
            v.setPadding(i.left, i.top, i.right, i.bottom);
            return WindowInsetsCompat.CONSUMED;
        });

        WebSettings settings = page.getSettings();
        settings.setJavaScriptEnabled(true);
        settings.setDomStorageEnabled(true);
        settings.setAllowFileAccess(false);
        settings.setAllowContentAccess(false);
        settings.setTextZoom(100);
        settings.setBlockNetworkLoads(true);

        WebViewAssetLoader assets = new WebViewAssetLoader.Builder()
            .addPathHandler("/given/", path -> give())
            .addPathHandler("/", new WebViewAssetLoader.AssetsPathHandler(this))
            .build();
        page.setWebViewClient(new WebViewClient() {
            @Override
            public WebResourceResponse shouldInterceptRequest(WebView view, WebResourceRequest request) {
                WebResourceResponse r = assets.shouldInterceptRequest(request.getUrl());
                /* older phones don't know these two, and the page needs them */
                if (r != null && String.valueOf(request.getUrl().getPath()).endsWith(".js")) r.setMimeType("text/javascript");
                if (r != null && String.valueOf(request.getUrl().getPath()).endsWith(".wasm")) r.setMimeType("application/wasm");
                return r;
            }

            @Override
            public boolean shouldOverrideUrlLoading(WebView view, WebResourceRequest request) {
                return !PAGE.equals(request.getUrl().toString());
            }

            @Override
            public void onPageFinished(WebView view, String url) {
                /* the page is ready a moment later, when its scripts have run */
                view.evaluateJavascript("new Promise(r => { const t = setInterval(() => { if (window.GC) { clearInterval(t); Phone.ready(); r(); } }, 30); }); 0", null);
            }

            @Override
            public boolean onRenderProcessGone(WebView view, RenderProcessGoneDetail detail) {
                recreate();
                return true;
            }
        });
        page.setWebChromeClient(new WebChromeClient() {
            @Override
            public boolean onShowFileChooser(WebView view, ValueCallback<Uri[]> callback, FileChooserParams params) {
                if (chosen != null) chosen.onReceiveValue(null);
                chosen = callback;
                try {
                    if (params.isCaptureEnabled()) takePhoto();
                    else choosePhoto(params.getMode() == FileChooserParams.MODE_OPEN_MULTIPLE);
                } catch (ActivityNotFoundException | IOException e) {
                    Log.e(TAG, "No app for photos", e);
                    chosen = null;
                    return false;
                }
                return true;
            }
        });
        page.addJavascriptInterface(new Phone(), "Phone");
        if (Build.VERSION.SDK_INT >= 33)
            getOnBackInvokedDispatcher().registerOnBackInvokedCallback(OnBackInvokedDispatcher.PRIORITY_DEFAULT, this::back);

        take(getIntent());
        page.loadUrl(PAGE);
    }

    private void choosePhoto(boolean many) {
        Intent i = new Intent(Intent.ACTION_GET_CONTENT).addCategory(Intent.CATEGORY_OPENABLE).setType("image/*").putExtra(Intent.EXTRA_ALLOW_MULTIPLE, many);

        startActivityForResult(i, CHOOSE);
    }

    private void takePhoto() throws IOException {
        taken = File.createTempFile("photo", ".jpg", shared());
        Uri to = FileProvider.getUriForFile(this, getPackageName() + ".files", taken);
        Intent i = new Intent(MediaStore.ACTION_IMAGE_CAPTURE).putExtra(MediaStore.EXTRA_OUTPUT, to);

        i.setClipData(ClipData.newRawUri("", to));
        i.addFlags(Intent.FLAG_GRANT_WRITE_URI_PERMISSION | Intent.FLAG_GRANT_READ_URI_PERMISSION);
        startActivityForResult(i, CAMERA);
    }

    @Override
    protected void onActivityResult(int request, int result, Intent data) {
        super.onActivityResult(request, result, data);
        ValueCallback<Uri[]> answer = chosen;
        Uri[] uris = null;

        chosen = null;
        if (answer == null) return;
        if (result == RESULT_OK && request == CAMERA && taken != null && taken.length() > 0)
            uris = new Uri[] {FileProvider.getUriForFile(this, getPackageName() + ".files", taken)};
        else if (result == RESULT_OK && request == CHOOSE && data != null) {
            ClipData all = data.getClipData();
            if (all != null) {
                uris = new Uri[all.getItemCount()];
                for (int i = 0; i < uris.length; i++) uris[i] = all.getItemAt(i).getUri();
            } else if (data.getData() != null) uris = new Uri[] {data.getData()};
        }
        answer.onReceiveValue(uris);
    }

    /* photos that other apps send here */
    @Override
    protected void onNewIntent(Intent intent) {
        super.onNewIntent(intent);
        setIntent(intent);
        take(intent);
        if (ready) showGiven();
    }

    private void take(Intent intent) {
        if (intent == null) return;
        Uri uri = null;

        if (Intent.ACTION_SEND.equals(intent.getAction())) {
            ClipData clip = intent.getClipData();
            uri = clip != null && clip.getItemCount() > 0 ? clip.getItemAt(0).getUri() : null;
            if (uri == null) uri = extra(intent);
        } else if (Intent.ACTION_VIEW.equals(intent.getAction()) || Intent.ACTION_EDIT.equals(intent.getAction())) uri = intent.getData();
        /* only what another app really shares, no path into this app */
        if (uri != null && ContentResolver.SCHEME_CONTENT.equals(uri.getScheme()) && !(getPackageName() + ".files").equals(uri.getAuthority())) given = uri;
    }

    @SuppressWarnings("deprecation")
    private static Uri extra(Intent intent) {
        return Build.VERSION.SDK_INT >= 33 ? intent.getParcelableExtra(Intent.EXTRA_STREAM, Uri.class) : (Uri) intent.getParcelableExtra(Intent.EXTRA_STREAM);
    }

    private void showGiven() {
        if (given != null) page.evaluateJavascript("phoneOpen('/given/" + System.nanoTime() + "')", null);
    }

    private WebResourceResponse give() {
        Uri uri = given;

        try {
            InputStream in = uri == null ? null : getContentResolver().openInputStream(uri);
            if (in != null) return new WebResourceResponse(getContentResolver().getType(uri), null, in);
        } catch (IOException | SecurityException e) {
            Log.e(TAG, "The photo can not be read", e);
        }
        return null;
    }

    private void back() {
        page.evaluateJavascript("window.phoneBack ? phoneBack() : false", done -> {
            if (!"true".equals(done)) moveTaskToBack(true);
        });
    }

    /* phones before Android 13, the newer ones use the callback in onCreate */
    @Override
    @SuppressWarnings("deprecation")
    @SuppressLint("GestureBackNavigation")
    public void onBackPressed() {
        back();
    }

    @Override
    protected void onPause() {
        page.evaluateJavascript("window.phoneAway && phoneAway()", null);
        super.onPause();
    }

    @Override
    protected void onDestroy() {
        worker.shutdown();
        updater.cancel();
        loader.shutdown();
        page.destroy();
        super.onDestroy();
    }

    @Override
    public void onRequestPermissionsResult(int request, String[] names, int[] results) {
        super.onRequestPermissionsResult(request, names, results);
        Runnable next = afterPermission;

        afterPermission = null;
        if (request == STORAGE && next != null) next.run();
    }

    private File shared() {
        File f = new File(getCacheDir(), "shared");

        if (!f.isDirectory() && !f.mkdirs()) Log.w(TAG, "No folder for photos to share");
        return f;
    }

    private static void clean(File folder) {
        File[] old = folder.listFiles();

        if (old != null) for (File f : old) if (!f.delete()) Log.w(TAG, "Could not delete " + f.getName());
    }

    /* ---- for web/phone.js, called from another thread ---- */

    final class Phone {
        private File file;

        private void answer(int id, Job job) {
            answer(id, worker, job);
        }

        private void answer(int id, ExecutorService on, Job job) {
            on.execute(() -> {
                String error = "", value = "";

                try {
                    value = job.run();
                } catch (Exception | OutOfMemoryError | UnsatisfiedLinkError e) {
                    Log.e(TAG, "Not done", e);
                    error = e instanceof OutOfMemoryError ? "memory" : String.valueOf(e);
                }
                String js = "phoneAnswer(" + id + "," + JSONObject.quote(error) + "," + JSONObject.quote(value) + ")";
                page.post(() -> page.evaluateJavascript(js, null));
            });
        }

        @JavascriptInterface
        public String version() {
            return BuildInfo.version(MainActivity.this);
        }

        /** Grows with every version, also with the ones for trying out. */
        @JavascriptInterface
        public double build() {
            return BuildInfo.build(MainActivity.this);
        }

        @JavascriptInterface
        public void ready() {
            page.post(() -> {
                ready = true;
                showGiven();
            });
        }

        @JavascriptInterface
        public void begin(int id) {
            answer(id, () -> {
                clean(shared());
                file = File.createTempFile("save", "", shared());
                return "";
            });
        }

        @JavascriptInterface
        public void piece(int id, String base64) {
            answer(id, () -> {
                try (OutputStream out = new FileOutputStream(file, true)) {
                    out.write(Base64.decode(base64, Base64.DEFAULT));
                }
                return "";
            });
        }

        @JavascriptInterface
        public void save(int id, String name, String type) {
            if (Build.VERSION.SDK_INT < 29 && checkSelfPermission(Manifest.permission.WRITE_EXTERNAL_STORAGE) != PackageManager.PERMISSION_GRANTED) {
                page.post(() -> {
                    afterPermission = () -> answer(id, () -> store(name, type));
                    requestPermissions(new String[] {Manifest.permission.WRITE_EXTERNAL_STORAGE}, STORAGE);
                });
                return;
            }
            answer(id, () -> store(name, type));
        }

        private String store(String name, String type) throws IOException {
            if (Build.VERSION.SDK_INT < 29) {
                File album = new File(Environment.getExternalStoragePublicDirectory(Environment.DIRECTORY_PICTURES), "GIMPCraft"), to = new File(album, name);
                if (!album.isDirectory() && !album.mkdirs()) throw new IOException("No album");
                copy(new FileOutputStream(to));
                MediaScannerConnection.scanFile(MainActivity.this, new String[] {to.getPath()}, new String[] {type}, null);
                return to.getPath();
            }
            ContentResolver all = getContentResolver();
            ContentValues v = new ContentValues();
            v.put(MediaStore.Images.Media.DISPLAY_NAME, name);
            v.put(MediaStore.Images.Media.MIME_TYPE, type);
            v.put(MediaStore.Images.Media.RELATIVE_PATH, Environment.DIRECTORY_PICTURES + "/GIMPCraft");
            v.put(MediaStore.Images.Media.IS_PENDING, 1);
            Uri uri = all.insert(MediaStore.Images.Media.EXTERNAL_CONTENT_URI, v);
            if (uri == null) throw new IOException("No place for the photo");
            try {
                OutputStream out = all.openOutputStream(uri);
                if (out == null) throw new IOException("No place for the photo");
                copy(out);
            } catch (IOException e) {
                all.delete(uri, null, null);
                throw e;
            }
            v.clear();
            v.put(MediaStore.Images.Media.IS_PENDING, 0);
            all.update(uri, v, null, null);
            return uri.toString();
        }

        private void copy(OutputStream to) throws IOException {
            try (InputStream in = new FileInputStream(file); OutputStream out = to) {
                byte[] part = new byte[1 << 16];
                for (int n; (n = in.read(part)) > 0; ) out.write(part, 0, n);
            }
            if (!file.delete()) Log.w(TAG, "Could not delete the copy");
        }

        @JavascriptInterface
        public void send(int id, String name, String type) {
            answer(id, () -> {
                File named = new File(shared(), new File(name).getName());
                if (!file.renameTo(named)) throw new IOException("Could not name the photo");
                Uri uri = FileProvider.getUriForFile(MainActivity.this, getPackageName() + ".files", named);
                Intent i = new Intent(Intent.ACTION_SEND).setType(type).putExtra(Intent.EXTRA_STREAM, uri).addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION);
                i.setClipData(ClipData.newRawUri("", uri));
                page.post(() -> startActivity(Intent.createChooser(i, null)));
                return "";
            });
        }

        @JavascriptInterface
        public void look(int id, String jpeg) {
            answer(id, () -> {
                if (finder == null) finder = new ObjectFinder(getApplicationContext());
                finder.look(Base64.decode(jpeg, Base64.DEFAULT));
                return "";
            });
        }

        @JavascriptInterface
        public void net(int id, String name, String input) {
            answer(id, () -> {
                if (networks == null) networks = new Networks(getApplicationContext());
                return networks.run(name, Base64.decode(input, Base64.DEFAULT));
            });
        }

        @JavascriptInterface
        public void releases(int id) {
            answer(id, loader, () -> updater.releases());
        }

        @JavascriptInterface
        public void getUpdate(int id, String address, String sha256, double size) {
            answer(id, loader, () -> {
                updater.get(address, sha256, (long) size, n -> page.post(() -> page.evaluateJavascript("phoneProgress(" + n + ")", null)));
                return "";
            });
        }

        @JavascriptInterface
        public void stopUpdate() {
            updater.cancel();
        }

        @JavascriptInterface
        public void installUpdate(int id, String sha256) {
            answer(id, () -> {
                updater.install(MainActivity.this, sha256);
                return "";
            });
        }

        @JavascriptInterface
        public void find(int id, String points) {
            answer(id, () -> finder.find(points));
        }
    }
}
