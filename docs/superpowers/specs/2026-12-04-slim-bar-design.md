# Slim bar (eog's header bar controls) — short design

Approved by the user on 2026-12-04.

## Intent
The user wants eog's header-bar controls in qeog, above all a visible zoom level. On KDE Plasma
(Wayland) KWin draws the title bar, so the controls go in a slim bar directly under it that
blends in as much as possible. "At least for now": a full custom title bar may come later.

## Goals
- eog's zoom box: − / percentage field with ▾ menu / +.
- eog's fullscreen button and ⋮ (gear) menu.
- Blends into the KWin title bar (no line under it, no colours of its own).
- First display keeps eog 50.4's border (26 px left/right, 27 px top/bottom) with the bar shown.

## Non-goals
- No file name in the bar (the user said leave it out: KWin shows it right above).
- No custom title bar, no window buttons.
- Prev/next arrows, rotate buttons, eog settings, layout and Properties sidebar: later items.

## Anti-goals
- Stealing keyboard focus: keys such as F, +, − must keep working.
- Slower zooming or loading.

## Approaches considered
1. **Slim bar under the native title bar (picked by the user).** Built as a non-movable
   `QToolBar` in the main window's top toolbar area (the widget is the builder's call); native style
   paints it; Breeze may give it the title bar's colour. Simple, and nothing to break in the
   window manager.
2. Full custom title bar (frameless window, own buttons). Matches eog's header bar exactly, but
   loses KWin's native decoration, snapping and theming; the user deferred it.
3. Overlay widgets on the image. Not eog's layout and covers the image.

## Decided (from eog's source, `a33e424`)
- − and + trigger eog's `win.zoom-out` / `win.zoom-in`: jump through the preferred levels, the
  same as Ctrl+− / Ctrl+= (qView's `zoomoutlevel` / `zoominlevel`). Tooltips "Shrink the image"
  and "Enlarge the image".
- Field: shows `floor(zoom × 100 + 0.5)%`, right-aligned, about 9 characters wide. Enter with
  "150" or "150%" (spaces allowed before %) sets that zoom; anything else, or losing focus,
  puts the current value back. Disabled when both buttons are (no image).
- ▾ menu: "Best fit" (toggle fit; a check item, as eog's stateful `toggle-zoom-fit`, its
  state read when the menu opens), then 33%, 50%, 100%, 133%, 200%, 500%, 1000%, 1500%, 2000%
  (eog's `zoom_levels`, capped at the maximum zoom).
- ⛶: fullscreen, tooltip "Show the current image in fullscreen mode".
- ⋮ menu in eog's gear-menu order, with the qView actions that exist: Open…, Open With…,
  Image Properties (`showfileinfo`), Slideshow, Preferences (`options`), About. eog's Save,
  Save As, Print, Set as Wallpaper, Show Presenter, the Show submenu and Keyboard Shortcuts
  have no qView action (qView's shortcuts live in its Preferences): listed in the differences.

## Left to the builder
- The view emits a zoom-changed signal from the one place the scale is applied; the field
  follows wheel, keys, buttons, refit on resize, a new file and rotation.
- Bar: not movable, no stylesheet; hidden in fullscreen; counted in the first-display window
  size. Buttons never take focus; the field takes focus on click only, and Enter or Escape
  hands focus back to the view.
- Menu actions are clones tracked like the other menus and untracked in `closeEvent`.
- Tests for all of the above; bench against the previous head.
