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
