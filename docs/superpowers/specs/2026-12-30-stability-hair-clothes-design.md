# Stability, long hair and clothes

What a user reported: after smooth skin and lipstick, coloring the second part of
the hair froze the program. The hair on the shoulders and the left side of the
dress were not found. The photo had 24 megapixels.

## The tool that never came

`gimp_image_duplicate()` makes GIMP busy until it is idle. The search for faces
used it each time something changed. While GIMP is busy the tool can't be changed,
and that was not only late: the change was thrown away. So one painted with the
Move tool, and nothing happened.

- `gimp_image_duplicate_to_read()` is for copies that nobody sees. It does not
  make GIMP busy.
- A tool that is chosen while GIMP is busy comes when it is ready
  (`tool_manager_wanted_timeout()`).
- If the photo is a plain layer, it is not copied and not rendered again to look
  for faces. That was 0.9 GB for 24 megapixels.

## A crash that looks like a freeze

- After a crash, the child process that should start the debugger asked for the
  version of GDB first. That needs memory, and the child of a program with threads
  can wait for the lock forever. Now it only starts the debugger, and has 25
  seconds. After 60 seconds the program ends in any case.
- `write_short_trace()` writes which functions were running, without any debugger,
  to `CrashLog`.
- In the AppImage the window after a crash did not start: it was the only program
  without the bundled loader.

## Hair and clothes

`app/core/gimppersonparts.cc`. The network of the object finder is asked with
points from the face:

1. Three points above the forehead. With short hair they come down until they are
   on the person, they were on the wall before.
2. The answer shows what this hair looks like. Where there is more of it, joined
   to it and on the person, are up to five more points for a second question.
3. Clothes are the person without hair, head and skin. Pieces of the same color
   that are cut off count if they are next to the hair or to a hand, not if they
   are only next to the clothes, are as wide as a table, or are nearer to somebody
   else.

The rules were tried on photos of thirteen people. Rather too little than too
much: what is missing can be painted.
