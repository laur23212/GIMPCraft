/* gimpmovetool-adjust.h — Corner handles, click-to-type and photos in frames
 * for the Move tool.
 *
 * exports: gimp_move_adjust_{update,draw,press,motion,release,cursor}
 * used_by: app/tools/gimpmovetool.c
 */

#pragma once


void       gimp_move_adjust_update  (GimpTool         *tool,
                                     GimpDisplay      *display);
void       gimp_move_adjust_draw    (GimpDrawTool     *draw_tool);
gboolean   gimp_move_adjust_press   (GimpTool         *tool,
                                     const GimpCoords *coords,
                                     GdkModifierType   state,
                                     GimpDisplay      *display);
gboolean   gimp_move_adjust_motion  (GimpTool         *tool,
                                     const GimpCoords *coords,
                                     GimpDisplay      *display);
gboolean   gimp_move_adjust_release (GimpTool              *tool,
                                     const GimpCoords      *coords,
                                     GimpButtonReleaseType  release_type,
                                     GimpDisplay           *display);
gboolean   gimp_move_adjust_key_press (GimpTool       *tool,
                                     GdkEventKey      *kevent,
                                     GimpDisplay      *display);
gboolean   gimp_move_adjust_cursor  (GimpTool         *tool,
                                     const GimpCoords *coords,
                                     GimpDisplay      *display);
