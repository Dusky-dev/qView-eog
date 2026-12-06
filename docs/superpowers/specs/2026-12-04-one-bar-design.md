# One bar (eog's header bar as the title bar) — design

Approved by the user on 2026-12-04 (including the calls marked "my call").
Follows the slim bar (`2026-12-04-slim-bar-design.md`), whose "a full custom title bar may come later" this is.

## Intent
The user wants eog's single header bar on KDE Plasma (Wayland): the zoom box, the file name,
fullscreen, ⋮ and the window buttons in one bar, with no KWin title bar above it. They named
Vesktop as the model: a frameless window whose own bar moves, maximises and opens KDE's
window menu, "works almost exactly how we want it". Two throwaway rounds (`dd94d7f`,
`55da0cc`) showed it working on their KWin (Qt 6.12.1, native Wayland): move, snap, maximise,
the window menu on right-click, the shadow, and the buttons staying visible at minimum width.

## Goals
- One bar: eog's zoom box (− / field with ▾ / +), the file name centred, fullscreen, ⋮,
  then minimise, maximise/restore and close at the right.
- The window moves by dragging the bar's empty space and maximises on a double-click there;
  KWin does the move (snapping and tiling keep working).
- Right-click on the bar's empty space opens KDE's own window menu.
- Edges and corners resize the window.
- A KWin-drawn shadow round the window and a 1 px outline (option 2, picked by the user).
- The window never gets narrower than the bar's controls: the file name shortens first.
- First open: the window has eog's size (image + 52 x 54 slack + the bar) from the moment it
  appears, on KWin as elsewhere.

## Non-goals
- Rounded corners and a self-drawn translucent shadow (option 3, not picked: every repaint
  would pay for translucency).
- macOS and Windows: they keep their native frames and the slim bar.
- eog's prev/next arrows, rotate buttons, settings, layout and Properties sidebar (later items).

## Anti-goals
- Slower zooming, panning or loading. The window stays opaque.
- A window that can't be closed, moved or resized when an optional library is missing.
- Breaking the build for anyone without the optional libraries.
- Stealing keyboard focus (F, +, − keep working), as for the slim bar.

## Constraints
- Linux, X11 and Wayland, Qt 5 and Qt 6 (the user's Qt is 6.12; this container has 6.4 and
  5.15).
- On Wayland a client can't place itself: moving and resizing go through the compositor
  (`QWindow::startSystemMove` / `startSystemResize`).
- The window menu on Wayland is `xdg_toplevel.show_window_menu`, which needs the input seat
  and serial: public in Qt 6.5+ (`QNativeInterface::QWaylandApplication`), plus the window's
  `xdg_toplevel` from Qt's platform native interface (a private header, `Qt6::GuiPrivate`,
  which Qt 6.10+ must find as its own CMake component). On X11 it is `_GTK_SHOW_WINDOW_MENU`
  (KWin supports it since 2022).
- The shadow is KDE Frameworks' `KWindowShadow` (KF6 for Qt 6, KF5 for Qt 5): KWin draws tiles
  that qeog supplies, outside the window. Optional at build time.
- This container can't build the Qt 6.5+ menu lines or the KF6 shadow; the user's machine
  can (both seen working in round 2).

## Approaches
1. **Slim bar under KWin's title bar** (what is merged now). Native frame, but two bars; the
   user prefers one.
2. **Frameless window, qeog's bar as the title bar; KWin moves, resizes, shows the menu and
   draws the shadow** (picked). What Vesktop does through Chromium. Costs: qeog must handle
   edges, the window buttons and the menu request itself; the menu needs Qt 6.5+ on Wayland.
3. **Frameless with rounded corners and a self-drawn shadow** (translucent window). Closest to
   eog's and Vesktop's look, but slower repaints and fiddly edges on Wayland; not picked.

For the window edge, the user picked approach 2's look: shadow plus 1 px outline, square
corners.

## Decided
Decided by the user: one bar replacing KWin's title bar; approach 2 with shadow and outline;
Vesktop's behaviour (KWin moves, snaps, maximises, opens its window menu). Marked "(my call)"
below: proposals the user hasn't confirmed; this document is where they confirm them.

- **Default on Linux (my call).** The one bar replaces the title bar by default on every Linux
  desktop, though only KWin has been tried (others get no shadow; the window still works). A
  setting (my call) brings back the native title bar with the slim bar under it.
- **Bar contents, left to right (the file name back in: my call; the user left it out while
  KWin's title bar showed it):** − / field ▾ / +, the file name (centred in the space left,
  shortened with "…" when it doesn't fit), fullscreen, ⋮, a separator, minimise, maximise
  (restore icon while maximised), close. Tooltips as eog's where eog has them.
- **Mouse on the bar's empty space** (the title included): left-drag past the drag distance
  starts a system move; double-click toggles maximise; right-click asks for the window menu.
  Starting the move on press would swallow the double-click (seen in design review, not
  tested).
- **Window menu:** Wayland with Qt 6.5+: `xdg_toplevel.show_window_menu` with the last input
  seat and serial, at the click's window position. X11: ungrab the pointer and send
  `_GTK_SHOW_WINDOW_MENU` to the root window with the click's position in device pixels, as
  GTK does. Anything else (Qt 5 or Qt < 6.5 on Wayland, a build without the Wayland pieces):
  no menu; Alt+F3 still opens KWin's.
- **Resizing (my call; the user tried an application-wide filter in the spikes and it worked):**
  thin grip strips along the edges and corners of the frameless window (not an
  application-wide event filter, which sees every mouse event in the app; a cursor left stuck
  when the pointer leaves is a guess, never observed). Each strip sets its own resize cursor and starts
  `startSystemResize` on press. Off while maximised or fullscreen.
- **Shadow and outline:** `KWindowShadow` with tiles drawn by qeog (a soft fall-off from the
  edge; round 2 used a 24 px radius, strongest alpha 110, which the user called right). A 1 px
  outline on the window's edge pixels, lighter than the window colour on a dark theme and
  darker on a light one. Neither shown while maximised or fullscreen.
- **Minimum width:** the sum of the bar's controls plus a small minimum for the title; the
  window can't be shrunk past it, so the buttons never hide (user's round 1 finding).
- **First-open size (my call):** a window opened for an image with "resize" set is shown only
  once that image has loaded (or failed to), already at eog's size. Applies to both layouts and
  all platforms, as eog does. The window then appears after the load: about 90 ms for a
  4000 x 3000 JPEG, about 1.2 s for a 12000 x 9000 PNG (bench `first_load` and `load` rows);
  today the size pre-read fails for PNGs ("QImageReader::size gave an invalid size"), so
  "size known" means "loaded". No timer: showing at 640 x 480 and resizing later is the very
  sequence that snaps back. Tried here as an uncommitted change under KWin 5.27 (Qt 6.4): the
  window's first configure is 777 x 741 at 100%, in both layouts. Cause (reproduced here under KWin 5.27 with
  `WAYLAND_DEBUG`): qeog shows the window at 640 x 480 before the image has loaded; KWin's
  first configure is empty, qeog then resizes itself, and KWin's next configure (on
  activation) still names 640 x 480, which Qt obeys. The native-frame path only escapes
  because its decoration handshake delays the first configure until after the load. eog
  also sizes its window before presenting it (`eog-window.c` 1412-1418,
  `eog_application_show_window`). A failed first load shows the window with its error (the load
  error also emits `fileChanged`). Every path that opens an image into a new window with
  "resize" set follows the same rule (`main.cpp`, `QVApplication::openFile(const QString &,
  bool)`). `setWindowSize` must not depend on the window being visible: it counts the menu bar
  with `isVisible()` (false while hidden; use `isHidden()` as the bar does) and finds the
  screen from `frameGeometry()`, which has no position before the first show.
- **Fullscreen:** the bar, shadow and outline hide; leaving fullscreen brings them back.
- **Title (my call):** follows the window title (the file name); regular weight, as eog's (the
  spikes showed it bold).
- **Build:** each platform piece is optional and found at configure time, with a status
  line saying what was found: X11 menu (with X11), Wayland menu (Qt 6.5+, wayland-client,
  wayland-protocols, wayland-scanner, `Qt6::GuiPrivate`), shadow (KF6/KF5 WindowSystem). A
  missing piece drops that feature only. A Qt update may need a rebuild because of the private
  header; the fallback is no menu.
- **The throwaway commits** `dd94d7f` and `55da0cc` are reverted (a new commit, no history
  rewrite) before the real work; no spike code is carried over without tests.

## Left to the builder
- Where the code lives (a window-frame class beside `QVZoomBar` is the obvious split). Keep
  the platform calls (Wayland menu, X11 menu, shadow creation) thin, and put what tests can
  reach in plain code: edge hit-testing and cursors, minimum width, title shortening,
  window-state handling (maximised, fullscreen), the setting, and the wait-for-size-before-show
  logic.
- How the "show once sized" wait is built (for example, show from the first `fileChanged` or
  load error when launched with an image, with a short timeout), and how it interacts with the
  welcome dialog on first launch.
- The setting's wording and place (a checkbox in Options beside the other window settings is the
  obvious one); it takes effect for new windows or at once, whichever is simpler and safe.
- The window-button icons (`window-minimize`, `window-maximize`, `window-restore`,
  `window-close`, symbolic first) and their text fallbacks.
- Grip width (the spikes used 5 px inside the window; whether the close button stays easy to
  hit was asked and not answered).
- Tests: everything reachable offscreen and on xcb (layout and order, minimum width, title
  shortening, the setting switching layouts, grips' edges and cursors, maximise and
  fullscreen hiding the outline, first-open size on xcb and headless Weston, the
  show-once-sized path including a failed load). The first-open test asserts the size at the
  window's first show (it fails today on every platform: the window is first shown at
  640 x 480), not the settled size, which xcb and headless Weston get right even with the bug.
  The settled size is checked by a scripted run under a local KWin (`kwin_wayland --virtual`;
  a copy of the binary without its file capability runs in this container) with
  `WAYLAND_DEBUG=1`, looking for no configure at 640 x 480. Bench against the previous head
  (zoom-step repaint and load must stay within noise; launch-to-window with the large image).

## Verification on the user's KDE (can't be done here)
- First open at eog's size under KWin 6 / Qt 6.12 (reproduced and fixed here only under KWin
  5.27 / Qt 6.4).
- Resizing from the grips (the spikes used a different mechanism).
- The X11 window menu: never seen to open (openbox here ignores the request); needs a KDE X11
  session.
- The shadow on Qt 6 (KF6) and the Wayland window menu (Qt 6.5+ lines): both compile only
  there; seen working in round 2 as spike code.
- A screenshot next to eog, and the keys (F, +, −, Escape in the field) once more.
