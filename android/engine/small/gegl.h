/* gegl.h — gimpinpaint.c only wants to share its work between threads. There is one. */
#pragma once
#include <glib.h>
#define gegl_parallel_distribute_range(size, cost, func, data) (func) (0, size, data)
