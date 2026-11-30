#include "orbit.h"
#include "config.h"
#include <gmp.h>

// Debug-only (MANDEX_ORBIT_STATS): record the highest index read.  Off by
// default so the hot orbit_at path never writes a shared field.
static bool orbit_track_reads = false;

// One step of z <- z^2 + c.  Generation and segment regeneration MUST share
// this function: MPFR is deterministic, so identical operations at identical
// precision reproduce bit-identical doubles.
static inline void
orbit_step (mpfr_t z_re, mpfr_t z_im, mpfr_t two, mpfr_t t, mpfr_t z_re_new,
            const mpfr_t c_re, const mpfr_t c_im)
{
  mpfr_sqr (t, z_im, MPFR_RNDN);
  mpfr_fms (z_re_new, z_re, z_re, t, MPFR_RNDN);
  mpfr_mul (t, z_re, z_im, MPFR_RNDN);
  mpfr_fma (z_im, t, two, c_im, MPFR_RNDN);
  mpfr_add (z_re, z_re_new, c_re, MPFR_RNDN);
}


// Fixed-point (GMP integer) mirror of orbit_step (stage 8, RFF-2.0
// fixed_point_complex).  A value is an integer scaled by 2^shift, so adding two
// values is a plain integer add and a product is one integer multiply followed
// by a shift.  MPFR pays per-call rounding/precision bookkeeping on top of the
// multiply; the integers do not.  The integer part is unbounded, so this is
// only valid while |z| stays O(1): the walk hands over to MPFR at the escape.
//
// The reference must stay correct at double resolution (the perturbation and
// BLA read doubles).  shift = prec + 64 gives an absolute error of ~2^-(prec+64)
// per step; the FPG guard bounds the error amplification by |bn| <= 2^(depth+2),
// so the final error stays ~2^-150, far below the 2^-53 a double keeps.
static inline f64
fx_to_d (const mpz_t v, i32 shift)
{
  signed long e;
  const f64 m = mpz_get_d_2exp (&e, v);
  return ldexp (m, (i32) e - shift);
}


static inline void
fx_to_mpfr (mpfr_t dst, const mpz_t v, i32 shift)
{
  mpfr_set_z (dst, v, MPFR_RNDN);
  mpfr_div_2ui (dst, dst, (unsigned long) shift, MPFR_RNDN);
}


// z <- z^2 + c in fixed point, re/im -= integer scaled by 2^shift.
static inline void
fx_step (mpz_t re, mpz_t im, mpz_t t, mpz_t u, i32 shift,
         const mpz_t c_re, const mpz_t c_im)
{
  mpz_mul (t, re, re);
  mpz_mul (u, im, im);
  mpz_sub (t, t, u);
  mpz_fdiv_q_2exp (t, t, shift);
  mpz_add (t, t, c_re);

  mpz_mul (u, re, im);
  mpz_mul_2exp (u, u, 1);
  mpz_fdiv_q_2exp (u, u, shift);
  mpz_add (u, u, c_im);

  mpz_set (re, t);
  mpz_set (im, u);
}


// Complex value as mantissa pair times 2^e.  FPG products of 2z overflow a
// plain double at depth, exactly like the BLA coefficients in bla.c.
struct cex
{
  f64 x, y;
  i32 e;
};

static struct cex
cex_norm (f64 x, f64 y, i32 e)
{
  const f64 m = fmax (fabs (x), fabs (y));

  if (m == 0.0 || !isfinite (m))
    return (struct cex) { 0.0, 0.0, 0 };

  i32 shift;
  frexp (m, &shift);

  const f64 sc = ldexp (1.0, -shift);
  return (struct cex) { x * sc, y * sc, e + shift };
}


static struct cex
cex_mul_complex (struct cex a, f64 x, f64 y)
{
  return cex_norm (a.x * x - a.y * y, a.x * y + a.y * x, a.e);
}


static struct cex
cex_add_one (struct cex a)
{
  const i32 d = a.e;

  if (d > 80)
    return a;

  const f64 sc = ldexp (1.0, -d);
  return cex_norm (a.x + sc, a.y, a.e);
}


static f64
cex_log2 (struct cex v)
{
  const f64 m = v.x * v.x + v.y * v.y;
  return m == 0.0 ? -INFINITY : (f64) v.e + 0.5 * log2 (m);
}


// a / b for extended-exponent complex values.  Both mantissas are normalised,
// so the ratio is O(1) and only the exponents are subtracted.
static struct cex
cex_div (struct cex a, struct cex b)
{
  const f64 den = b.x * b.x + b.y * b.y;

  if (den == 0.0 || !isfinite (den))
    return (struct cex) { 0.0, 0.0, 0 };

  return cex_norm ((a.x * b.x + a.y * b.y) / den,
                   (a.y * b.x - a.x * b.y) / den, a.e - b.e);
}


static void
orbit_release_checkpoints (struct orbit *o)
{
  if (o->re)
    {
      for (usize i = 0; i < o->count; ++i)
        mpfr_clear (o->re[i]);

      free (o->re);
      o->re = NULL;
    }

  if (o->im)
    {
      for (usize i = 0; i < o->count; ++i)
        mpfr_clear (o->im[i]);

      free (o->im);
      o->im = NULL;
    }

  o->count = 0;
}


static void
orbit_release_buffers (struct orbit *o)
{
  orbit_release_checkpoints (o);

  free (o->periods);
  o->periods = NULL;
  o->period_count = 0;
  o->period_cap = 0;
  o->fpg_limit = 0;
  o->fpg_z_re = 0.0;
  o->fpg_z_im = 0.0;
  o->fpg_bn_re = 0.0;
  o->fpg_bn_im = 0.0;
  o->fpg_bn_e = 0;
  o->period_zero = 0;

  free (o->flat_re);
  free (o->flat_im);
  o->flat_re = NULL;
  o->flat_im = NULL;
  o->flat_cap = 0;
}


void
orbit_init (struct orbit *o)
{
  memset (o, 0, sizeof *o);

  o->stride = ORBIT_STRIDE;

  // Read tracking is debug-only: updating a shared field from every worker is
  // false sharing and measurably slows a deep render.
  if (getenv ("MANDEX_ORBIT_STATS"))
    orbit_track_reads = true;

  const char *env = getenv ("MANDEX_ORBIT_STRIDE");

  if (env)
    {
      const long v = strtol (env, NULL, 10);

      if (v >= 32 && v <= (1L << 20))
        o->stride = (u64) v;
    }

  mpfr_inits2 (FLOAT_PREC, o->c_re, o->c_im, (mpfr_ptr) NULL);
}


void
orbit_clear (struct orbit *o)
{
  orbit_release_buffers (o);
  mpfr_clears (o->c_re, o->c_im, (mpfr_ptr) NULL);
  memset (o, 0, sizeof *o);
}


void
orbit_invalidate (struct orbit *o)
{
  orbit_release_buffers (o);
  o->valid = false;
  ++o->version;
}


bool
orbit_generate (struct orbit *o, u64 n, const mpfr_t c_re, const mpfr_t c_im,
                mpfr_prec_t prec, f64 dc_log2, f64 bailout, bool allow_flat,
                orbit_cancel_fn cancel, void *cancel_arg)
{
  // Stage 6: a capped reference is only generated up to `ref_len`, and the
  // renderer rebases (z becomes the new perturbation, index resets to 0)
  // whenever it reaches it.  Rebasing is exact (Z_0 = 0), so this only trades
  // skip accuracy for generation time.  Without a cap ref_len == n and every
  // existing check reduces to the old one.
  const u64 requested_n = n;
  u64 ref_cap = n;

  const char *cap_env = getenv ("MANDEX_REF_CAP");

  if (cap_env)
    {
      const long long v = strtoll (cap_env, NULL, 10);

      if (v > 0 && (u64) v < ref_cap)
        ref_cap = (u64) v;
    }

  // Fraction cap for a genuinely periodic (interior) reference that never
  // escapes: generate min(N / MANDEX_REF_DIV, MANDEX_REF_DIV_MAX) iterations.
  // MANDEX_REF_DIV_MAX == 0 disables the ceiling.  Opt-in.
  const char *div_env = getenv ("MANDEX_REF_DIV");

  if (div_env)
    {
      long div = strtol (div_env, NULL, 10);

      if (div < 2)
        div = 16;

      u64 b = n / (u64) div;
      u64 bmax = (u64) 1 << 22;

      const char *m_env = getenv ("MANDEX_REF_DIV_MAX");

      if (m_env)
        {
          const long long v = strtoll (m_env, NULL, 10);

          if (v >= 0)
            bmax = (u64) v;
        }

      if (bmax > 0 && b > bmax)
        b = bmax;

      if (b >= 1024 && b < ref_cap)
        ref_cap = b;
    }

  // Stage 7 (RFF MB2ReferenceGenerator): the reference length can come from the
  // reference orbit's own termination.  RFF's generation loop is
  // `while (... && z0.norm_sqr() < bailoutSqr)` and its `longestPeriod` (the
  // render's rebase point) is wherever that loop stopped.  We do the same: stop
  // the walk where the reference itself escapes.  Past that point the reference
  // is meaningless for perturbation, and every pixel of the tile escapes around
  // the same iteration, so the tail is never read.
  const bool ref_auto = getenv ("MANDEX_REF_AUTO") != NULL;
  const f64 bailout2 = bailout > 0.0 ? bailout * bailout : INFINITY;

  const u64 gen_to = ref_cap;
  n = gen_to;

  orbit_release_checkpoints (o);
  o->valid = false;
  o->n = n;
  o->ref_len = n;
  o->prec = prec;
  o->max_read = 0;
  o->escape_iter = 0;
  o->count = n / o->stride + 1;

  mpfr_set (o->c_re, c_re, MPFR_RNDN);
  mpfr_set (o->c_im, c_im, MPFR_RNDN);

  const bool flat = allow_flat && (u64) (n + 1) * 16u <= (u64) ORBIT_FLAT_BUDGET;

  if (flat)
    {
      // Keep the old buffers when their size still fits.  An asynchronous GPU
      // job may still be reading them from the previous frame; the old full
      // arrays were overwritten in place for exactly this reason.
      if (!o->flat_re || o->flat_cap < n + 1)
        {
          free (o->flat_re);
          free (o->flat_im);

          o->flat_re = calloc ((usize) n + 1, sizeof (f64));
          o->flat_im = calloc ((usize) n + 1, sizeof (f64));
          o->flat_cap = n + 1;
        }

      if (!o->flat_re || !o->flat_im)
        {
          orbit_release_buffers (o);
          return false;
        }
    }
  else
    {
      free (o->flat_re);
      free (o->flat_im);
      o->flat_re = NULL;
      o->flat_im = NULL;
      o->flat_cap = 0;
    }

  o->re = malloc (o->count * sizeof (mpfr_t));
  o->im = malloc (o->count * sizeof (mpfr_t));

  if (!o->re || !o->im)
    {
      orbit_release_buffers (o);
      return false;
    }

  for (usize k = 0; k < o->count; ++k)
    {
      mpfr_init2 (o->re[k], prec);
      mpfr_init2 (o->im[k], prec);
    }

  mpfr_t two, z_re, z_im, z_re_new, t;

  mpfr_inits2 (prec, two, z_re, z_im, z_re_new, t, (mpfr_ptr) NULL);

  mpfr_set_d (two, 2.0, MPFR_RNDN);
  mpfr_set_d (z_re, 0.0, MPFR_RNDN);
  mpfr_set_d (z_im, 0.0, MPFR_RNDN);

  // Optional fixed-point fast path (MANDEX_ORBIT_FIXED=1).  z_re/z_im stay the
  // authoritative MPFR value once the walk escapes; before that `fixed` routes
  // the arithmetic through the integers.
  const bool fixed_wanted = getenv ("MANDEX_ORBIT_FIXED") != NULL;
  bool fixed = fixed_wanted;
  i32 fx_shift = 0;
  mpz_t fx_re, fx_im, fx_c_re, fx_c_im, fx_t, fx_u;
  mpfr_t fx_conv;

  if (fixed_wanted)
    {
      // Enough fractional bits to hold `c` exactly at prec, plus a margin for
      // the absolute error that builds up over the walk.
      fx_shift = (i32) prec + 64;

      mpz_inits (fx_re, fx_im, fx_c_re, fx_c_im, fx_t, fx_u, (mpz_ptr) 0);
      mpz_set_ui (fx_re, 0);
      mpz_set_ui (fx_im, 0);

      mpfr_init2 (fx_conv, prec + 80);
      mpfr_mul_2ui (fx_conv, c_re, (unsigned long) fx_shift, MPFR_RNDN);
      mpfr_get_z (fx_c_re, fx_conv, MPFR_RNDN);
      mpfr_mul_2ui (fx_conv, c_im, (unsigned long) fx_shift, MPFR_RNDN);
      mpfr_get_z (fx_c_im, fx_conv, MPFR_RNDN);
    }

  // FPG state (RFF MB2ReferenceGenerator::tryUpdateAnBn).  bn = bn*2z_k + 1 is
  // the first-order derivative dZ/dc; the guard |bn|*dcMax > |z|^2 marks where
  // a linear skip from this reference stops being valid for the tile.  bn is
  // always tracked (one extended-exponent complex multiply-add per iteration);
  // it is cheap and gives both RFF's reference length (the guard stop) and the
  // Locate-Minibrot offset (-z/bn).  `an` is only needed by PA/MPA and stays
  // opt-in, since that is the expensive one.
  const bool track_an = getenv ("MANDEX_FPG") != NULL;
  struct cex an = { 1.0, 0.0, 0 };
  struct cex bn = { 0.0, 0.0, 0 };
  f64 min_z2 = 1.0;

  for (u64 iter = 0; iter <= n; ++iter)
    {
      if (cancel && cancel (cancel_arg))
        {
          mpfr_clears (two, z_re, z_im, z_re_new, t, (mpfr_ptr) NULL);
          orbit_release_buffers (o);
          return false;
        }

      const f64 zr = fixed ? fx_to_d (fx_re, fx_shift)
                           : mpfr_get_d (z_re, MPFR_RNDN);
      const f64 zi = fixed ? fx_to_d (fx_im, fx_shift)
                           : mpfr_get_d (z_im, MPFR_RNDN);

      if (flat)
        {
          o->flat_re[iter] = zr;
          o->flat_im[iter] = zi;
        }

      if (iter % o->stride == 0)
        {
          const usize k = (usize) (iter / o->stride);

          if (fixed)
            {
              fx_to_mpfr (o->re[k], fx_re, fx_shift);
              fx_to_mpfr (o->im[k], fx_im, fx_shift);
            }
          else
            {
              mpfr_set (o->re[k], z_re, MPFR_RNDN);
              mpfr_set (o->im[k], z_im, MPFR_RNDN);
            }
        }

      const f64 z2 = zr * zr + zi * zi;

      // RFF stops the reference walk at escape (`z0.norm_sqr() < bailoutSqr`).
      // Record it either way; stop the walk only in auto mode so the default
      // path stays bit-identical.  A stop shorter than the cap's usefulness
      // threshold must not end the walk, or the tail of the reference is left
      // unfilled while ref_len still claims the full length.
      if (iter > 0 && z2 > bailout2)
        {
          if (!o->escape_iter)
            o->escape_iter = iter;

          if (ref_auto && iter >= 1024)
            break;

          if (fixed)
            {
              // The reference escapes here, so |z| grows without bound and the
              // fixed-point integer part would grow with it.  Hand the rest of
              // the walk to MPFR: past the escape the values are never read by
              // the pixels, but ref_len still spans them.
              mpfr_set_z (z_re, fx_re, MPFR_RNDN);
              mpfr_div_2ui (z_re, z_re, (unsigned long) fx_shift, MPFR_RNDN);
              mpfr_set_z (z_im, fx_im, MPFR_RNDN);
              mpfr_div_2ui (z_im, z_im, (unsigned long) fx_shift, MPFR_RNDN);
              fixed = false;
            }
        }

      if (iter > 0)
        {
          f64 bn_log2 = 0.0;

          // bn is only needed until the guard fires: after that the stored
          // fpg_bn is what Locate Minibrot uses, and a capped reference stops
          // there anyway.  Keeping it inside the `!fpg_limit` test means a
          // 2^25 walk does not pay a log2 per iteration for the whole run when
          // the guard never fires (deep boundary views), but does wherever the
          // guard does (interior views).
          if (!o->fpg_limit)
            {
              // bn_{k+1} = 2 z_k bn_k + 1, with an explicit binary exponent.
              const struct cex bn_next =
                cex_add_one (cex_mul_complex (bn, 2.0 * zr, 2.0 * zi));

              bn_log2 = cex_log2 (bn_next);

              // Guard stop: |bn| * dcMax > |z|^2.  Record z and bn there for the
              // Locate-Minibrot offset, and (auto) stop the walk: this is the
              // reference's own length, RFF's `longestPeriod`.
              if (bn_log2 + dc_log2 > (z2 > 0.0 ? log2 (z2) : -INFINITY))
                {
                  o->fpg_limit = iter;
                  o->fpg_z_re = zr;
                  o->fpg_z_im = zi;
                  o->fpg_bn_re = bn_next.x;
                  o->fpg_bn_im = bn_next.y;
                  o->fpg_bn_e = bn_next.e;

                  if (ref_auto && iter >= 1024)
                    break;
                }

              bn = bn_next;
            }

          if (track_an)
            an = cex_mul_complex (an, 2.0 * zr, 2.0 * zi);

          // record-minima period candidates (RFF tryAppendPeriodCandidate).
          // This is a single comparison per iteration, so it stays on.
          if (min_z2 > z2)
            {
              min_z2 = z2;

              // A genuine periodic return: the critical orbit passes through 0
              // for a minibrot centre, so Z[p] is far below the view scale.
              // Rebasing at p is then exact (Z[p + k] = Z[k]).  Tested only at
              // record minima (O(log N) times), which is where the return is.
              if (ref_auto && !o->period_zero
                  && (z2 == 0.0
                      || 0.5 * log2 (z2) < dc_log2 - 8.0))
                {
                  o->period_zero = iter;
                  break;
                }

              if (o->period_count == o->period_cap)
                {
                  const usize cap = o->period_cap ? o->period_cap * 2 : 64;
                  struct orbit_period *p =
                    realloc (o->periods, cap * sizeof *p);

                  if (p)
                    {
                      o->periods = p;
                      o->period_cap = cap;
                    }
                }

              if (o->period_count < o->period_cap)
                {
                  struct orbit_period *q = &o->periods[o->period_count++];
                  q->iter = iter;
                  q->z2 = z2;
                  q->an_log2 = track_an ? cex_log2 (an) : 0.0;
                  q->bn_log2 = bn_log2;
                }
            }
        }

      if (fixed)
        fx_step (fx_re, fx_im, fx_t, fx_u, fx_shift, fx_c_re, fx_c_im);
      else
        orbit_step (z_re, z_im, two, t, z_re_new, c_re, c_im);
    }

  if (fixed_wanted)
    {
      mpz_clears (fx_re, fx_im, fx_c_re, fx_c_im, fx_t, fx_u, (mpz_ptr) 0);
      mpfr_clear (fx_conv);
    }

  mpfr_clears (two, z_re, z_im, z_re_new, t, (mpfr_ptr) NULL);

  if (!o->fpg_limit)
    o->fpg_limit = n;

  // Stage 7: the reference's own length.  RFF's generation loop is
  // `while (tryUpdateAnBn(...) && z0.norm_sqr() < bailoutSqr)`, so its
  // `longestPeriod` (the render's rebase point) is the first of the FPG guard
  // stop and the escape.  We stop the walk there in auto mode (see the loop) and
  // take the same value as ref_len.  No record-min snapping: RFF rebases at the
  // termination point, and snapping a boundary reference one period back is what
  // turned the 2^25 fixture all-inside.
  bool auto_cap = false;

  if (ref_auto)
    {
      u64 L = 0;

      if (o->escape_iter && o->escape_iter < gen_to)
        L = o->escape_iter;

      if (o->fpg_limit && o->fpg_limit < gen_to
          && (L == 0 || o->fpg_limit < L))
        L = o->fpg_limit;

      // Ignore stops short enough to be useless (a tile much larger than the
      // structure being rendered); the reference is then generated in full.
      // A genuine periodic return is exempt: the minibrot's period can be tiny
      // and rebasing at it is still exact (stage 7-period).
      if (L < 1024)
        L = 0;

      if (o->period_zero >= 2 && (L == 0 || o->period_zero < L))
        L = o->period_zero;

      if (L)
        {
          auto_cap = true;
          n = L;
          o->n = n;
          o->ref_len = n;
        }
    }

  // Stage 6: when generation was capped, snap the rebase point to the last
  // record-min period candidate <= n.  At a record minimum |Z_p| is small, so
  // after rebasing (perturbation := z, index := 0) the perturbation stays small
  // and the skip tables remain usable.  Generation already stopped at n, so
  // snapping never adds work.
  if (gen_to < requested_n)
    {
      u64 ref_len = gen_to;

      for (usize i = 0; i < o->period_count; ++i)
        {
          const u64 p = o->periods[i].iter;

          if (p >= ORBIT_MIN_PERIOD && p <= gen_to)
            ref_len = p;
        }

      o->ref_len = ref_len;
      o->n = ref_len;
    }

  if (getenv ("MANDEX_REF_STATS"))
    fprintf (stderr,
             "reference: generated %llu of %llu, ref_len %llu (%.2f%%),"
             " periods %zu, escape %llu, guard %llu, zero %llu%s\n",
             (unsigned long long) (auto_cap ? n : gen_to),
             (unsigned long long) requested_n,
             (unsigned long long) o->ref_len,
             100.0 * (f64) o->ref_len / (f64) requested_n,
             o->period_count, (unsigned long long) o->escape_iter,
             (unsigned long long) o->fpg_limit,
             (unsigned long long) o->period_zero,
             auto_cap ? " [auto]" : "");

  const char *periods_env = getenv ("MANDEX_DUMP_PERIODS");

  if (periods_env)
    {
      long lim = strtol (periods_env, NULL, 10);

      if (lim <= 0)
        lim = 32;

      fprintf (stderr,
               "FPG: %zu candidates, fpg_limit=%llu of %llu iterations\n",
               o->period_count, (unsigned long long) o->fpg_limit,
               (unsigned long long) n);

      for (usize i = 0; i < o->period_count && (long) i < lim; ++i)
        {
          const struct orbit_period *q = &o->periods[i];
          fprintf (stderr,
                   "  #%zu iter=%llu z2=%.3e an=%.2f bn=%.2f\n", i,
                   (unsigned long long) q->iter, q->z2, q->an_log2,
                   q->bn_log2);
        }
    }

  ++o->version;
  o->valid = true;
  return true;
}


// Per-thread window.  A window covers [base, base+stride] inclusive so the
// renderer's consecutive orbit[j] / orbit[j+1] reads never cross a boundary.
static _Thread_local struct
{
  struct orbit *owner;
  u64 version;
  u64 base;
  u64 len;
  f64 *re;
  f64 *im;
  usize cap;
} cursor;


static bool
orbit_regen (struct orbit *o, u64 j)
{
  const u64 base = (j / o->stride) * o->stride;
  u64 end = base + o->stride;

  if (end > o->n)
    end = o->n;

  const u64 len = end - base + 1;

  if (len > cursor.cap)
    {
      f64 *re = realloc (cursor.re, (usize) len * sizeof (f64));

      if (!re)
        return false;

      cursor.re = re;

      f64 *im = realloc (cursor.im, (usize) len * sizeof (f64));

      if (!im)
        return false;

      cursor.im = im;
      cursor.cap = (usize) len;
    }

  mpfr_t two, z_re, z_im, z_re_new, t;

  mpfr_inits2 (o->prec, two, z_re, z_im, z_re_new, t, (mpfr_ptr) NULL);

  mpfr_set_d (two, 2.0, MPFR_RNDN);

  const usize k = (usize) (base / o->stride);

  mpfr_set (z_re, o->re[k], MPFR_RNDN);
  mpfr_set (z_im, o->im[k], MPFR_RNDN);

  for (u64 i = 0; i < len; ++i)
    {
      cursor.re[i] = mpfr_get_d (z_re, MPFR_RNDN);
      cursor.im[i] = mpfr_get_d (z_im, MPFR_RNDN);

      if (i + 1 < len)
        orbit_step (z_re, z_im, two, t, z_re_new, o->c_re, o->c_im);
    }

  mpfr_clears (two, z_re, z_im, z_re_new, t, (mpfr_ptr) NULL);

  cursor.owner = o;
  cursor.version = o->version;
  cursor.base = base;
  cursor.len = len;
  return true;
}


bool
orbit_at (struct orbit *o, u64 j, f64 *re, f64 *im)
{
  if (!o || !o->valid || j > o->n)
    return false;

  if (orbit_track_reads && j > o->max_read)
    o->max_read = j;

  if (o->flat_re)
    {
      *re = o->flat_re[j];
      *im = o->flat_im[j];
      return true;
    }

  if (cursor.owner != o || cursor.version != o->version
      || j < cursor.base || j >= cursor.base + cursor.len)
    {
      if (!orbit_regen (o, j))
        return false;
    }

  *re = cursor.re[j - cursor.base];
  *im = cursor.im[j - cursor.base];
  return true;
}


bool
orbit_has_flat (const struct orbit *o)
{
  return o && o->flat_re && o->flat_im;
}


u64
orbit_stride (const struct orbit *o)
{
  return o ? o->stride : ORBIT_STRIDE;
}


usize
orbit_period_count (const struct orbit *o)
{
  return o ? o->period_count : 0;
}


bool
orbit_period_at (const struct orbit *o, usize i, struct orbit_period *out)
{
  if (!o || !out || i >= o->period_count)
    return false;

  *out = o->periods[i];
  return true;
}


u64
orbit_fpg_limit (const struct orbit *o)
{
  return o ? o->fpg_limit : 0;
}


// RFF MB2Locator::calcCenterOffset: off = -Z_L / bn_L, where Z_L is the
// reference value at the FPG guard stop and bn_L = dZ_L/dc is the accumulated
// first-order derivative there (|Z|/|bn| is ~dcMax by the guard, i.e. the
// minibrot is within about one view).  Returned as an extended-exponent complex
// because |Z|/|bn| can leave the f64 range.
bool
orbit_minibrot_offset (struct orbit *o, f64 *re, f64 *im, i32 *e)
{
  if (!o || !o->valid || !o->fpg_limit || !re || !im || !e)
    return false;

  const struct cex z = cex_norm (o->fpg_z_re, o->fpg_z_im, 0);
  const struct cex bn = { o->fpg_bn_re, o->fpg_bn_im, o->fpg_bn_e };
  const struct cex off = cex_div (z, bn);

  *re = -off.x;
  *im = -off.y;
  *e = off.e;
  return isfinite (*re) && isfinite (*im);
}
