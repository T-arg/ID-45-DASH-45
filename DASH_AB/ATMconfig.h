#ifndef _ATMCONFIG_H_
#define _ATMCONFIG_H_

// ATMlib for DASH 45: only what the race loop (music.h) uses. Every other effect, function and octave is left out.

// voices: CH0 is not used, so its mixer is switched off (a shorter sound interrupt)
#define ATM_WAVE_PULSE  0
#define ATM_WAVE_SQUARE 1
#define ATM_WAVE_NOISE  2
#define ATM_WAVE_SAW    3
#define ATM_WAVE_OFF    255
#define ATM_WAVE_CH0 ATM_WAVE_PULSE     // the game's own: engine and sound effects (sound.h)
#define ATM_WAVE_CH1 ATM_WAVE_SQUARE      // kick
#define ATM_WAVE_CH2 ATM_WAVE_SAW         // bass
#define ATM_WAVE_CH3 ATM_WAVE_NOISE       // hats, snare
#define ATM_ALT_WIRING 0

// effects the song uses: volume, volume slide, frequency slide (the kick), transposition (the bass), tempo
#define ATM_FX_VOLUME      1
#define ATM_FX_VOL_SLIDE   1
#define ATM_FX_FREQ_SLIDE  0      // (DASH41: no song uses it)
#define ATM_FX_TRANSPOSE   1
#define ATM_FX_TEMPO       0      // off: the sketch sets the tempo once (sound.h), -96 B
#define ATM_FX_ARP         0
#define ATM_FX_NOISE       0
#define ATM_FX_TREMOLO     0
#define ATM_FX_VIBRATO     0
#define ATM_FX_GLISSANDO   0
#define ATM_FX_NOTE_CUT    0
#define ATM_FX_CUE         0
#define ATM_FX_GOTO_ADV    0
#define ATM_FX_STOP        0      // the song never stops a channel (self-loop, the unused channel rests)

// functions: the sketch only calls ATM.play()
#define ATM_FUNC_STOP      0
#define ATM_FUNC_PAUSE     0
#define ATM_FUNC_RESUME    0
#define ATM_FUNC_PLAYPAUSE 0
#define ATM_FUNC_MUTE      0
#define ATM_FUNC_UNMUTE    0
#define ATM_FUNC_SFX       0
#define ATM_FUNC_TEMPO     0
#define ATM_FUNC_CUE       0

// octaves the song uses (C2-B4)
#define ATM_OCTAVE_2 1
#define ATM_OCTAVE_3 1
#define ATM_OCTAVE_4 1
#define ATM_OCTAVE_5 0
#define ATM_OCTAVE_6 0
#define ATM_OCTAVE_7 0

// the song calls 3 deep (tools/gen_music.py checks it): 3 levels instead of 7 = 48 bytes of RAM back
#define ATM_STACK_DEPTH 2      // (DASH41: the songs call 2 deep)

#endif
