#ifndef SOUND_H
#define SOUND_H

// Sound: the music (music.h: one song per track; the title screen plays INFINITY's) plays on ATMlib's channels 1-3.
// Channel 0 (a pulse wave) is the game's own: the song leaves it alone (its mute bit), and soundFrame() sets its pitch and volume once a frame: the engine, or a sound effect. One effect at a time; a stronger one takes over (1 bump, 2 refuel / menu blip, 3 boost, 4 shield block lost).
// osc freq = 4 x Hz. CONF (DASH35): SFX ON/OFF and MUSIC ON/OFF (sndBits, kept in EEPROM byte SND_EE). MUSIC OFF with
// SFX ON plays the silent song (the synth must run for CH0); both off: the speaker pins off (Arduboy2Audio) and the
// synth's interrupt off (no CPU: about 200K cycles a frame more for the game).
static uint8_t sndBits;                    // bit 0 sound effects, bit 1 music
#define SND_EE ((uint8_t *)450)            // (an EEPROM byte: 0xD4 | sndBits; anything else: both on)

static uint8_t sfxT, sfxK;                 // frames left of the effect, which effect

static void sfx(uint8_t k, uint8_t t) { if (!demo && (k >= sfxK || !sfxT)) { sfxK = k; sfxT = t; } }   // (none in the demo)

#ifdef __AVR__
#include <avr/eeprom.h>
extern byte ChannelActiveMute;
extern uint16_t cia;
// song k of music.h (the tracks' songs), from the top; with sound on only
static void playSong(uint8_t k)
{
  if (!sndBits) return;
  if (!(sndBits & 2)) k = TRACK_COUNT;                          // music off: the silent song
  ATM.play((const uint8_t *)pgm_read_word(&songList[k]));
  cia = pgm_read_word(&songCia[k]);                             // the song's tempo (there is no SET_TEMPO in the songs)
  ChannelActiveMute |= 1;                                       // CH0 is the game's (the engine, the effects)
}
// the song for now: the track's in a race and on the PLAY screen (track and pod), else INFINITY's (the title's)
static uint8_t menu;
static void music() { playSong(!demo || menu == 2 || menu == 8 ? trackNo : 0); }   // (FREE and CAMPAIGN: the track's song)
NOINLINE static void soundSet()            // after a change: keep it, and sound on (the song starts over) or off
{
  eeprom_update_byte(SND_EE, 0xD4 | sndBits);
  if (sndBits) { arduboy.audio.on(); music(); }
  else { arduboy.audio.off(); TIMSK4 = 0; }
  arduboy.audio.saveOnOff();
}
static void soundFrame()
{
  uint8_t f = 0, v = 0, t = sfxT;                                         // f: the pitch in steps of 2 Hz (osc freq / 8)
  if (t)
  {
    sfxT--; v = 40;
    if (sfxK == 1) f = 25 + ((uint8_t)sPos >> 3);                         // bump / rail: a short rough thud (pitch from the position)
    else if (sfxK == 2) { f = 200 + ((raceT & 3) << 5); v = 20; }         // refuel / menu blip: a fast rising arpeggio
    else if (sfxK == 3) { f = 250 - (t << 4); v = 28; }                   // boost and countdown beeps: a rising sweep
    else if (sfxK < 30) { f = 75 + (t << 4); if (t & 1) v = 0; }          // a shield block breaks: falling, crackling
    else { f = sfxK; v = t << 2; }                                        // (DASH45) an intro note: sfxK is its pitch, fading out
  }
  else if (!demo && !finished) { f = 22 + (pV >> 3) + (raceT & 1); v = 12; }    // the engine: a low buzz, higher with speed
  osc[0].freq = (uint16_t)f << 3; osc[0].vol = sndBits & 1 ? v : 0;   // (SFX OFF: CH0 quiet)
}
#else
static uint8_t menu;
static void playSong(uint8_t) {}
static void music() {}
static void soundSet() {}                                     // (PC builds: no synth)
static void soundFrame() {}
#endif

#endif
