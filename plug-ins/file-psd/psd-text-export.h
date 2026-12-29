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

/* psd-text-export.h — Texts in PSD files stay texts.
 *
 * exports: psd_texts_*(), psd_text_*()
 * used_by: plug-ins/file-psd/psd.c, psd-export.c, psd-load.c
 */

#ifndef __PSD_TEXT_EXPORT_H__
#define __PSD_TEXT_EXPORT_H__


/*  the name of a style in our files: the text has effects that only its pixels
 *  show
 */
#define PSD_TEXT_WITH_EFFECTS "GIMPCraft text with effects"


/*  Before the image is prepared for the export, that makes pixels of texts
 *  with effects
 */
void     psd_texts_collect    (GimpImage                  *image);
/*  The copy is what will be exported  */
void     psd_texts_match      (GimpImage                  *image,
                               GimpImage                  *copy);
void     psd_texts_free       (void);

/*  Writes nothing if the layer was not a text  */
gboolean psd_text_write       (GOutputStream              *output,
                               GimpLayer                  *layer,
                               GError                    **error);

/*  How high a line is, and how far down its letters stand. Returns the
 *  PostScript name of the font.
 */
gchar  * psd_text_get_metrics (const PangoFontDescription *desc,
                               gdouble                     size,
                               gdouble                    *line_height,
                               gdouble                    *baseline);

#endif /* __PSD_TEXT_EXPORT_H__ */
