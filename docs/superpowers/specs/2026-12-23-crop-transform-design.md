# Crop that straightens, Free Transform that resizes

Date: 2026-12-23

## Why

The second round of the everyday-jobs comparison (see
`2026-12-23-everyday-jobs-comparison.md`) found two jobs, done on almost every
photo, where the tool did not do what its name says:

* **Free Transform**: dragging a corner bent the layer in perspective. The
  perspective handle lies on top of the scale handle and wins. The panel shows
  a 3 × 3 matrix, and on small text the handles hide the letters.
* **Crop**: no frame until one is drawn, and no way to turn the picture. A
  tilted horizon needs another tool, then a crop by eye to lose the corners.

Healing already works: paint, release, gone.

## What the user gets

### Free Transform

* Eight small white handles. A corner resizes and keeps the proportions, a
  side stretches, inside moves, outside turns.
* Shift frees the proportions (and turns by steps of 15°, moves straight).
  Alt resizes around the center. Ctrl on a corner distorts, Ctrl on a side
  slants.
* The panel shows width and height in percent and the angle, all editable,
  with buttons to flip and to turn by 90°. Then Reset, Cancel and Done.
* "All Handles" in the options brings the old handles back.

### Crop

* The frame is there as soon as the tool is chosen. Drag its edges, or drag
  inside the untouched frame to draw another one.
* "Straighten": draw a line along the horizon or a wall. The picture turns,
  the frame gets smaller by itself, so that no empty corner is left.
* Dragging outside of the frame turns the picture too. "Angle" shows the
  exact number and can be typed.
* Reset, Cancel and Done appear once something has changed. Ctrl+Z takes the
  frame back.

## Approaches

* **Turn the view, not the picture**: quick, but the frame then has to be
  drawn and hit-tested in another space than everything else on the canvas.
* **Turn the frame, keep the picture still**: least work, but one has to
  imagine the result with a tilted head.
* **Show a turned preview of the picture, keep the frame straight** (chosen):
  Free Transform already shows such a preview of a whole image. The frame
  stays an ordinary rectangle.

## How it is built

* `app/core/gimpturn.c`: the geometry. Which turn makes a line level, how far
  a frame can go inside of a turned picture. No GUI, unit-tested.
* `gimp_image_crop_turned ()` in `app/core/gimpimage-transform.c`: turns
  everything and crops, as one undo step. Text stays text. Layers which had
  no transparency get none, as long as the frame lies inside of the picture.
* `GimpToolRectangle` can be limited to a turned picture. The frame slides
  along its edges.
* `GimpToolTransformGrid` has the property "simple-handles". Only Free
  Transform uses it, the other transform tools stay as they are.

* The input devices, with the last tool of each, are now set up when the image
  window gets the focus (`gimpimagewindow.c`). It waited for the canvas before.
  Without a splash screen that replaced the first tool the user chose.

## Not part of this

* Turning a single layer with the crop tool ("Selected layers only").
* Filling the empty corners instead of cutting them off.
