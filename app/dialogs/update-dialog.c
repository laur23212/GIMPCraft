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

#include "config.h"

#include <string.h>

#include <gegl.h>
#include <gtk/gtk.h>

#include "libgimpbase/gimpbase.h"
#include "libgimpwidgets/gimpwidgets.h"

#include "dialogs-types.h"

#include "core/gimp.h"

#include "widgets/gimphelp-ids.h"

#include "gimp-updater.h"
#include "gimp-updater-utils.h"

#include "update-dialog.h"

#include "gimp-intl.h"


enum
{
  RESPONSE_CHECK = 1,
  RESPONSE_SKIP,
  RESPONSE_DOWNLOAD,
  RESPONSE_OPEN_PAGE,
  RESPONSE_CANCEL_DOWNLOAD,
  RESPONSE_ON_EXIT,
  RESPONSE_RESTART
};

typedef struct
{
  gint         response;
  const gchar *label;
} UpdateButton;

typedef struct
{
  GimpUpdater *updater;
  GtkWidget   *dialog;
  GtkWidget   *title;
  GtkWidget   *status;
  GtkWidget   *progress;
  GtkWidget   *notes_window;
  GtkWidget   *notes;
} UpdateDialog;


static void   update_dialog_map      (GtkWidget    *widget,
                                      UpdateDialog *private);
static void   update_dialog_response (GtkWidget    *widget,
                                      gint          response,
                                      UpdateDialog *private);
static void   update_dialog_destroy  (GtkWidget    *widget,
                                      UpdateDialog *private);
static void   update_dialog_update   (UpdateDialog *private);


static const UpdateButton buttons[] =
{
  { RESPONSE_CHECK,           N_("Check for _Updates")          },
  { RESPONSE_SKIP,            N_("_Skip This Version")          },
  { RESPONSE_CANCEL_DOWNLOAD, N_("_Cancel Download")            },
  { RESPONSE_OPEN_PAGE,       N_("Open Download _Page")         },
  { RESPONSE_ON_EXIT,         N_("Install When GIMP _Closes")   },
  { GTK_RESPONSE_CLOSE,       N_("C_lose")                      },
  { RESPONSE_DOWNLOAD,        N_("_Download and Install")       },
  { RESPONSE_RESTART,         N_("_Restart and Update Now")     }
};


/*  public functions  */

GtkWidget *
update_dialog_create (Gimp *gimp)
{
  UpdateDialog  *private;
  GtkWidget     *vbox;
  PangoAttrList *attrs;

  g_return_val_if_fail (GIMP_IS_GIMP (gimp), NULL);

  if (! gimp_updater_get ())
    return NULL;

  private = g_new0 (UpdateDialog, 1);

  private->updater = gimp_updater_get ();
  private->dialog  = gimp_dialog_new (_("Updates"), "gimp-update-dialog",
                                      NULL, 0,
                                      NULL, NULL,
                                      NULL);

  g_object_set_data_full (G_OBJECT (private->dialog), "update-dialog",
                          private, g_free);

  for (gint i = 0; i < G_N_ELEMENTS (buttons); i++)
    gtk_dialog_add_button (GTK_DIALOG (private->dialog),
                           gettext (buttons[i].label), buttons[i].response);

  vbox = gtk_box_new (GTK_ORIENTATION_VERTICAL, 12);
  gtk_container_set_border_width (GTK_CONTAINER (vbox), 12);
  gtk_box_pack_start (GTK_BOX (gtk_dialog_get_content_area (GTK_DIALOG (private->dialog))),
                      vbox, TRUE, TRUE, 0);
  gtk_widget_set_visible (vbox, TRUE);

  private->title = gtk_label_new (NULL);
  gtk_label_set_xalign (GTK_LABEL (private->title), 0.0);
  attrs = pango_attr_list_new ();
  pango_attr_list_insert (attrs, pango_attr_scale_new (PANGO_SCALE_X_LARGE));
  pango_attr_list_insert (attrs, pango_attr_weight_new (PANGO_WEIGHT_BOLD));
  gtk_label_set_attributes (GTK_LABEL (private->title), attrs);
  pango_attr_list_unref (attrs);
  gtk_box_pack_start (GTK_BOX (vbox), private->title, FALSE, FALSE, 0);
  gtk_widget_set_visible (private->title, TRUE);

  private->status = gtk_label_new (NULL);
  gtk_label_set_xalign (GTK_LABEL (private->status), 0.0);
  gtk_label_set_line_wrap (GTK_LABEL (private->status), TRUE);
  gtk_label_set_width_chars (GTK_LABEL (private->status), 60);
  gtk_label_set_max_width_chars (GTK_LABEL (private->status), 60);
  gtk_box_pack_start (GTK_BOX (vbox), private->status, FALSE, FALSE, 0);
  gtk_widget_set_visible (private->status, TRUE);

  private->progress = gtk_progress_bar_new ();
  gtk_progress_bar_set_show_text (GTK_PROGRESS_BAR (private->progress), TRUE);
  gtk_box_pack_start (GTK_BOX (vbox), private->progress, FALSE, FALSE, 0);

  private->notes_window = gtk_scrolled_window_new (NULL, NULL);
  gtk_scrolled_window_set_shadow_type (GTK_SCROLLED_WINDOW (private->notes_window),
                                       GTK_SHADOW_IN);
  gtk_scrolled_window_set_policy (GTK_SCROLLED_WINDOW (private->notes_window),
                                  GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
  gtk_widget_set_size_request (private->notes_window, -1, 220);
  gtk_box_pack_start (GTK_BOX (vbox), private->notes_window, TRUE, TRUE, 0);

  private->notes = gtk_label_new (NULL);
  gtk_label_set_xalign (GTK_LABEL (private->notes), 0.0);
  gtk_label_set_yalign (GTK_LABEL (private->notes), 0.0);
  gtk_label_set_line_wrap (GTK_LABEL (private->notes), TRUE);
  gtk_label_set_max_width_chars (GTK_LABEL (private->notes), 60);
  g_object_set (private->notes, "margin", 8, NULL);
  gtk_container_add (GTK_CONTAINER (private->notes_window), private->notes);
  gtk_widget_set_visible (private->notes, TRUE);

  g_signal_connect (private->dialog, "map",
                    G_CALLBACK (update_dialog_map),
                    private);
  g_signal_connect (private->dialog, "response",
                    G_CALLBACK (update_dialog_response),
                    private);
  g_signal_connect (private->dialog, "destroy",
                    G_CALLBACK (update_dialog_destroy),
                    private);
  g_signal_connect_swapped (private->updater, "changed",
                            G_CALLBACK (update_dialog_update),
                            private);

  update_dialog_update (private);

  return private->dialog;
}


/*  private functions  */

static void
update_dialog_map (GtkWidget    *widget,
                   UpdateDialog *private)
{
  /* Opened from the menu with nothing to say yet: find out. */
  if (gimp_updater_get_phase (private->updater) == GIMP_UPDATER_IDLE &&
      ! gimp_updater_get_whats_new (private->updater, NULL)          &&
      ! gimp_updater_get_error (private->updater))
    gimp_updater_check (private->updater);
}

static void
update_dialog_destroy (GtkWidget    *widget,
                       UpdateDialog *private)
{
  g_signal_handlers_disconnect_by_data (private->updater, private);

  gimp_updater_dismiss_whats_new (private->updater);
}

static void
update_dialog_response (GtkWidget    *widget,
                        gint          response,
                        UpdateDialog *private)
{
  GimpUpdater *updater = private->updater;

  switch (response)
    {
    case RESPONSE_CHECK:
      gimp_updater_dismiss_whats_new (updater);
      gimp_updater_check (updater);
      break;

    case RESPONSE_DOWNLOAD:
      gimp_updater_download (updater);
      break;

    case RESPONSE_CANCEL_DOWNLOAD:
      gimp_updater_cancel (updater);
      break;

    case RESPONSE_OPEN_PAGE:
      gtk_show_uri_on_window (GTK_WINDOW (widget),
                              gimp_updater_get_page_url (updater),
                              GDK_CURRENT_TIME, NULL);
      break;

    case RESPONSE_RESTART:
      /* This may destroy the dialog. */
      gimp_updater_restart (updater);
      break;

    case RESPONSE_ON_EXIT:
      gimp_updater_install_on_exit (updater);
      gtk_widget_destroy (widget);
      break;

    case RESPONSE_SKIP:
      gimp_updater_skip (updater);
      gtk_widget_destroy (widget);
      break;

    case GTK_RESPONSE_CLOSE:
    case GTK_RESPONSE_DELETE_EVENT:
      gtk_widget_destroy (widget);
      break;

    default:
      break;
    }
}

static void
update_dialog_show_button (UpdateDialog *private,
                           gint          response,
                           gboolean      visible)
{
  GtkWidget *button =
    gtk_dialog_get_widget_for_response (GTK_DIALOG (private->dialog), response);

  gtk_widget_set_visible (button, visible);
}

static void
update_dialog_set_notes (UpdateDialog *private,
                         const gchar  *notes)
{
  if (notes && *notes)
    {
      gchar *markup = gimp_updater_notes_to_markup (notes);

      /* Not while someone reads or selects them. */
      if (strcmp (markup, gtk_label_get_label (GTK_LABEL (private->notes))) != 0)
        gtk_label_set_markup (GTK_LABEL (private->notes), markup);

      g_free (markup);
    }

  gtk_widget_set_visible (private->notes_window, notes && *notes);
}

static void
update_dialog_update (UpdateDialog *private)
{
  GimpUpdater      *updater     = private->updater;
  GimpUpdaterPhase  phase       = gimp_updater_get_phase (updater);
  gboolean          can_install = gimp_updater_can_install (updater);
  const gchar      *version     = gimp_updater_get_latest_version (updater);
  const gchar      *error       = gimp_updater_get_error (updater);
  const gchar      *notes       = gimp_updater_get_notes (updater);
  const gchar      *installed_notes;
  const gchar      *installed;
  gchar            *title       = NULL;
  gchar            *status      = NULL;
  gint              default_response = GTK_RESPONSE_CLOSE;

  installed = gimp_updater_get_whats_new (updater, &installed_notes);

  if (version)
    title = g_strdup_printf (_("GIMPCraft %s is available"), version);

  switch (phase)
    {
    case GIMP_UPDATER_IDLE:
      if (error)
        {
          title  = g_strdup (_("No answer"));
          status = g_strdup (error);
        }
      else if (installed)
        {
          title  = g_strdup_printf (_("GIMPCraft %s is installed"), installed);
          status = g_strdup (_("What is new in this version:"));
          notes  = installed_notes;

          if (! notes || ! *notes)
            g_clear_pointer (&status, g_free);
        }
      else
        {
          title  = g_strdup (_("GIMPCraft is up to date"));
          status = g_strdup_printf (_("You have version %s."),
                                    GIMPCRAFT_VERSION);
        }
      break;

    case GIMP_UPDATER_CHECKING:
      g_free (title);
      title  = g_strdup (_("Checking for updates..."));
      status = g_strdup_printf (_("You have version %s."), GIMPCRAFT_VERSION);
      break;

    case GIMP_UPDATER_AVAILABLE:
      if (can_install)
        {
          status = g_strdup_printf (_("You have version %s. The update is "
                                      "downloaded now and installed when you "
                                      "choose to."),
                                    GIMPCRAFT_VERSION);
          default_response = RESPONSE_DOWNLOAD;
        }
      else
        {
          status = g_strdup_printf (_("You have version %s. This copy can not "
                                      "update itself: get the new version from "
                                      "its page."),
                                    GIMPCRAFT_VERSION);
          default_response = RESPONSE_OPEN_PAGE;
        }
      break;

    case GIMP_UPDATER_DOWNLOADING:
      status = g_strdup (_("Downloading. You can close this window and keep "
                           "working."));
      break;

    case GIMP_UPDATER_READY:
      g_free (title);
      title = g_strdup_printf (_("GIMPCraft %s is ready to install"), version);

      if (gimp_updater_get_install_on_exit (updater))
        status = g_strdup (_("It will be installed when GIMP closes."));
      else
        status = g_strdup (_("GIMP has to close to be updated. You can save "
                             "your images first."));

      default_response = RESPONSE_RESTART;
      break;

    case GIMP_UPDATER_FAILED:
      status = g_strdup (error);
      break;
    }

  gtk_label_set_text (GTK_LABEL (private->title), title);
  gtk_label_set_text (GTK_LABEL (private->status), status ? status : "");
  gtk_widget_set_visible (private->status, status != NULL);
  update_dialog_set_notes (private, notes);

  g_free (title);
  g_free (status);

  gtk_widget_set_visible (private->progress,
                          phase == GIMP_UPDATER_DOWNLOADING);

  if (phase == GIMP_UPDATER_DOWNLOADING)
    {
      gint64  received;
      gint64  total;
      gchar  *received_text;
      gchar  *text;

      gimp_updater_get_progress (updater, &received, &total);

      received_text = g_format_size (received);

      if (total > 0)
        {
          gchar *total_text = g_format_size (total);

          /* Translators: for instance "12 MB of 300 MB". */
          text = g_strdup_printf (_("%s of %s"), received_text, total_text);
          gtk_progress_bar_set_fraction (GTK_PROGRESS_BAR (private->progress),
                                         CLAMP ((gdouble) received / total,
                                                0.0, 1.0));
          g_free (total_text);
        }
      else
        {
          text = g_strdup (received_text);
          gtk_progress_bar_pulse (GTK_PROGRESS_BAR (private->progress));
        }

      gtk_progress_bar_set_text (GTK_PROGRESS_BAR (private->progress), text);
      g_free (received_text);
      g_free (text);
    }

  /* After a failure, whatever is still to be done can be tried again. */
  {
    gboolean staged = (phase == GIMP_UPDATER_READY ||
                       (phase == GIMP_UPDATER_FAILED &&
                        gimp_updater_is_downloaded (updater)));
    gboolean offered = (phase == GIMP_UPDATER_AVAILABLE ||
                        (phase == GIMP_UPDATER_FAILED && ! staged));

    update_dialog_show_button (private, RESPONSE_CHECK,
                               phase == GIMP_UPDATER_IDLE);
    update_dialog_show_button (private, RESPONSE_SKIP,
                               offered || phase == GIMP_UPDATER_FAILED);
    update_dialog_show_button (private, RESPONSE_CANCEL_DOWNLOAD,
                               phase == GIMP_UPDATER_DOWNLOADING);
    update_dialog_show_button (private, RESPONSE_OPEN_PAGE,
                               offered && ! can_install &&
                               gimp_updater_get_page_url (updater));
    update_dialog_show_button (private, RESPONSE_DOWNLOAD,
                               offered && can_install);
    update_dialog_show_button (private, RESPONSE_ON_EXIT,
                               staged &&
                               ! gimp_updater_get_install_on_exit (updater));
    update_dialog_show_button (private, RESPONSE_RESTART, staged);

    if (phase == GIMP_UPDATER_FAILED)
      default_response = staged ? RESPONSE_RESTART :
                         can_install ? RESPONSE_DOWNLOAD : RESPONSE_OPEN_PAGE;
  }

  gtk_dialog_set_default_response (GTK_DIALOG (private->dialog),
                                   default_response);
}
