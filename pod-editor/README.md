# DASH 45 Pod Editor

Open `index.html` in a browser (no install). Style and logo follow the track editor.

- **New pod**: choose Diamond, Box or Tetrahedron, press *Create*.
- **Views**: Top, Front (button switches to Back), Left (button switches to Right), Isometric (turn/tilt sliders; select only).
- **Edit**: drag a point (2D in the view you drag in, grid snap, mirror left/right on by default). Click a line, then *Add point on line* (or double click a line). Delete/right click removes a point. Shift+click several points (3-4) and *Make face*. Flip face / 2-sided in the face list. Points 0,1,2 = nose, rear-left, rear-right (far triangle).
- **Limits** (warned live): 18 points, 17 faces, 4 corners/face, face data < 256 bytes. Coordinates are never negative: every point lies in 0..110 on each axis (middle of the pod: x 55, y 20, z 56; the game subtracts these).
- **Views**: each view has its own zoom slider (also the mouse wheel), a *Center pod* button, and dragging empty space pans.
- **Export**: *Download models.h* replaces `DASH_AB/models.h` (unsigned numbers, normals included; needs the matching `model.h`). The *Also set in the sketch* box holds `POD_COUNT`, `podStat` and the names for `globals.h` / `race.h`.
- **Import**: *Import models.h* (or paste into the box and *Import from textarea*, with the race.h lines to load stats and names).
- Work is autosaved in the browser; Ctrl+Z undoes.

`build.py` regenerates `index.html` from `template.html` (logo from the track editor, default pods from `DASH_AB`).
