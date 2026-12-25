# GIMPCraft for Android

Easy Mode of GIMPCraft as an app for the phone, made for fingers. It has no
permission for the internet: photos stay on the phone.

## How it is made

| Folder | What |
|---|---|
| `web/` | The interface: HTML and JavaScript without a framework, shown by a WebView |
| `engine/` | All that is calculated, in C, compiled to WebAssembly. The looks are the ones of the desktop: `app/operations/gimpphotolook.h` |
| `app/` | The Android part, in Java: choosing, taking, saving and sending photos, and the object finder (SAM 2.1 from `data/models`, with ONNX Runtime) |
| `tests/` | `run.sh` uses the interface in a browser, `PhoneTest.java` the app on a virtual phone |

`gather.sh` puts the interface, the engine, the fonts of `design-templates` and the
start pictures of `branding` together. Nothing of them is copied by hand.

A photo is never changed. All steps are a small document (`web/photo.js`), and are
calculated again: small for the screen, and with every pixel when it is saved. A
photo that was only turned, mirrored or cropped keeps exactly its pixels.

A new tool is one line in `web/tools.js`, and its name on a page in `web/sheets.js`.
Romanian words are in `web/ro.js`.

## Build

GitHub does it for every pull request that changes something here. On a computer it
needs JDK 17, the Android SDK, Gradle 8.14 and `pip install ziglang`:

    cd android && gradle assembleRelease

## Publish a version

Write the news into `NOTES.md`, then on GitHub: Actions > Android app > Run workflow,
with a version like `0.2.0`. It becomes a
**pre-release**: the desktop versions look for updates in the newest normal release
and would not find their files in one with only an app.

### The key

Android only updates an app that is signed with the same key. The test key in this
folder is public, so it is only good for trying the app. Before the app goes to a
store or to many people, make an own key once, keep it safe, and put it into the
secrets of the repository: `ANDROID_KEY` (the file as base64),
`ANDROID_KEY_STORE_PASSWORD`, `ANDROID_KEY_ALIAS`, `ANDROID_KEY_PASSWORD`. Whoever has
a test version then has to remove it once before installing the new one.

## Not there yet

Retouch (removing people and things, healing), Portrait, Fun Faces, layer masks and
blend modes, paths, and opening XCF files. The desktop has them.
