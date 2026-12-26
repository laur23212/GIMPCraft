/* GIMP - The GNU Image Manipulation Program
 * Copyright (C) 1995 Spencer Kimball and Peter Mattis
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */
/* gimpscopes.h — Waveform, parade, vectorscope and histogram of the picture, as it
 *                is seen.
 *
 * exports: gimp_scopes_new(), gimp_scopes_render()
 * used_by: app/dialogs/dialogs-constructors.c, app/tests/test-scopes.c
 * agent:   claude-opus-5-6 | anthropic | 2026-12-26 | scopes | created
 */

#pragma once

#include "gimpimageeditor.h"


/*  Saved as a number, only add to the end  */
typedef enum
{
  GIMP_SCOPE_WAVEFORM,
  GIMP_SCOPE_PARADE,
  GIMP_SCOPE_VECTORSCOPE,
  GIMP_SCOPE_HISTOGRAM,

  GIMP_N_SCOPES
} GimpScope;


#define GIMP_TYPE_SCOPES (gimp_scopes_get_type ())
#define GIMP_SCOPES(obj)    (G_TYPE_CHECK_INSTANCE_CAST ((obj), GIMP_TYPE_SCOPES, GimpScopes))
#define GIMP_IS_SCOPES(obj) (G_TYPE_CHECK_INSTANCE_TYPE ((obj), GIMP_TYPE_SCOPES))

typedef struct _GimpScopes      GimpScopes;
typedef struct _GimpScopesClass GimpScopesClass;


GType       gimp_scopes_get_type (void);


GtkWidget * gimp_scopes_new    (Gimp         *gimp);

/*  @pixels are R'G'B'A u8, @result is CAIRO_FORMAT_RGB24 of @width * @height.
 *  Without the lines and texts
 */
void        gimp_scopes_render (GimpScope     scope,
                                const guchar *pixels,
                                gint          n_columns,
                                gint          n_rows,
                                guint32      *result,
                                gint          width,
                                gint          height);
