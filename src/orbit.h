#ifndef ORBIT_H
#define ORBIT_H

#include "common.h"
#include <mpfr.h>

// Stage 1 of the deep-zoom port (docs/RFF_2_ANALYSIS.md).
//
// The reference orbit is stored as exact MPFR states at every ORBIT_STRIDE
// iterations instead of as two f64 arrays of length N.  Doubles for the
// current segment are regenerated on demand with the very same MPFR operations
// and precision used during generation, so every orbit value is bit-identical
// to the old full-array representation.
//
// Small scenes additionally keep an f64 mirror (filled during the same MPFR
// pass, at zero extra cost) so current render speeds and the GPU path stay
// unchanged.  Above ORBIT_FLAT_BUDGET the mirror is omitted and access goes
// through a per-thread regenerating cursor; memory then no longer grows as
// 16 bytes/iteration.

#define ORBIT_STRIDE 4096
// Record-minima candidates below this length are ignored when choosing a
// rebase point for a capped reference (stage 6).
#define ORBIT_MIN_PERIOD 4
// 2^25 iterations need 512 MiB + 16 bytes for the mirror.  Without it BLA
// rebuilds regenerate the whole orbit through MPFR on every vibe frame, which
// is far more expensive than the mirror itself.
#define ORBIT_FLAT_BUDGET ((usize) 640u * 1024u * 1024u)

// A period candidate is an iteration where |z| reaches a new record minimum.
// an/bn are the first-order perturbation coefficients accumulated up to that
// iteration (log2 magnitudes); they are the raw material for stage 3 (PA).
struct orbit_period
{
  u64 iter;
  f64 z2;
  f64 an_log2;
  f64 bn_log2;
};

struct orbit
{
  bool valid;
  u64 n;                 // highest valid iteration index
  u64 ref_len;           // renderer must rebase on reaching this index (<= n)
  u64 stride;            // checkpoint interval
  mpfr_prec_t prec;      // precision of the generation pass
  usize count;           // number of checkpoints
  mpfr_t *re;            // exact z_re at checkpoint k*stride
  mpfr_t *im;            // exact z_im at checkpoint k*stride
  mpfr_t c_re;           // exact centre the orbit was generated for
  mpfr_t c_im;
  f64 *flat_re;          // optional full f64 mirror (NULL for large N)
  f64 *flat_im;
  u64 flat_cap;          // allocated iterations, reused across regenerations
  u64 version;           // bumped whenever the orbit is regenerated

  // Stage 2 (FPG): record-min period candidates and the first iteration where
  // the linear perturbation no longer covers dcMax.
  struct orbit_period *periods;
  usize period_count;
  usize period_cap;
  u64 fpg_limit;

  // FPG state at the guard stop (`fpg_limit`): z there and the accumulated
  // first-order derivative bn = dZ_L/dc.  RFF's `fpgBn`/`checkpoints.back().z`,
  // used by Locate Minibrot (-z / bn) and as the reference's own length.
  f64 fpg_z_re;
  f64 fpg_z_im;
  f64 fpg_bn_re;
  f64 fpg_bn_im;
  i32 fpg_bn_e;

  // First iteration where |z|^2 exceeds bailout^2 (0 = the reference never
  // escapes within n).  RFF's generator stops walking the reference here; it is
  // also the natural reference length for a boundary view (stage 7).
  u64 escape_iter;

  // First genuine return to the critical point: the critical orbit passes
  // through 0 for a minibrot centre, so this iteration p has Z[p] = 0 (within
  // the view scale) and the reference is periodic with period p.  Rebasing at p
  // is exact; generation can stop there instead of walking iter_max.
  u64 period_zero;

  // Debug: highest reference index read through orbit_at since generation.
  u64 max_read;
};

// Return true to abandon generation (the caller changed generation).
typedef bool (*orbit_cancel_fn) (void *arg);

void orbit_init (struct orbit *o);
void orbit_clear (struct orbit *o);
void orbit_invalidate (struct orbit *o);

bool orbit_generate (struct orbit *o, u64 n, const mpfr_t c_re,
                     const mpfr_t c_im, mpfr_prec_t prec, f64 dc_log2,
                     f64 bailout, bool allow_flat, orbit_cancel_fn cancel,
                     void *cancel_arg);

// First-order offset (extended-exponent complex: mantissa * 2^e per component)
// from the reference centre to the nearest minibrot, from the FPG guard stop:
// off = -Z_L / bn_L (RFF MB2Locator::calcCenterOffset).  Returns false if the
// guard never fired (no meaningful bn) or the reference is invalid.
bool orbit_minibrot_offset (struct orbit *o, f64 *re, f64 *im, i32 *e);

// Thread-safe: each calling thread owns its own regenerating window.
bool orbit_at (struct orbit *o, u64 j, f64 *re, f64 *im);

bool orbit_has_flat (const struct orbit *o);
u64 orbit_stride (const struct orbit *o);

usize orbit_period_count (const struct orbit *o);
bool orbit_period_at (const struct orbit *o, usize i, struct orbit_period *out);
u64 orbit_fpg_limit (const struct orbit *o);

#endif // ORBIT_H
