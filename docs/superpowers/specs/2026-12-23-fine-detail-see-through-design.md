# Fine detail and see-through cloth

## Why

Select Subject shows the network the whole image at 1024x1024 pixels. In a photo
of 24 megapixels, a spoke or a wire is thinner than one of these pixels and gets
lost. Thin cloth is another problem: the network says "cloth" or "not cloth",
but the background shows through all of it.

## Fine detail

- After the usual result, the network looks at the edges once more in up to nine
  overlapping parts, each 1536 pixels wide (larger if there would be more).
- A part alone does not show what the subject is. So only what is close to the
  edges of the first result may change (`Certain` in `gimpsubjectfinder.cc`).
- Measured with BEN2 on pictures where the right answer is known (part of the
  image that is wrong): bike 2.54 % -> 1.23 %, cart 4.54 % -> 3.22 %.
- *Select > Subject with Fine Detail* does it once. The checkbox *Fine Detail*
  next to the button *Select Subject* is a setting, also used by *Best Quality*
  of Object Selection.
- Progress in percent and Cancel, as before.

Approaches: parts of 1024 pixels are only a little better (cart 2.87 %) and
take more than twice the runs. A larger network input is not possible, the
model has a fixed size.

## See-through cloth

- In *Refine Edge*, a brush marks where the cloth is. Ctrl erases.
- `gimp_sheer_refine_mask()` takes the background from unselected pixels next to
  the painted area, and the color of the cloth from its thickest pixels. How far
  a pixel is between both is how much is cloth. Other colors, like the arm below
  the cloth, stay as solid as they are.
- It calculates in linear light, like layers do.
- `gimp_matte_remember()` also keeps the colors without the background, for
  Layer via Copy and Layer via Cut.

Approaches: another network for see-through things would need another download.
Finding the cloth automatically is not reliable; painting is quick, and shows
the result at once.

## Limits

- Cloth in front of a busy background keeps traces of it.
- Fine detail only helps with images larger than 1024 pixels.
