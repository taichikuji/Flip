# Flip V90 review

Base: `main` matched dev16 (`a01b9d27a0b37c2d5eb0776f649b8c76d4bbc6ac`).
Design references only. All changes are original Flip code. No upstream
code, artwork or dependencies were imported.

## 1. Flip Launcher

- [x] Added L1/R1 jumps by displayed initial. [SimpleMenu groups digits and
  reads aliases](https://github.com/taichikuji/simplemenu/blob/29b02a7edcc46be420e34712249a3ab4eb97e914/simplemenu/src/logic/control.c#L305-L357)
  and [GMenu2X skips runs of matching initials](https://github.com/MiyooCFW/gmenu2x/blob/f11610ab4056793686aa6a20d5c5c58a43844410/src/browsedialog.cpp#L176-L188).
  Flip had only row and page movement. Walk the existing bounded list in
  [launcher.c](src/launcher.c), keeping Music and favorites distinct.
- [x] Kept [page navigation and position feedback](https://github.com/MiyooCFW/gmenu2x/blob/f11610ab4056793686aa6a20d5c5c58a43844410/src/browsedialog.cpp#L150-L175).
  Flip already preserves the row, clamps short pages and shows position
  and total. No extra scrollbar needed for 33 entries.
- [x] Kept [app-specific manuals](https://github.com/MiyooCFW/gmenu2x/blob/f11610ab4056793686aa6a20d5c5c58a43844410/src/linkapp.cpp#L131-L150).
  [apps.c](src/apps.c) already reads sidecar or bundle help and falls back
  to a description. The built-in Music guide needs no SD file.
- [x] Improved [text scrolling](https://github.com/MiyooCFW/gmenu2x/blob/f11610ab4056793686aa6a20d5c5c58a43844410/src/textdialog.cpp#L119-L154).
  Help clipped wrapped lines and output discarded earlier lines from view.
  Replaced the seven-newline shortcut in [screen.c](src/screen.c) with
  shared wrapping and scroll bounds. Output opens at the latest line.
  The existing 383-byte capture limit stays in place.
