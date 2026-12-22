# Select Subject: design and plan

**Intent:** one click selects the main subject with soft hair, close to what
Photoshop does in the cloud, but on the user's own computer. Up to about a
minute of waiting is fine. Approved 2026-12-22, built on pull request #12.

**Approach:** BiRefNet HR Matting (MIT, 2048x2048 input) run with the ONNX
Runtime that Object Selection already uses.
- Not shipped in the installer (450 MB): downloaded on first use, after asking.
- Rejected: a cloud service (photos would leave the computer, costs money);
  MobileSAM alone (its masks are 256 pixels wide, no hair).

**Model contract** (`PinkPixel/birefnet-hr-matting-onnx`, revision
`792518b9d4dfe9793891712677de25e554f948c6`, `model_fp16.onnx`, 471320622 bytes,
SHA-256 `c0216070c15542b7197bcf13eb3ea07af0fc5595c591037b7c9766c3cc6470f0`):
input `image` float32 [1,3,2048,2048], ImageNet mean/std, stretched to the
square; output `alpha` float32 [1,1,2048,2048], sigmoid already applied.

## Parts

1. `app/core/gimponnx.{h,cc}`: loads ONNX Runtime once for both finders.
2. `app/core/gimpsubjectfinder.{h,cc}`: image (and optional guide mask) -> soft
   mask, on a worker thread, can be stopped. With a guide, only the region
   around it is looked at, which gives more detail, and other objects are cut off.
3. `app/core/gimpmatte.{h,cc}`: takes the old background out of the color of
   half transparent pixels, for Layer via Copy/Cut. Only for pixels whose
   selection came from a matte: a feathered selection keeps its colors.
4. `app/dialogs/select-subject.{h,c}`: asks, downloads (gimp-updater-utils),
   shows progress with Cancel, applies the result.
5. Select > Subject, a button in the bars of the selection tools, and "Best
   quality (slower)" in Object Selection.

## What must not go wrong

- The image is closed, resized or edited while the network runs: no crash, and
  no mask of the wrong size is applied.
- A second click while one is running: refused with a message, not queued.
- No subject found: say so, keep the current selection.
- Not enough memory, or no ONNX Runtime: say so in words the user understands.
- Lost connection or damaged download: resumes; a wrong file is never used.
