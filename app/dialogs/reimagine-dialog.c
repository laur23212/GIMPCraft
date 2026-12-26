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
/* reimagine-dialog.c — AI Reimagine in a window, for the Legacy mode.
 *
 * exports: reimagine_dialog_create()
 * used_by: app/dialogs/dialogs-constructors.c
 * related: app/display/gimpreimaginebox.c — everything in it
 * agent:   claude-opus-5-6 | anthropic | 2026-12-26 | ai reimagine | created
 */

#include "config.h"

#include <gegl.h>
#include <gtk/gtk.h>

#include "libgimpwidgets/gimpwidgets.h"

#include "dialogs-types.h"

#include "core/gimp.h"

#include "display/display-types.h"
#include "display/gimpreimaginebox.h"

#include "reimagine-dialog.h"

#include "gimp-intl.h"


#define DIALOG_WIDTH 320


GtkWidget *
reimagine_dialog_create (Gimp *gimp)
{
  GtkWidget *dialog;
  GtkWidget *box;

  g_return_val_if_fail (GIMP_IS_GIMP (gimp), NULL);

  dialog = gimp_dialog_new (_("AI Reimagine"), "gimp-reimagine-dialog",
                            NULL, 0,
                            NULL, NULL,

                            _("_Close"), GTK_RESPONSE_CLOSE,

                            NULL);

  g_signal_connect (dialog, "response",
                    G_CALLBACK (gtk_widget_destroy),
                    NULL);

  box = gimp_reimagine_box_new (gimp_get_user_context (gimp));
  gtk_container_set_border_width (GTK_CONTAINER (box), 12);
  gtk_widget_set_size_request (box, DIALOG_WIDTH, -1);
  gtk_box_pack_start (GTK_BOX (gtk_dialog_get_content_area (GTK_DIALOG (dialog))),
                      box, TRUE, TRUE, 0);

  /*  not the opacity in the list of layers  */
  gtk_widget_grab_focus (gtk_dialog_get_widget_for_response (GTK_DIALOG (dialog),
                                                             GTK_RESPONSE_CLOSE));

  return dialog;
}
