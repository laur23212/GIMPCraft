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

/* gimpdreamfile.c — Makes one file out of the downloaded ones, for drawing.
 *
 * exports: gimp_dream_file_merge()
 * used_by: app/dialogs/remove-object.c → remove_object_download_thread
 * related: app/core/gimpphotodreamer.cc — uses the result
 *          tools/make-dream-models.py — expects matrices to be turned, as here
 * rules:   the result has the header of the model, so everything is at the same
 *          place in it as before
 * agent:   claude-opus-5-6 | anthropic | 2026-12-24 | reimagine | created
 */

/*  The network could do this itself every time it is loaded, but would need
 *  18 GB of memory for that, instead of 6.
 *
 *  A "safetensors" file is the length of its header, the header in JSON, and then
 *  the numbers. These are "half" numbers in both files. A "LoRA" file changes the
 *  matrices of a network: the change of each is the product of two small ones.
 */

#include "config.h"

#include <string.h>

#include <gegl.h>
#include <gio/gio.h>
#include <glib/gstdio.h>
#include <json-glib/json-glib.h>

#include "gimpdreamfile.h"


#define HALF 2  /*  bytes  */


typedef struct
{
  GMappedFile  *file;
  JsonParser   *parser;
  JsonObject   *header;   /*  belongs to the parser  */
  const guint8 *numbers;
  gsize         size;     /*  of the numbers         */
} Tensors;

typedef struct
{
  const gchar  *name;
  const guint8 *data;
  gsize         offset;
  gsize         length;   /*  how many numbers       */
  gint          rows;
  gint          columns;  /*  all other dimensions   */
  gint          n_dims;
} Tensor;

typedef struct
{
  gfloat       *result;
  const gfloat *up;
  const gfloat *down;
  gint          rank;
  gint          columns;
  gfloat        scale;
} Product;


static void
tensors_clear (Tensors *tensors)
{
  g_clear_object (&tensors->parser);
  g_clear_pointer (&tensors->file, g_mapped_file_unref);
}

static gboolean
tensors_open (Tensors      *tensors,
              const gchar  *path,
              GError      **error)
{
  const guint8 *data;
  gsize         size;
  guint64       length = 0;

  tensors->file = g_mapped_file_new (path, FALSE, error);
  if (! tensors->file)
    return FALSE;

  data = (const guint8 *) g_mapped_file_get_contents (tensors->file);
  size = g_mapped_file_get_length (tensors->file);

  if (size > 8)
    {
      memcpy (&length, data, 8);
      length = GUINT64_FROM_LE (length);
    }

  if (length == 0 || length > size - 8)
    {
      g_set_error (error, G_IO_ERROR, G_IO_ERROR_INVALID_DATA,
                   "%s is damaged", path);
      return FALSE;
    }

  tensors->parser = json_parser_new ();
  if (! json_parser_load_from_data (tensors->parser, (const gchar *) data + 8,
                                    length, error))
    return FALSE;

  if (! JSON_NODE_HOLDS_OBJECT (json_parser_get_root (tensors->parser)))
    {
      g_set_error (error, G_IO_ERROR, G_IO_ERROR_INVALID_DATA,
                   "%s is damaged", path);
      return FALSE;
    }

  tensors->header  = json_node_get_object (json_parser_get_root (tensors->parser));
  tensors->numbers = data + 8 + length;
  tensors->size    = size - 8 - length;

  return TRUE;
}

static gboolean
tensors_get (Tensors     *tensors,
             const gchar *name,
             Tensor      *tensor)
{
  JsonObject *entry;
  JsonArray  *shape;
  JsonArray  *offsets;
  gint64      begin, end;

  if (! json_object_has_member (tensors->header, name))
    return FALSE;

  entry   = json_object_get_object_member (tensors->header, name);
  shape   = json_object_get_array_member (entry, "shape");
  offsets = json_object_get_array_member (entry, "data_offsets");

  if (! shape || ! offsets || json_array_get_length (offsets) != 2 ||
      g_strcmp0 (json_object_get_string_member (entry, "dtype"), "F16"))
    return FALSE;

  begin = json_array_get_int_element (offsets, 0);
  end   = json_array_get_int_element (offsets, 1);

  if (begin < 0 || end < begin || end > (gint64) tensors->size)
    return FALSE;

  tensor->name    = name;
  tensor->data    = tensors->numbers + begin;
  tensor->offset  = begin;
  tensor->length  = (end - begin) / HALF;
  tensor->n_dims  = json_array_get_length (shape);
  tensor->rows    = tensor->n_dims ? json_array_get_int_element (shape, 0) : 1;
  tensor->columns = 1;

  for (gint i = 1; i < tensor->n_dims; i++)
    tensor->columns *= json_array_get_int_element (shape, i);

  return (gsize) tensor->rows * tensor->columns == tensor->length;
}

static gint
tensor_compare (gconstpointer a,
                gconstpointer b)
{
  const Tensor *first  = a;
  const Tensor *second = b;

  return first->offset < second->offset ? -1 : first->offset > second->offset;
}

static void
convert (const gchar   *from,
         gconstpointer  in,
         const gchar   *to,
         gpointer       out,
         gsize          n)
{
  babl_process (babl_fish (babl_format_n (babl_type (from), 1),
                           babl_format_n (babl_type (to), 1)),
                in, out, n);
}

static gfloat *
tensor_read (const Tensor *tensor)
{
  gfloat *values = g_new (gfloat, MAX (tensor->length, 1));

  convert ("half", tensor->data, "float", values, tensor->length);

  return values;
}

static void
add_product (gsize    offset,
             gsize    size,
             gpointer data)
{
  const Product *product = data;

  for (gsize row = offset; row < offset + size; row++)
    {
      gfloat *result = product->result + row * product->columns;

      for (gint r = 0; r < product->rank; r++)
        {
          const gfloat *down   = product->down + (gsize) r * product->columns;
          const gfloat  factor = (product->scale *
                                  product->up[row * product->rank + r]);

          for (gint i = 0; i < product->columns; i++)
            result[i] += factor * down[i];
        }
    }
}

/*  %FALSE if the files do not fit together. No change at all is fine.  */
static gboolean
apply_change (Tensors      *change,
              const Tensor *tensor,
              gfloat       *values,
              gint         *n_changed)
{
  GString  *base;
  gchar    *name;
  Tensor    alpha, up, down;
  gboolean  found;
  gboolean  fits = TRUE;

  if (! g_str_has_suffix (tensor->name, ".weight"))
    return TRUE;

  base = g_string_new ("lora_unet_");
  g_string_append_len (base, tensor->name,
                       strlen (tensor->name) - strlen (".weight"));
  g_strdelimit (base->str, ".", '_');

  name  = g_strconcat (base->str, ".alpha", NULL);
  found = tensors_get (change, name, &alpha);
  g_free (name);

  if (found)
    {
      name = g_strconcat (base->str, ".lora_up.weight", NULL);
      fits = tensors_get (change, name, &up);
      g_free (name);

      name = g_strconcat (base->str, ".lora_down.weight", NULL);
      fits = fits && tensors_get (change, name, &down);
      g_free (name);

      fits = (fits                             &&
              alpha.length  == 1               &&
              up.rows       == tensor->rows    &&
              up.columns    == down.rows       &&
              down.columns  == tensor->columns &&
              down.rows     >  0);
    }

  if (found && fits)
    {
      gfloat  *a       = tensor_read (&alpha);
      gfloat  *u       = tensor_read (&up);
      gfloat  *d       = tensor_read (&down);
      Product  product = { values, u, d, down.rows, down.columns,
                           a[0] / down.rows };

      gegl_parallel_distribute_range (tensor->rows, 1.0, add_product, &product);

      g_free (a);
      g_free (u);
      g_free (d);

      (*n_changed)++;
    }

  g_string_free (base, TRUE);

  return fits;
}

static gfloat *
turn (gfloat *values,
      gint    rows,
      gint    columns)
{
  gfloat *turned = g_new (gfloat, (gsize) rows * columns);

  for (gint y = 0; y < rows; y++)
    for (gint x = 0; x < columns; x++)
      turned[(gsize) x * rows + y] = values[(gsize) y * columns + x];

  g_free (values);

  return turned;
}


/*  public functions  */

/**
 * gimp_dream_file_merge:
 * @model:       the numbers of the network
 * @change:      the "LoRA" file for it
 * @result:      where to write what comes out
 * @cancellable: to stop it from another thread
 * @error:       return location for errors
 *
 * Adds @change to @model. Takes some seconds, call it in a thread. @result is
 * only there when all of it was written.
 *
 * Returns: %TRUE if it worked
 **/
gboolean
gimp_dream_file_merge (const gchar   *model,
                       const gchar   *change,
                       const gchar   *result,
                       GCancellable  *cancellable,
                       GError       **error)
{
  Tensors            from      = { 0, };
  Tensors            by        = { 0, };
  GArray            *list      = g_array_new (FALSE, FALSE, sizeof (Tensor));
  gchar             *part      = g_strconcat (result, ".part", NULL);
  GFile             *file      = g_file_new_for_path (part);
  GFileOutputStream *output    = NULL;
  gsize              at        = 0;
  gint               n_changed = 0;
  gboolean           success   = FALSE;
  GList             *names     = NULL;

  if (! tensors_open (&from, model, error) ||
      ! tensors_open (&by, change, error))
    goto out;

  names = json_object_get_members (from.header);

  for (GList *iter = names; iter; iter = iter->next)
    {
      Tensor tensor;

      if (! strcmp (iter->data, "__metadata__"))
        continue;

      if (! tensors_get (&from, iter->data, &tensor))
        goto damaged;

      g_array_append_val (list, tensor);
    }

  g_array_sort (list, tensor_compare);

  output = g_file_replace (file, NULL, FALSE, G_FILE_CREATE_NONE,
                           cancellable, error);
  if (! output ||
      ! g_output_stream_write_all (G_OUTPUT_STREAM (output),
                                   g_mapped_file_get_contents (from.file),
                                   g_mapped_file_get_length (from.file) - from.size,
                                   NULL, cancellable, error))
    goto out;

  for (guint i = 0; i < list->len; i++)
    {
      const Tensor *tensor = &g_array_index (list, Tensor, i);
      gfloat       *values;
      guint8       *data;
      gboolean      written;

      if (tensor->offset != at)
        goto damaged;

      values = tensor_read (tensor);

      if (! apply_change (&by, tensor, values, &n_changed))
        {
          g_free (values);
          goto damaged;
        }

      if (tensor->n_dims == 2)
        values = turn (values, tensor->rows, tensor->columns);

      data = g_malloc (MAX (tensor->length, 1) * HALF);
      convert ("float", values, "half", data, tensor->length);

      written = g_output_stream_write_all (G_OUTPUT_STREAM (output),
                                           data, tensor->length * HALF,
                                           NULL, cancellable, error);
      g_free (data);
      g_free (values);

      if (! written)
        goto out;

      at += tensor->length * HALF;
    }

  if (at != from.size || n_changed == 0)
    goto damaged;

  if (! g_output_stream_close (G_OUTPUT_STREAM (output), cancellable, error))
    goto out;

  if (g_rename (part, result) != 0)
    {
      g_set_error (error, G_IO_ERROR, G_IO_ERROR_FAILED,
                   "%s could not be written", result);
      goto out;
    }

  success = TRUE;
  goto out;

 damaged:
  g_set_error (error, G_IO_ERROR, G_IO_ERROR_INVALID_DATA,
               "%s is damaged", model);

 out:
  g_clear_object (&output);

  if (! success)
    g_unlink (part);

  g_list_free (names);
  g_array_free (list, TRUE);
  g_object_unref (file);
  g_free (part);
  tensors_clear (&from);
  tensors_clear (&by);

  return success;
}
