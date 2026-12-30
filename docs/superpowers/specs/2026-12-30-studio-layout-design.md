# Studio layout

**Goal:** people who know Canva feel at home in GIMPCraft. Classic and Easy Mode
stay as they are, only a "Studio" button is new in both.

**Clean room.** Only how Canva works for its users was looked at, on its public
pages and in the editor. No code, picture, template, icon, font choice or text
was taken from it. All templates, drawings and backgrounds come from the scripts
in this repository, no picture was made by an AI. The fonts are free (OFL), their
licenses are in `design-templates/fonts`.

## What makes Canva easy, and what the Studio does

| What people like | Studio |
|---|---|
| It asks what you want to make | Start page: the two other ways to work, empty pages, shelves of templates, search |
| Many good templates | 53 new ones, also sets for a whole wedding |
| Only what fits the thing you clicked on | One bar above the page (`gimpstudiobar.c`) |
| Everything from the left: elements, text, pictures | Panels which are pages of the Easy Mode panel (`gimpstudiopages.c`) |
| Drag it onto the page, and it snaps | Drag from the panels, guides over the whole page |
| Select a person, and the light fits | Grab, Remove Background, Match Light |
| One Download button | PNG, JPG, PDF, or copy |

## Who starts where

- New users see the start page. "Professional tools" (Classic) and "Quick photo
  edit" (Easy Mode) are its first two cards.
- Who used GIMPCraft before keeps the layout. The welcome window shows all three
  after an update.
- `start-layout` in `gimprc`: the last one, or always the same one.

## How

- `easy-layout` and `studio-layout` in `gimprc`. Older versions only know the
  first and show Easy Mode. Ask with `gimp_gui_config_get_layout()`.
- The Studio has its own theme settings, so the others keep their colors. Classic
  and Easy Mode share theirs.
- `gimplayoutchooser.c` is the same choice everywhere: in the welcome window, in
  the "Layout" button of the Studio, and behind the palette button in the others.
- Six themes are made by `tools/generate-themes.py` from the gray of GIMPCraft.
  Graphite, Cherry and Gold keep it, because colors around a photo change how one
  sees the photo.
- `gimp_image_window_apply_layout()` still decides what is visible.
- Drawings are layers marked "sticker" by the parasite `gimpcraft-photo-job`, so
  the bar does not offer to smooth the skin of a lemon.
- Match Light is a layer effect (`gimp:match-light`), so it can be changed or
  taken away. The math is in `gimpmatchlight.c` and moves only a part of the way:
  a black cat stays black in the snow.
- Design files are XCF files, compressed with xz. Their larger pictures are WebP
  files in `design-templates/pictures`, which makes all of them together a
  quarter of the size. `gimp_design_open()` in `gimpdesigns.c` puts them in, and
  so does `ready_designs.py` for Easy Mode. A design that somebody saves has
  everything in it.

## Make the pictures again

- `design-templates/make-wedding-templates.py`, `make-social-templates.py`: need
  `gimp-console`. `botanica.py` draws, `studio-page.py` puts it on a page.
- `design-templates/make-more-templates.py`: all since 2.3.1, with `more-page.py`
  and the drawings in `things.py`. It needs the photos in a folder, `PHOTOS`;
  they are listed in `design-templates/pictures/SOURCES.md`.
- Then `design-templates/make-small.py`, which moves the pictures out of the XCF.
- A new template also needs a line in `gimpdesigns.c`, `ready_designs.py` and
  `design-templates/meson.build`.
- `tools/generate-botanica-stickers.py`, `tools/generate-studio-backgrounds.py`.

## What a lifelong Canva user complained about

Fixed: a brush was active after opening a template; centered text jumped when
the words changed; a copy was exactly over the first; Ctrl+D did nothing; no
guides; backgrounds could be dragged away by accident; drawings had one color
only; nothing could be dragged from the panel; the file was called "-Untitled-".

Not solved: a design has one page; no working together online; a design is not
saved on its own, there is only a copy every two minutes for emergencies; the
library of photos and videos is much smaller; no videos.
