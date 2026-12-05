# Plan: qtEog rebrand and packages

Spec: `docs/superpowers/specs/2026-12-05-qteog-rebrand-and-packages-design.md`. Inline execution.

1. Compile the current head with Qt 6.5+ (KDE SDK 6.11). Done: builds, 60/0.
2. Rename (one commit): CMake version/OUTPUT_NAME/install names; `dist/linux` desktop, metainfo and
   icons renamed to the ID; `main.cpp` org/app name; `setDesktopFileName`; window title strings
   (`mainwindow.cpp`, CRLF); About dialog; user-visible strings; Open With; KWin gate config path;
   README. Check: both suites offscreen + xcb on Qt 6.4 and 5.15, KWin gate on `build/qteog`,
   WM_CLASS (xprop) and Wayland app_id (WAYLAND_DEBUG), staged install validates and greps clean.
3. CMake options (one commit): update-check condition fixed and default ON; `QV_REQUIRE_WINDOW_FEATURES`.
   Check: configure fails with it ON on Qt 6.4 and Qt 5, passes in the SDK; both suites still green.
4. Arch (one commit): `dist/linux/arch/PKGBUILD`. Check: bootstrap chroot, build user, git
   `insteadOf` to a local clone; `makepkg`, `namcap`, install, suite offscreen, KWin gate once.
5. AppImage (one commit): `dist/scripts/appimage.sh`, `build.yml` line. Check: built and launched in
   the chroot; Wayland + KWindowSystem plugins present in the AppDir.
6. Flatpak (one commit): manifest. Check: flatpak-builder from the local checkout, install, exports
   present, launch offscreen; sandbox notes (trash, Open With, show in folder).
7. Notes, PR title/body, memory note. Advisor review before reporting.
