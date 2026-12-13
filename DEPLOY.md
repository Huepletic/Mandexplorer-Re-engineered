# Deployment

This branch is deployed. `release/v1` was merged into `main` on 2026-12-14,
GitHub Pages is built from `main /docs`, and release `v1.0.0` is published.
The steps below document how it was done and how to repeat it.

The cut: rewritten README, a static project page in `docs/`, the full 720p web
cut (plus an optional 30 s teaser), a build workflow, and the video packaging
script.

## What is in the branch

- `README.md` — project front page, film specs, build and render instructions.
- `docs/index.html` — GitHub Pages landing page (no external JS or fonts).
- `docs/assets/` — hero/gallery stills, social preview, full 720p film,
  optional 30 s teaser.
- `.github/workflows/build.yml` — Ubuntu build + smoke test.
- `tools/make_web_video.sh` — makes the 720p inline cut and 1080p release cut.
- `docs/.nojekyll` — serve the folder as-is, no Jekyll processing.

## 1. Push the branch

Done on 2026-12-14; `main` now contains the release. To repeat from a machine
that has push access:

```bash
cd /root/mandexplorer-site
git push -u origin release/v1
```

Or move the branch as a bundle. A ready one is at
`/root/mandexplorer-release-v1.bundle` (94 MB, includes the 720p web cut);
regenerate it with:

```bash
# on this host
git bundle create /root/mandexplorer-release-v1.bundle release/v1

# on the machine with credentials
git clone https://github.com/Huepletic/Mandexplorer-Re-engineered.git
cd Mandexplorer-Re-engineered
git fetch /path/to/mandexplorer-release-v1.bundle release/v1:release/v1
git push -u origin release/v1
```

Open a pull request against `main`. The branch already contains the whole
render/performance history (`perf/blueprint`, 40+ commits ahead of `main`).

## 2. Merge and enable Pages

1. Merge the PR into `main`.
2. Repository **Settings → Pages**:
   - Source: **Deploy from a branch**
   - Branch: **main**
   - Folder: **/docs**
   - Save.
3. Wait for the Pages build, then check:
   - <https://huepletic.github.io/Mandexplorer-Re-engineered/>
   - <https://huepletic.github.io/Mandexplorer-Re-engineered/assets/og.jpg>

`docs/.nojekyll` is present, so the folder is served verbatim.

## 3. Make the web cuts

The archival master is the silent `20261201_084906_full_v3.mp4`. Do not upload
the raw master to the repository; GitHub rejects files over 100 MB and the
repository should stay cloneable.

```bash
THREADS=4 tools/make_web_video.sh /root/Mandexplorer/20261201_084906_full_v3.mp4
```

Outputs:

- `docs/assets/film-720p.mp4` — inline player, commit this file (the encode is
  capped at 1.5 Mbit/s so it stays below GitHub's 100 MB file limit).
- `dist/mandexplorer-1080p.mp4` — release asset, do not commit (`dist/` is
  ignored).

Both cuts add the public-domain Satie score. The master remains silent.

The player already points at the full film:

```html
<source src="assets/film-720p.mp4" type="video/mp4">
```

and the label reads `FILM` plus the runtime. The 30 s teaser is kept only as an
optional short preview; nothing links to it. Remove it if a smaller clone
matters more than the preview.

## 4. Create the release

Tag `v1.0.0` and attach:

- `dist/mandexplorer-1080p.mp4` (recommended download)
- `docs/assets/film-720p.mp4` (optional, same file as the site)
- SHA-256 checksums for both.

With GitHub CLI:

```bash
gh release create v1.0.0 \
  dist/mandexplorer-1080p.mp4 \
  --title "Mandexplorer v1.0.0 — 91 orders of magnitude" \
  --notes-file docs/RELEASE_NOTES_v1.0.md
```

Or create the release in the web UI and upload the files there. Use
[`docs/RELEASE_NOTES_v1.0.md`](docs/RELEASE_NOTES_v1.0.md) as the body once the
final numbers are filled in.

## 5. Repository metadata

Suggested **About** text:

> Mandelbrot explorer and deterministic deep-zoom video renderer in C/SDL2.

Website: `https://huepletic.github.io/Mandexplorer-Re-engineered/`

Topics: `mandelbrot`, `fractal`, `deep-zoom`, `sdl2`, `c`, `mpfr`,
`perturbation`, `video-renderer`.

## Music licence

Erik Satie (1866–1925), *Gymnopédies* Nos. 1–3. Recordings by Michael Laucke,
released into the public domain on Wikimedia Commons:

- <https://commons.wikimedia.org/wiki/File:Satie_Gymnopedie_No_1_performed_by_Michael_Laucke.flac>
- <https://commons.wikimedia.org/wiki/File:Satie_Gymnopedie_No_2_performed_by_Michael_Laucke.flac>
- <https://commons.wikimedia.org/wiki/File:Satie_Gymnopedie_No_3_performed_by_Michael_Laucke.flac>

The composition and these recordings are public domain. Attribution is kept in
the README, the site footer, and the release notes.

## Post-deploy checklist

- [ ] Landing page loads over HTTPS.
- [ ] Hero, gallery, and OG images return 200.
- [ ] Teaser or full film plays inline; audio fades in/out.
- [ ] README images render on GitHub.
- [ ] Release assets download and match their SHA-256.
- [ ] Build workflow is green on `main`.
- [ ] Pages URL is set in the repository About section.
