# Mandexplorer v1.0.0 — 91 orders of magnitude

A six-minute Mandelbrot zoom, rendered deterministically on a 6-core CPU.

## Film

- **Runtime:** 6:21 (381.233 s) at 30 fps
- **Frames:** 11,437, all unique
- **Resolution:** 1920×1080, 2×2 supersampling (3840×2160 samples)
- **Zoom:** width 8 → 9.03595517049343551 × 10<sup>−91</sup>
  (8.85 × 10<sup>90</sup> magnification, 302.1 doublings)
- **Reference orbit:** 16,777,216 iterations
- **Palette:** `palettes/big.pal`
- **Render:** three parts, spliced by MPEG-TS remux without re-encoding
- **Music:** Erik Satie, *Gymnopédies* Nos. 1–3, performed by Michael Laucke
  (public domain)

## Assets

| File | Size | Notes |
|---|---:|---|
| `mandexplorer-1080p.mp4` | 1.20 GB | 1080p web cut with music, H.264/AAC |
| `mandexplorer-720p.mp4` | 77.9 MB | smaller 720p web cut |
| `SHA256SUMS` | — | checksums for the uploaded files |

The silent archival master is kept offline; it is not a release asset. Its
SHA-256 is `e1c1a6b1eee3298aec0a6c30b7c62d60fb8ad85d74cdff9bb73dc2c04b75da10`.

## Technical notes

- Deep-zoom frames use MPFR reference orbits and perturbation; for widths below
  10<sup>−12</sup> a second-order BLA path runs 18–20× faster with
  byte-identical output.
- The deep iteration floor is applied after the iteration cap, so boundary
  pixels are not clamped into the interior at the tail.
- Period detection requires eight persistent hits and validates the reference
  orbit per frame, removing false flat regions.
- The final part uses a 2.5× keyframe magnification and a 51-frame cadence,
  matching the first two parts; the 8× express mode was rejected because of
  visible warp. It rendered 7,120 frames in 44.8 h with 140 keyframes.
- The master passed frame-count, full-decode, seam `framemd5`, and SHA-256
  verification; the deep tail (after 4:32) is detailed rather than flat.

## Links

- Release: <https://github.com/Huepletic/Mandexplorer-Re-engineered/releases/tag/v1.0.0>
- Source: <https://github.com/Huepletic/Mandexplorer-Re-engineered>
- Performance log: [`docs/PERF_BLUEPRINT.md`](https://github.com/Huepletic/Mandexplorer-Re-engineered/blob/main/docs/PERF_BLUEPRINT.md),
  [`docs/perf_baseline.md`](https://github.com/Huepletic/Mandexplorer-Re-engineered/blob/main/docs/perf_baseline.md)

## Checksums

```text
3e846118aa69bb4cd12181e55fd1181b21e10945cbf470b9a4736dbf997c8178  mandexplorer-720p.mp4
fea2e908443b1a61ddbcf81a750078f20868c8aa41477bdb3b3a772773c8f061  mandexplorer-1080p.mp4

silent archival master (not uploaded):
e1c1a6b1eee3298aec0a6c30b7c62d60fb8ad85d74cdff9bb73dc2c04b75da10  master_v3.mp4
```
