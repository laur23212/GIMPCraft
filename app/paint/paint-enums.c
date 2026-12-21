
/* Generated data (by gimp-mkenums) */

#include "stamp-paint-enums.h"
#include "config.h"
#include <gio/gio.h>
#include "libgimpbase/gimpbase.h"
#include "paint-enums.h"
#include "gimp-intl.h"

/* enumerations from "paint-enums.h" */
GType
gimp_brush_application_mode_get_type (void)
{
  static const GEnumValue values[] =
  {
    { GIMP_BRUSH_HARD, "GIMP_BRUSH_HARD", "hard" },
    { GIMP_BRUSH_SOFT, "GIMP_BRUSH_SOFT", "soft" },
    { 0, NULL, NULL }
  };

  static const GimpEnumDesc descs[] =
  {
    { GIMP_BRUSH_HARD, "GIMP_BRUSH_HARD", NULL },
    { GIMP_BRUSH_SOFT, "GIMP_BRUSH_SOFT", NULL },
    { 0, NULL, NULL }
  };

  static GType type = 0;

  if (G_UNLIKELY (! type))
    {
      type = g_enum_register_static ("GimpBrushApplicationMode", values);
      gimp_type_set_translation_context (type, "brush-application-mode");
      gimp_enum_set_value_descriptions (type, descs);
    }

  return type;
}

GType
gimp_perspective_clone_mode_get_type (void)
{
  static const GEnumValue values[] =
  {
    { GIMP_PERSPECTIVE_CLONE_MODE_ADJUST, "GIMP_PERSPECTIVE_CLONE_MODE_ADJUST", "adjust" },
    { GIMP_PERSPECTIVE_CLONE_MODE_PAINT, "GIMP_PERSPECTIVE_CLONE_MODE_PAINT", "paint" },
    { 0, NULL, NULL }
  };

  static const GimpEnumDesc descs[] =
  {
    { GIMP_PERSPECTIVE_CLONE_MODE_ADJUST, NC_("perspective-clone-mode", "Modify Perspective"), NULL },
    { GIMP_PERSPECTIVE_CLONE_MODE_PAINT, NC_("perspective-clone-mode", "Perspective Clone"), NULL },
    { 0, NULL, NULL }
  };

  static GType type = 0;

  if (G_UNLIKELY (! type))
    {
      type = g_enum_register_static ("GimpPerspectiveCloneMode", values);
      gimp_type_set_translation_context (type, "perspective-clone-mode");
      gimp_enum_set_value_descriptions (type, descs);
    }

  return type;
}

GType
gimp_source_align_mode_get_type (void)
{
  static const GEnumValue values[] =
  {
    { GIMP_SOURCE_ALIGN_NO, "GIMP_SOURCE_ALIGN_NO", "no" },
    { GIMP_SOURCE_ALIGN_YES, "GIMP_SOURCE_ALIGN_YES", "yes" },
    { GIMP_SOURCE_ALIGN_REGISTERED, "GIMP_SOURCE_ALIGN_REGISTERED", "registered" },
    { GIMP_SOURCE_ALIGN_FIXED, "GIMP_SOURCE_ALIGN_FIXED", "fixed" },
    { 0, NULL, NULL }
  };

  static const GimpEnumDesc descs[] =
  {
    { GIMP_SOURCE_ALIGN_NO, NC_("source-align-mode", "None"), NULL },
    { GIMP_SOURCE_ALIGN_YES, NC_("source-align-mode", "Aligned"), NULL },
    { GIMP_SOURCE_ALIGN_REGISTERED, NC_("source-align-mode", "Registered"), NULL },
    { GIMP_SOURCE_ALIGN_FIXED, NC_("source-align-mode", "Fixed"), NULL },
    { 0, NULL, NULL }
  };

  static GType type = 0;

  if (G_UNLIKELY (! type))
    {
      type = g_enum_register_static ("GimpSourceAlignMode", values);
      gimp_type_set_translation_context (type, "source-align-mode");
      gimp_enum_set_value_descriptions (type, descs);
    }

  return type;
}

GType
gimp_sponge_mode_get_type (void)
{
  static const GEnumValue values[] =
  {
    { GIMP_SPONGE_DESATURATE, "GIMP_SPONGE_DESATURATE", "desaturate" },
    { GIMP_SPONGE_SATURATE, "GIMP_SPONGE_SATURATE", "saturate" },
    { 0, NULL, NULL }
  };

  static const GimpEnumDesc descs[] =
  {
    { GIMP_SPONGE_DESATURATE, NC_("sponge-mode", "Desaturate"), NULL },
    { GIMP_SPONGE_SATURATE, NC_("sponge-mode", "Saturate"), NULL },
    { 0, NULL, NULL }
  };

  static GType type = 0;

  if (G_UNLIKELY (! type))
    {
      type = g_enum_register_static ("GimpSpongeMode", values);
      gimp_type_set_translation_context (type, "sponge-mode");
      gimp_enum_set_value_descriptions (type, descs);
    }

  return type;
}

GType
gimp_color_replace_mode_get_type (void)
{
  static const GEnumValue values[] =
  {
    { GIMP_COLOR_REPLACE_COLOR, "GIMP_COLOR_REPLACE_COLOR", "color" },
    { GIMP_COLOR_REPLACE_HUE, "GIMP_COLOR_REPLACE_HUE", "hue" },
    { GIMP_COLOR_REPLACE_SATURATION, "GIMP_COLOR_REPLACE_SATURATION", "saturation" },
    { GIMP_COLOR_REPLACE_LUMINOSITY, "GIMP_COLOR_REPLACE_LUMINOSITY", "luminosity" },
    { 0, NULL, NULL }
  };

  static const GimpEnumDesc descs[] =
  {
    { GIMP_COLOR_REPLACE_COLOR, NC_("color-replace-mode", "Color"), NULL },
    { GIMP_COLOR_REPLACE_HUE, NC_("color-replace-mode", "Hue"), NULL },
    { GIMP_COLOR_REPLACE_SATURATION, NC_("color-replace-mode", "Saturation"), NULL },
    { GIMP_COLOR_REPLACE_LUMINOSITY, NC_("color-replace-mode", "Luminosity"), NULL },
    { 0, NULL, NULL }
  };

  static GType type = 0;

  if (G_UNLIKELY (! type))
    {
      type = g_enum_register_static ("GimpColorReplaceMode", values);
      gimp_type_set_translation_context (type, "color-replace-mode");
      gimp_enum_set_value_descriptions (type, descs);
    }

  return type;
}

GType
gimp_retouch_sampling_get_type (void)
{
  static const GEnumValue values[] =
  {
    { GIMP_RETOUCH_SAMPLING_CONTINUOUS, "GIMP_RETOUCH_SAMPLING_CONTINUOUS", "continuous" },
    { GIMP_RETOUCH_SAMPLING_ONCE, "GIMP_RETOUCH_SAMPLING_ONCE", "once" },
    { GIMP_RETOUCH_SAMPLING_BACKGROUND, "GIMP_RETOUCH_SAMPLING_BACKGROUND", "background" },
    { 0, NULL, NULL }
  };

  static const GimpEnumDesc descs[] =
  {
    { GIMP_RETOUCH_SAMPLING_CONTINUOUS, NC_("retouch-sampling", "Continuous"), NULL },
    { GIMP_RETOUCH_SAMPLING_ONCE, NC_("retouch-sampling", "Once"), NULL },
    { GIMP_RETOUCH_SAMPLING_BACKGROUND, NC_("retouch-sampling", "Background color"), NULL },
    { 0, NULL, NULL }
  };

  static GType type = 0;

  if (G_UNLIKELY (! type))
    {
      type = g_enum_register_static ("GimpRetouchSampling", values);
      gimp_type_set_translation_context (type, "retouch-sampling");
      gimp_enum_set_value_descriptions (type, descs);
    }

  return type;
}

GType
gimp_retouch_limits_get_type (void)
{
  static const GEnumValue values[] =
  {
    { GIMP_RETOUCH_LIMITS_CONTIGUOUS, "GIMP_RETOUCH_LIMITS_CONTIGUOUS", "contiguous" },
    { GIMP_RETOUCH_LIMITS_DISCONTIGUOUS, "GIMP_RETOUCH_LIMITS_DISCONTIGUOUS", "discontiguous" },
    { 0, NULL, NULL }
  };

  static const GimpEnumDesc descs[] =
  {
    { GIMP_RETOUCH_LIMITS_CONTIGUOUS, NC_("retouch-limits", "Contiguous"), NULL },
    { GIMP_RETOUCH_LIMITS_DISCONTIGUOUS, NC_("retouch-limits", "Discontiguous"), NULL },
    { 0, NULL, NULL }
  };

  static GType type = 0;

  if (G_UNLIKELY (! type))
    {
      type = g_enum_register_static ("GimpRetouchLimits", values);
      gimp_type_set_translation_context (type, "retouch-limits");
      gimp_enum_set_value_descriptions (type, descs);
    }

  return type;
}

GType
gimp_history_source_get_type (void)
{
  static const GEnumValue values[] =
  {
    { GIMP_HISTORY_SOURCE_OLDEST, "GIMP_HISTORY_SOURCE_OLDEST", "oldest" },
    { GIMP_HISTORY_SOURCE_MARKED, "GIMP_HISTORY_SOURCE_MARKED", "marked" },
    { 0, NULL, NULL }
  };

  static const GimpEnumDesc descs[] =
  {
    { GIMP_HISTORY_SOURCE_OLDEST, NC_("history-source", "Oldest state"), NULL },
    { GIMP_HISTORY_SOURCE_MARKED, NC_("history-source", "Marked state"), NULL },
    { 0, NULL, NULL }
  };

  static GType type = 0;

  if (G_UNLIKELY (! type))
    {
      type = g_enum_register_static ("GimpHistorySource", values);
      gimp_type_set_translation_context (type, "history-source");
      gimp_enum_set_value_descriptions (type, descs);
    }

  return type;
}

GType
gimp_art_history_style_get_type (void)
{
  static const GEnumValue values[] =
  {
    { GIMP_ART_HISTORY_TIGHT_SHORT, "GIMP_ART_HISTORY_TIGHT_SHORT", "tight-short" },
    { GIMP_ART_HISTORY_TIGHT_MEDIUM, "GIMP_ART_HISTORY_TIGHT_MEDIUM", "tight-medium" },
    { GIMP_ART_HISTORY_TIGHT_LONG, "GIMP_ART_HISTORY_TIGHT_LONG", "tight-long" },
    { GIMP_ART_HISTORY_LOOSE_MEDIUM, "GIMP_ART_HISTORY_LOOSE_MEDIUM", "loose-medium" },
    { GIMP_ART_HISTORY_LOOSE_LONG, "GIMP_ART_HISTORY_LOOSE_LONG", "loose-long" },
    { GIMP_ART_HISTORY_DAB, "GIMP_ART_HISTORY_DAB", "dab" },
    { GIMP_ART_HISTORY_TIGHT_CURL, "GIMP_ART_HISTORY_TIGHT_CURL", "tight-curl" },
    { GIMP_ART_HISTORY_LOOSE_CURL, "GIMP_ART_HISTORY_LOOSE_CURL", "loose-curl" },
    { 0, NULL, NULL }
  };

  static const GimpEnumDesc descs[] =
  {
    { GIMP_ART_HISTORY_TIGHT_SHORT, NC_("art-history-style", "Tight short"), NULL },
    { GIMP_ART_HISTORY_TIGHT_MEDIUM, NC_("art-history-style", "Tight medium"), NULL },
    { GIMP_ART_HISTORY_TIGHT_LONG, NC_("art-history-style", "Tight long"), NULL },
    { GIMP_ART_HISTORY_LOOSE_MEDIUM, NC_("art-history-style", "Loose medium"), NULL },
    { GIMP_ART_HISTORY_LOOSE_LONG, NC_("art-history-style", "Loose long"), NULL },
    { GIMP_ART_HISTORY_DAB, NC_("art-history-style", "Dab"), NULL },
    { GIMP_ART_HISTORY_TIGHT_CURL, NC_("art-history-style", "Tight curl"), NULL },
    { GIMP_ART_HISTORY_LOOSE_CURL, NC_("art-history-style", "Loose curl"), NULL },
    { 0, NULL, NULL }
  };

  static GType type = 0;

  if (G_UNLIKELY (! type))
    {
      type = g_enum_register_static ("GimpArtHistoryStyle", values);
      gimp_type_set_translation_context (type, "art-history-style");
      gimp_enum_set_value_descriptions (type, descs);
    }

  return type;
}


/* Generated data ends here */

