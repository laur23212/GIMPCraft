# A bar next to the selection

Date: 2026-12-23

## Why

After selecting something, GIMPCraft shows nothing. The next step is in one of
several menus, and "Add Layer Mask" asks questions and ignores the selection
unless told otherwise. See item 4 of `2026-12-23-everyday-jobs-comparison.md`.

## What the user gets

A small bar below the selection, as soon as the mouse button is released:

| Button | What it does |
|---|---|
| Recolor | New Hue-Saturation adjustment layer, only for the selection |
| Mask | Hides everything else, at once. The selection becomes the layer mask |
| Refine Edge | Opens Refine Edge |
| Copy to layer (icon) | Layer via Copy |
| Invert (icon) | Selects everything else |
| Deselect (icon) | Dismisses the selection |

* It stays below the selection while zooming and scrolling. Without room below,
  it goes above, else to the lower edge of the view.
* It hides during a drag, and while Refine Edge or a tool shows a preview. It leaves when a tool which does not select is
  chosen, and comes back with the next change of the selection.
* It never takes the keyboard focus from the picture.
* View > Show Selection Bar turns it off, for good.

"Mask from Selection" is also in the Layer > Layer Mask menu. It is one undo step.

## Approaches

* **Buttons in the options bar at the top**: no new place needed, but far from
  the selection, and gone when a command and not a tool made the selection.
* **A tool window like the one of Crop**: exists already, but it has a title and
  belongs to a tool.
* **A widget on the canvas which belongs to the view** (chosen): the text tool
  has one like it. All its buttons run ordinary actions, so shortcuts, undo and
  sensitivity are the usual ones.

## How it is built

* `app/display/gimpdisplayshell-selectionbar.c`: one bar for every view.
  `gimp_selection_bar_place ()` decides where it goes, and is unit-tested.
* The setting "show-selection-bar" is in `GimpDisplayConfig`.
* The action `layers-mask-from-selection`.
* The welcome window switched the saving of the settings off and never on again,
  so that every setting changed outside of the preferences was forgotten after a
  start which showed it. Fixed in `welcome-dialog.c`.

## Not part of this

* Choosing which buttons are shown, or dragging the bar elsewhere.
