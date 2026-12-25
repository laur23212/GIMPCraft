/* engine.h — What all files of the engine share.
 *
 * used_by: engine.c, people.c, fix.c
 * rules:   Pictures are R, G, B, A in bytes, not multiplied with alpha.
 *          Without memory all stops, worker.js starts again and tells the user.
 * agent:   claude-opus-5-6 | anthropic | 2026-12-25 | Android faces | created
 */
#pragma once

#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

typedef uint8_t u8;

#define EXPORT(name) __attribute__ ((export_name (#name)))
#ifndef MIN
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define MAX(a, b) ((a) > (b) ? (a) : (b))
#endif
#ifndef CLAMP
#define CLAMP(x, a, b) MIN (MAX (x, a), b)
#endif

static inline void *
get (size_t size)
{
  void *p = malloc (size);

  if (! p) __builtin_trap ();
  return p;
}

static inline void *
get_empty (size_t n, size_t size)
{
  void *p = calloc (n, size);

  if (! p) __builtin_trap ();
  return p;
}

static inline float unit (float x) { return CLAMP (x, 0.0f, 1.0f); }
static inline u8    byte (float x) { return (u8) (CLAMP (x, 0.0f, 255.0f) + 0.5f); }

void gauss   (u8 *image, int w, int h, float sigma, float amount);
void unsharp (u8 *image, int w, int h, float sigma, float amount, float threshold);
