/* GIMP - The GNU Image Manipulation Program
 * Copyright (C) 1995 Spencer Kimball and Peter Mattis
 *
 * gimpstudiopictures.h -- Search free photos in the Pictures page
 *
 * exports: see below
 * used_by: app/display/gimpstudiopages.c
 * related: plug-ins/python/local-ai/picture_search.py -- asks the websites
 * rules:   The internet is only asked when somebody searches, and it gets the words,
 *          nothing else. The program never waits for it.
 * agent:   claude-opus-5-6 | anthropic | 2026-12-31 | search in the page | created
 */

#pragma once


/*  Cuts the picture out that was just added  */
typedef void (* GimpStudioCutFunc) (GtkWidget *page);


/*  NULL when the search is not installed. @others is hidden while there are
 *  results
 */
GtkWidget * gimp_studio_pictures_new (GimpContext       *context,
                                      GtkWidget         *others,
                                      GimpStudioCutFunc  cut);
