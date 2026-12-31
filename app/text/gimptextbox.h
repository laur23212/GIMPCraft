/* GIMP - The GNU Image Manipulation Program
 * Copyright (C) 1995 Spencer Kimball and Peter Mattis
 *
 * gimptextbox.h -- The box goes around the text, not the text into a box
 *
 * exports: see below
 * used_by: app/tools/gimptexttool.c, app/tools/gimpmovetool-adjust.c,
 *          app/text/gimptextlayer.c, app/tests/test-text-box.c
 * rules:   No letter is ever cut. A box has a width of its own only while a line
 *          in it is broken, its height is always the height of its lines. The
 *          functions change a GimpText, they never touch the pixels.
 * agent:   claude-opus-5-6 | anthropic | 2026-12-31 | text boxes | created
 */

#pragma once


typedef struct
{
  gint     width;    /*  of the longest line, with border and outline  */
  gint     height;   /*  of all lines                                  */
  gint     lines;
  gboolean wrapped;  /*  a line was broken because it was too long     */
} GimpTextSize;


/*  @width is where the lines are broken, in pixels, 0 for nowhere  */
void      gimp_text_box_measure  (GimpTextLayer  *layer,
                                  GimpText       *text,
                                  gdouble         width,
                                  GimpTextSize   *size);
/*  in pixels, 0 if @text has no box  */
gdouble   gimp_text_box_get_width (GimpTextLayer *layer,
                                  GimpText       *text);

/*  After other words: lines are broken at @width  */
void      gimp_text_box_fit      (GimpTextLayer  *layer,
                                  GimpText       *text,
                                  gdouble         width);
/*  After another font: grows if something would be cut. @hugs is what
 *  gimp_text_box_hugs() said before.
 */
gboolean  gimp_text_box_hugs     (GimpTextLayer  *layer,
                                  GimpText       *text);
void      gimp_text_box_keep     (GimpTextLayer  *layer,
                                  GimpText       *text,
                                  gboolean        hugs);

/*  A side was dragged: the letters stay as large as they are  */
void      gimp_text_box_wrap     (GimpTextLayer  *layer,
                                  GimpText       *text,
                                  gdouble         width);
/*  A corner was dragged: all grows, the lines are broken where they were  */
void      gimp_text_box_scale    (GimpTextLayer  *layer,
                                  GimpText       *text,
                                  GimpText       *before,
                                  gdouble         factor);

/*  How long a line may get on the page before it is broken, for a text which
 *  was at @x and @width when one began to type. @anchor is 0 for a text which
 *  begins at the left, 0.5 for one in the middle, 1 for one that ends at the
 *  right.
 */
gdouble   gimp_text_box_get_limit (GimpImage     *image,
                                  gdouble         x,
                                  gdouble         width,
                                  gdouble         anchor);
/*  The left edge after the text has got @new_width  */
gdouble   gimp_text_box_get_x    (GimpImage      *image,
                                  gdouble         x,
                                  gdouble         width,
                                  gdouble         new_width,
                                  gdouble         anchor);
