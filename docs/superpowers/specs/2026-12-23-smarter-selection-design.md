# Smarter selection, tool demos and the update window: design

**Intent:** Object Selection and Quick Selection must also work on small details
and on bad photos: pixelated, strongly compressed, noisy, tiny. That is where a
selection tool proves its worth. Requested 2026-12-23, together with a window for
updates which looks like GIMP, and demos of the tools as in Photoshop 2025.

## Selection

- **Network:** SAM 2.1 small instead of MobileSAM (`data/models/README.md`). It is
  larger (92 MB instead of 25 MB) and needs about twice the time to look at an
  image. Compared on photos of the COCO set with outlines drawn by people; the
  tiny size was not much faster, but worse.
- **Squares are smoothed first.** `find_grid()` finds the grid of pixelated photos
  and of strong JPEG compression. The network takes the squares for edges
  otherwise. Good photos have no grid and are not changed.
- **Which answer?** The network has three for one click, and its own score picks
  the wrong one often. `rate_answer()` asks again with the rectangle around each
  answer: a real object is found again. The weights were fitted on good, pixelated
  and compressed copies of the same photos, tested on photos left out. More
  features and more complex rules were not better.
- **A second look** at the part of the image around a small object, enlarged. It
  has to find the same thing, or the first answer stays. Not while the pointer
  only moves, that must be quick.

**Measure on bad photos.** Every change here has to be tried on good and on bad
copies of the same photos, and the bad ones decide.

## Tool demos

- `app/widgets/gimptooldemo.c` draws an animation for each tool. No video files, so
  they are sharp on every screen, and there is no text to translate.
- They are part of the tooltips of the toolbox, and of the menus of its groups.
  The tooltip appears as before. Only when the pointer stays does it grow and play
  the demo, so nobody who knows the tools is disturbed.
- Without animations in the system settings, one still picture is shown.
- `app/tests/test-tool-demo.c` fails if a tool has no demo.

## Update window

`app/gimp-updater-install.ps1`: gray like GIMP, with rulers and a canvas. The
progress is a brush stroke. At the end Wilber appears with a selection around
him. The window belongs to the version which is installed *before* an update, so
the new look is first seen one update later.
