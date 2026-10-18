# DASH 45 (Arduboy, Team a.r.g.)
3D pod racer in the style of WIPEOUT. Own 3D engine, no sprites, no dither: white planes, black lines, stroke-font text.

Open `DASH_AB/DASH_AB.ino` in the Arduino IDE (Arduboy2 library).

Controls: A gas, B brake, Up boost, Down chase/cockpit view, Left/Right steer, A+B pause.
Content: 3 tracks (MESA RUN, NEON CANYON, ICE SPINE), 3 pods (VIPER, MANTA, HORNET), 3 AI rivals, 3 laps.

Build size (avr-gcc): ~24.2 KB flash, ~2.2 KB RAM. Not yet tested on hardware.
Road look: black lane with white curved walls. In `road.h`: `CENTER_WHITE 1` = white road; `xFrac`/`xLift` shape the arc.
`tools/gen_assets.py` regenerates font.h, models.h, tracks.h, sintab.h.
