# Site assets

Generated from the silent archival master
(`20261201_084906_full_v3.mp4` when available). The stills are 16:9 crops of
full-resolution frames; the video is a separate web encode.

| File | Source |
|---|---|
| `hero.jpg` | t = 30 s (frame 900), 1920×1080 |
| `poster.jpg` | t = 0 s, the initial Mandelbrot view |
| `gallery-blue.jpg` | t = 1:30, 1280×720 |
| `gallery-magenta.jpg` | t = 4:00, 1280×720 |
| `gallery-cyan.jpg` | t = 6:15, 1280×720 |
| `og.jpg` | 1200×630 social crop with title |
| `teaser.mp4` | optional first 30 s, 720p, Gymnopédie No. 1 |
| `film-720p.mp4` | full 6:21 web cut from v3, produced by `tools/make_web_video.sh` |

Regenerate a still with:

```bash
ffmpeg -ss 30 -i /path/to/master.mp4 -frames:v 1 -update 1 hero.png
ffmpeg -i hero.png -q:v 2 hero.jpg
```

The full web cut (and the optional teaser) add the public-domain Satie
recordings; the master stays silent. See `DEPLOY.md` for the release pipeline.
