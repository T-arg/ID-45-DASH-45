#ifndef ATMCONFIG_H
#define ATMCONFIG_H

// Only what the title loop uses (volume, volume slide, frequency slide for the kick, arpeggio, transposition,
// tempo, octaves 2-4). Everything else is left out.

// effects that are NOT used
#define ATM_FX_NOISE            0
#define ATM_FX_TREMOLO          0
#define ATM_FX_VIBRATO          0
#define ATM_FX_GLISSANDO        0
#define ATM_FX_NOTE_CUT         0
#define ATM_FX_CUE              0
#define ATM_FX_GOTO_ADV         0

// functions: the sketch only uses ATM.play() and ATM.stop()
#define ATM_FUNC_SFX            0
#define ATM_FX_STOP             0       // no sound effects: the song has no ATM_STOP_CHAN
#define ATM_FUNC_PLAYPAUSE      0
#define ATM_FUNC_PAUSE          0
#define ATM_FUNC_RESUME         0
#define ATM_FUNC_MUTE           0
#define ATM_FUNC_UNMUTE         0
#define ATM_FUNC_TEMPO          0
#define ATM_FUNC_CUE            0

// RAM: every channel keeps a call stack of 7 levels (4 bytes each). This song never nests deeper than 2 (checked by gen_dash.py),
// so 2 levels are enough: 4 channels x 5 levels x 4 bytes = 80 bytes of RAM back for the 3D engine.
#define ATM_STACK_DEPTH         2

// octaves that are NOT used (C2-B2 = 2 ... C7-D7 = 7)
#define ATM_OCTAVE_5            0
#define ATM_OCTAVE_6            0
#define ATM_OCTAVE_7            0

#endif
