#ifndef SCENE_H
#define SCENE_H


#include "common.h"
#include <mpfr.h>


#define SCENE_FILE_VERSION 1


struct scene
{
  mpfr_t c_re;
  mpfr_t c_im;

  // Actual view width is `width * 2^width_exp`.  Shallow scenes (the f64
  // range) keep width_exp == 0 so every existing code path is unchanged;
  // a deep scene stores a normalised mantissa in [0.5, 1) plus the exponent,
  // which is what makes depths past ~1e-308 representable (stage 5).
  f64 width;
  i32 width_exp;

  f64 bailout;

  f64 lx;
  f64 ly;
  f64 lz;

  u64 iter_max;
  u64 iter_per_color;

  char palette_path[4096];
};


struct scene *
scene_create (void);

void
scene_destroy (struct scene *scene);

i32
scene_save (const char *path, struct scene *scene);

struct scene *
scene_load (const char *path);


// log2 of the actual view width.  Works for both representations: for a
// shallow scene width_exp == 0, so this is exactly log2(width).
static inline f64
scene_log2_width (const struct scene *scene)
{
  if (scene->width == 0.0)
    return -INFINITY;

  return (f64) scene->width_exp + log2 (scene->width);
}


// The actual view width (width * 2^width_exp) as an exact MPFR value, for the
// pixel -> world conversions (pan) that need the real magnitude at depth.
void scene_width_mpfr (const struct scene *scene, mpfr_t out);


// A deep scene stores its width as mantissa * 2^exp with exp != 0; shallow
// scenes (the whole f64 range) keep exp == 0 and the legacy f64 width.
static inline bool
scene_is_deep (const struct scene *scene)
{
  return scene->width_exp != 0;
}


// Split a log2 width into the normalised representation: mantissa in
// [0.5, 1), exponent i32.  Used when a shallow view zooms past the f64 range
// and when a deep view is rescaled/renormalised.
static inline void
scene_width_from_log2 (f64 lw, f64 *mant, i32 *exp)
{
  const i32 il = (i32) floor (lw);
  const f64 m0 = exp2 (lw - (f64) il);   // [1, 2)

  *mant = m0 * 0.5;
  *exp = il + 1;
}


// Renormalise the stored width after it was modified in place.  Shallow widths
// still inside the f64 normal range are left exactly as they are (so the legacy
// path stays bit-identical); a width that left the range, or an already-deep
// one, is folded back into `mantissa * 2^exp`.
static inline void
scene_renormalise_width (struct scene *scene)
{
  if (scene->width == 0.0)
    {
      scene->width_exp = 0;
      return;
    }

  if (scene->width_exp == 0 && scene->width > 1e-300 && scene->width < 1e300)
    return;

  scene_width_from_log2 (scene_log2_width (scene), &scene->width,
                         &scene->width_exp);
}


#endif // SCENE_H

