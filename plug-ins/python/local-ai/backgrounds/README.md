# Backgrounds as JSON files

Every file here is one background of **File > Create > Backgrounds**. Nothing in it is in pixels: sizes are
hundredths of the short side of the page. So a business card, a square post and a poster for a building get
snowflakes that look equally large, and a long banner gets more of them.

Your own files go in the folder `backgrounds` of your GIMPCraft profile. The easiest way to get one is the button
**Keep my version…** in the window. A file with a mistake is skipped.

| Key | What it is |
| --- | --- |
| `version` | `1` |
| `id` | a short name: small letters, digits and `-` |
| `name` | `{"en": "…", "ro": "…"}`, English is needed |
| `order` | where it stands in the window, small numbers first |
| `room` | where words can stand: `middle`, `sky` or `disc` |
| `sliders` | which ones are shown: `amount`, `size`, `free` |
| `seed` | the first arrangement |
| `looks` | sets of colors. All have the same names, `page` and `words` are needed |
| `start` | where the sliders are at first, for example `{"size": 1.4}` |
| `layers` | what is drawn, from the back to the front |

Every layer has `kind`, `name` and `colors` (names from `looks`), and can have `opacity` (0 to 100).

| `kind` | What it draws | Its own keys |
| --- | --- | --- |
| `gradient` | the page, with its colors from the top to the bottom | |
| `scatter` | many things without touching each other | `shapes`, `where` (`edges`, `everywhere`, `sky`, `left`), `size` [smallest, largest], `amount` (per 100 square units), `band` (how far it reaches from the edge), `gap` (0: they may touch), `fade`, `turn`, `spread`, `mix` (each thing another color), `single` (each one its own layer) |
| `hills` | a hill, or mountains with `"round": 0` | `id`, `height`, `wave`, `length` |
| `row` | things that stand on a hill | `on` (the `id` of the hill), `shapes`, `size`, `gap`, `sink`, `at` (one thing, at this part of the width) |
| `place` | one thing | `shapes`, `size`, `at` [across, down] in parts of the page, `turn`, `around` (measured from the disc) |
| `disc` | a moon with a shade | `size`, `at` |
| `rays` | circles inside each other | `size`, `at` |
| `border` | a thin line around the page | `inset`, `width` |
| `brush` | a stroke of a dry brush | `at`, `width`, `length` (parts of the page), `angle` |
| `blocks` | tiles along two edges | `size`, `band` |
| `garland` | different things one after the other along an edge | `edge` (`top` or `bottom`), `gap`, `reach` (how much of the page it needs, words stand after that), `things`: each with `shape`, `colors`, `size`, `at` (how far from the edge), `turn` (parts of a full turn) and `room` (how much width it takes, 1 is twice its size). It has no `colors` of its own |

Shapes: `flake`, `flake-diamond`, `flake-fine`, `flake-fern`, `dot`, `spark`, `star`, `cloud`, `swallow`, `blossom`,
`petal`, `bough`, `leaves`, `willow`, `berries`, `fir-twig`, `plum`, `orchard`, `rose`, `tulip`, `eucalyptus`, `mallow`. These stand on a hill: `fir`, `fir-plain`, `tree`,
`bare-tree`, `house`, `church`, `daisy`, `grass`.
