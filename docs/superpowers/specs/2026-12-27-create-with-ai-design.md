# Create with AI

**Why.** People want a poster, a card or a post without knowing layers, and without results that look like AI. They describe it, add their own pictures, choose a look, and get something they can still edit.

## What the person sees

1. An empty window has three buttons: **Create with AI**, **Open a picture**, **Start with an empty page**. Easy Mode has the same as a card, and it is in File > Create.
2. One page asks: which format, what it is about, their pictures (drop box), something they like the look of (drop box), and how it should look: **Surprise me** or one of the layouts shown as small posters. Ten work for everything. Forty-two were made for one occasion: book launch, conference, concert, exhibition and theatre, church, community, shop and café, wedding/baptism/birthday, greeting card. The church ones follow Orthodox customs (iconostasis, icon, Moldavian church, candles of the Paschal night, headpiece of a manuscript), and so do the wedding crowns, the red eggs and the carolers' star. The occasion is read from what the person types (or they press its button), and then only its templates are shown and chosen from.
3. Without an AI, the next page offers three ways: download the local one, connect Claude or another assistant, or fill it in without AI.
4. The result is a live preview with three tabs: Words, Picture, Look. **Another idea** gives a new one. **Open in GIMPCraft** makes the layers.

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
| `local-ai/photo_sources.py` | Wikimedia Commons, Openverse, The Met, Cleveland Museum of Art, NASA. Only free pictures, no keys |
| `local-ai/create_ai.py` | The window |
| `local-ai/design_jobs.py` | The same for assistants, one procedure with JSON in and out |
| `gimp_agent_mcp/connect.py` | One-click connection for Claude, Claude Code, Cursor, Windsurf, Gemini CLI and LM Studio. Keeps a backup of their settings |
| `app/display/gimpdisplayshell-start.c` | The buttons in the empty window |

An assistant cannot be called, it has to call us. So the window saves the request, starts the MCP bridge and gives a sentence to paste. The assistant reads the request with `gimp_design_brief`, searches with `gimp_design_pictures`, and builds with `gimp_create_design`.

## Limits

- Pexels, Pixabay and Unsplash need a key from every user, so they are left out.
- Openverse allows few searches a day without an account. It is only asked when Commons has nothing.
- A reference picture gives its colors. Its layout is not copied.
- The bridge runs in the process of the window, and stays on after the window is closed, until Stop MCP Bridge or the end of GIMPCraft.

The pictures of the layouts use works without copyright by Winslow Homer, George Brookshaw, Eadweard Muybridge, Pieter Holsteyn II, an unknown Byzantine painter, and NASA.
