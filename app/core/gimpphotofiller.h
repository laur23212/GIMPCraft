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

/* gimpphotofiller.h — Fills holes in photos with a neural network.
 *
 * exports: gimp_photo_filler_is_supported(), gimp_photo_filler_fill_async(),
 *          gimp_photo_fill_free()
 * used_by: app/dialogs/remove-object.c, app/tests/test-photo-filler.c
 * related: app/core/gimpphotodreamer.cc — draws something new
 *          app/core/gimpinpaint.c — fills without a network, for small spots
 * rules:   takes some seconds, so it runs in a thread: cancel the GimpAsync to
 *          stop it
 * agent:   claude-opus-5-6 | anthropic | 2026-12-23 | remove people | created
 */

#pragma once

G_BEGIN_DECLS


typedef enum
{
  GIMP_PHOTO_FILL_DONE,
  GIMP_PHOTO_FILL_NOTHING,     /*  nothing to fill, or nothing to learn from  */
  GIMP_PHOTO_FILL_NO_MEMORY,
  GIMP_PHOTO_FILL_FAILED       /*  the model can't be used                    */
} GimpPhotoFillStatus;

typedef struct
{
  GimpPhotoFillStatus  status;
  GeglBuffer          *pixels;   /*  "R'G'B'A float", what to paint over the
                                  *  photo. Smaller than the photo           */
  gchar               *message;  /*  not translated                          */
} GimpPhotoFill;


gboolean    gimp_photo_filler_is_supported (void);

GimpAsync * gimp_photo_filler_fill_async   (GeglBuffer    *photo,
                                            GeglBuffer    *mask,
                                            gint           mask_x,
                                            gint           mask_y,
                                            const gchar   *model,
                                            const gchar   *folder);
void        gimp_photo_filler_prepare      (const gchar   *model);
GimpPhotoFill *
            gimp_photo_filler_fill         (GeglBuffer    *photo,
                                            GeglBuffer    *mask,
                                            const gchar   *model,
                                            GimpAsync     *async);
gdouble     gimp_photo_filler_get_progress (GimpAsync     *async);

void        gimp_photo_fill_free           (GimpPhotoFill *fill);


G_END_DECLS
