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
| Toolbox and docks | A rail of twelve topics, each with a page of cards |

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

## Languages

The start page has a choice of English, Romanian, and the language of the
computer. It is the `language` of the preferences, so it needs a restart. The
hint about that is in both languages. The name "Easy Mode" is not translated.

## Photos of people

Every job is one click, and every job is a layer, so it can be changed or taken
away at any time, also after saving.

- **Portrait** (`gimpeasyportrait.c`): skin, eyes, teeth, makeup, hair, clothes.
  `gimpfacefinder.cc` finds 468 points in every face, so the areas of the lips,
  the cheeks ... are painted by themselves. Hair and clothes are painted over
  roughly, the edges are found. "Paint more" and "Rub away" correct the rest.
  "Smudged mascara" removes what is darker and also grayer than the skin around
  it, so shadows stay. "Less foundation" goes toward the color of the neck, or
  only gets paler if there are several people or the neck can't be seen.
- **Fun Faces** (`gimpeasyfaces.c`): moods, things to wear and a slider for every
  part of the face, previewed on the real face. All effects are in one layer,
  "Face effects". The amounts are saved with it, and it is always calculated
  from what is beneath it, so the photo stays untouched.
  Something to wear can be moved, resized and turned with handles on the photo,
  each drag is one undo step. `gimpfaceitemtool.c` does that, it is hidden from
  the toolbox and only borrowed while such an item is chosen. A place is stored
  relative to the one that was found, in distances of the eyes, so it stays with
  the face. Whiskers, noses and tongues of animals can't be moved, only the ears.
- **Looks** (`gimpeasylooks.c`): one adjustment layer, `gimp:photo-look`.
- **Remove a person**: Object Selection, then `edit-remove-object`. The network
  (LaMa, 92 MB) is downloaded when it is first needed, after a question. In poor
  photos the hole is made a little larger, because colors reach over the edges.
- **Another background, blur, plain colors**: Select Subject first, if nothing is
  selected. **Put a picture in there** needs a selection, for a new sky.
- **Share**: shapes for social networks with a blurred edge instead of cutting,
  borders, and collages of two to nine photos.

Not done: other clothes or places made by a neural network, and exchanging heads
between two photos. Faces from the side are left alone.
