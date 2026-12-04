# Making qView behave like Eye of GNOME

Reference: eog at `a33e424` (`src/eog-scroll-view.c`). Base: qView at `b8b993a`.

## Performance baseline (unmodified qView)

Bench: `tests/bench_viewer.cpp`, run with `tests/run_bench.sh build 5` (medians of 5 runs).
Release build, Qt 6.4.2, `QT_QPA_PLATFORM=offscreen`, 4-core cloud container, 1280x800 view.
Offscreen numbers are only useful to compare builds on the same machine; they say
nothing about how smooth zooming feels on a real screen.

```
first_load_4000x3000_jpg                87.97 ms  (n=5)
next_paced_median                       37.81 ms  (n=5)
previous_rapid_median                   94.24 ms  (n=5)
zoom_step_repaint_median                 1.26 ms  (n=5)
zoom_step_repaint_max                    1.68 ms  (n=5)
zoom_settle_incl_50ms_timer             61.53 ms  (n=5)
load_12000x9000_png                   1167.74 ms  (n=5)
large_zoom_step_repaint_median           1.39 ms  (n=5)
peak_rss                              1144.62 MiB  (n=5)
```

- `next_paced`: next image after a 400 ms pause (neighbour preload has finished).
- `previous_rapid`: previous image with no pause (preload cannot keep up).
- `zoom_step_repaint`: one zoom step plus a forced repaint, 20 in and 20 out.
- `zoom_settle`: one step until the delayed smooth rescale (50 ms timer) is painted.
- `peak_rss`: whole run, including a 12000x9000 PNG.

## After the changes

Same machine, same bench. With the new defaults (5% step, so the 20 zoom steps cover a
much smaller range than the baseline's 25% steps):

```
first_load_4000x3000_jpg                96.03 ms  (n=5)
next_paced_median                       37.16 ms  (n=5)
previous_rapid_median                   93.16 ms  (n=5)
zoom_step_repaint_median                 1.28 ms  (n=5)
zoom_step_repaint_max                    1.68 ms  (n=5)
zoom_settle_incl_50ms_timer             61.18 ms  (n=5)
load_12000x9000_png                   1215.18 ms  (n=5)
large_zoom_step_repaint_median           1.36 ms  (n=5)
peak_rss                              1142.58 MiB  (n=5)
```

With `scalefactor=25` and `pastactualsizeenabled=true`, so the zoom rows are like for like:

```
first_load_4000x3000_jpg                99.94 ms  (n=5)
next_paced_median                       38.88 ms  (n=5)
previous_rapid_median                   96.72 ms  (n=5)
zoom_step_repaint_median                 1.31 ms  (n=5)
zoom_step_repaint_max                    1.80 ms  (n=5)
zoom_settle_incl_50ms_timer             61.71 ms  (n=5)
load_12000x9000_png                   1164.98 ms  (n=5)
large_zoom_step_repaint_median           1.37 ms  (n=5)
peak_rss                              1143.10 MiB  (n=5)
```

Every number is within run-to-run noise of the baseline (single runs of
`first_load` vary between about 82 and 101 ms).

## What changed

| Behaviour | Now | Where |
|---|---|---|
| Zoom units | 1.0 = one image pixel per logical screen pixel | `QVGraphicsView::getZoomLevel` |
| Limits | 2% to 2000%, clamped; never below 1 px a side | `QVZoom::clampedTarget` |
| Step | 5% per notch or key, at least one percentage point | `QVZoom::steppedZoom`, `scalefactor` default 5 |
| Anchor | point under the cursor stays put; smaller-than-view axes are centred; no gaps at edges | `QVGraphicsView::placeImage` |
| Fit | 95% of the window on the limiting side; no upscaling in a window; fullscreen upscales | `QVZoom::fitZoom`, `QVZoom::fitMargin` |
| Resize | fitted stays fitted; zoomed keeps its zoom | `resizeEvent` |
| Left drag | pans if the image is larger than the view, otherwise drags the file URL out (copy or link) | `mousePressEvent`, `startDragOut` |
| Keys | `=`/`+`/`-` step; `Ctrl`+`=`/`Ctrl`+`-` jump between eog's preferred levels | `shortcutmanager.cpp` |
| Wheel | `Shift` scrolls sideways; `Ctrl` scrolls vertically (when the wheel zooms) | `wheelEvent` |

## Checked headless (xvfb and offscreen)

- First display through the real \`MainWindow\`: centred, border on every side (screenshots).
- A drag-out starts on a fitted image with the file URL only and no image data
  (offscreen platform only; under xcb a drag needs a real pointer), and none on a pannable one.
- Double-click still toggles fullscreen; middle button still resets the zoom.
- Builds and tests pass on Qt 6.4 and Qt 5.15; clang-tidy is clean on changed files; no new
  clang-format violations (upstream already has some with clang-format 18).

## Not verified here (needs a real desktop)

- Dropping the dragged file into another program, and the drag icon's look.
- How zooming and panning feel on a real screen, and a side-by-side with eog.
- macOS (titlebar overlay offsets) and Windows; high-DPI scaling other than 1.
- Pinch and native zoom gestures (they go through the same clamped `zoom()`).

## Open questions

- 100% now means actual pixels, as in eog. The original request described 100% as the
  whole image; the fitted view now shows its real percentage instead.
- eog's one-point minimum step makes steps larger below about 20%.
- The 95% margin is a suggestion, not a measured eog value.
- Drag-out offers copy and link; eog also offers move.
- `F` (qView: mirror) and `Ctrl+0` (qView: fit) differ from eog (toggle fit, 100%).
- Middle button: eog pans, qView resets zoom.
