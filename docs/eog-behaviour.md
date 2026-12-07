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

### Upstream and this branch, extended bench

The bench now also times zooming a 12000x9000 PNG to twice its fitted size and waiting
for the delayed smooth rescale (the expensive path, which runs after each burst of
steps). Both builds use the same bench file, each with its own defaults:

upstream `b8b993a`:
```
first_load_4000x3000_jpg                86.56 ms  (n=5)
next_paced_median                       34.52 ms  (n=5)
previous_rapid_median                   82.73 ms  (n=5)
zoom_step_repaint_median                 1.02 ms  (n=5)
zoom_step_repaint_max                    1.47 ms  (n=5)
zoom_settle_incl_50ms_timer             61.12 ms  (n=5)
load_12000x9000_png                   1143.29 ms  (n=5)
large_zoom_2x_fit_settle_incl_50ms_timer      75.21 ms  (n=5)
large_zoom_step_repaint_median           0.97 ms  (n=5)
peak_rss                              1144.96 MiB  (n=5)
```

this branch:
```
first_load_4000x3000_jpg                90.79 ms  (n=5)
next_paced_median                       38.41 ms  (n=5)
previous_rapid_median                   95.63 ms  (n=5)
zoom_step_repaint_median                 1.28 ms  (n=5)
zoom_step_repaint_max                    1.68 ms  (n=5)
zoom_settle_incl_50ms_timer             61.53 ms  (n=5)
load_12000x9000_png                   1218.47 ms  (n=5)
large_zoom_2x_fit_settle_incl_50ms_timer      77.23 ms  (n=5)
large_zoom_step_repaint_median           1.29 ms  (n=5)
peak_rss                              1142.79 MiB  (n=5)
```

The smooth rescale takes about 25 ms after its 50 ms timer on both. Running the two
builds alternately (three rounds of three runs) puts this branch within ±10% of upstream
on every row, ahead about as often as behind. With 5% steps the rescale runs after each
pause in zooming, as before; its cost per run is unchanged.

### Final round (all changes, including panning, keys and drag-out)

Upstream `b8b993a` and this branch run alternately, three rounds of two runs each; each
cell is one round's median.

```
                                         upstream                 this branch
first_load_4000x3000_jpg                 90.71  87.77  88.43       77.88  82.98  82.67 ms
next_paced_median                        35.69  33.19  36.56       33.64  34.64  34.31 ms
previous_rapid_median                    92.33  84.60  91.53       81.77  82.75  86.41 ms
zoom_step_repaint_median                  1.22   1.08   1.22        0.98   1.01   1.06 ms
zoom_step_repaint_max                     1.57   1.78   1.64        1.39   1.40   1.43 ms
zoom_settle_incl_50ms_timer              61.54  61.55  61.50       61.06  60.82  60.81 ms
load_12000x9000_png                    1165.06 1063.08 1140.11   1085.12 1071.22 1108.60 ms
large_zoom_2x_fit_settle_incl_50ms_timer 77.29  75.98  76.44       61.60  77.38  79.15 ms
large_zoom_step_repaint_median            1.19   0.98   1.08        1.13   1.11   1.06 ms
peak_rss                               1145.36 1145.29 1145.26   1143.64 1143.78 1143.58 MiB
```

No row is slower beyond run-to-run noise.

## What changed

| Behaviour | Now | Where |
|---|---|---|
| Zoom units | 1.0 = one image pixel per logical screen pixel | `QVGraphicsView::getZoomLevel` |
| Limits | 2% to 2000%, clamped; never below 1 px a side | `QVZoom::clampedTarget` |
| Step | 5% per notch or key, at least one percentage point | `QVZoom::steppedZoom`, `scalefactor` default 5 |
| Anchor | point under the cursor stays put; smaller-than-view axes are centred; no gaps at edges | `QVGraphicsView::placeImage` |
| Fit | no margin, as eog's `zoom_fit_scale`; no upscaling in a window; fullscreen upscales | `QVZoom::fitZoom`, `fitInViewMarginless` |
| First display | window sized like `eog_window_obtain_desired_size`: image + 52 x 54 px (measured from eog 50.4 on KDE Plasma, Wayland), at most 85% of the screen, at least 360x350; an image that fits opens at 100% with a 26 px border left and right and 27 px top and bottom. As in eog, only the window of a launch with an image is sized; opening another file keeps the window size. A window opened for an image is shown only once the image has loaded (or failed to), already at that size, as eog presents its window after preparing the image; on KWin a window shown first at 640 x 480 got that size back | `MainWindow::setWindowSize`, `MainWindow::showWhenLoaded` |
| Resize | fitted stays fitted; zoomed keeps its zoom | `resizeEvent` |
| Panning | every pan is clamped so no gap opens at an edge; the middle button pans (it used to reset the zoom) | `keepImageInView`, `mousePressEvent` |
| Left drag | pans if the image is larger than the view, otherwise drags the file URL out (copy, move or link; copy by default). In wheel-scrolls mode a left drag always drags out, as eog | `mousePressEvent`, `startDragOut` |
| File moved away | if a drop target moves the file, the next file is shown, as after deleting it in qView | `dragOutFinished`, `MainWindow::currentFileRemoved` |
| Folder watch | the current folder is watched, as eog's list store does with a `GFileMonitor` (`file_monitor_changed_cb` in `eog-list-store.c`): files added join the list; a file removed, moved or renamed by any program leaves it; if it was on show, the next file is shown, or the new last one if it was last (no wrap round), and the last file gone leaves an empty window, as eog's `eog_window_list_store_image_removed` (`MIN (position, n_images - 1)`). Bursts are handled once, 250 ms after they settle, and never while a file is loading (so qView's own rename does not jump to a neighbour). Re-listing 10,000 files takes 12–48 ms | `QVImageCore::folderWatcher`, `removeCurrentFileIfGone` |
| Keys | `=`/`+`/`-` (and keypad) step; `Ctrl`+`=`/`Ctrl`+`-` jump between eog's preferred levels; `1`, `Ctrl+0` (and keypad) 100%; `F` toggles fit | `shortcutmanager.cpp` (eog: accels in `eog-application.c`) |
| Fullscreen | small images are enlarged in fullscreen and refit on leaving it | `MainWindow::fullscreenChanged` |
| Wheel | `Shift` scrolls sideways; `Ctrl` scrolls vertically (when the wheel zooms) | `wheelEvent` |
| Settings | saved values equal to upstream's old defaults are dropped once (a step counter, `eogmigration`), so existing users get the new defaults; values they chose are kept | `SettingsManager::migrateFromUpstreamDefaults` |
| Slim bar | eog's header-bar controls in a bar under the window manager's title bar: zoom out, the zoom level (type a value such as `150` or `150%` and press Enter; Escape or leaving the field puts the current value back), a ▾ menu with Best fit and eog's levels 33% to 2000%, zoom in, fullscreen, and a ⋮ menu in eog's order (Open, Open With, Image Properties, Slideshow, Show ▸ Side Pane, Preferences, About); Image Properties (Alt+Return) is eog's `win.properties`: it shows or hides the side pane, not qView's file info dialog. Its icons are eog's 16 px (`GTK_ICON_SIZE_BUTTON`), whatever the style's toolbar icon size. Zoom in is off at 2000% and zoom out at the smallest zoom, as eog. No file name (the title bar shows it). Native style, no colours of its own; hidden in fullscreen; counted in the first-display size, so the 26/27 px border stays. Used as it is only with "Use the system title bar" (Options); otherwise it is the one bar below | `QVZoomBar`, `QVGraphicsView::zoomLevelChanged`, `QVZoom::formatPercent`/`parsePercent` |
| One bar | on Linux the bar is the window's title bar, as eog's header bar: the window is frameless; the bar adds the file name (centred, shortened with "…", whole in the tooltip) and minimise, maximise/restore and close. Dragging the bar's empty space moves the window and a double-click maximises, both done by the window manager (so KWin's snapping and tiling work); a right-click opens the window manager's window menu (X11 `_GTK_SHOW_WINDOW_MENU`; Wayland `xdg_toplevel.show_window_menu`, Qt 6.5 and later). 5 px grips inside the edges resize (16 px corners); a 1 px outline marks the edge; KWin draws a shadow (24 px, from `KWindowShadow`). Where the window can be see-through (Wayland, or X11 with a compositing manager owning `_NET_WM_CM_Sn`) its four corners are rounded as Breeze rounds a window's: 2.5 small spacings (5 px on Wayland; on X11 a small spacing is a quarter of the font's grid unit, at least 2 px). The outline overlay clears the window's pixels outside the curves and draws the outline round them, and the shadow's corner tiles reach under the corners so the shadow shows through them, as Breeze's does. Grips, outline, rounding and shadow go while maximised or fullscreen. The window can't get narrower than the bar's controls plus 60 px of title. Each platform piece is optional at build time (a CMake status line for each): without one, that feature is missing and the window still works. "Use the system title bar" (Options, Linux, new windows) brings back the window manager's title bar with the slim bar under it  Under Plasma (`XDG_CURRENT_DESKTOP` has KDE) the window buttons go where KWin puts its own: kwinrc's `[org.kde.kdecoration2]` `ButtonsOnLeft` before the zoom controls and `ButtonsOnRight` after the ⋮ menu, each in its order (KWin's defaults `MS`, `MSE` in current KWin, and `HIAX`; the codes and group checked in KWin's `decorations/settings.cpp`). Only minimise (I), maximise (A) and close (X) are made; the window menu, all desktops, help, keep above/below, shade and spacers are skipped. Under Plasma the bar also takes Breeze's look: the colour scheme's title bar colours from kdeglobals, as KWin's `DecorationPalette` picks them (`[Colors:Header]`, its `[Inactive]` subgroup for an inactive window, else the old `[WM]` group, else `[Colors:Window]`, else the palette), the close button's red from the inactive header's `ForegroundNegative`, and the outline as Breeze's (the frame colour moved towards the text colour by `[KDE] frameContrast`, 0.2 by default). The window buttons are drawn as Breeze's (`breezebutton.cpp`): a chevron down, a chevron up (a diamond when maximised) and a cross, 1.01 px lines on a 20-unit square two grid units wide (the height of "M", made even); on hover a round backdrop in the text colour with the symbol in the bar's colour, red behind close; darker while pressed. Inside a Flatpak, kwinrc and kdeglobals are read from the host's `~/.config`. Read when a window opens | `QVWindowFrame`, `QVWindowPlatform`, `QVZoomBar::setWindowControls`, `QVZoomBar::kwinButtonLayout`, `QVZoomBar::setKdeLook`, `QVKdeLook` |
| Overlay buttons | eog's buttons over the image (`eog-scroll-view.c`): previous and next 12 px in from the side edges, vertically centred; rotate left and right joined, centred 12 px above the bottom. 44 x 40 px, near-black at about 93% opacity, 5 px corners, light icons (measured from eog 50.4). A pointer move over the image shows them (1 s fade in); they fade out (1 s) 2 s after the last move, and stay while the pointer is on one. They act through the window's actions, so previous/next are off with fewer than two images (as eog's gallery actions) and all four with no image. They never take focus, so the arrow keys still go to the image. eog has no setting to hide them (its `scroll-buttons` key is the gallery's), so neither does qtEog. Panning in a 1280 x 800 window is unchanged (median move 1.85–2.30 ms against 1.69–2.22 ms before, within noise) | `QVOverlayButtons` |
| Preferences | eog's Image View and Slideshow pages come first in Preferences, with eog's sections, labels and defaults (`eog-preferences-dialog.ui`, `org.gnome.eog.gschema.xml`); qtEog's own pages follow. The background colour and the slideshow timer and direction moved there from the Window and Miscellaneous pages | `QVOptionsDialog::buildEogPages` |
| Background | black by default, as eog's `background-color`; a saved `#212121` (qView's default, written by its dialog on every OK) is dropped once (migration step 3); fullscreen is always black, as `eog_window_run_fullscreen` | `settingsmanager.cpp`, `MainWindow::paintEvent` |
| Smoothing | "Smooth images when zoomed out" and "... zoomed in" (eog's `extrapolate` and `interpolate`) choose by zoom direction; at exactly 100% eog keeps cairo's default (smooth) filter, so qtEog smooths there only with display scaling, where one image pixel covers a fraction of device pixels. qView's own filtering and scaling switches (Image page) still apply on top | `QVGraphicsView::isSmoothingWanted` |
| Automatic orientation | the EXIF orientation is followed (eog's `autorotate`); turning it off rereads the image and drops cached copies | `QVImageCore::readFile`, `settingsUpdated` |
| Transparent parts | behind images with an alpha channel: eog's check pattern by default (8 px squares of `#808080` and `#cccccc` in screen pixels, counted from the image's corner), a custom colour, or nothing ("As background"). Panning a transparent 4000 x 3000 image at 100% in a 1280 x 800 window: 2.5 ms a move with the pattern, 2.3 ms without | `QVGraphicsView::drawBackground` |
| Fullscreen upscale | "Expand images to fit screen" (eog's `upscale`) decides whether fullscreen enlarges small images | `QVGraphicsView::fitInViewMarginless` |
| Slideshow loop | "Loop sequence" (eog's `loop`): off, the slideshow stops at the last image, as `slideshow_switch_cb`; next/previous always wrap, as eog's gallery | `MainWindow::slideshowAction` |
| File changed on disk | the image on show is read again when another program changes it, as eog's `image_file_changed_cb`: written in place, replaced (a copy renamed over it, as many editors save), or deleted and written again. The file itself is watched as well as its folder (the folder watch does not see writes in place), and the watch is renewed after every load. Changes are handled 250 ms after they settle and never mid-load; a change of attributes only (same size and modification time) is ignored. A file caught half-written shows the error until the finished file replaces it. The image is shown afresh (fitted), as `eog_window_reload_image`. Cached copies are keyed on the modification time too, so a file rewritten at the same size is not served stale. Load and navigation benches unchanged | `QVImageCore::reloadIfChangedOnDisk`, `watchCurrentFile` |
| Fullscreen toolbar | eog's fullscreen popup (`fullscreen-toolbar.ui`, `eog-window.c`): in fullscreen only, moving the pointer into the top 5 px of the screen slides a toolbar down across the top (250 ms): first, previous, next, last; zoom in, zoom out, normal size, best fit (pressed while fitted); rotate left and right; pause (pressed while no slideshow runs; releasing it starts one); and Leave Fullscreen at the right. It goes 2 s after the pointer last moved, but not while the pointer is on it; the pointer is hidden at the same time and comes back when it moves, as eog's cursor. eog's gallery toggle is left out (qtEog has no gallery). Icons come from the icon theme, with text where there is none. Panning unchanged (1.9–2.0 ms a move) | `QVFullscreenToolbar` |
| Your window decoration | Under Plasma the bar is drawn by the window decoration chosen in System Settings, whatever it is, by hosting its own plugin as KWin's decoration preview does: kwinrc's (read as KConfig cascades it: `~/.config`, then Plasma's `kdedefaults`, where a global theme puts the decoration, then `XDG_CONFIG_DIRS`; kdeglobals the same way) `[org.kde.kdecoration2]` `library` and `theme` (Breeze when unset), `BorderSize` and `BorderSizeAuto` (then the plugin's recommended size), as KWin reads them (`decorations/decorationbridge.cpp`, `settings.cpp`). The decoration paints the bar's background and its own minimise, maximise and close buttons, in their places and with their hover, press and inactive looks; the bar takes the height of the decoration's top border, or the toolbar's own height where that is more (title strips are 28 to 32 px, less than the Breeze widget style's toolbar needs: the strip is then stretched to the bar, unsmoothed, and the button groups drawn at their own size, centred, answering over the bar's whole height: only the buttons, painted alone over the strip beside them, so the strip's corner art stays at the top), fits its controls in it and keeps them clear of the buttons; the decoration gets no caption, and the bar draws the title in the scheme's title bar text colour, or white or black where that colour doesn't stand out on the decoration (read back from its painting). An Aurorae SVG theme runs on Aurorae's newer engine, as KWin does (`migrateAuroraeTheme`). Breeze keeps its rounded corners; another decoration's window gets the corners it draws (KDecoration3's border radius where the decoration sets one, which Aurorae doesn't, else measured from what its top left corner leaves see-through: r²(1 − π/4) of the corner is clear, counted against the strip's own opacity, so a theme translucent all over for a blur behind it, as Willow's "Shaders" ones, measures as square and leaves its rounding to the KWin effect it is made for), on all four corners; a square decoration gives a square window. The hosting lives in an optional module, `qteog-kdecoration.so` (in `lib/qteog`), the only part that links KDecoration3, whose hosting interface is private and tied to the Plasma version: if it is missing or no longer loads (after a Plasma update, before qtEog is rebuilt), or the decoration exposes no buttons (Aurorae's QML themes such as Plastik), the bar keeps its own buttons: Breeze-drawn for Breeze, the icon theme's otherwise, never Breeze over another decoration. Not in the Flatpak or AppImage, which can't reach the host's decoration plugins. `QTEOG_NO_DECORATION_MODULE=1` turns it off; `QT_LOGGING_RULES=qteog.decoration=true` logs the files read, the decoration and whether it was hosted | `QVZoomBar::loadDecoration`, `QVDecorationHost`, `src/kdecoration/qvkdecorationhost.cpp`, `QVKdeLook::decorationConfig` |
| Context menu | eog's `view-popup-menu` (`popup-menus.ui`) with the actions qtEog has: Open With ▸ · Copy · Move to Trash · Properties (the side pane, as eog) and Show Containing Folder. eog's Save, Save As, Print and Set as Wallpaper are left out: qtEog has no such actions. The rest of qView's old menu (Open, Open URL, Recents, Rename, next/previous, View, Tools, Help) is gone from it; the actions keep their keys | `MainWindow` (`contextMenu`) |
| Side pane | eog's side pane with its Properties page (`eog-sidebar.c`, `metadata-sidebar.ui`) at the right of the image, 210 px wide: the title and a close button ("Hide sidebar"), then Size (`300 × 200 pixels`), Type (the MIME type's description), File Size (GLib's `g_format_size`: SI units, one decimal) and Folder (a link that opens it), then Aperture, Exposure, Focal Length, ISO, Metering and Camera, then Date and Time. The camera rows come from a JPEG's EXIF data (`QVExif`, a small bounds-checked reader of the APP1 segment, first 128 KiB only), in libexif's text (`f/2.8`, `1/100 sec.` with C rounding, `Pattern`) and eog's focal length text (`75.0 (35mm film), 50.0 (lens)`); Date is `%a, %d %B %Y`, Time is 24-hour `HH:mm:ss` where eog uses the locale's `%X`. Show Details, shown only for a file with EXIF data, opens the Image Properties dialog (eog opens its own Properties dialog on the Details page). Other formats' metadata (PNG, TIFF, HEIF, XMP) is not read. F9, ⋮ ▸ Show ▸ Side Pane, ⋮ ▸ Image Properties, the image's Properties or Alt+Return toggles it for every window, and the choice is kept. Never shown in fullscreen. Opening or closing it keeps the zoom. An open pane widens a window sized for a newly opened image, as eog's decoration size (window minus view). Closed by default, unlike eog's schema: the user's eog, measured for the first display, had it closed | `QVSidePane`, `MainWindow::applySidePane` |

## Checked headless (xvfb and offscreen)

- First display through the real `MainWindow`: centred, border on every side (screenshots).
- A drag-out starts on a fitted image with the file URL only and no image data
  (offscreen platform only; under xcb a drag needs a real pointer), and none on a pannable one.
- Double-click still toggles fullscreen; the middle button pans a zoomed image.
- `F`, `Ctrl+0`, keypad `1`, `+`, `-` through the real window's shortcuts.
- A drag-out offers copy, move and link; a file moved away (now, or a second later)
  makes the window show the next file, exactly once (no skip when the folder watch sees it too).
- Folder watch: another file removed or added updates the list and keeps the image; the
  image on show moved away shows the next one; 100 new files in a burst are one refresh;
  qView's own rename and delete do not skip a file; the last file, and the whole folder,
  removed leave an empty window; the last file in the list moved away shows the new last
  one (folder looping on and off). Mutation checks: without the watch, three of the four
  folder tests fail; without the debounce the burst test fails (10 refreshes); without the
  load guard the rename test fails; without the last-file rule the last-file test fails.
- Bench after the folder watch, three interleaved runs against the previous head: every
  number within noise (for example first load 89–101 ms against 90–94 ms, zoom repaint
  1.05–1.09 ms against 1.06–1.25 ms, peak memory the same).
- eog 45.3 itself, run headless (Xvfb 1920x1080, openbox): small images open at 100% with
  a 5 px border; large ones fill a window of at most 85% of the screen. On a real desktop the
  border is larger: the user's eog 50.4 on KDE Plasma (Wayland) shows 26 px left and right
  and 27 px top and bottom around a 725 x 656 image, which is what qeog now uses. The figure
  comes from GTK's window allocation (eog's `deco = window - view`), so it may differ with
  another GTK theme; it could not be re-measured here, because the installed eog has no
  debug output.
- Under headless Weston (`QT_QPA_PLATFORM=wayland`), the suite passes apart from
  `mainWindowEogKeys`, which fails the same way before and after this change: key clicks
  do not reach the window's shortcuts there. The keys work on the user's KDE Wayland desktop.
- Rotated, mirrored and flipped, animated GIF and SVG images; the whole behaviour suite
  also passes with `QT_SCALE_FACTOR=2`.
- Slim bar: the field follows wheel, keys, buttons, fit, refit on resize, a new file,
  rotation and closing the image; typing a value, Escape and focus-out; the menus; limits at
  2000% and at the smallest zoom; nothing enabled with no image. `I` reaches the window with
  the bar's menu copies present; after a value is typed, `F` reaches the window and Escape
  in the field only restores the value (xcb and offscreen). Right-click on the bar offers
  no menu; fullscreen hides it; closing one of two windows leaves the other's ⋮ menu working.
  The real binary (Qt 6 and Qt 5, Xvfb with openbox) quits with exit code 0 on `Ctrl+Q` and
  on closing the window, and the bar is destroyed once. Real binary under Xvfb at 2560x1440: a 725 x 656
  image opens at 777 x 741 (the window without the bar is 777 x 710; the bar is 31 px).
- Under headless Weston the suite needs `QT_IM_MODULE=compose` (without it Qt's Wayland text
  input crashes when a test types into the field); `mainWindowZoomBarKeys` fails there the
  same way as `mainWindowEogKeys` (key clicks do not reach shortcuts on headless Weston).
- Bench with the bar, three interleaved runs against the previous head: zoom repaint
  1.08–1.33 ms against 1.10–1.36 ms; a zoom step in a whole window with the bar (new
  `zoom_step_with_bar_median`) 1.31–1.51 ms; peak memory 1151.6 against 1143.9 MiB, where
  the new run also builds a whole window for the bar bench. Every other row within noise.
- No two default shortcuts share a key.
- Builds and tests pass on Qt 6.4 and Qt 5.15; clang-tidy is clean on changed files; no new
  clang-format violations (upstream already has some with clang-format 18).

- One bar (Qt 6.4 and 5.15, offscreen and xcb): grips on the edges with the right cursors
  and corner rule, the outline's 1 px mask, minimum width with the title shortened and every
  button in the bar, double-click maximising and restoring, maximised and fullscreen hiding
  grips and outline, the setting (also for "New Window"), the shadow's tiles, the minimum
  width following a larger font, and the whole title in a tooltip when shortened. A
  double-click on a disabled control (the zoom field with no image passes its clicks on to the
  bar) doesn't maximise. Mutation checks: a plain label for the title, a minimum width without
  the spacing, or treating controls as empty space, fail the tests.
- First open: the window is first shown at its final size (both layouts, menu bar on and
  off), after a missing file, an empty folder and a broken PNG too, and the welcome dialog
  comes with the window. `tests/check_first_open_kwin.sh` runs the real binary under a
  private KWin 5.27 (`kwin_wayland --virtual`, Qt 6.4 and Qt 5.15): a 725 x 656 PNG opens at
  777 x 741 with no configure at 640 x 480 and no decoration request; with the window shown
  before the load (the old order) it ends at 640 x 480 and the script fails. The Qt 5 build
  sends KWin its shadow (`org_kde_kwin_shadow`).
- Real binaries under Xvfb with openbox (Qt 6 and Qt 5): frameless; dragging the title moves
  the window; a double-click maximises and restores; a corner grip resizes; the fullscreen
  button and Escape; the narrowest window (343 px) keeps every control and the title;
  right-click (the menu request; openbox shows none) then `Ctrl+Q`, and the close button,
  exit 0.
- Bench of the one bar, three interleaved runs against `bdc4529`: every row within noise
  (first load 77–91 ms against 78–83 ms, zoom repaint 1.05–1.21 ms against 1.03–1.18 ms,
  12000 x 9000 PNG load 1.10–1.16 s against 1.08–1.17 s, peak memory the same). Panning a
  zoomed image in a 1200 x 900 window costs the same with the grips and outline over the view
  (the view repaints its whole viewport on every pan step either way).
- Cost of showing the window once its image has loaded (launch to window, Xvfb 2560x1440):
  a 4000 x 3000 JPEG 190–200 ms (was 65 ms for an empty 640 x 480 window, then the image);
  a 12000 x 9000 noise PNG (273 MB) 2.4 s (was 60 ms empty, the image at the same 2.4 s).

## Not verified here (needs a real desktop)

- Dropping the dragged file into another program, and the drag icon's look.
- How zooming and panning feel on a real screen, and a side-by-side with eog.
- macOS (titlebar overlay offsets) and Windows; real high-DPI screens.
- Pinch and native zoom gestures (they go through the same clamped `zoom()`).
- The slim bar on KDE Plasma (Breeze): whether it blends into the title bar, and its icons.
  macOS and Windows: not checked at all.
- Checked by the user on KDE Plasma 6, Wayland, with the 1.0 Arch package (2026-12-06): first
  open at eog's size, one title bar, the right-click window menu, the KWin shadow, dragging,
  snapping, double-click, maximise and restore, resizing from the corners; deleting the image
  on show moves to the next one, as in eog. The Flatpak was not tried. The rest of this entry
  is what was open before that check.
- One bar on the user's KDE: first open at eog's size under KWin 6 / Qt 6.12 (fixed here
  only under KWin 5.27 / Qt 6.4); resizing from the grips; the X11 window menu (openbox
  ignores the request; needs a KDE X11 session); the Wayland window menu (compiles on Qt 6.11
  and 6.12.1 since 2026-12-05, never triggered) and how the KF6 shadow looks (created and
  committed under KWin 5.27 by the AppImage); a screenshot next to eog; the keys again.
  The bar was rebuilt after the spikes, so also again: dragging, snapping and double-click on
  Wayland; the shadow coming back after maximise and restore; the three CMake status lines.
- The hosted decoration (2026-12-06), checked only in an Arch chroot under Xvfb (Plasma 6.8.3,
  plasma-integration and the Breeze widget style: Breeze, Willow Dark from its sources with a
  hover, Oxygen, and without the module; Plastik under Fusion), not on a Plasma desktop: the
  strip next to KWin's own title bars; hover and press with a real pointer; decorations other
  than Breeze, Oxygen and Aurorae SVG themes (Klassy and the like should work the same way but
  weren't tried); HiDPI scaling; a Plasma update that changes the private
  interface (the module should then fail to load and the bar keep its own buttons).
- Breeze look and rounded corners (2026-12-06), not yet seen on Plasma: the bar's colours
  next to a Breeze title bar, in light and dark schemes, active and inactive; the drawn
  buttons on hover and press; the zoom and menu icons on a scheme whose title bar is dark
  and window light (they may not follow the bar's colours); the corners for fringes, the
  shadow at the corners (the changed tiles have only compiled in CI, with KF6WindowSystem),
  and the corners while panning; a quick-tiled window, whose corners Breeze squares and this
  window keeps round. Under KWin 5.27 (virtual) the rounded window no longer sends an opaque
  region, which the square one did; nothing more could be checked there.
- Several screens: a window is sized before it is shown, against the screen Qt reports for
  it (usually the primary one), not the one KWin then puts it on; with screens of different
  sizes the 85% cap may come from the wrong one.

## Differences from eog that remain

- Preferences apply with OK or Apply (qView's dialog); eog applies each change at once. eog's
  Plugins tab is not ported, and eog's slideshow runs in fullscreen while qtEog's runs in the
  window as it is.
- eog shrinks the window only when the image does not fit the whole screen; qView uses
  its existing max-window setting (now 85%) as the trigger.
- With the wheel set to scroll, `Ctrl`+left drag still moves the window (a qView feature)
  rather than panning as in eog.
- Keys outside the four requests keep qView's defaults: rotate (`Up`/`Down`; eog `Ctrl+R`,
  `Ctrl+Shift+R`), random (`R`; eog `Ctrl+M`), slideshow (none; eog `F5`, which is
  Reload in qView), file info (`I`). Mirror and Reset Zoom now have no default key, as
  eog has none; both can be bound in the settings.
- eog's drag also offers "ask"; Qt has no such action.
- eog asks before reloading a changed file only when the image has unsaved edits (a rotation
  not yet saved); qtEog has no unsaved edits, so it always reloads without asking.
- When the image on show is changed in place by another program, eog reloads it (or, if
  it was edited in eog, asks in an info bar). qView does not yet: a folder watch does not
  report writes to an existing file, so this needs a watch on the file itself.
- A file removed outside qView follows qView's "after deleting" setting: with "do nothing"
  the window goes empty, where eog always shows a neighbour. qView's own delete keeps
  upstream's behaviour (it wraps to the first file when the last one is deleted and folder
  looping is on); only removals from outside use eog's "new last file" rule.
- eog's list uses its own image MIME list and skips names that start with a dot; the folder
  watch uses qView's existing file filter and its "skip hidden files" setting.

- The slim bar has no Save, Save As, Print, Set as Wallpaper, Show Presenter, the Show
  submenu or Keyboard Shortcuts: qView has no such actions (its shortcuts are in its
  Preferences).
- eog's header bar has rounded top corners and a GTK-drawn shadow; qeog's window has all four
  corners rounded with Breeze's radius (everywhere, not only under Plasma), a 1 px outline and
  KWin's shadow (other window managers draw none). Without a compositor on X11 it stays square.
- Under Plasma the window buttons are the decoration's own, drawn by its plugin (see "Your
  window decoration"); without the module they are qtEog's: Breeze-drawn under Breeze, the
  icon theme's under another decoration. Either way only minimise, maximise and close exist. Breeze's fades (hover and window activation) are left out, as are
  the colour scheme's inactive-window effects (`[ColorEffects:Inactive]`) and the title font
  from `[WM]`; the colours are read when a window opens, not when the scheme changes.
- Not yet ported: eog's image gallery and status bar (both hidden by default in eog), and eog's
  resizable divider beside the side pane (qtEog's pane has a fixed width).

## Open questions

- F11 toggles fullscreen (eog's `win.view-fullscreen` key). Upstream qView's `d0c945a`
  (April 2026) had dropped the "Full Screen" shortcut entry; it is back, and always has F11.
  Unlike eog, it also keeps the platform theme's standard fullscreen key.

- 100% now means actual pixels, as in eog. The original request described 100% as the
  whole image; the fitted view now shows its real percentage instead.
- eog's one-point minimum step makes steps larger below about 20%.
- The fork still uses upstream's settings name internally. It will become its own app
  (to be renamed later), so sharing a settings file with upstream qView is not a concern.

## Packages (2026-12-05)

- **Arch** (`dist/linux/arch/PKGBUILD`, `qteog-git`): built with makepkg in an Arch bootstrap chroot
  (Qt 6.12.1, KF 6.32) from this branch on GitHub; all three window features on; namcap clean
  apart from implicit glibc/libgcc/libstdc++ and a false qt6-svg note. The suite there: 60 passed
  offscreen, 57 passed + 3 skipped on xcb. The KWin gate could not run in the chroot: its KWin 6.8
  crashes when any client connects (Qt Designer as well as qtEog, with or without the system title
  bar); the container's own KWin passes the gate. The PKGBUILD builds
  `main`; after the merge (2026-12-06) it built from `main` as `qteog-git 1.0.r1835.g8c9584d`
  (built only, not installed). Rebuild after a qt6-base update (the
  Wayland menu uses Qt's private headers).
- **Flatpak** (`dist/linux/flatpak/io.github.dusky_dev.qtEog.yml`, `org.kde.Platform` 6.11): builds
  from the checkout with all three window features on; desktop file, icons and metainfo are
  exported; it runs in the sandbox. The runtime has `libqwayland.so`, xdg-shell and both
  KWindowSystem plugins. Sandbox limits:
  - Delete: checked: a file on another mount goes to that mount's `.Trash-<uid>`, and Qt's home
    trash in the sandbox is `~/.var/app/io.github.dusky_dev.qtEog/data`. Expected, not tested: a
    file under the home folder then lands in that private trash, not the desktop's. Fix: the trash
    portal.
  - Expected, not tested: Open With lists only the apps inside the sandbox, not the host's.
  - Show in folder goes through the OpenURI portal: not checked on a desktop.
- **AppImage** (`dist/scripts/appimage.sh`): built in the Arch chroot (41 MB). Qt 6.12.1, the xcb
  and Wayland platform plugins, xdg-shell, SVG and other image plugins, and both KWindowSystem
  plugins are inside. On xcb (Xvfb) it runs with everything loaded from the bundle, KWindowSystem's
  X11 plugin included. On Wayland, run against the container's KWin 5.27: app_id
  `io.github.dusky_dev.qtEog`, the KWin shadow created and committed (the first run of the KF6
  shadow), first configure 777 x 741 with no 640 x 480. It has no offscreen platform plugin, so
  it can't run headless without a display. linuxdeploy's bundled `strip` can't read Arch's
  binaries, so the script turns stripping off. It won't run on this container's Ubuntu 24.04
  (older glibc).
- **Releases** (`.github/workflows/release.yml`): every push builds the AppImage in an `archlinux`
  container (smoke test under Xvfb: `--version` must print `qtEog <version>`) and a Flatpak bundle
  on Ubuntu (installed and run with `--version`, offscreen), then writes the release notes from
  `dist/linux/release-notes.md` and checks that the release PKGBUILD's `pkgver` matches the CMake
  version. Pushing a tag equal to the CMake version (`1.0`, no `v`: the update checker reads
  `tag_name` as a number) publishes a pre-release with the AppImage, the Flatpak bundle and
  `dist/linux/arch-release/PKGBUILD` (package `qteog`, built from the tag; it conflicts with
  `qteog-git`). It was built with makepkg against tag `1.0` in the Arch chroot; namcap gave the
  same notes as `qteog-git`. Cloud sessions can't create releases or push tags, so the user pushes
  the tag.
- The KWin gate's log patterns accept libwayland 1.26's `interface#id` as well as `interface@id`.
- Old packaging removed (2026-12-05): upstream's `build.yml` (Windows, macOS and Qt 5 builds, plus a
  "qView Nightly" release from `main`), its deploy scripts, `dist/linux/rpm`, `dist/linux/debian`
  and the Windows installer. CI now builds only the Arch AppImage (`release.yml`) and the checks
  (`test.yml`). Kept, because CMake uses them: `dist/win/qView.ico`, `dist/win/qView.rc.in`,
  `dist/mac/*.icns`, `dist/mac/Info.plist.in`.
