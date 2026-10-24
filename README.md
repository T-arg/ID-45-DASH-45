# DASH 45 (Arduboy, Team a.r.g.)
3D pod racer in the style of WIPEOUT. Own 3D engine: a black void and a black road drawn with white lines and rings, white cockpit, white sun.
The road is "faked 3D": only lines (no filled road polygons). Pods are polygon models. Cockpit, text, numbers and the menu words are sprites.

Open `DASH_AB/DASH_AB.ino` in the Arduino IDE (Arduboy2 library). `DASH_AB.hex` is a ready build.

Controls: A gas, B brake, Up boost, Left/Right steer, A+B pause.
Title screen: a turning 3D pod and three sprite placeholders (PLAY, INFO, CONF). PLAY goes on to track and pod select.
Content: 3 tracks (MESA RUN, NEON CANYON, ICE SPINE), 3 pods (VIPER, MANTA, HORNET), 3 laps. No rivals and no sound yet (ATMlib is planned).

Draw order: sun, horizon, cones, road and rings, (racing pods), cockpit.

Build size (avr-gcc): ~24.5 KB flash (85%), ~2.2 KB RAM (86%): the RAM is tight, keep an eye on the stack.

## Sprites
`tools/gen_sprites.py` writes `DASH_AB/sprites.h`: the small 3x5 text font, the big digits (countdown, finish place) and the menu placeholders.
They are drawn from the old stroke font for now; replace the bitmaps with real art (same sizes, or change the sizes in the script).
The cockpit is the packed bitmap in `cockpit_pack.h`. The HUD is in `race.h` (`HUD_ON`, off for a clear view).

`tools/gen_assets.py` regenerates models.h, tracks.h, sintab.h.

## Track editor
`track-editor/index.html` edits the tracks (keypoints, corkscrew, loop closing, scenery) and exports `tracks.h`. See `track-editor/README.md`.

## Versions
`_versions/` keeps snapshots to go back to (`DASH-TEST_AB_good1`: the faked-3D test; `DASH_AB_before_fake3d`: the game before the new engine).
