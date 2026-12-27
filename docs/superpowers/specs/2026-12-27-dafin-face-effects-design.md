# Dafin's missing face effects in GIMPCraft

**Intent:** the user likes Dafin's face effects and wants the same ones here.
Decided on 2026-12-27: only add what is missing, leave the existing ones alone.

**Added:** Eyes & Mouth Cutout, Mewing, Jelly Face, Wide Mouth, Fisheye, Face Swap.

**Approaches:** (1) port the math of Dafin's shaders into the CPU renderer of
`gimpfaceeffects.c` (chosen: same look, saved in XCF like all others);
(2) run the GLSL shaders (needs OpenGL, which GIMPCraft does not use);
(3) imitate them with new math (would not be "the same effects").

**Rules:** one slider per effect, 0.7 after a click is Dafin's default look.
A moving effect is one frozen moment. New enum values go after the last one,
so that old XCF files stay right. Face Swap comes second: it needs a second
face and more than the renderer of one face.
