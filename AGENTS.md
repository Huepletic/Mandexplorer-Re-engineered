# Mandexplorer

C/SDL2 Mandelbrot explorer. Single binary built from `src/*.c`.

## Build
- `make` (output `a`). Requires `gcc`, SDL2, SDL2_ttf, mpfr.
- No tests configured.

## Source layout
- `src/main.c` — event loop, rendering pipeline, period detection, UI overlay (Alt toggles info).
- `src/scene.c`/`scene.h` — scene state, iter_max handling, extended-range width.
- `src/deep.c`/`deep.h` — extended-exponent (mantissa + binary exponent) real and complex used by the deep perturbation path.
- `src/color.c`, `src/image.c`, `src/palette.c`, `src/common.c`, `src/thread_pool.c`.

## Key bindings (see src/main.c)
- Alt: toggle info overlay. F1/h: help. v: vibe zoom. i: adaptive iterations.
- b: interior color. m/o: Mandelbrot/Omnibrot. [ / ]: omni a.
- x: reset view. c: center on mouse.
- Insert/Delete: bailout ±. Home/End: iter_max ±. PgUp/PgDn: iter per color.
- s: save .sce. 1/2/4/8: SSAA.
- r: record video (press to start, press again to stop and render mp4).
- `.` / `,`: period detection tolerance up/down (below 1e-60 disables → "off").

## Period detection
- The test is a near-miss check against a snapshot of the same orbit taken at
  iteration 1, 2, 4, 8, ... (`period` doubles). `|z_n - z_p|² < tol*(1+|z|²)`
  used to paint interior on the *first* hit; a single lucky near-miss on a
  boundary view therefore flattened deep frames.
- Now a pixel needs `PERIOD_HITS` (8) hits with gaps `<= 4*period` before it is
  painted interior. The same rule is used in the f64 path, the deep path and
  the GPU kernel.
- Before each render `measure_reference_period()` runs the identical test on
  the reference orbit (capped at 1M iterations). If the reference escapes or
  never reaches 8 persistent hits, `period_safe = false` and the pixel loops
  skip the test entirely. This is measured per frame, not guessed from `c` or
  the zoom depth; it removes the false flats at loose tolerances.
- `period_enabled()` requires `period_tol >= 1e-60` (`PERIOD_MIN_TOL`); below
  that the overlay prints "off" and both CPU and GPU paths disable the test.
  `MANDEX_PERIOD_TOL=v` overrides it (`0` disables, same as pressing `,` past
  1e-60). Default 1e-40.
- Validation: user scene `c=-0.75+4.2e-3i`, `w=3.8e-2`, `N=2048` byte-identical
  at `0`/`1e-9`/`1e-8`/`1e-40`/`1e-60`/`1e-61`; seahorse `w=1e-5`/`1e-7` at
  `1e-8` went from 3%/86% false pixels to 0%; `b_3200` at `N=16.7M` with
  `1e-40` is byte-identical to `period=off` (`07e669bf...`) instead of the
  previous 100% flat `96ac31...`. A genuine interior period-3 view at
  `w=1e-6` renders byte-identically and ~18x faster at `1e-9`.

## Vibe zoom
- The display thread only presents the last complete texture; orbit and GPU/CPU rendering run outside it.
- A render is never killed by a frame counter. When it completes, `PHASE_COMPUTE_IMAGE` sets `redraw` and commits the accumulated view.
- Zoom keeps the legacy 1.02 per frame; final quality (`iter_max`/SSAA/resolution) is unchanged.
- `bake_display()` (ported from `mandexplorer.goose`) resamples the image that
  is actually shown with the pending transform at every rebase, so the CPU
  pixels and the SDL canvas agree with the rebased scene. Sampling coords
  match the SDL `vr` transform (no Goose half-pixel offset).
- `canvas_frozen` is set when the SDL texture transform is baked into
  `texture_canvas` at a rebase and cleared when the next full frame is ready.
  While frozen the stale `s.image` is not pasted over the whole canvas (that
  overwrites the baked pixels and snaps the view back by the accumulated zoom).
  It is uploaded, but composited only inside the growing render circle
  (horizontal clip slices, radius from `render_items_done`), so the expanding
  circle stays visible. Vibe always shows the live bilinear half-res stream,
  never the late neural result.
- `gpu_job_active` suppresses texture uploads while a GPU frame is being written.
- `orbit_ready` stays true after a render, so queueing `compute_orbit` must
  clear it first; otherwise the next tick starts render workers while
  `compute_orbit` rebuilds `bla_table` (use-after-free in `bla_try_skip`).
- `compute_orbit()` uses a **dynamic MPFR precision** (`orbit_precision()`):
  `-log2(width) + log2(iter_max) + 64`, clamped to [160, FLOAT_PREC].  Fixed
  2048 bits made the orbit loop dominate (2.5 s per 262144 iterations vs
  0.4 s at 182 bits); view centres, recording and period detection keep
  `FLOAT_PREC` so they are unaffected.
- The reference-orbit delta is computed from the exact MPFR centres, not as a
  double subtraction (which quantises to ~2e-16 and is useless at deep zoom).
  In vibe only, the orbit is reused while the cached centre stays within half
  a view width (`ORBIT_REUSE_DEEP_EPS`) and BLA is rebuilt for the new delta;
  final renders keep the strict check so they stay pixel-identical.

## Checkpointed orbit (stage 1 of the deep-zoom port)
- `src/orbit.c`/`orbit.h` replace the two `f64[N+1]` arrays. Exact MPFR `z`
  is stored every `ORBIT_STRIDE` (4096) iterations; doubles are regenerated on
  demand by a per-thread window using the **same MPFR ops and precision**, so
  every orbit value is bit-identical to the old representation.
- Scenes with `N <= 2^25` also get an f64 mirror filled during the same MPFR
  pass (zero extra cost), keeping old speed and the GPU path. The 640 MiB
  budget is deliberate: without the mirror `bla_build()` regenerates every
  orbit value through MPFR on **each vibe rebase** (~33.5M MPFR steps per
  frame at 2^25). Above 2^25 only checkpoints are kept (~64 bytes per 4096
  iterations instead of 16 bytes per iteration).
- If the flat mirror is absent the GPU is disabled (its kernel indexes an
  arbitrary orbit position). The flat buffers are reused across regenerations
  so an in-flight async GPU job never reads freed memory.
- `MANDEX_ORBIT_FLAT=0` forces checkpoint-only mode at any N;
  `MANDEX_ORBIT_STRIDE=N` overrides the checkpoint interval (32..1M).
- Stage 2 (FPG): record-min `|z|^2` period candidates are always collected in
  `orbit->periods` (one comparison/iteration). The expensive extended-exponent
  `an`/`bn` guard is opt-in via `MANDEX_FPG=1`; `MANDEX_DUMP_PERIODS=N` prints
  candidates and `fpg_limit`. Groundwork for stage 3 PA, no render change.
- Pixel-identity regression (`--reverse-video` + `MANDEX_DUMP`, 64x48,
  `palettes/big.pal`): default.sce `3759b222515d7334179e8d76fbb53266`,
  deep scene `20261126_071203.sce` `96ac31aeb421f2737a2289edd38d19e3`,
  mid-deep `20261126_002836.sce` `63d350482e6c3d1ba52689a0ef075154`
  (the last two also pass with `MANDEX_ORBIT_FLAT=0`). The 2^25 scene
  `20261126_091423.sce` at 32x24 gives `d520021bc6b466f38ac395d27ca621e9`,
  45 s after the budget fix vs 47 s for the pre-stage-1 binary (>180 s broken).
- This stage removes the memory wall but NOT the O(N) time wall: generating
  checkpoints still walks every iteration, so 10^16 needs stages 3-4
  (rebase + MPA skips) as well.

## First-order PA (stage 3)
- `src/pa.c`/`pa.h`: RFF-style first-order PA, `eps' = an*eps + bn*dc`,
  coefficients as mantissa + binary exponent, with the `PAGenerator` radius
  guard `(epsilon*|2Z| - |bn|*dcMax)/|an|`. Opt-in via `MANDEX_PA=1`,
  `MANDEX_PA_EPS=N` (bits, default 30), `MANDEX_PA_STATS=1`.
- RFF's `MPAView::uLookup()` rejects `refIteration == 0`: PA coefficients from
  `Z_0 = 0` are invalid. Our entries therefore start at BLA-aligned iterations
  >= 32, and store the longest guard-valid length (not a fixed horizon) so
  BLA alignment survives the skip.
- Pixel identity verified on default, mid-deep and deep BLA scenes (MD5s
  unchanged). Enabling PA is currently SLOWER on deep scenes (16M: 143 s vs
  22 s): the linearized eps changes BLA's radius decisions, and the naive
  table is O(entries × skip) (capped at `PA_MAX_ENTRIES` 8192). It stays
  default-off groundwork until stage 4's hierarchical MPA table replaces it.

## Multi-periodic approximation (stage 4)
- `src/pa.c` now also hosts RFF's uncompressed MPA: levels built from the
  record-minimum period candidates (`orbit->periods`), artificial periods
  inserted so neighbours differ by at most `MPA_MAX_MULT^2`, mixed-radix
  `skippable`/`elements` counts, and a closed-form `iteration -> table offset`
  mapper. Table memory is O(levels × periods), not O(N).
- `mpa_build()` walks the reference up to the last period candidate, with the
  same amortized merge loop as RFF's `uGenerateTable` (single-threaded); the
  mapper is recomputed instead of stored, so no per-iteration array is needed.
  `MANDEX_MPA_MAPCHECK=1` verifies it against RFF's running layout.
- Runtime `mpa_try_skip()` runs before PA/BLA in the pixel loop and applies the
  longest guard-valid entry. `radius == -INFINITY` is the "invalid entry"
  sentinel in log2 space (unlike the naive PA, which uses `0`).
- Opt-in: `MANDEX_MPA=1`, `MANDEX_MPA_EPS=N` (bits, default 46),
  `MANDEX_MPA_STATS=1`, `MANDEX_MPA_SELFTEST=1` (compares every readable entry
  with exact quadratic perturbation; worst relative error ~1e-10).
- Validation: deep scene `20261126_071203.sce` is byte-identical to BLA
  (`96ac31...`) and ~6× faster (12 s vs 78 s at 64×48); the boundary test scene
  at 1e-14 differs in <0.1% of pixels at 2^-46. Default-off until the deep
  representation (stage 5) and reference rebasing (stage 6) land.
- `MANDEX_MPA` with `MANDEX_BLA=0` also works on some scenes, but BLA acts as a
  bootstrap on others (BLA moves the perturbation to a phase where MPA entries
  become valid), so keep both enabled for now.

## Deep representation (stage 5)
- `src/scene.c` stores the view width as `width * 2^width_exp`. Shallow scenes
  (the whole f64 range, `width_exp == 0`) keep the exact legacy `f64 width`, so
  every existing path — including the pixel-identical regressions — is
  unchanged. A width below ~1e-300 is parsed through MPFR (`mpfr_get_d_2exp`)
  into a normalised mantissa in [0.5, 1) plus an `i32` exponent; saving goes
  back through MPFR's `%Re`, which prints exponents far outside f64.
- `src/deep.c`/`deep.h` provide `struct dxr` (real) and `struct dcx` (complex)
  as mantissa `[0.5, 1) * 2^e` with a full-width exponent. They are the shared
  generalisation of the extended-exponent types that `bla.c`/`pa.c` already
  used internally.
- `mandelbrot_deep()` mirrors the f64 perturbation loop but carries the pixel
  offset `dc`, the travelling perturbation `eps` and the derivative `D` as
  `struct dcx`, so a view at 1e-400 neither underflows nor collapses to zero.
  The reference orbit stays f64 (its values are O(1)). Escape, smooth colour,
  period detection and rebasing are all done in log space so no intermediate
  needs an f64 magnitude. The gradient uses `z * conj(D)`, matching the f64
  path's lighting.
- The worker selects the deep path when `scene_is_deep()`. MPA/PA and the GPU
  stay off for deep scenes (their radius guards are built from an f64 `dc`
  bound, which underflows here). BLA now runs on deep scenes too: `bla_build()`
  takes `log2(dc_max)` instead of `dc_max`, and `mandelbrot_deep()` applies the
  skip through `bla_try_skip_dcx()` (`struct h` and `struct dcx` share the
  layout, so the polynomial is the same; only the precheck and write-back use
  the exponent). Deep renders are therefore approximate to BLA's 2^-16 budget
  like the f64 path; `MANDEX_BLA=0` restores the exact unskipped walk.
- Validation: `MANDEX_DEEP_CHECK=1` compares `mandelbrot_deep()` with a naive
  exact MPFR orbit on a 4x4 pixel grid. On the 1e-14 boundary scene it reports
  16/16 escaped, 0 mismatches, max iteration delta 1 (smooth-colour alignment)
  and `nu` within 0.45 of the f64 path. At 1e-400 it matches the exact orbit on
  every sample (`mis3` centre escapes, `seahorse`/`real2` stay inside). With BLA
  enabled on the 1e-400 scenes the check still reports 0 mismatches and 0
  iteration delta (`mis3`, `deep400`); the rendered image differs from the
  unskipped walk by at most 1 colour LSB per channel. `MANDEX_DEEP_FORCE=1` runs
  the deep path on a shallow scene, which is how the arithmetic is A/B tested
  against the f64 path.
- Headless single-frame render: `MANDEX_DUMP_ONCE=1` (with `MANDEX_DUMP=dir/`)
  writes the first completed interactive frame and exits, without the video
  pipeline. Used to test deep scenes under `SDL_VIDEODRIVER=dummy`.
- Stage 5b (video / recording at depth): `struct view_state` and the reverse-video
  generator now carry the width as `mantissa * 2^width_exp` too (`i32
  width_exp`), interpolate the width trajectory in log2 and fold the result
  back into the normalised pair.  A shallow-to-shallow trajectory keeps the
  exact legacy f64 path (byte-identical), while a trajectory with a deep
  endpoint crosses the f64 range.  The uncommitted pan is applied through
  `effective_center()` (real width; the bare mantissa would pan by 2^width_exp
  too little), and the interactive commit renormalises the width with
  `scene_renormalise_width()` so a shallow view zooming past 1e-300 becomes a
  deep scene (`scene_width_from_log2()` in `scene.h`).  Keyframe reuse is
  disabled for deep frames (the warp is an f64
  SDL texture transform and cannot express the extended width).  Duplicate
  detection compares deep views in log2 with a relative pixel tolerance.
  Validated: `default`/`mid`/deep-16.7M/2^25 regressions unchanged; a shallow
  trajectory `default -> 20261126_002836` is byte-identical to the pre-5b
  binary; `--from default.sce --dir in` to `deep400.sce` produces width
  `2^3 -> 2^-1328` with the centre converging to the target.

## Reference rebasing (stage 6)
- The reference no longer has to span all `iter_max`. `struct orbit` carries
  `ref_len` (the index at which the renderer rebases) in addition to `n` (the
  highest valid `orbit_at` index). Without a cap they are equal and the old
  behaviour is bit-exact.
- `MANDEX_REF_CAP=N` generates only `min(iter_max, N)` reference iterations.
  `MANDEX_REF_AUTO=1` caps at `min(iter_max / MANDEX_REF_AUTO_C,
  MANDEX_REF_AUTO_MAX)` (defaults 16 and 2^22), which keeps generation bounded
  even when `iter_max` is in the trillions. `MANDEX_REF_STATS=1` prints the
  generated length and the chosen `ref_len`.
- After generation the cap is snapped down to the last record-min period
  candidate `<= cap`. At a record minimum `|Z|` is small, so after rebasing the
  travelling perturbation stays small and BLA/MPA skips remain usable.
- Both renderers rebase when `iter_orbit` reaches `ref_len`: `eps := z`,
  `iter_orbit := 0`. This is exact because `Z_0 = 0`, so `z` is continuous and
  only the decomposition changes. Skip conditions are clamped to `ref_len` and
  `bla_try_skip()` rejects a level whose span would overshoot.
- Rebasing also fixes a BLA inefficiency: uncapped, `iter_orbit / 32` accumulates
  trailing zeros over millions of steps, so late in the reference only small
  levels qualify. A capped reference keeps the index small, so big skips stay
  available for the whole render.
- Capped references disable the GPU: the kernel walks the reference linearly and
  cannot wrap.
- Validation: `default.sce` unchanged; mid scene `20261126_002836.sce`
  with `ref_len = 661` (0.5% of 131072) byte-identical; deep scene
  `20261126_071203.sce` with `ref_len = 263856` (1.6% of 16.7M), MD5
  `96ac31aeb421f2737a2289edd38d19e3`, 2 frames in 11 s vs ~4.4 min uncapped.
- Caveat: capping is only valid when the reference is genuinely periodic
  (interior/minibrot view). For boundary views the reference drifts and escapes,
  and wrapping it changes the dynamics. The 2^25 regression scene
  `20261126_091423.sce` is such a case: an exact MPFR orbit
  (`/tmp/opencode/exact_one`) escapes at ~15.9M iterations for every sampled
  pixel, so the uncapped BLA escape is correct. Capped, the wrap makes the orbit
  look periodic and `period_tol` (1e-40) reports it inside; with
  `MANDEX_PERIOD_TOL=0` the capped render escapes again (0 inside), confirming
  the failure mode is false period detection. So `MANDEX_REF_CAP`/`AUTO` are
  opt-in and must be validated per scene; they are not yet a safe default.
- Not yet addressed: a safe automatic rule (cap only when the reference really
  returns to itself at view precision) and a cheaper way to detect that without
  generating all N. `MANDEX_REF_CAP` is the explicit knob for validated interior
  views.

## Reference length from the reference's own termination (stage 7a)
- RFF's generator does not walk `iter_max` iterations: its loop is
  `while (tryUpdateAnBn(...) && z0.norm_sqr() < bailoutSqr)` and its
  `longestPeriod` (which becomes the render's rebase point
  `maxRefIteration`) is simply wherever that loop stopped. The reference is
  therefore at most "as long as it stays inside".
- We mirror that: `orbit_generate` always records `orbit->escape_iter` (the
  first iteration with `|z|^2 > bailout^2`, 0 if none, `bailout` now passed in).
  `MANDEX_REF_AUTO=1` stops the generation walk there and sets
  `ref_len = escape_iter` -- no record-min snapping, because RFF rebases exactly
  at the termination point and snapping a boundary reference one period back is
  what turned the 2^25 fixture all-inside.
- This is safe in both directions: for a boundary view the reference escapes and
  every pixel of the tile escapes around the same iteration, so the tail is never
  read; for an interior view the reference never escapes and the cap does not
  fire at all (the fraction knob `MANDEX_REF_DIV` / `MANDEX_REF_DIV_MAX` remains
  for those).
- Validation: `default.sce` (no escape) unchanged;
  mid `20261126_002836.sce` (escape 2126) and deep `20261126_071203.sce`
  (escape 4385977) byte-identical (`63d35048...`, `96ac31...`); deep generation
  drops from 16.7M to 4.39M iterations and the render from ~4.4 min uncapped to
  ~2.4 min.
- The plain `MANDEX_REF_CAP=N` hard cap and its record-min snap remain available
  and are still the fastest option *on scenes where they were validated*
  (deep `ref_len = 263856` gives the same `96ac31...` in 11 s), but they are
  opt-in and scene-dependent.

## FPG guard stop: RFF's exact reference length (stage 7c)
- RFF's loop condition has a second clause, `tryUpdateAnBn(...)`, which stops the
  reference when `|bn| * dcMax > |z|^2` -- `bn` is the accumulated first-order
  derivative `bn_{k+1} = 2 z_k bn_k + 1` and `dcMax` is the tile's largest |dc|.
  Its `longestPeriod` (= `maxRefIteration`, the rebase point) is therefore
  `min(guard stop, escape)`, not the escape alone.
- We now track `bn` (extended-exponent complex, always on) and record
  `orbit->fpg_limit` plus `z` and `bn` at the guard (`fpg_z_*`, `fpg_bn_*`).
  `dc_max` is passed to `orbit_generate` as **`dc_log2`** (log2), so deep scenes
  whose width underflows f64 still get a guard. `MANDEX_REF_AUTO=1` now takes
  `ref_len = min(escape_iter, fpg_limit)` (stops shorter than 1024 are ignored so
  a huge tile is not capped at nothing), which is RFF's rule exactly.
- `an` (only needed by PA/MPA) stays behind `MANDEX_FPG=1`, and `bn` is only
  advanced until the guard fires, so a walk whose guard never fires (deep
  boundary views) does not pay a log2 per iteration for the whole run.
- Validation (byte-identical to the uncapped render): `default` unchanged; mid
  `20261126_002836.sce` guard 2157 > escape 2126 so `ref_len = 2126`;
  deep `20261126_071203.sce` guard 3384240 < escape 4385977 so
  `ref_len = 3384240` -> `96ac31...` in 116 s; the 2^25 fixture guard 15908439 <
  escape 15908838 -> `17f4b362...` in 69 s (was 106 s at the escape cap).
- Locate Minibrot (`l`): the first-order offset `off = -Z_L / bn_L` (RFF
  `MB2Locator::calcCenterOffset`) with L the guard stop, via
  `orbit_minibrot_offset()`. It is a good initial guess for an interior view
  (on `default.sce` it lands exactly on 0, the period-2 centre) but is not the
  full STMS locator: a boundary view's z/bn is far outside, so the key rejects an
  offset larger than ~4 view widths and, when the guard fired after escape.

## True period detection (stage 7-period)
- A minibrot centre is exactly where the critical orbit is periodic: `Z_0 = 0`
  and `Z_p = 0` again for the minibrot's period `p`. Rebasing at such a `p` is
  exact (`Z_{p+k} = Z_k`), so the reference can stop there instead of walking
  `iter_max` -- the "safe automatic rule" that stage 6 left open.
- `orbit_generate()` tests this only at record minima (`O(log N)` times, and
  where the return is) and only under `MANDEX_REF_AUTO`: if
  `|Z_k|^2 == 0` or `0.5*log2(|Z_k|^2) < dc_log2 - 8` (`Z_k` far below the view
  scale), it records `orbit->period_zero = k` and stops. `MANDEX_REF_AUTO=1`
  then takes `ref_len = period_zero` even when tiny (the 1024 floor that
  protects the other stops does not apply -- a period of 3 is still exact).
- Validation: none of the boundary fixtures has a genuine return (`default`,
  mid, deep, 2^25 all report `zero 0`), so their regressions are unchanged. On a
  constructed period-3 centre (`-1.7548776662466927600495...`, width 1e-20) the
  walk stops at 3 of 5000; a centred width-0.5 view renders byte-identically
  (`0814cf2f...`, 249 colours) with `ref_len = 3` and with `ref_len = 5000`,
  confirming the rebase is exact.
- Caveat: this bounds *generation*, not the pixel loop. A uniform
  minibrot-centre view still runs `iter_max` iterations per pixel; skipping over
  a period needs MPA (which is off for deep scenes), so this is a scalability
  fix for generation, not the render-time trillions wall on its own.

## Iteration ceiling
- `MAX_ITER_MAX` is **33554432** (2^25, was 2^24). It is a hard clamp in
  `apply_iter_max()`, the adaptive controller and the reverse-video generator;
  the `.sce` format and `--iter-max` itself have no such limit.
- The orbit is stored as two `f64` arrays (`16 bytes/iteration`), so 2^25 needs
  ~536 MB just for the orbit plus ~600 MB for BLA. Larger values require
  checkpointing or a disk-backed orbit rather than just raising the constant.

## BLA acceleration
- `src/bla.c`/`bla.h`: second-order bilinear approximation of the reference
  orbit, with double mantissa + explicit binary exponent for coefficients.
  Coefficients overflow plain `double` at depth (~10^700).
- Enabled automatically for `width <= 1e-12`; disable with `MANDEX_BLA=0`,
  tune the log2 safety margin with `MANDEX_BLA_MARGIN` (default 16).
- Uses the CPU renderer: `gpu_init()` is skipped while BLA is enabled because
  PoCL cannot compile the extended-exponent kernel on this host.
- Debug hooks: `MANDEX_AUTO_FRAMES`, `MANDEX_DUMP`, `MANDEX_DUMP_LIMIT`,
  `MANDEX_DIFF_REUSE`, `MANDEX_NO_AUTO`.

## Recording
- `r` starts/stops capturing views; the confirmation `r` triggers the mp4 render.
- Duplicate detection compares against the previous view with a **sub-pixel**
  tolerance (`width / W * 1e-3`). A fixed absolute tolerance used to freeze
  recording at ~1300 frames once deep zoom made 2% steps smaller than it.
- Capture buffer grows 256 -> 65536 views; a full buffer prints a message and
  renders immediately rather than silently dropping frames.
- Each captured view stores its centre as **MPFR**, not a double. A double
  centre near -1.75 has ~2e-16 resolution; once the zoom is deeper than that
  (~frame 1500 from width 0.01 at 1.02/frame) the recorded target quantises to
  neighbouring ulps, so the video zooms into the wrong point and keyframe
  warps oscillate. `view_offset_px()` also works from the exact centres, and
  `MANDEX_DUMP_VIEWS=1` dumps all recorded centres to
  `/tmp/mandexplorer_views.txt` when rendering starts.
- Preview is suspended for the whole recording/video render: frames are
  rendered at full `s.w x s.h` into `s.image`, never through FSRCNN.
- A keyframe is warped instead of a full render for up to 10 consecutive
  frames (`keyframe_max_reuse`, was 5); override with `MANDEX_DIFF_REUSE=N`.

## Reverse video
- `Shift+R` or `--reverse-video TARGET.sce` generates the zoom trajectory
  offline from `--from START.sce` (default `default.sce`) to TARGET (or the
  current view for the key). `--dir in|out` (default out), `--frames N`
  (default 900). No real-time recording; CLI mode exits after the MP4.
- The centre is interpolated in MPFR with the target point anchored:
  `c(t) = c_target - (c_target - c_start) * w(t)/w_start`, width geometric.
- Per-frame `iter_max` follows log-depth (deep frames only get the full N),
  with a bounded probe raising it if pixels are still changing.
- Gotcha: the log-depth schedule can sit *below* what the target needs, because
  the centre is target-anchored from very early (the offset scales with
  `w/w_start`) while `iter_max` ramps slowly. When a frame's `iter_max` is under
  the target boundary's escape iteration, every pixel reaches `iter_max` and is
  painted the interior colour, so the frame is a solid band; the probe does not
  catch it (a uniformly-inside view has no changing pixels). Measured on the
  offline `default -> 20261126_091423` render (900 frames, binary `065d81d`):
  frames 246-824 (579/900) were solid RGB(24,20,48); frame 824 has
  `iter_max = 15 822 361` and frame 825 `15 981 750`, straddling the target's
  escape iteration `15 908 838`. Confirmed at a fixed width (2.768e-83):
  `iter_max 15.822M -> 1` colour, `15.982M -> 1181` colours. To avoid it, the
  schedule must reach the target's escape/reference length before the view
  becomes target-dominated (or the probe must raise N when a frame is
  all-interior).

## Neural preview
- `--preview`: fractal is computed into `preview_render_image` at half of
  `s.w x s.h`, then a dedicated worker thread pipes it through
  `tools/nn_preview.py` (FSRCNN x2, `models/FSRCNN_x2.onnx`) into `s.image`.
- `s.image` stays full-size for the texture, video and UI; the GPU path is
  disabled in preview mode while BLA still accelerates the half-res render.
- Display never blocks: `preview_display_image()` shows a live bilinear upscale
  of the half-res buffer until the worker publishes the neural result.
  At most one upscale job is in flight; newest completed frame wins.
  After the first neural result the last complete frame stays on screen until
  the next one arrives (no flicker back to the partial bilinear image), and
  the half-res buffer is cleared at every commit so vibe frames do not leave
  stale pixels. `preview_active()` is false while recording/video rendering.
- `--fullscreen` sizes the window to the desktop display mode (useful with
  `--preview` so the half-res render still has detail).
- Never use preview output as final output: it invents detail.

## Reference-orbit speed (stage 8)
- The reference walk is O(iter_max) and single-threaded: ~0.71 µs/iteration on
  the VPS, i.e. ~13 s for a 16.7M-iteration reference, and it sits in front of
  every deep keyframe's pixel render. Per iteration `orbit_generate` runs five
  MPFR ops (`orbit_step`) at `orbit_precision()` (~390 bits for a 1e-91 view),
  two `mpfr_get_d`, and the FPG guard.
- **Fixed-point walk** (`src/orbit.c`): `MANDEX_ORBIT_FIXED=1` keeps z as a GMP
  integer scaled by 2^(prec+64) and does z²+c with three `mpz_mul` + a shift
  (RFF-2.0's `fixed_point_complex`), dropping MPFR's per-call rounding/precision
  overhead. The absolute error per step is ~2^-(prec+64); the FPG guard bounds
  the amplification by |bn| <= 2^(depth+2), so what the doubles see stays
  ~2^-150, far below 2^-53. The integer part is unbounded, so the walk hands
  over to MPFR at the escape (where |z| starts growing without bound); past the
  escape the values are never read but ref_len still spans them, so pixels are
  unchanged. Validated byte-identical (default; deep 20261126_091423 at 48×27,
  iter 2M; and a scene that escapes mid-walk): 19.7 s → 12.8 s (1.54×).
- **Keyframe pipeline** (`src/main.c`): `MANDEX_KEYFRAME_PREFETCH=1` walks the
  reference of the *predicted* next keyframe on a dedicated thread while the
  current keyframe renders its pixels, so the walk leaves the critical path.
  The prediction reuses the render loop's reuse test (`keyframe_reusable`, with
  the span passed in); a wrong guess is harmless because the orbit is adopted
  only when the view centre, width, `iter_max` and `bailout` match the scene
  about to render. Adoption must bump `reference_orbit.version`: `orbit_at`'s
  per-thread window is keyed by owner+version, so an unchanged version reads the
  replaced orbit's values. The prefetch passes `allow_flat=false` (those frames
  render on the CPU anyway, and the GPU mirror is 16 bytes/iteration), which
  also lowers the video render's peak memory. A prefetch still running at the
  next keyframe is cancelled. Validated byte-identical (framemd5 of the mp4).

## Notes
- `terminate()` called before state changes requiring recompute.
- `apply_iter_max()` reallocates orbit buffers.
