# Easy Mode

**Goal:** a second layout with a gentle learning curve, inspired by Canva. New
users see jobs in plain words ("Remove the background", "Make it sharper"), not
the names of tools. One button goes there and back, and the work goes on.

**Not a workspace.** Easy Mode only shows and hides widgets of the same window.
It uses the same image, view, selection, tool, colors, actions and undo history.
A text that is being typed stays open while the layout changes.

## What is shown

| Classic | Easy Mode |
|---|---|
| Menu bar | Open, Undo, Redo, Save, Save as Photo, Find Anything |
| All options of the tool | Its name and its few important options, as sliders |
| Toolbox and docks | A rail of nine topics, each with a page of cards |

The button is at the end of the options bar, in both layouts ("Easy Mode" and
"Classic Layout"). It is also in the Window menu and in the search.

## How

- The setting is `easy-layout` in `gimprc`. It only counts in single-window mode.
- `gimp_image_window_apply_layout()` is the only place that decides which parts
  of the window are visible.
- `gimpeasypanel.c` holds the pages as tables. A new job is one line.
- `gimplayouttransition.c` animates the change: it takes a picture of the window
  before and after, and moves only those. The real widgets change once, so it is
  smooth on slow computers too. It obeys the "no animations" setting.
- An image that could be seen completely is centered in the new space, and made
  smaller if needed. Otherwise the detail on the screen stays where it is.
- The width of the docks is remembered while they are hidden.
- "Remove the background" is Select Subject followed by a layer mask, so nothing
  is deleted. Choosing another job in the meantime leaves only the selection.
