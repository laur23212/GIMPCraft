# Select Subject: design and plan

**Intent:** one click selects the main subject with soft hair, close to what
Photoshop does in the cloud, but on the user's own computer. Up to about a
minute of waiting is fine. Approved 2026-12-22, built on pull request #12.

**Approach:** BEN2 Base (MIT, 1024x1024 input) run with the ONNX Runtime that
Object Selection already uses, a second time from closer if the subject is small.
- Not shipped in the installer (223 MB): downloaded on first use, after asking.
- Rejected: a cloud service (photos would leave the computer, costs money);
  MobileSAM alone (its masks are 256 pixels wide, no hair).
- Changed on 2026-12-22: the first choice was BiRefNet HR Matting at 2048x2048.
  Measured with random weights, it takes 4.3 GB at 512x512 and more than 5 GB at
  1024x1024, so 2048x2048 does not fit in most computers. BEN2 takes 3.9 GB.

**Model contract** (`PramaLLC/BEN2`, revision
`e48a20765fb421d19dcdb0bf3cc61e802ca5ec8f`, `BEN2_Base.onnx`, 222932053 bytes,
SHA-256 `22cea62108ff53b7ccc20f7a008bf30494228d84b1687f29ecbe76936a998101`):
input float32 [1,3,1024,1024], RGB from 0 to 1 without mean and deviation,
stretched to the square; output float32 [1,1,1024,1024], to be stretched so that
it goes from 0 to 1.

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
