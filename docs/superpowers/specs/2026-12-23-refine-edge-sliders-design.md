# Refine Edge: smooth, feather, contrast, shift

## Why

Refine Edge finds hair and fine details, but the outline itself could not be
changed: not rounder, softer, harder, or a little further in to lose a halo.

## What the user sees

Four sliders below the one for hair. All start at zero, which changes nothing,
and the image shows the result while they move.

| Slider | Range | What it does |
|--------|-------|--------------|
| Smooth | 0 to 100 px | Rounds bumps and jagged edges. The edge stays as sharp as it was |
| Feather | 0 to 250 px | Makes the edge soft, as far as *Select > Feather* does |
| Contrast | 0 to 100 % | Makes soft edges harder |
| Shift edge | -50 to 50 px | Moves the edge in or out |

They work in this order. OK is one step to undo.

## How

- `app/core/gimpmaskedges.c`, `gimp_mask_edges_adjust()`. Sizes are in pixels of
  the image, the preview passes its scale.
- Smooth is a blur, followed by as much contrast as makes a straight edge one
  pixel wide again.
- Shift edge uses the same operations as *Select > Grow* and *Shrink*. Between
  two whole pixels it mixes both, so half a pixel works, and a small preview is
  right too.
- Nothing pulls the edge away from the border of the image.

## What must not go wrong

- **See-through cloth** that was painted keeps its transparency. The sliders
  change the edges around it. The background is still looked for in the
  selection before the sliders.
- **Layer via Copy** takes the old background out of soft edges. After Feather
  or Shift edge, the softness no longer says how much of a pixel is background,
  so the colors stay as they are (except for painted cloth).
- The slow part, looking for hair, does not run again when these sliders move.

## Approaches

Doing it as filters on the selection which can be changed later would need
selections that remember how they were made. Shifting by blurring and moving the
threshold is faster, but changes how soft the edge is.

## Limits

Smooth removes fine hair and thin lines, as it can't tell them from bumps. The
tooltip says so.
