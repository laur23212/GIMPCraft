# GIMPCraft for Android

Easy Mode of GIMPCraft as an app for the phone, made for fingers. All
photos stay on the phone: the page that shows them can not use the internet.

## How it is made

| Folder | What |
|---|---|
| `web/` | The interface: HTML and JavaScript without a framework, shown by a WebView |
| `engine/` | All that is calculated, in C, compiled to WebAssembly. The looks, faces, portraits and healing are the code of the desktop itself: `app/operations/gimpphotolook.h` and `gimpportrait.h`, `app/core/gimpfaceeffects.c`, `gimpinpaint.c` and `gimpfilldetail.h`. `engine/small` has the little of GLib and Cairo they need |
| `app/` | The Android part, in Java: choosing, taking, saving and sending photos, and the networks with ONNX Runtime: objects (SAM 2.1), faces (YuNet and the MediaPipe face mesh) from `data/models`, and filling holes (LaMa) |
| `models.py` | Gets LaMa while the app is built, from the same place as the desktop, and makes it a little smaller. Without it the app still builds, the engine then fills holes itself |
| `tests/` | `run.sh` uses the interface in a browser, `PhoneTest.java` the app on a virtual phone |

`gather.sh` puts the interface, the engine, the fonts of `design-templates` and the
start pictures of `branding` together. Nothing of them is copied by hand.

A photo is never changed. All steps are a small document (`web/photo.js`), and are
calculated again: small for the screen, and with every pixel when it is saved. A
photo that was only turned, mirrored or cropped keeps exactly its pixels.

A new tool is one line in `web/tools.js`, and its name on a page in `web/sheets.js`.
Retouching is in `web/retouch.js`, portraits and funny faces in `web/people.js`.
Romanian words are in `web/ro.js`.

## Build

GitHub does it for every pull request that changes something here. On a computer it
needs JDK 17, the Android SDK, Gradle 8.14 and
`pip install ziglang onnx onnxruntime numpy`:

    cd android && python3 models.py && gradle assembleRelease

## Publish a version

Write the news into `NOTES.md`, then on GitHub: Actions > Android app > Run workflow,
with a version like `0.2.0`. It becomes a
**pre-release**: the desktop versions look for updates in the newest normal release
and would not find their files in one with only an app.

### How phones get it

Once a day the app looks for a newer release called `android-v…` (`web/updates.js`),
and offers it on its start page. `Updater.java` downloads it from GitHub, compares the
checksum, the name of the app and the key, and hands it to Android, which asks the
user. It is the only code that uses the internet, and can be switched off in the
settings. The Play Store does not allow apps to update themselves: a version for it has
to be without `Updater.java` and its two permissions.

### The key

Android only updates an app that is signed with the same key. The test key in this
folder is public, so it is only good for trying the app. Before the app goes to a
store or to many people, make an own key once, keep it safe, and put it into the
secrets of the repository: `ANDROID_KEY` (the file as base64),
`ANDROID_KEY_STORE_PASSWORD`, `ANDROID_KEY_ALIAS`, `ANDROID_KEY_PASSWORD`. Whoever has
a test version then has to remove it once before installing the new one.

## Not there yet

Layer masks and blend modes, paths, and opening XCF files. The desktop has them.
