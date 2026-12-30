# Ask Qwen

What the user asked for: if Qwen is installed, a button that shows and hides the
chat, also in Easy Mode. It should do things like "select the subject and put a
tropical background behind it, dye the hair blue" with the tools of GIMPCraft,
without AI Fill.

There was a chat before, but only in the Filters menu, and it only knew light,
colors, crop and text.

## The button

- One toggle action, `edit-ask-qwen`. The buttons in the bar at the top (Classic,
  Easy, Studio), next to AI Fill below the picture, and the cards next to AI Fill
  follow it: its `visible` is "there is an assistant", its `active` is "the chat
  is open".
- The plug-in knows best if there is a Qwen, because it looks for those of Dafin,
  LM Studio, Ollama and Hugging Face too. It keeps an empty file
  `local-ai/chat-ready` while one can be used, and `gimpaichat.c` watches it. So
  the button is there at once at the next start, and appears when a download ends.
- 12 seconds after each start the plug-in looks again in the background.
- While the window exists, the plug-in has one temporary procedure:
  `python-fu-local-ai-hide` when it is visible, `-show` when it is not. Closing it
  with the button keeps the conversation and the loaded model.

## The tools

`app/core/gimpimage-assistant.c`, for plug-ins as `gimp-assistant-select`, `-do`,
`-adjust`, `-background` and `-get-jobs`.

- Mostly the same code as the buttons of Easy Mode, so the results are the same,
  are layers, and can be changed there by hand.
- What a job needs is found first: the subject for a new background, the clothes
  for another color of the clothes.
- "Everyone" leaves out faces that are far smaller than the largest one, like in a
  photo on the wall.
- The subject is found with the model of Select Subject. If it was not downloaded,
  the people are found with the built-in object finder. That is good enough, but
  hair is less fine.
- A new background is a free photo (`photo_sources.py`). Only the search words
  leave the computer.
- A smile with teeth, on a person or an animal, is drawn by the AI of AI Fill. If
  that is not installed, the assistant says so and does the rest. While it draws,
  the language model is ended, because both do not fit on most graphics cards.

## Not tested

How well the real Qwen chooses the tools. The tests used a program that answers
like Ollama with prepared answers.
