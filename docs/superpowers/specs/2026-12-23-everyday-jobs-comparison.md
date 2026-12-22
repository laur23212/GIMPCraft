# Everyday jobs: Photoshop 2027 and GIMPCraft

**How this was made.** Both programs were used by hand on the same sample photo
(two red tulips, 1920x1200), 2026-12-23. These notes describe only what a person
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
| Remove something | Paint over it, it is gone when the button is released | Not compared |
| Transform, crop | Handles at once, a bar with Cancel and Done | Not compared |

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
4. **A bar next to the selection:** recolor, mask, refine, invert, deselect.
5. **Color Replacement brush:** say that black, white and gray have no hue, and
   offer to choose a color. The gray patch is correct but nobody expects it.
6. **Replace Color:** add and remove samples, and show what is matched.
7. **Refine Edge:** smooth, feather, contrast and a brush.
8. Compare next: healing, transform, crop, text, layer styles, export.
