# Color Warper: drag colors to other colors

Date: 2026-12-25. Made at the same time as Dafin's, after a video about the one in
DaVinci Resolve.

## Why

Hue-Saturation changes one of six fixed ranges, Replace Color makes one color
another one. Neither can say "the green a bit more blue and less saturated, the
skin stays, and the sky darker" in one place, and see where the colors are.

## What the user gets

Image > Adjustments > Color Warper, and Layer > New Adjustment Layer > Color Warper.

| Action | Result |
|---|---|
| Drag a color in the image | Its point of the grid comes along |
| Drag a point of the grid | Its colors move, those around it come along |
| Auto lock, 1 to 6 points | Only so many points around it come along |
| Right-click, or Pin | This point stays when others are dragged |
| Shift+click, Ring, Spoke | Several points at once |
| Double-click, Delete, Put back | The point goes back |
| Color and brightness | The other grid: one color axis across, brightness up. Darkens the sky and leaves the snow |
| Grid 6 x 6 up to 24 x 16 | The change stays nearly the same, pins are lost |

The colors of the layer are shown as dots, where they are after the change.

## How a color moves

* Hue and saturation are HSV's. Brightness is what stays the same: as the eye sees
  it (HSP), video luma (HSY) or the largest channel (HSV).
* Between the points, a curve which never goes further than the points say. Between
  points which don't move, nothing changes, not even the last digit. That is what
  pins and Auto lock rely on.
* A color halfway between two hues gets the saturation of both, not the gray in the
  middle of the straight line.
* Gray stays gray, unless the middle point itself is dragged.
* What is brighter than white stays so much brighter.

## One text

The filter has one property, a text (`cw1|hsp|12x6|...`), saved in XCF files and
presets. Dafin has the same text and the same math, so a grid can be copied from one
to the other. Both tests hold the same numbers (`same-as-dafin`, `sameAsGimpCraft`):
change both, or neither.

## Where

* Math: `app/operations/gimpcolorwarp.c`. Filter:
  `app/operations/gimpoperationcolorwarper.c`.
* Grid: `app/widgets/gimpcolorwarpview.c`. Window:
  `app/propgui/gimppropgui-color-warper.c`.
* Test: `app/tests/test-color-warper.c`.
