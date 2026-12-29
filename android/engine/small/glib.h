/* glib.h — The few things of GLib that the code of the desktop needs here.
 *
 * used_by: people.c, fix.c, through the files of the desktop which they include
 * rules:   Only for the engine of the phone. The numbers of g_rand have to be the ones
 *          of GLib, freckles and beards should look the same as on the desktop.
 * agent:   claude-opus-5-6 | anthropic | 2026-12-25 | Android faces | created
 */
#pragma once

#include <float.h>
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

typedef int            gint;
typedef int8_t         gint8;
typedef int16_t        gint16;
typedef int            gboolean;
typedef unsigned int   guint;
typedef unsigned char  guchar;
typedef char           gchar;
typedef float          gfloat;
typedef double         gdouble;
typedef size_t         gsize;
typedef int64_t        gint64;
typedef uint32_t       guint32;
typedef void          *gpointer;
typedef const void    *gconstpointer;

#define TRUE  1
#define FALSE 0
#define G_PI       3.14159265358979323846
#define G_MAXFLOAT FLT_MAX
#define G_MAXDOUBLE DBL_MAX
#define G_MAXINT   INT32_MAX
#define G_N_ELEMENTS(a) (sizeof (a) / sizeof ((a)[0]))
#define G_BEGIN_DECLS
#define G_END_DECLS
#define RINT(x) rint (x)
#ifndef MIN
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define MAX(a, b) ((a) > (b) ? (a) : (b))
#endif
#ifndef CLAMP
#define CLAMP(x, a, b) MIN (MAX (x, a), b)
#endif

/*  get() and get_empty() of engine.c stop everything when there is no memory  */
#define g_new(type, n)   ((type *) get ((size_t) (n) * sizeof (type)))
#define g_new0(type, n)  ((type *) get_empty ((size_t) (n), sizeof (type)))
#define g_malloc(n)      get (n)
#define g_free           free
#define g_clear_pointer(p, destroy) do { if (*(p)) { destroy (*(p)); *(p) = NULL; } } while (0)
#define g_return_if_fail(x)          do { if (! (x)) return; } while (0)
#define g_return_val_if_fail(x, y)   do { if (! (x)) return (y); } while (0)

static inline gpointer
g_memdup2 (gconstpointer p, gsize n)
{
  return memcpy (get (n), p, n);
}

/*  there is one thread  */
typedef struct { gpointer result; } GThread;
#define g_get_num_processors() 1
static inline GThread *g_thread_new  (const char *n, gpointer (* f) (gpointer), gpointer d) { f (d); return NULL; }
static inline gpointer g_thread_join (GThread *t) { return NULL; }

/*  the Mersenne Twister  */
typedef struct { guint32 mt[624]; guint i; } GRand;

static inline GRand *
g_rand_new_with_seed (guint32 seed)
{
  GRand *r = get (sizeof (GRand));

  r->mt[0] = seed;
  for (r->i = 1; r->i < 624; r->i++)
    r->mt[r->i] = 1812433253u * (r->mt[r->i - 1] ^ (r->mt[r->i - 1] >> 30)) + r->i;
  return r;
}
static inline void g_rand_free (GRand *r) { free (r); }

static inline guint32
g_rand_int (GRand *r)
{
  guint32 y;

  if (r->i >= 624)
    {
      int k;

      for (k = 0; k < 624; k++)
        {
          y = (r->mt[k] & 0x80000000u) | (r->mt[(k + 1) % 624] & 0x7fffffffu);
          r->mt[k] = r->mt[(k + 397) % 624] ^ (y >> 1) ^ ((y & 1) ? 0x9908b0dfu : 0);
        }
      r->i = 0;
    }
  y  = r->mt[r->i++];
  y ^= y >> 11;
  y ^= (y << 7)  & 0x9d2c5680u;
  y ^= (y << 15) & 0xefc60000u;
  return y ^ (y >> 18);
}

static inline gdouble
g_rand_double (GRand *r)
{
  gdouble v = g_rand_int (r) * 2.3283064365386962890625e-10;

  v = (v + g_rand_int (r)) * 2.3283064365386962890625e-10;
  return v >= 1.0 ? g_rand_double (r) : v;
}
static inline gdouble
g_rand_double_range (GRand *r, gdouble a, gdouble b)
{
  gdouble v = g_rand_double (r);

  return v * b - (v - 1) * a;
}
