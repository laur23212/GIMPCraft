# Smarter AI Fill and Reimagine, tips, scopes

## Why
"Make my hair green" on a selected head must only change the hair. An image model
draws all of the marked place again, so it also changes the haircut. GIMPCraft has
tools which do such things exactly, quickly, and without a download.

## Commands
- `app/core/gimpaicommand.c` reads the text (English and Romanian, with or without
  accents). It uses rules, not a language model: loading one would make each fill
  slow, and people without the download would have nothing. **In doubt the AI draws.**
- `app/core/gimpimage-ai-command.c` runs them: hair, lips, skin, eyes, teeth, recolor,
  light and color, blur, sharpen, background, removing things and shadows. Each is
  one undo step and adds a layer, the photo itself never changes.
- AI Fill says what it will do while one types. "Draw with AI" is always there.
- Without a text, AI Fill repairs the place from what is around it.
- Reimagine sets the style, the amount and the faces from the text, but never changes
  what was chosen by hand. For one thing only, it offers "Change Only This".
- `match_light.py` corrects light and color of what the AI drew, from how far off it is
  around the hole.

## Tips
- Easy Mode: one line at the top of a page, "Got it" makes it a small button for good.
- Classic layout: one line at the bottom of the picture, the first two times a tool is
  used, gone with the first click. Never a window, never takes the focus.
- View > Show Tips turns all of them off, or on again from the start.

## Scopes
- `app/widgets/gimpscopes.c`: waveform, RGB parade, vectorscope, histogram, of the
  picture as it is seen. They wait until it is drawn, and rest while not visible.
- They take the place of Patterns, which stays in Windows > Dockable Dialogs.
- `session.c` changes a layout of an earlier version once, and only if these panels
  were not moved.

## Not done
- A language model for unusual wording.
- Quality of the real image models was not tested here, only with a stand-in.
