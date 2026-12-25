# Professional tools and one-click edits: design

**Intent:** Easy Mode does half or all of a job after one click. The classic
layout gets what professionals miss in GIMP. Both use the same code, so an edit
that was started in Easy Mode can be finished in the classic layout.

## One engine: `gimp:light-color`

Exposure, contrast, highlights, shadows, whites, blacks, temperature, tint,
vibrance, saturation, clarity, dehaze, even light (`gimplightcolor.c`). All zero
changes nothing. What needs the surroundings uses a guided filter, so there are
no halos. Pieces of the photo are calculated with a margin, so they fit exactly.

## Classic layout

| What | Where |
|---|---|
| Light & Color, Selective Color, Color Lookup (.cube), Gradient Map | New Adjustment Layer, and Image > Adjustments |
| Layer Style (`gegl:styles`, was hidden as "Text Styling"), Blend If | Layer menu, as effects that can be changed later |
| Create or Release Clipping Mask, Ctrl+Alt+G | A group with "clip to backdrop", also for adjustment layers |
| Frequency Separation, Dodge & Burn, Luminosity Masks | Layer > Retouching Setup |
| Layer Comps | Layer menu. Visibility, place, opacity and mode, kept in XCF files |
| Process Many Photos | File menu, `plug-ins/python/process-photos.py` |

A color grade is saved in the image itself, not as a path.

## Easy Mode

- **Adjust**: nine edits with previews of the own photo (`gimpeasyauto.c`). How
  strong they are depends on the photo (`gimp_photo_stats_get()`): a good one is
  hardly changed. Sliders below change the same layer.
- **Portrait**: "Natural retouch" does six jobs at once, "Better face from
  another shot" repairs closed eyes.
- **Before**: shows the photo as long as the button is held.
- Straighten, copy the colors of a photo, only the subject in color, text behind
  the person, sticker, many photos at once.
- No questions about color profiles and rotation when a photo is opened.

## Better face, and why it is not a face swap

`gimpimage-best-face.c` only takes a face from **another shot of the same
moment**. `gimp_best_face_match_shots()` lines up both photos without looking at
the faces, and refuses if they are not alike (0.55; shots of a series have more
than 0.9, other photos less than 0.3). Then only the person at the same place can
be taken. This is on purpose, it must not put people into photos they were never
in. Do not add a way around it.

The points of the face mesh hardly move when someone blinks. So the openness of
eyes also looks at the pixels: is there an eye, or only skin?

## Make Picture Editable

`gimpimage-editable.c` takes a flat picture apart from the top to the bottom:

1. `gimptextfinder.cc` finds and reads the lines (PP-OCRv6, on this computer).
2. Every font is written and compared with the letters. The size and the place are
   those that cover them best. A line that no font can imitate stays pixels.
3. What was behind the letters is filled, then the elements are cut out, the small
   ones first, and their places are filled as well. A person stays in one piece.
4. A plain surface continues as a gradient. For the rest the network of "Remove
   from Photo" is used, if the user downloads it (92 MB), else texture around it.

Before something is moved, the result looks like the picture: elements exactly,
texts as well as the font fits. The picture itself is only hidden. The layers are
mixed in non-linear light, as in most other programs.

## Pixel accuracy

- `gimp_drawable_transform_snap()`: a whole layer that is scaled, moved or turned by
  90 degrees ends on whole pixels, and its edges are not mixed with emptiness.
- A picture in a frame could leave one line empty, because of rounding. Fixed.
- **Image > Pixel Check** (`gimpimage-pixel-check.c`): layers moved by 1 to 3
  pixels, thin lines at edges, edges between two pixels, gaps, things nearly but
  not aligned, forgotten pixels. It shows each place, and fixes one or all.

## Limits

- Fonts that are not installed are replaced by the most similar one.
- Letters with an outline, a gradient or on a curve are not turned into texts.

- The spot healing tool works on the photo, below a better face.
- The subject has to be selected once for color pop, sticker and text behind.
  After that it is remembered.

## Tests

`test-pro-jobs.c`, `test-auto-edit.c`, `test-editable.c`, `test-pixel-check.c`. Tried by hand on Linux on a virtual screen.
