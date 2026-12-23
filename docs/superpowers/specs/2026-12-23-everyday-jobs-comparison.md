# Everyday jobs: Photoshop 2027 and GIMPCraft

**How this was made.** Both programs were used by hand on the same sample photo
(two red tulips, 1920x1200), 2026-12-23. The rows from "Remove something" on were
tried in a second round with a beach whose horizon is tilted by 3 degrees. These notes describe only what a person
sees and does. No program files of Photoshop were opened, and no code, icons,
pictures or texts of it were copied. Whoever builds from this works from these
notes and from the code of GIMPCraft. GIMPCraft was the installed build of
`1cd38cd`, without the changes of the branch `live-selections-replace-color`.

## What was seen

| Job | Photoshop | GIMPCraft |
|---|---|---|
| Point at an object | It is tinted within about a second | Nothing |
| Click it with Object Selection | The whole tulip, with its stem | A meaningless patch inside the tulip |
| Quick Selection, same stroke | The outline grows during the drag and follows the petals. The next stroke adds | Nothing during the drag. The result hugs the stroke |
| Select Subject | Not tried | "Does not run on this computer" |
| Color Replacement brush with black | Gray patch | Gray patch, the same |
| Replace Color | One click misses the shaded red. Adding samples to it spills into the background. Shows a small mask of what is matched | Color Exchange, tested earlier: the threshold is hard to set |
| Recolor a selected object | Selection, adjustment layer, drag Hue. The selection becomes the mask, the picture changes during the drag, all of it can be changed later | No adjustment layers in the Layer menu |
| Refine a selection | One place with a see-through view, a brush and sliders for radius, smooth, feather and contrast | One radius, without a preview |
| After selecting | A small bar next to the selection offers the next steps | Nothing |
| Remove something | Paint over it, it is gone when the button is released | The same, equally good |
| Transform | Eight small squares. A corner keeps the proportions, outside turns, inside moves. Width, height and angle as numbers | A corner bends the layer in perspective. A 3 x 3 matrix instead of numbers. The big handles hide small text |
| Crop | A frame at once, around everything. Drag its edges, or outside of it to turn the picture. Cancel and Done | No frame until one is drawn. Cannot turn |
| Straighten a horizon | Draw a line along it: the picture turns, the frame shrinks so that no corner is empty (1800x1020 became 1654x937 at 2.9 degrees) | Another tool, then a crop by eye |
| Add text | Click and type, a small bar next to it, stays text after a transform | The same |
| Drop shadow | A list of effects, the shadow can be dragged on the picture | Not compared |

## The main cause

`onnxruntime.dll` in the Windows installer does not load. The package of MSYS2
was built with Abseil 2605, the installer has Abseil 2608. Object Selection,
Quick Selection and Select Subject then use only colors, and only Select Subject
says so. Fixed by `build/windows/2_bundle-onnxruntime.ps1`, which also stops the
build when the library does not load.

**Confirmed on the same photo**, with ONNX Runtime 1.29.0 of Microsoft put into the
installed `1cd38cd` by hand: one click with Object Selection selects the whole
tulip with its stem, one stroke with Quick Selection selects the flower along its
petals, and Select Subject starts (it offers its model of 222 MB, which was not
downloaded). The version must be the one of the headers: 1.24.4 loads, but does
not have API 29 and is refused.

Linux has its own ONNX Runtime from Microsoft, whose tests run in the build. The
finished AppImage was not tried by hand. `linux-appimage.yml` now also loads the
library from the AppImage on Ubuntu. Everything below is for both systems.

## What to build, in this order

1. **The network runs** (done on this branch, tried by hand on Windows).
2. **Live selections, Replace Color, Refine Edge preview** (done on this branch,
   needs a build).
3. **Adjustment layers.** Hue-Saturation first, then Levels, Curves and
   Brightness-Contrast. With a selection, it becomes the mask. The settings stay
   open next to the picture and can be opened again. GIMPCraft has filters which
   can be edited later, that is the base to build on.
4. **A bar next to the selection:** recolor, mask, refine, copy, invert, deselect
   (done on this branch, see `2026-12-23-selection-bar-design.md`).
5. **Color Replacement brush:** say that black, white and gray have no hue, and
   offer to choose a color. The gray patch is correct but nobody expects it.
6. **Replace Color:** add and remove samples, and show what is matched (done on
   this branch, see `2026-12-23-replace-color-samples-design.md`).
7. **Refine Edge:** smooth, feather, contrast and a brush (done on this branch, see
   `2026-12-23-refine-edge-sliders-design.md`).
8. **Free Transform and Crop** (done on this branch, see
   `2026-12-23-crop-transform-design.md`). The same line along the same horizon
   now gives 1652x936 at 2.9 degrees.
9. Compare next: layer styles, export.
