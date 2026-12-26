# AI Reimagine, and the list of optional features

Date: 2026-12-26

## What the user gets

**AI Reimagine** draws a whole layer again, in another style or from a description.

- Easy Mode: the page "Reimagine", after "Looks". Legacy: Layer > AI Reimagine, also
  in the menu of the Layers panel. Both show the same controls.
- The layer is chosen in a list with thumbnails. It is never changed: each result is
  a new layer above it, and the layer itself is hidden while a result is shown.
- 12 styles, a description, or both. "How much changes": a little, medium, a lot.
- "Keep faces as they are" puts the original faces back. On for styles that stay a
  photo, off for paintings and drawings, until the user decides.
- A cut-out layer keeps its shape. Results can be compared with the original, kept
  or discarded.

**Optional Features** lists what is not in the installer: Select Subject, Remove from
Photo, Remove with AI, AI Fill and Reimagine, the local assistant.

- Check boxes, sizes, one button that downloads, one that removes each of them.
- In the Welcome dialog, below the languages: at the first start and at the first
  start of a new version. After an update it also tells what is new, in place of the
  window which did that before.
- Later: Edit > Optional Features, and a card on the page "Start" of Easy Mode.
- Nothing is checked beforehand and nothing is downloaded without a click.

## Approaches

1. **Same engine as AI Fill (chosen).** FLUX.2 klein 4B by stable-diffusion.cpp:
   Apache 2.0, made for editing, and one download for both features.
2. Qwen-Image-Edit: better at texts, but needs a card with 16 GB.
3. FLUX 3 Image Klein: newer, but its license is not open source.

## How it works

- `fill_engine.py` has the prompts, and what "a little" means for each model. FLUX
  gets the picture as a reference, and starts from the picture plus noise.
- `ai_reimagine.py` writes the layer to a file, and makes a layer from the result.
  GIMPCraft finds the faces and passes them on.
- `gimpairun.c` runs a plug-in and handles its results. It was a part of the AI Fill
  box, which uses it now.
- `optional-features.c` has the queue and the list. Each feature brings its own
  download: the dialogs in C, `local_downloads.py` for the plug-in.
- Removing only deletes what GIMPCraft downloaded. Models of other programs stay.

## Limits

- The AI draws about one megapixel. A larger layer gets softer, which the page says.
- Descriptions work best in English.
