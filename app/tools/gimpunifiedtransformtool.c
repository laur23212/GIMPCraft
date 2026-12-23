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

#include <gegl.h>
#include <gtk/gtk.h>

#include "libgimpmath/gimpmath.h"
#include "libgimpwidgets/gimpwidgets.h"

#include "tools-types.h"

#include "widgets/gimphelp-ids.h"

#include "core/gimpturn.h"

#include "display/gimpdisplay.h"
#include "display/gimpdisplayshell.h"
#include "display/gimpdisplayshell-transform.h"
#include "display/gimptoolgui.h"
#include "display/gimptooltransformgrid.h"

#include "gimptoolcontrol.h"
#include "gimptransformgridoptions.h"
#include "gimpunifiedtransformtool.h"

#include "gimp-intl.h"


/*  index into trans_info array  */
enum
{
  X0,
  Y0,
  X1,
  Y1,
  X2,
  Y2,
  X3,
  Y3,
  PIVOT_X,
  PIVOT_Y,
};


/*  What the dialog shows instead of a matrix. NULL if it shows the matrix.  */
typedef struct _GimpUnifiedTransformToolPrivate GimpUnifiedTransformToolPrivate;

struct _GimpUnifiedTransformToolPrivate
{
  GtkAdjustment *width_adj;
  GtkAdjustment *height_adj;
  GtkAdjustment *angle_adj;
  GtkWidget     *chain;
  GtkWidget     *size_label;

  /*  the last values, to know how much a linked one has to change  */
  gdouble        width;
  gdouble        height;
};


/*  local function prototypes  */

static void             gimp_unified_transform_tool_matrix_to_info (GimpTransformGridTool    *tg_tool,
                                                                    const GimpMatrix3        *transform);
static void             gimp_unified_transform_tool_apply_info     (GimpTransformGridTool    *tg_tool,
                                                                    const TransInfo           info);
static void             gimp_unified_transform_tool_dialog         (GimpTransformGridTool    *tg_tool);
static void             gimp_unified_transform_tool_dialog_update  (GimpTransformGridTool    *tg_tool);
static void             gimp_unified_transform_tool_prepare        (GimpTransformGridTool    *tg_tool);
static void             gimp_unified_transform_tool_readjust       (GimpTransformGridTool    *tg_tool);
static GimpToolWidget * gimp_unified_transform_tool_get_widget     (GimpTransformGridTool    *tg_tool);
static void             gimp_unified_transform_tool_update_widget  (GimpTransformGridTool    *tg_tool);
static void             gimp_unified_transform_tool_widget_changed (GimpTransformGridTool    *tg_tool);

static void             gimp_unified_transform_tool_info_to_points (GimpGenericTransformTool *generic);


static void             gimp_unified_transform_tool_numbers_changed (GtkAdjustment            *adj,
                                                                    GimpTransformGridTool    *tg_tool);
static void             gimp_unified_transform_tool_turn           (GtkWidget                *button,
                                                                    GimpTransformGridTool    *tg_tool);


G_DEFINE_TYPE_WITH_PRIVATE (GimpUnifiedTransformTool,
                            gimp_unified_transform_tool,
                            GIMP_TYPE_GENERIC_TRANSFORM_TOOL)

#define GET_PRIVATE(obj) ((GimpUnifiedTransformToolPrivate *) \
                          gimp_unified_transform_tool_get_instance_private ((GimpUnifiedTransformTool *) (obj)))

#define parent_class gimp_unified_transform_tool_parent_class


void
gimp_unified_transform_tool_register (GimpToolRegisterCallback  callback,
                                      gpointer                  data)
{
  (* callback) (GIMP_TYPE_UNIFIED_TRANSFORM_TOOL,
                GIMP_TYPE_TRANSFORM_GRID_OPTIONS,
                gimp_transform_grid_options_gui,
                GIMP_CONTEXT_PROP_MASK_BACKGROUND,
                "gimp-unified-transform-tool",
                _("Free Transform"),
                _("Free Transform Tool: "
                  "Transform the layer, selection or path"),
                N_("_Free Transform"), "<primary>T",
                NULL, GIMP_HELP_TOOL_UNIFIED_TRANSFORM,
                GIMP_ICON_TOOL_UNIFIED_TRANSFORM,
                data);
}

static void
gimp_unified_transform_tool_class_init (GimpUnifiedTransformToolClass *klass)
{
  GimpTransformToolClass        *tr_class      = GIMP_TRANSFORM_TOOL_CLASS (klass);
  GimpTransformGridToolClass    *tg_class      = GIMP_TRANSFORM_GRID_TOOL_CLASS (klass);
  GimpGenericTransformToolClass *generic_class = GIMP_GENERIC_TRANSFORM_TOOL_CLASS (klass);

  tg_class->matrix_to_info      = gimp_unified_transform_tool_matrix_to_info;
  tg_class->apply_info          = gimp_unified_transform_tool_apply_info;
  tg_class->dialog              = gimp_unified_transform_tool_dialog;
  tg_class->dialog_update       = gimp_unified_transform_tool_dialog_update;
  tg_class->has_simple_mode     = TRUE;
  tg_class->prepare             = gimp_unified_transform_tool_prepare;
  tg_class->readjust            = gimp_unified_transform_tool_readjust;
  tg_class->get_widget          = gimp_unified_transform_tool_get_widget;
  tg_class->update_widget       = gimp_unified_transform_tool_update_widget;
  tg_class->widget_changed      = gimp_unified_transform_tool_widget_changed;

  generic_class->info_to_points = gimp_unified_transform_tool_info_to_points;

  tr_class->undo_desc           = C_("undo-type", "Unified Transform");
  tr_class->progress_text       = _("Unified transform");
}

static void
gimp_unified_transform_tool_init (GimpUnifiedTransformTool *unified_tool)
{
}

static void
gimp_unified_transform_tool_matrix_to_info (GimpTransformGridTool *tg_tool,
                                            const GimpMatrix3     *transform)
{
  GimpTransformTool        *tr_tool    = GIMP_TRANSFORM_TOOL (tg_tool);
  GimpTransformGridOptions *tg_options = GIMP_TRANSFORM_GRID_TOOL_GET_OPTIONS (tg_tool);

  if (! tg_options->fixedpivot)
    {
      GimpMatrix3 transfer;

      gimp_transform_grid_tool_info_to_matrix (tg_tool, &transfer);
      gimp_matrix3_invert (&transfer);
      gimp_matrix3_mult (transform, &transfer);

      gimp_matrix3_transform_point (&transfer,
                                    tg_tool->trans_info[PIVOT_X],
                                    tg_tool->trans_info[PIVOT_Y],
                                    &tg_tool->trans_info[PIVOT_X],
                                    &tg_tool->trans_info[PIVOT_Y]);
    }

  gimp_matrix3_transform_point (transform,
                                tr_tool->x1,
                                tr_tool->y1,
                                &tg_tool->trans_info[X0],
                                &tg_tool->trans_info[Y0]);
  gimp_matrix3_transform_point (transform,
                                tr_tool->x2,
                                tr_tool->y1,
                                &tg_tool->trans_info[X1],
                                &tg_tool->trans_info[Y1]);
  gimp_matrix3_transform_point (transform,
                                tr_tool->x1,
                                tr_tool->y2,
                                &tg_tool->trans_info[X2],
                                &tg_tool->trans_info[Y2]);
  gimp_matrix3_transform_point (transform,
                                tr_tool->x2,
                                tr_tool->y2,
                                &tg_tool->trans_info[X3],
                                &tg_tool->trans_info[Y3]);
}

static void
gimp_unified_transform_tool_apply_info (GimpTransformGridTool *tg_tool,
                                        const TransInfo        info)
{
  GimpTransformGridOptions *tg_options = GIMP_TRANSFORM_GRID_TOOL_GET_OPTIONS (tg_tool);

  tg_tool->trans_info[X0] = info[X0];
  tg_tool->trans_info[Y0] = info[Y0];

  tg_tool->trans_info[X1] = info[X1];
  tg_tool->trans_info[Y1] = info[Y1];

  tg_tool->trans_info[X2] = info[X2];
  tg_tool->trans_info[Y2] = info[Y2];

  tg_tool->trans_info[X3] = info[X3];
  tg_tool->trans_info[Y3] = info[Y3];

  if (! tg_options->fixedpivot)
    {
      tg_tool->trans_info[PIVOT_X] = info[PIVOT_X];
      tg_tool->trans_info[PIVOT_Y] = info[PIVOT_Y];
    }
}

static void
gimp_unified_transform_tool_get_corners (GimpTransformGridTool *tg_tool,
                                         GimpVector2           *corners)
{
  gint i;

  for (i = 0; i < 4; i++)
    {
      corners[i].x = tg_tool->trans_info[X0 + 2 * i];
      corners[i].y = tg_tool->trans_info[Y0 + 2 * i];
    }
}

static void
gimp_unified_transform_tool_dialog (GimpTransformGridTool *tg_tool)
{
  GimpUnifiedTransformToolPrivate *private = GET_PRIVATE (tg_tool);
  GtkWidget                       *vbox;
  GtkWidget                       *grid;
  GtkWidget                       *hbox;
  GtkWidget                       *button;
  gint                             i;

  struct
  {
    const gchar *icon_name;
    const gchar *tooltip;
  }
  turns[] =
  {
    { GIMP_ICON_OBJECT_ROTATE_270,      N_("Turn by 90 degrees to the left")  },
    { GIMP_ICON_OBJECT_ROTATE_90,       N_("Turn by 90 degrees to the right") },
    { GIMP_ICON_OBJECT_FLIP_HORIZONTAL, N_("Flip horizontally")               },
    { GIMP_ICON_OBJECT_FLIP_VERTICAL,   N_("Flip vertically")                 }
  };

  memset (private, 0, sizeof (GimpUnifiedTransformToolPrivate));

  if (! gimp_transform_grid_tool_is_simple (tg_tool))
    {
      GIMP_TRANSFORM_GRID_TOOL_CLASS (parent_class)->dialog (tg_tool);
      return;
    }

  vbox = gimp_tool_gui_get_vbox (tg_tool->gui);

  grid = gtk_grid_new ();
  gtk_grid_set_row_spacing (GTK_GRID (grid), 4);
  gtk_grid_set_column_spacing (GTK_GRID (grid), 6);
  gtk_box_pack_start (GTK_BOX (vbox), grid, FALSE, FALSE, 0);
  gtk_widget_set_visible (grid, TRUE);

  private->width_adj = gtk_adjustment_new (100.0, -100000.0, 100000.0,
                                           1.0, 10.0, 0.0);
  button = gimp_spin_button_new (private->width_adj, 1.0, 1);
  gtk_spin_button_set_numeric (GTK_SPIN_BUTTON (button), TRUE);
  gtk_entry_set_width_chars (GTK_ENTRY (button), 8);
  gimp_grid_attach_aligned (GTK_GRID (grid), 0, 0, _("_Width (%):"),
                            0.0, 0.5, button, 1);

  private->height_adj = gtk_adjustment_new (100.0, -100000.0, 100000.0,
                                            1.0, 10.0, 0.0);
  button = gimp_spin_button_new (private->height_adj, 1.0, 1);
  gtk_spin_button_set_numeric (GTK_SPIN_BUTTON (button), TRUE);
  gtk_entry_set_width_chars (GTK_ENTRY (button), 8);
  gimp_grid_attach_aligned (GTK_GRID (grid), 0, 1, _("_Height (%):"),
                            0.0, 0.5, button, 1);

  private->chain = gimp_chain_button_new (GIMP_CHAIN_RIGHT);
  gimp_chain_button_set_active (GIMP_CHAIN_BUTTON (private->chain), TRUE);
  gimp_help_set_help_data (private->chain, _("Keep the proportions"), NULL);
  gtk_grid_attach (GTK_GRID (grid), private->chain, 2, 0, 1, 2);
  gtk_widget_set_visible (private->chain, TRUE);

  private->angle_adj = gtk_adjustment_new (0.0, -180.0, 180.0, 0.1, 15.0, 0.0);
  button = gimp_spin_button_new (private->angle_adj, 0.1, 1);
  gtk_spin_button_set_numeric (GTK_SPIN_BUTTON (button), TRUE);
  gtk_spin_button_set_wrap (GTK_SPIN_BUTTON (button), TRUE);
  gtk_entry_set_width_chars (GTK_ENTRY (button), 8);
  gimp_grid_attach_aligned (GTK_GRID (grid), 0, 2, _("_Angle (°):"),
                            0.0, 0.5, button, 1);

  g_signal_connect (private->width_adj, "value-changed",
                    G_CALLBACK (gimp_unified_transform_tool_numbers_changed),
                    tg_tool);
  g_signal_connect (private->height_adj, "value-changed",
                    G_CALLBACK (gimp_unified_transform_tool_numbers_changed),
                    tg_tool);
  g_signal_connect (private->angle_adj, "value-changed",
                    G_CALLBACK (gimp_unified_transform_tool_numbers_changed),
                    tg_tool);

  hbox = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 2);
  gtk_box_pack_start (GTK_BOX (vbox), hbox, FALSE, FALSE, 0);
  gtk_widget_set_visible (hbox, TRUE);

  for (i = 0; i < G_N_ELEMENTS (turns); i++)
    {
      button = gtk_button_new_from_icon_name (turns[i].icon_name,
                                              GTK_ICON_SIZE_MENU);
      gtk_button_set_relief (GTK_BUTTON (button), GTK_RELIEF_NONE);
      gimp_help_set_help_data (button, gettext (turns[i].tooltip), NULL);
      g_object_set_data (G_OBJECT (button), "gimp-turn", GINT_TO_POINTER (i));
      gtk_box_pack_start (GTK_BOX (hbox), button, FALSE, FALSE, 0);
      gtk_widget_set_visible (button, TRUE);

      g_signal_connect (button, "clicked",
                        G_CALLBACK (gimp_unified_transform_tool_turn),
                        tg_tool);
    }

  /*  the size in pixels  */
  private->size_label = gtk_label_new (NULL);
  gtk_box_pack_end (GTK_BOX (hbox), private->size_label, FALSE, FALSE, 0);
  gtk_widget_set_visible (private->size_label, TRUE);
}

static void
gimp_unified_transform_tool_dialog_update (GimpTransformGridTool *tg_tool)
{
  GimpUnifiedTransformToolPrivate *private = GET_PRIVATE (tg_tool);
  GimpTransformTool               *tr_tool = GIMP_TRANSFORM_TOOL (tg_tool);
  GimpVector2                      corners[4];
  GimpTurnBox                      box;
  GtkAdjustment                   *adjs[3];
  gchar                           *text;
  gint                             i;

  if (! private->width_adj)
    {
      GIMP_TRANSFORM_GRID_TOOL_CLASS (parent_class)->dialog_update (tg_tool);
      return;
    }

  gimp_unified_transform_tool_get_corners (tg_tool, corners);
  gimp_turn_get_box (corners, &box);

  private->width  = 100.0 * box.width  / MAX (tr_tool->x2 - tr_tool->x1, 1);
  private->height = 100.0 * box.height / MAX (tr_tool->y2 - tr_tool->y1, 1);

  adjs[0] = private->width_adj;
  adjs[1] = private->height_adj;
  adjs[2] = private->angle_adj;

  for (i = 0; i < G_N_ELEMENTS (adjs); i++)
    {
      g_signal_handlers_block_by_func (adjs[i],
                                       gimp_unified_transform_tool_numbers_changed,
                                       tg_tool);
      gtk_adjustment_set_value (adjs[i],
                                i == 0 ? private->width  :
                                i == 1 ? private->height :
                                         box.angle);
      g_signal_handlers_unblock_by_func (adjs[i],
                                         gimp_unified_transform_tool_numbers_changed,
                                         tg_tool);
    }

  /*  TRANSLATORS: width × height, in pixels  */
  text = g_strdup_printf (_("%d × %d px"),
                          (gint) SIGNED_ROUND (fabs (box.width)),
                          (gint) SIGNED_ROUND (fabs (box.height)));
  gtk_label_set_text (GTK_LABEL (private->size_label), text);
  g_free (text);
}

static void
gimp_unified_transform_tool_set_box (GimpTransformGridTool *tg_tool,
                                     const GimpTurnBox     *box,
                                     gboolean               compress)
{
  GimpTransformTool *tr_tool = GIMP_TRANSFORM_TOOL (tg_tool);
  GimpVector2        corners[4];
  gint               i;

  gimp_unified_transform_tool_get_corners (tg_tool, corners);

  if (gimp_turn_set_box (corners, box))
    {
      for (i = 0; i < 4; i++)
        {
          tg_tool->trans_info[X0 + 2 * i] = corners[i].x;
          tg_tool->trans_info[Y0 + 2 * i] = corners[i].y;
        }

      gimp_transform_grid_tool_push_internal_undo (tg_tool, compress);
    }

  /*  also shows the old numbers again if the new ones are impossible  */
  gimp_transform_tool_recalc_matrix (tr_tool, GIMP_TOOL (tg_tool)->display);
}

static void
gimp_unified_transform_tool_numbers_changed (GtkAdjustment         *adj,
                                             GimpTransformGridTool *tg_tool)
{
  GimpUnifiedTransformToolPrivate *private = GET_PRIVATE (tg_tool);
  GimpTransformTool               *tr_tool = GIMP_TRANSFORM_TOOL (tg_tool);
  GimpVector2                      corners[4];
  GimpTurnBox                      box;
  gdouble                          value = gtk_adjustment_get_value (adj);

  if (! GIMP_TOOL (tg_tool)->display)
    return;

  gimp_unified_transform_tool_get_corners (tg_tool, corners);
  gimp_turn_get_box (corners, &box);

  /*  Change only what the user did, the others are rounded in the dialog  */
  if (adj == private->angle_adj)
    {
      box.angle = value;
    }
  else
    {
      gboolean linked = gimp_chain_button_get_active (GIMP_CHAIN_BUTTON (private->chain));
      gboolean width  = (adj == private->width_adj);
      gdouble  old    = width ? private->width : private->height;

      if (linked && fabs (old) > 1e-6)
        {
          /*  the sign stays with the side that has been edited  */
          gdouble factor = value / old;

          box.width  *= width ? factor : fabs (factor);
          box.height *= width ? fabs (factor) : factor;
        }
      else if (width)
        {
          box.width = value / 100.0 * (tr_tool->x2 - tr_tool->x1);
        }
      else
        {
          box.height = value / 100.0 * (tr_tool->y2 - tr_tool->y1);
        }
    }

  gimp_unified_transform_tool_set_box (tg_tool, &box, TRUE);
}

static void
gimp_unified_transform_tool_turn (GtkWidget             *button,
                                  GimpTransformGridTool *tg_tool)
{
  GimpVector2 corners[4];
  GimpTurnBox box;

  if (! GIMP_TOOL (tg_tool)->display)
    return;

  gimp_unified_transform_tool_get_corners (tg_tool, corners);
  gimp_turn_get_box (corners, &box);

  switch (GPOINTER_TO_INT (g_object_get_data (G_OBJECT (button), "gimp-turn")))
    {
    case 0:
      box.angle -= 90.0;
      break;

    case 1:
      box.angle += 90.0;
      break;

    /*  a mirror also turns the other way round  */
    case 2:
      box.width = - box.width;
      box.angle = - box.angle;
      break;

    case 3:
      box.height = - box.height;
      box.angle  = - box.angle;
      break;
    }

  gimp_unified_transform_tool_set_box (tg_tool, &box, FALSE);
}

static void
gimp_unified_transform_tool_prepare (GimpTransformGridTool *tg_tool)
{
  GimpTransformTool *tr_tool = GIMP_TRANSFORM_TOOL (tg_tool);

  GIMP_TRANSFORM_GRID_TOOL_CLASS (parent_class)->prepare (tg_tool);

  tg_tool->trans_info[PIVOT_X] = (gdouble) (tr_tool->x1 + tr_tool->x2) / 2.0;
  tg_tool->trans_info[PIVOT_Y] = (gdouble) (tr_tool->y1 + tr_tool->y2) / 2.0;

  tg_tool->trans_info[X0] = (gdouble) tr_tool->x1;
  tg_tool->trans_info[Y0] = (gdouble) tr_tool->y1;
  tg_tool->trans_info[X1] = (gdouble) tr_tool->x2;
  tg_tool->trans_info[Y1] = (gdouble) tr_tool->y1;
  tg_tool->trans_info[X2] = (gdouble) tr_tool->x1;
  tg_tool->trans_info[Y2] = (gdouble) tr_tool->y2;
  tg_tool->trans_info[X3] = (gdouble) tr_tool->x2;
  tg_tool->trans_info[Y3] = (gdouble) tr_tool->y2;
}

static void
gimp_unified_transform_tool_readjust (GimpTransformGridTool *tg_tool)
{
  GimpTool                 *tool       = GIMP_TOOL (tg_tool);
  GimpTransformGridOptions *tg_options = GIMP_TRANSFORM_GRID_TOOL_GET_OPTIONS (tg_tool);
  GimpDisplayShell         *shell      = gimp_display_get_shell (tool->display);
  gdouble                   x;
  gdouble                   y;
  gdouble                   r;

  x = shell->disp_width  / 2.0;
  y = shell->disp_height / 2.0;
  r = MAX (MIN (x, y) / G_SQRT2 -
           GIMP_TOOL_TRANSFORM_GRID_MAX_HANDLE_SIZE / 2.0,
           GIMP_TOOL_TRANSFORM_GRID_MAX_HANDLE_SIZE / 2.0);

  if (! tg_options->fixedpivot)
    {
      gimp_display_shell_untransform_xy_f (shell,
                                           x, y,
                                           &tg_tool->trans_info[PIVOT_X],
                                           &tg_tool->trans_info[PIVOT_Y]);
    }

  gimp_display_shell_untransform_xy_f (shell,
                                       x - r, y - r,
                                       &tg_tool->trans_info[X0],
                                       &tg_tool->trans_info[Y0]);
  gimp_display_shell_untransform_xy_f (shell,
                                       x + r, y - r,
                                       &tg_tool->trans_info[X1],
                                       &tg_tool->trans_info[Y1]);
  gimp_display_shell_untransform_xy_f (shell,
                                       x - r, y + r,
                                       &tg_tool->trans_info[X2],
                                       &tg_tool->trans_info[Y2]);
  gimp_display_shell_untransform_xy_f (shell,
                                       x + r, y + r,
                                       &tg_tool->trans_info[X3],
                                       &tg_tool->trans_info[Y3]);
}

static GimpToolWidget *
gimp_unified_transform_tool_get_widget (GimpTransformGridTool *tg_tool)
{
  GimpTool          *tool    = GIMP_TOOL (tg_tool);
  GimpTransformTool *tr_tool = GIMP_TRANSFORM_TOOL (tg_tool);
  GimpDisplayShell  *shell   = gimp_display_get_shell (tool->display);
  GimpToolWidget    *widget;

  widget = gimp_tool_transform_grid_new (shell,
                                         &tr_tool->transform,
                                         tr_tool->x1,
                                         tr_tool->y1,
                                         tr_tool->x2,
                                         tr_tool->y2);

  g_object_set (widget,
                "pivot-x",                 (tr_tool->x1 + tr_tool->x2) / 2.0,
                "pivot-y",                 (tr_tool->y1 + tr_tool->y2) / 2.0,
                "inside-function",         GIMP_TRANSFORM_FUNCTION_MOVE,
                "outside-function",        GIMP_TRANSFORM_FUNCTION_ROTATE,
                "use-corner-handles",      TRUE,
                "use-perspective-handles", TRUE,
                "use-side-handles",        TRUE,
                "use-shear-handles",       TRUE,
                "use-pivot-handle",        TRUE,
                "simple-handles",          gimp_transform_grid_tool_is_simple (tg_tool),
                NULL);

  return widget;
}

static void
gimp_unified_transform_tool_update_widget (GimpTransformGridTool *tg_tool)
{
  GimpTransformTool *tr_tool = GIMP_TRANSFORM_TOOL (tg_tool);

  GIMP_TRANSFORM_GRID_TOOL_CLASS (parent_class)->update_widget (tg_tool);

  g_object_set (tg_tool->widget,
                "x1",      (gdouble) tr_tool->x1,
                "y1",      (gdouble) tr_tool->y1,
                "x2",      (gdouble) tr_tool->x2,
                "y2",      (gdouble) tr_tool->y2,
                "pivot-x", tg_tool->trans_info[PIVOT_X],
                "pivot-y", tg_tool->trans_info[PIVOT_Y],
                "simple-handles", gimp_transform_grid_tool_is_simple (tg_tool),
                NULL);
}

static void
gimp_unified_transform_tool_widget_changed (GimpTransformGridTool *tg_tool)
{
  GimpTransformTool *tr_tool = GIMP_TRANSFORM_TOOL (tg_tool);
  GimpMatrix3       *transform;

  g_object_get (tg_tool->widget,
                "transform", &transform,
                "pivot-x",   &tg_tool->trans_info[PIVOT_X],
                "pivot-y",   &tg_tool->trans_info[PIVOT_Y],
                NULL);

  gimp_matrix3_transform_point (transform,
                                tr_tool->x1, tr_tool->y1,
                                &tg_tool->trans_info[X0],
                                &tg_tool->trans_info[Y0]);
  gimp_matrix3_transform_point (transform,
                                tr_tool->x2, tr_tool->y1,
                                &tg_tool->trans_info[X1],
                                &tg_tool->trans_info[Y1]);
  gimp_matrix3_transform_point (transform,
                                tr_tool->x1, tr_tool->y2,
                                &tg_tool->trans_info[X2],
                                &tg_tool->trans_info[Y2]);
  gimp_matrix3_transform_point (transform,
                                tr_tool->x2, tr_tool->y2,
                                &tg_tool->trans_info[X3],
                                &tg_tool->trans_info[Y3]);

  g_free (transform);

  GIMP_TRANSFORM_GRID_TOOL_CLASS (parent_class)->widget_changed (tg_tool);
}

static void
gimp_unified_transform_tool_info_to_points (GimpGenericTransformTool *generic)
{
  GimpTransformTool     *tr_tool = GIMP_TRANSFORM_TOOL (generic);
  GimpTransformGridTool *tg_tool = GIMP_TRANSFORM_GRID_TOOL (generic);

  generic->input_points[0]  = (GimpVector2) {tr_tool->x1, tr_tool->y1};
  generic->input_points[1]  = (GimpVector2) {tr_tool->x2, tr_tool->y1};
  generic->input_points[2]  = (GimpVector2) {tr_tool->x1, tr_tool->y2};
  generic->input_points[3]  = (GimpVector2) {tr_tool->x2, tr_tool->y2};

  generic->output_points[0] = (GimpVector2) {tg_tool->trans_info[X0],
                                             tg_tool->trans_info[Y0]};
  generic->output_points[1] = (GimpVector2) {tg_tool->trans_info[X1],
                                             tg_tool->trans_info[Y1]};
  generic->output_points[2] = (GimpVector2) {tg_tool->trans_info[X2],
                                             tg_tool->trans_info[Y2]};
  generic->output_points[3] = (GimpVector2) {tg_tool->trans_info[X3],
                                             tg_tool->trans_info[Y3]};
}
