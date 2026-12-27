# Dafin face effects: plan

Spec: ../specs/2026-12-27-dafin-face-effects-design.md

1. `app/core/gimpfacefunny.h` (new): warps and paint of the five effects;
   enum `GIMP_FACE_CUTOUT, _JELLY, _MEWING, _WIDE_MOUTH, _FISHEYE`.
   Check: each changes the face and nothing far from it (harness, then
   `/gimp-faces/effects`, which loops over all effects).
2. Buttons in `app/display/gimpeasyfaces.c` (Moods, 0.7), names in `po/ro.po`.
3. Look at every effect on a face.
4. Face Swap: between two faces of the photo, designed after 1-3.

Review focus: tilted head; face at the border of the photo; two faces, only one
chosen; old XCF with face effects; amount 0 changes nothing.
