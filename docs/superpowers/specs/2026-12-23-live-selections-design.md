# Live selections and Replace Color: design and plan

**Intent:** see the result while working, as in Photoshop, instead of guessing
and undoing. Approved 2026-12-23. Out of scope for now: Color Range, adjustment
layers.

**Approach:** change the tools of GIMPCraft itself. Rejected: a plug-in (cannot
update a selection while the pointer moves) and a new editor (loses what works).

## Rules

- What is previewed is what is applied: both use the same algorithm.
- Esc cancels. Each action is one undo step.
  Selection previews look at a reduced copy, so on larger images the edge of
  the final selection can differ by a few pixels.
- The pointer never waits for a selection preview. The reduced copy is at most
  1024 pixels wide and high, and the search runs on a thread. Refine Edge uses
  800 pixels and calculates when the slider rests, on the main thread.

## Parts

1. **Replace Color** (Image > Adjustments), operation `gimp:replace-color`:
   `from-color` (transparent = nothing picked yet, the image stays as it is),
   `fuzziness` 0 to 200, default 40, `to-color`. The math is in
   `app/operations/gimpreplacecolor.h`, without dependencies. It compares colors
   as if they were equally lit, so shaded parts match as well, and keeps the
   light, shadow and texture. Color Exchange leaves the menu, but stays
   available for files and searches. Its picker reads the pixels of the layer,
   not the preview, so a second click works. Filters which the layer has
   already are not taken into account there.
2. **Quick Selection** shows the outline of what it finds while dragging.
   `app/tools/gimpselectpreview.{c,h}` does the search on a thread. It keeps only
   the newest request.
3. **Object Selection** tints the object under the pointer. Same helper.
4. **Magic Wand** and Select by Color: dragging no longer changes the threshold.
5. **Refine Edge**: `app/dialogs/refine-edge-dialog.{c,h}`, a slider with the
   result shown on the image.

`gimp_object_finder_find()` gets a `reduced` copy for the network to look at, so
the search on release reuses what the preview has computed. It is thread safe.

## What must not go wrong

- The image is edited, closed, or another layer is selected during a search: the
  answer is dropped.
- The tool is switched while an object is tinted: the tint goes away.
- Refine Edge and Object Selection both draw a mask on the image: neither
  removes the one of the other.
- No neural network: Quick Selection previews with colors only, Object Selection
  has no highlight, both still select.
