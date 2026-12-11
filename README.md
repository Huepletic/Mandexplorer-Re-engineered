<div align="center">

# Mandexplorer

**A deep-zoom Mandelbrot explorer and deterministic offline renderer.**

[![License: MIT](https://img.shields.io/badge/license-MIT-ff6b6b?style=flat-square)](LICENSE)
[![C11](https://img.shields.io/badge/C-C11-7aa2ff?style=flat-square)](Makefile)
[![SDL2](https://img.shields.io/badge/SDL2-2.x-74d6a5?style=flat-square)](https://www.libsdl.org/)
[![Render](https://img.shields.io/badge/render-1080p%20%C2%B7%20SSAA%202%C3%972-ffb86b?style=flat-square)](#the-film)
[![Build](https://github.com/Huepletic/Mandexplorer-Re-engineered/actions/workflows/build.yml/badge.svg)](https://github.com/Huepletic/Mandexplorer-Re-engineered/actions/workflows/build.yml)

[**Watch the film**](https://huepletic.github.io/Mandexplorer-Re-engineered/#film) ·
[Download 1080p](https://github.com/Huepletic/Mandexplorer-Re-engineered/releases/latest) ·
[Build](#build) ·
[Reverse video](#reverse-video-offline-zoom) ·
[Documentation](#documentation)

<a href="https://huepletic.github.io/Mandexplorer-Re-engineered/">
  <img src="docs/assets/hero.jpg" alt="A red Mandelbrot spiral rendered by Mandexplorer" width="100%">
</a>

<sub>11,437 frames · 1920×1080 · 2×2 SSAA · 91 orders of magnitude</sub>

</div>

---

## The film

A six-minute fall from the classic Mandelbrot set into a view
**9.03595517049343551 × 10<sup>−91</sup>** wide — a magnification of
**8.85 × 10<sup>90</sup>**, or 302.1 doublings.

| | |
|---|---|
| Runtime | 6:21 (381.233 s) at 30 fps |
| Frames | 11,437, all unique |
| Resolution | 1920×1080, 2×2 supersampling (3840×2160 samples) |
| Zoom | width 8 → 9.03595517049343551 × 10<sup>−91</sup> |
| Reference orbit | 16,777,216 iterations |
| Palette | [`palettes/big.pal`](palettes/big.pal) |
| Renderer | CPU, 6 cores, perturbation + BLA |
| Master | silent H.264/MP4; parts spliced by remux, no re-encode |
| Web cut | + Erik Satie, *Gymnopédies* Nos. 1–3, perf. Michael Laucke (public domain) |

The film lives on the [project page](https://huepletic.github.io/Mandexplorer-Re-engineered/#film).
The archival master is silent; music is added only to the web release.

## What it is

Mandexplorer is a C11/SDL2 application for exploring the Mandelbrot set and for
rendering long zooms offline. The same renderer drives the live window and the
video path, so switching to output does not switch to a different image.

- **Deep zoom without shortcuts.** Scene centres use 2048-bit MPFR. The
  reference orbit is checkpointed; doubles are regenerated on demand instead of
  keeping a 16 GB orbit array.
- **Perturbation + BLA.** Below a view width of 10<sup>−12</sup>, a second-order
  bilinear approximation (BLA) replaces the classic perturbation loop. It is
  measured at **18–20× faster** and produces **byte-identical** frames.
- **Deterministic video.** `--reverse-video` renders every frame at full size;
  nothing is captured from the live window. All 11,437 frames of the film are
  unique by `framemd5`.
- **Period-safe interior.** A pixel needs eight persistent period hits before it
  is painted as interior. The reference orbit is measured per frame, which
  removes the false flat regions that used to appear at depth.
- **2×2 supersampling.** Video frames are computed at 3840×2160 and filtered
  down to 1920×1080. The video path forces SSAA=2.
- **Optional OpenCL.** The GPU path accelerates shallow frames when a usable
  device is present; deep BLA frames run on the CPU.
- **Honest preview.** The FSRCNN neural preview is for navigation only. It
  invents detail, so it is never used for final output.

## Build

Requirements: a C11 compiler, [SDL2](https://www.libsdl.org/),
[SDL2_ttf](https://github.com/libsdl-org/SDL_ttf), and
[GNU MPFR](https://www.mpfr.org/) (with GMP). OpenCL is optional.

```bash
# Debian / Ubuntu
sudo apt install build-essential libsdl2-dev libsdl2-ttf-dev \
                 libmpfr-dev libgmp-dev

make
```

The build produces `./a`. A prebuilt Linux binary is tracked in the repository
for convenience, but building from source is recommended.

```bash
./a default.sce
./a --help
```

Press `F1` inside the window for the overlay help. `Alt` toggles the info
overlay.

## Controls

| Key | Action |
|---|---|
| `F1` / `h` | help overlay |
| `Alt` | toggle info overlay |
| `v` | vibe zoom |
| `i` | adaptive iterations |
| `b` | interior colour |
| `m` / `o` | Mandelbrot / Omnibrot |
| `[` / `]` | Omnibrot `a` parameter |
| `x` | reset view |
| `c` | centre on mouse |
| `Insert` / `Delete` | bailout ± |
| `Home` / `End` | `iter_max` ± |
| `PgUp` / `PgDn` | iterations per colour ± |
| `s` | save `.sce` scene |
| `1` / `2` / `4` / `8` | SSAA level |
| `r` | start / stop video recording |
| `.` / `,` | period detection tolerance ± (below 10<sup>−60</sup> disables) |

## Reverse video (offline zoom)

No realtime capture is needed: zoom to the target view, save it with `s`, and
let the renderer generate the whole MP4 from two scenes.

```bash
# zoom out from the saved deep scene to default.sce
./a default.sce --reverse-video target.sce --dir out --frames 900

# zoom in from default.sce to the saved deep scene
./a default.sce --reverse-video target.sce --dir in

# continue from a scene saved mid-zoom
./a saved_mid.sce --from saved_mid.sce --reverse-video target.sce --dir in
```

`--from` defaults to `default.sce`, `--dir` to `out`, and `--frames` to 900
(30 s at 30 fps). `Shift+R` does the same using the **current view** as the
target and `--from` (or `default.sce`) as the start. The generated trajectory
keeps the target point anchored on screen; the iteration count grows with
log-depth (16.7M only on the deepest frames), and a probe raises it if pixels
are still moving. Frames are rendered full-size with SSAA=2, same as recorded
video.

For long renders, the pipeline supports resuming from a scene saved mid-zoom
and splicing parts with MPEG-TS remux ([`tools/splice_video_multi.sh`](tools/splice_video_multi.sh)).
Splices do not re-encode and do not add a generation loss.

## Deep zoom acceleration (BLA)

For `width <= 1e-12` the renderer automatically enables a second-order bilinear
approximation of the reference orbit. Coefficients use a double mantissa plus an
explicit binary exponent, so deep-zoom frames render about 18–20× faster while
staying byte-identical to the classic perturbation path (see
[`bla_results.txt`](bla_results.txt)). Resolution, SSAA and iteration counts are
unchanged.

- `MANDEX_BLA=0` — force the classic perturbation path.
- `MANDEX_BLA_MARGIN=<n>` — log2 safety margin (default 16).
- `MANDEX_NO_AUTO=1`, `MANDEX_AUTO_FRAMES=<n>`, `MANDEX_DUMP=<prefix>`,
  `MANDEX_DUMP_LIMIT=<n>`, `MANDEX_DIFF_REUSE=<n>` — A/B measurement hooks.

The GPU/OpenCL path is skipped while BLA is active: PoCL on the development
host cannot compile the extended-exponent kernel, so rendering uses the CPU
worker pool.

## Deterministic video pipeline

The final film was rendered in three parts and assembled without a lossy
re-encode. A few invariants make the result reproducible:

- Every frame is unique; the "held frame" look in earlier cuts was keyframe
  warp, not duplicated output. The last part uses a 2.5× keyframe magnification
  and a 51-frame cadence (1.7 s), matching the first two parts.
- The deep iteration floor is applied **after** `MANDEX_ITER_CAP`; otherwise the
  cap clamps the floor and boundary pixels that need more than 12.58M
  iterations are painted as interior, producing a flat tail.
- Period detection requires eight persistent hits and validates the reference
  orbit per frame. The old single-hit rule could flatten boundary views.
- The archival master is verified by frame count, full decode, seam `framemd5`,
  and SHA-256. The web cut is a separate encode with music.

The engineering log, measurements, and failure analysis are in
[`docs/PERF_BLUEPRINT.md`](docs/PERF_BLUEPRINT.md) and
[`docs/perf_baseline.md`](docs/perf_baseline.md).

## Performance

BLA verification (`--no-gpu`, SSAA=2, `MANDEX_DIFF_REUSE=1`,
`MANDEX_NO_AUTO=1`), from [`bla_results.txt`](bla_results.txt):

| Test | Classic perturbation | BLA | Speedup |
|---|---:|---:|---:|
| 320×180, 4 frames | 61.659 s | 3.119 s | **19.8×** |
| 640×360, 2 frames | 150.215 s | 8.148 s | **18.4×** |
| 1920×1080 SSAA=2, 2 frames | ~675 s/frame (extrapolated) | 35.15 s/frame | **~19×** |

Pixel comparison: 4/4 and 2/2 frames byte-identical to the classic path.
BLA is disabled for `width > 1e-12`; at `1e-11` the guard keeps baseline speed.

## Neural preview (experimental)

[`tools/nn_preview.py`](tools/nn_preview.py) upscales a dumped frame 2× with a
tiny FSRCNN ONNX model ([`models/FSRCNN_x2.onnx`](models/FSRCNN_x2.onnx),
37 KB). It is intended **only** for a fast interactive preview, never for final
output: a neural network invents detail that was not computed, which is
unacceptable for a mathematical fractal.

```bash
python3 -m venv .venv-preview
.venv-preview/bin/pip install numpy opencv-contrib-python-headless
.venv-preview/bin/python tools/nn_preview.py in.ppm out.ppm
```

In-app preview uses the same model:

```bash
./a --preview --fullscreen my_scene.sce
# or pick the size explicitly:
./a --preview -w 1600 -h 900 my_scene.sce
```

The window stays at the requested size; the fractal is computed at half
resolution and upscaled with FSRCNN before display. Upscaling runs on its own
thread, so navigation never freezes: a cheap bilinear preview of the half-res
buffer is shown until the neural result arrives (~1 s at 800×600, ~3.5 s at
1600×900). This is for navigation only.

The model comes from `opencv_extra` (converted from the Apache-2.0 FSRCNN
TensorFlow model) and is included as `models/FSRCNN_x2.onnx`.

## Project layout

```
src/            C sources: explorer, renderer, deep path, BLA, PA, video
palettes/       colour ramps (.pal)
scenes/         example scenes
docs/           performance blueprint, baselines, RFF analysis
models/         FSRCNN_x2.onnx for the preview
tools/          neural preview helper
res/            overlay font
goose-port/     Go port notes (separate track)
```

## Documentation

- [Performance blueprint](docs/PERF_BLUEPRINT.md) — what was optimized, what
  was rejected, and why.
- [Baseline and phase results](docs/perf_baseline.md) — raw timings, BLA
  statistics, part-by-part render log.
- [RFF 2 analysis](docs/RFF_2_ANALYSIS.md) — reference-orbit and perturbation
  notes.
- [Deployment notes](DEPLOY.md) — how the site and release assets are built.

## License and credits

Code and documentation: MIT, © 2026 Pető Milán — see [LICENSE](LICENSE).

Film score: Erik Satie, *Gymnopédies* Nos. 1–3, performed by Michael Laucke.
Public domain, via Wikimedia Commons. The archival master is silent; the score
is mixed only into the web cut.

The Mandelbrot set image itself is mathematics, not a copyrighted work. The
palette and the rendered frames are produced by this program.
