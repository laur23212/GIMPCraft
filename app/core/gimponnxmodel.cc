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

/* gimponnxmodel.cc — Reads the file of a neural network.
 *
 * exports: gimp_onnx_model_read()
 * used_by: app/core/gimpsubjectfinder.cc → get_network
 * related: the format is in onnx.proto of github.com/onnx/onnx. A message of
 *          Protocol Buffers is a list of fields: number, type, value
 * rules:   the file may be damaged: check every length before using it
 *          fields that are not known here are copied as they are
 *          convert() is called twice: to know the size, and to write
 * agent:   claude-opus-5-6 | anthropic | 2026-12-24 | half floats | created
 */

#include "config.h"

#include <string.h>

#include <gio/gio.h>

#include "gimponnxmodel.h"


#define FLOAT 1    /*  TensorProto.DataType  */
#define HALF  10


namespace
{

enum Message
{
  MODEL,
  GRAPH,
  NODE,
  CAST,        /*  a node that changes the type of numbers  */
  ATTRIBUTE,
  CAST_TO,     /*  its attribute with the new type          */
  TENSOR,
  HALF_TENSOR,
  VALUE,
  TYPE,
  TENSOR_TYPE,
  NOTHING
};

struct Field
{
  guint         number;
  guint         type;     /*  0: a number, 2: bytes, 1 and 5: 8 and 4 bytes  */
  guint64       value;    /*  the number, or how many bytes                  */
  const guchar *start;    /*  of the whole field                             */
  const guchar *data;
  const guchar *end;
};

/*  Something that can not be converted, or is not a network  */
struct Damaged {};

}


/*  private functions  */

static guint64
read_number (const guchar **data,
             const guchar  *end)
{
  guint64 value = 0;

  for (gint shift = 0; shift < 64; shift += 7)
    {
      if (*data >= end)
        throw Damaged ();

      const guchar byte = *(*data)++;

      value |= (guint64) (byte & 0x7f) << shift;

      if (! (byte & 0x80))
        return value;
    }

  throw Damaged ();
}

static gsize
write_number (guint64  value,
              guchar  *out)
{
  gsize size = 0;

  do
    {
      const guchar byte = value & 0x7f;

      value >>= 7;

      if (out)
        out[size] = byte | (value ? 0x80 : 0);
      size++;
    }
  while (value);

  return size;
}

static Field
read_field (const guchar *data,
            const guchar *end)
{
  Field field;

  field.start  = data;
  field.value  = read_number (&data, end);
  field.number = field.value >> 3;
  field.type   = field.value & 7;

  switch (field.type)
    {
    case 0:
      field.value = read_number (&data, end);
      field.data  = data;
      break;

    case 1:
      field.data  = data;
      field.value = 8;
      break;

    case 2:
      field.value = read_number (&data, end);
      field.data  = data;
      break;

    case 5:
      field.data  = data;
      field.value = 4;
      break;

    default:
      throw Damaged ();
    }

  if (field.type != 0)
    {
      if (field.value > (guint64) (end - data))
        throw Damaged ();

      data += field.value;
    }

  field.end = data;

  return field;
}

static gboolean
field_is (const Field &field,
          const gchar *text)
{
  return field.type == 2               &&
         field.value == strlen (text)  &&
         ! memcmp (field.data, text, field.value);
}

/*  What is in a field that is a message itself  */
static Message
get_message (Message       parent,
             const Field  &field)
{
  Message message = NOTHING;

  if (field.type != 2)
    return NOTHING;

  switch (parent)
    {
    case MODEL:
      if (field.number == 7)
        message = GRAPH;
      break;

    case GRAPH:
      if (field.number == 1)
        message = NODE;
      else if (field.number == 5)
        message = TENSOR;
      else if (field.number >= 11 && field.number <= 13)
        message = VALUE;
      break;

    case NODE:
    case CAST:
      if (field.number == 5)
        message = ATTRIBUTE;
      break;

    case ATTRIBUTE:
      if (field.number == 5 || field.number == 10)
        message = TENSOR;
      else if (field.number == 6 || field.number == 11)
        message = GRAPH;
      break;

    case VALUE:
      if (field.number == 2)
        message = TYPE;
      break;

    case TYPE:
      if (field.number == 1)
        message = TENSOR_TYPE;
      break;

    default:
      break;
    }

  /*  some are only interesting with something in them  */
  if (message == NODE || message == TENSOR ||
      (message == ATTRIBUTE && parent == CAST))
    {
      const guchar *data = field.data;

      while (data < field.end)
        {
          const Field inner = read_field (data, field.end);

          if (message == NODE && inner.number == 4 && field_is (inner, "Cast"))
            return CAST;
          else if (message == ATTRIBUTE && inner.number == 1 && field_is (inner, "to"))
            return CAST_TO;
          else if (message == TENSOR && inner.number == 2 &&
                   inner.type == 0 && inner.value == HALF)
            return HALF_TENSOR;

          data = inner.end;
        }
    }

  return message;
}

static gfloat
half_to_float (guint16 half)
{
  const guint32 sign     = (guint32) (half & 0x8000) << 16;
  const guint32 exponent = (half >> 10) & 0x1f;
  const guint32 mantissa = half & 0x3ff;
  guint32       bits;
  gfloat        value;

  if (exponent == 0)
    {
      value = mantissa * (1.0f / (1 << 24));

      return sign ? -value : value;
    }

  bits = sign | (mantissa << 13) |
         (exponent == 31 ? 0x7f800000 : (exponent + 112) << 23);
  memcpy (&value, &bits, sizeof (value));

  return value;
}

/*  Returns the size, and writes if there is an @out  */
static gsize
convert (Message       message,
         const guchar *data,
         const guchar *end,
         guchar       *out)
{
  gsize size = 0;

  while (data < end)
    {
      const Field    field = read_field (data, end);
      const Message  inner = get_message (message, field);
      guchar        *here  = out ? out + size : NULL;

      if (inner != NOTHING)
        {
          const gsize inner_size = convert (inner, field.data, field.end, NULL);

          size += write_number ((guint64) field.number << 3 | 2, here);
          size += write_number (inner_size, out ? out + size : NULL);

          if (out)
            convert (inner, field.data, field.end, out + size);
          size += inner_size;
        }
      else if (field.type == 0 && field.value == HALF &&
               ((message == HALF_TENSOR && field.number == 2) ||
                (message == TENSOR_TYPE && field.number == 1) ||
                (message == CAST_TO     && field.number == 3)))
        {
          size += write_number ((guint64) field.number << 3, here);
          size += write_number (FLOAT, out ? out + size : NULL);
        }
      else if (message == HALF_TENSOR && field.number == 9 && field.type == 2)
        {
          size += write_number ((guint64) field.number << 3 | 2, here);
          size += write_number (field.value / 2 * 4, out ? out + size : NULL);

          if (out)
            for (guint64 i = 0; i < field.value / 2; i++)
              {
                const gfloat value =
                  half_to_float (field.data[2 * i] | field.data[2 * i + 1] << 8);

                memcpy (out + size + 4 * i, &value, 4);
              }
          size += field.value / 2 * 4;
        }
      else if (message == HALF_TENSOR &&
               (field.number == 5 || field.number == 13 || field.number == 14))
        {
          /*  the numbers are somewhere else  */
          throw Damaged ();
        }
      else
        {
          const gsize field_size = field.end - field.start;

          if (out)
            memcpy (here, field.start, field_size);
          size += field_size;
        }

      data = field.end;
    }

  return size;
}


/*  public functions  */

/**
 * gimp_onnx_model_read:
 * @path:  the file
 * @error: return location for an error
 *
 * Returns: (transfer full) (nullable): the network, with numbers of 32 bits
 **/
GBytes *
gimp_onnx_model_read (const gchar  *path,
                      GError      **error)
{
  GMappedFile  *file;
  const guchar *data;
  guchar       *result = NULL;
  GBytes       *bytes;
  gsize         size;

  g_return_val_if_fail (path != NULL, NULL);
  g_return_val_if_fail (error == NULL || *error == NULL, NULL);

  file = g_mapped_file_new (path, FALSE, error);
  if (! file)
    return NULL;

  data = (const guchar *) g_mapped_file_get_contents (file);
  size = g_mapped_file_get_length (file);

  try
    {
      const gsize new_size = convert (MODEL, data, data + size, NULL);

      if (new_size != size)
        {
          result = (guchar *) g_try_malloc (new_size);

          if (result)
            {
              convert (MODEL, data, data + size, result);
              size = new_size;
            }
        }
    }
  catch (const Damaged &damaged)
    {
      /*  ONNX Runtime can tell what is wrong with it  */
      g_clear_pointer (&result, g_free);
    }

  if (result)
    bytes = g_bytes_new_take (result, size);
  else
    bytes = g_mapped_file_get_bytes (file);

  g_mapped_file_unref (file);

  return bytes;
}
