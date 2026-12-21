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

#pragma once


typedef enum
{
  GIMP_UPDATER_IDLE,        /* Up to date, or not checked yet.          */
  GIMP_UPDATER_CHECKING,
  GIMP_UPDATER_AVAILABLE,
  GIMP_UPDATER_DOWNLOADING,
  GIMP_UPDATER_READY,       /* Downloaded and verified.                 */
  GIMP_UPDATER_FAILED       /* The download or the installation failed. */
} GimpUpdaterPhase;


#define GIMP_TYPE_UPDATER (gimp_updater_get_type ())
G_DECLARE_FINAL_TYPE (GimpUpdater, gimp_updater, GIMP, UPDATER, GObject)


gboolean           gimp_updater_yield_to_installer    (void);

gboolean           gimp_updater_is_supported          (void);

void               gimp_updater_start                 (Gimp           *gimp,
                                                       GimpCoreConfig *config);
GimpUpdater      * gimp_updater_get                   (void);

GimpUpdaterPhase   gimp_updater_get_phase             (GimpUpdater    *updater);
gboolean           gimp_updater_can_install           (GimpUpdater    *updater);
gboolean           gimp_updater_is_downloaded         (GimpUpdater    *updater);
gboolean           gimp_updater_get_install_on_exit   (GimpUpdater    *updater);
const gchar      * gimp_updater_get_latest_version    (GimpUpdater    *updater);
const gchar      * gimp_updater_get_notes             (GimpUpdater    *updater);
const gchar      * gimp_updater_get_page_url          (GimpUpdater    *updater);
const gchar      * gimp_updater_get_error             (GimpUpdater    *updater);
const gchar      * gimp_updater_get_whats_new         (GimpUpdater    *updater,
                                                       const gchar   **notes);
void               gimp_updater_get_progress          (GimpUpdater    *updater,
                                                       gint64         *received,
                                                       gint64         *total);

void               gimp_updater_check                 (GimpUpdater    *updater);
void               gimp_updater_download              (GimpUpdater    *updater);
void               gimp_updater_cancel                (GimpUpdater    *updater);
void               gimp_updater_skip                  (GimpUpdater    *updater);
void               gimp_updater_install_on_exit       (GimpUpdater    *updater);
void               gimp_updater_restart               (GimpUpdater    *updater);
void               gimp_updater_dismiss_whats_new     (GimpUpdater    *updater);
