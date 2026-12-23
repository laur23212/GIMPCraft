# Replace Color: several samples, and a view of what changes

Date: 2026-12-23. Item 6 of `2026-12-23-everyday-jobs-comparison.md`.

## Why

One click and one slider are not enough when the thing to recolor has two
colors, or when something else has nearly the same one. And nothing shows what
is matched, only the result does.

## What the user gets

| Action | Result |
|---|---|
| Click | Replaces this color. Starts over |
| Shift+click, or the + button | Also replaces this color |
| Ctrl+click (or Alt), or the - button | Leaves this color alone |
| Click on a swatch in the window | Takes this sample back |
| "Show what will change" | The rest of the picture turns gray and dark |

Dragging moves the newest sample, it does not add one for every pixel. OK turns
the view off by itself, it can never become part of the picture.

## How a pixel is decided

* It matches when it is near enough (Fuzziness) to any color to replace.
* It is left alone when it is nearer to a protected color than to a replaced one,
  with a soft transition. So a protected color does not eat into the wanted one,
  however large Fuzziness is. In other programs, removing a sample usually also
  removes much of what should stay.
* Every replaced sample becomes the new color. In between, they are blended. Light
  and shadow are always relative to the first color.

## Approaches

* **Samples as a list in one text property** (chosen): saved in XCF files and
  presets as any other text, without a new kind of property.
* One property for each sample: a fixed number, and many properties.
* A mask instead of samples: cannot be edited later, does not fit a filter.

## Where

* Math: `app/operations/gimpreplacecolor.h`. The list:
  `app/operations/gimpoperationreplacecolor.c`, "samples".
* Window: `app/propgui/gimppropgui-replace-color.c`.
* `show-match` is always off in saved files and presets: `gimpfiltertool.c` turns
  it off before a commit.
