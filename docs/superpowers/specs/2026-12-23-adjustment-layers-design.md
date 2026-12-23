# Adjustment layers: design

**Intent:** select something, drag a color slider, and change it again whenever
you like, without touching the photo. Approved 2026-12-23.

**Approach:** `GimpAdjustmentLayer`, a layer group which never has layers in it.
It is a pass through group, so its content is what the layers below look like.
It has one effect, which changes that, and a mask, which says where. Rejected:
a new kind of layer from scratch (copies most of the group and effect code), and
an effect on the photo's own layer (it can't cover several layers, and its area
can't be painted).

## Rules

- **New Adjustment Layer** is in the Layer menu, the menu of the Layers panel,
  and behind the sun icon at the bottom of that panel.
- The layer goes above the selected one. The selection becomes its mask, and
  goes away, so painting on the mask is not limited by it. Without a selection
  the adjustment works everywhere.
- The settings open at once, except for Invert, which has none. Cancel takes the new layer away again.
- Double-click on the icon of the layer opens the settings again. After that,
  or after one click on the icon, the mask is selected: painting with black
  hides the adjustment, white shows it.
- The histograms in Levels and Curves, and the eyedroppers, look at the colors
  below the adjustment, not at the mask.
- The rectangle of the layer always covers the canvas, also after the canvas,
  the image or the layer changes. The mask grows by repeating its edge.
- Merge Down onto an adjustment is refused, as it is for groups. Merging the
  adjustment itself down, Merge Visible and Flatten work.

## Files

- XCF: written as a group with an effect and the parasite
  `gimpcraft-adjustment-layer`. Programs which don't know it show an empty pass
  through group with the effect.
- Every other format gets the finished picture. PSD and OpenRaster files with
  layers, and plug-ins which look at single layers, see an empty group.

## Limits

- With View > Show All, what is outside of the canvas may not be adjusted.
- Images with indexed colors have no adjustment layers. Grayscale images have
  those which don't need color.

## Tests

`app/tests/test-adjustment-layer.c`. The last one makes 30 times 25 random
changes, and compares every picture after undo and redo, twice.
