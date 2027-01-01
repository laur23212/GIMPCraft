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

/* gimpimage-scene.h — Clones, a flash at night, a fisheye lens and ghosts.
 *
 * exports: see below
 * used_by: app/display/gimpeasypanel.c, app/tests/test-scene.c
 * related: app/core/gimpimage-auto-edit.h, app/core/gimpimage-photo-jobs.h
 * rules:   Like for all photo jobs: one step to undo, the photo itself stays
 *          unchanged, and a second click makes it again, not twice. They are
 *          always in the same order, whatever was clicked first: the fisheye is
 *          above the night, which is above the clones or the ghosts. Only one of
 *          these two can be there.
 *          Nothing is invented: clones and ghosts are the same person as in the
 *          photo, in the same pose.
 * agent:   claude-opus-5-6 | anthropic | 2027-01-01 | scene effects | created
 */

#pragma once


/*  Recorded as a number, only add to the end  */
typedef enum
{
  GIMP_SCENE_CLONES,
  GIMP_SCENE_NIGHT_FLASH,
  GIMP_SCENE_FISHEYE,
  GIMP_SCENE_PHANTOM
} GimpScene;


/*  All but the fisheye need to know what is in front, see
 *  gimp_image_has_subject()
 */
gboolean    gimp_scene_needs_subject (GimpScene  scene);

/*  NULL if that is not known, or if there is no room for clones and ghosts. Then
 *  nothing is changed.
 */
GimpLayer * gimp_image_set_scene     (GimpImage *image,
                                      GimpScene  scene);
