# Create with AI

**Why.** People want a poster, a card or a post without knowing layers, and without results that look like AI. They describe it, add their own pictures, choose a look, and get something they can still edit.

## What the person sees

1. An empty window has three buttons: **Create with AI**, **Open a picture**, **Start with an empty page**. Easy Mode has the same as a card, and it is in File > Create.
2. One page asks: which format, what it is about, their pictures (drop box), something they like the look of (drop box), and how it should look: **Surprise me** or one of the layouts shown as small posters. Ten work for everything. Fifty-five were made for one occasion: book launch, conference, concert, exhibition and theatre, church, community, shop and café, wedding/baptism/birthday, greeting card. The church ones follow Orthodox customs (iconostasis, icon, Moldavian church, candles of the Paschal night, headpiece of a manuscript), and so do the wedding crowns, the red eggs and the carolers' star. The occasion is read from what the person types (or they press its button), and then only its templates are shown and chosen from.
3. Without an AI, the next page offers three ways: download the local one, connect Claude or another assistant, or fill it in without AI.
4. The result is a live preview with three tabs: Words, Picture, Look. **Another idea** gives a new one. **Open in GIMPCraft** makes the layers.

5. **Templates** (empty window, Easy Mode, File > Create) shows the same designs without AI and without internet, with example words. **Use this template** opens it.
6. **Easy Edit** (Edit menu, Easy Mode) changes what is open: a box for every text, every picture with a button, a zoom slider and a small map to drag it, the colors, and a Hue slider that is always in sight. What is clicked on the page is marked in the window, and the other way round. In Easy Mode it opens by itself with every design, in the Legacy mode only when somebody wants that.
7. **Backgrounds** (File > Create, Layer menu, Easy Mode): snow, a village, flower borders, a daisy field and others, for every size from a business card to a banner, with sliders. They are JSON files, and people can keep their own.
8. **Hue** (Colors menu, Easy Mode) turns the colors of any image.
9. **Free pictures** (File > Create, Layer and Windows menus, Easy Mode, and a button in Easy Edit) searches photos, museum art, textures, icons and space. The button fits the picture on the page as a layer. A picture can also be dragged onto the page or into the Layers panel, and **Keep open** leaves the window there while working. **Sources** lists the websites, and is where people put in their own keys.

For professionals a design is a normal layered file: real text layers, vector shapes for the path tool, pictures in frames with masks, tints and hues as effects that can be changed or taken away, and groups for what belongs together. Nothing needs Easy Edit.

Designs for one time of the year, like the Easter eggs, are only proposed when the request is about that time.

## Approaches

- *An AI draws the poster.* Letters and faces come out wrong, and nothing can be edited. Rejected.
- *An AI writes GIMP commands.* Claude can, a small local model cannot. Rejected as the only way. An assistant can still refine the result with its other tools.
- *An AI writes words and chooses from lists, code does the layout.* **Chosen.** A small model is good enough, the result is always clean, and the same path works without AI.

## Parts

| File | What it does |
|---|---|
| `local-ai/design_layouts.py` | Ten layouts, palettes, letterings. Measures the text and makes it fit. No GIMP in it |
| `local-ai/design_occasions.py` | The occasions, how they are recognized, their templates. The drawing is in `design_church.py`, `design_culture.py`, `design_trade.py` and `design_family.py`, with outlines from `design_shapes.py` |
| `local-ai/design_builder.py` | Builds the layers. The preview and the final image come from the same code |
| `local-ai/design_ai.py` | Asks the model, and removes numbers, dates, phones and websites the person never wrote |
| `local-ai/photo_sources.py` | Wikimedia Commons, Openverse, The Met, Cleveland Museum of Art, Smithsonian, Europeana, Internet Archive, NASA, Poly Haven, Iconify, Pixabay. Only free pictures |
| `local-ai/picture_window.py` | The window Free pictures |
| `local-ai/create_ai.py` | The window. What all windows share is in `window_parts.py` |
| `local-ai/templates.py` | The window with all designs, and their example words |
| `local-ai/easy_edit.py` | Easy Edit and Hue |
| `local-ai/background_art.py`, `backgrounds/*.json` | The backgrounds as outlines. No GIMP in it. `backgrounds/README.md` describes the files |
| `local-ai/background_window.py` | Their window. `design_scenes.py` uses the same art for templates without a picture |
| `local-ai/design_jobs.py` | The same for assistants, one procedure with JSON in and out |
| `gimp_agent_mcp/connect.py` | One-click connection for Claude, Claude Code, Cursor, Windsurf, Gemini CLI and LM Studio. Keeps a backup of their settings |
| `app/display/gimpdisplayshell-start.c` | The buttons in the empty window |
| `app/display/gimpeasypanel.c` | The page Design in Easy Mode |

An assistant cannot be called, it has to call us. So the window saves the request, starts the MCP bridge and gives a sentence to paste. The assistant reads the request with `gimp_design_brief`, searches with `gimp_design_pictures`, and builds with `gimp_create_design`.

## Limits

- Hue keeps every color as light as it was, so that words stay readable. Black and white do not change.
- Pixabay needs a key from every user, so it is optional. Smithsonian and Europeana work with the public demo keys of these sites, and better with an own one. Keys are in the GIMPCraft folder of the user, readable only for them. The program contains no key of a person.
- The Art Institute of Chicago and the Library of Congress refuse programs, so they are left out.
- Anybody can put things in the Internet Archive, also what is not free. Only two museum collections in it are searched: works marked CC0, or from before 1900.
- Windows of plug-ins belong to other programs for the desktop. They are left out of the taskbar once they have the main window as their parent (`window_parts.belong`, and `gimp_window_transient_on_mapped` for all others).
- Openverse allows few searches a day without an account. It is only asked when Commons has nothing.
- A reference picture gives its colors. Its layout is not copied.
- The bridge runs in the process of the window, and stays on after the window is closed, until Stop MCP Bridge or the end of GIMPCraft.

The pictures of the layouts use works without copyright by Winslow Homer, George Brookshaw, Eadweard Muybridge, Pieter Holsteyn II, an unknown Byzantine painter, and NASA.
