#!/usr/bin/env python3
"""
DASH 45 race loop - bass and drums only, for ATMlib (written with the house rules of ATMlib/README.md).

8 bars x 64 ticks = 512 ticks, D minor, tempo 40 (hardware value: about 40 ticks a second = 150 BPM), 12.8 s.
The song has no SET_TEMPO (ATM_FX_TEMPO is off to save flash): the sketch sets cia = 15625 / 40 after ATM.play().
  CH0        a silent self-loop, muted by the sketch: the game plays its engine and effects there (sound.h)
  CH1 SQUARE kick  : four on the floor, a pitch-drop kick (SL_FRQ -127); the last beat of bar 8 is a double kick
  CH2 SAW    bass  : rolling off-beat bass (ducked under the kick), ONE bar transposed per chord:
                     Dm | Dm | Bb | C | Dm | Dm | F | A
  CH3 NOISE  drums : tempo, closed/open hats, snare on 2 and 4, a snare roll at the end of bars 4 and 8
LOOP: every channel's entry track ends with GOTO(itself) and holds exactly 512 ticks (self-loop, no STOP, no hop).
Track 0 is only CH3's entry point and is never called.
Run from this folder:  python3 gen_music.py   (writes ../music.h)
"""
import sys, os
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), 'atm'))
import atmsim
from atmsim import simulate, note_name

SONG_VAR = 'raceLoop'
TEMPO = 40
L = 512

_NAMES = ['C', 'C_', 'D', 'D_', 'E', 'F', 'F_', 'G', 'G_', 'A', 'A_', 'B']
_PC = {'C': 0, 'C#': 1, 'D': 2, 'D#': 3, 'E': 4, 'F': 5, 'F#': 6, 'G': 7, 'G#': 8, 'A': 9, 'A#': 10, 'B': 11}
def nnum(name):
    pc, o = (name[:2], name[2:]) if name[1] == '#' else (name[0], name[1:])
    return (int(o) - 2) * 12 + _PC[pc] + 1
def NOTE(name):
    n = nnum(name); pc = _NAMES[(n - 1) % 12]
    return (f'ATM_NOTE_{pc[0]}{2 + (n - 1) // 12}{"_" if len(pc) > 1 else ""}', [n])
def DELAY(d):
    assert 1 <= d <= 64, d
    return (f'ATM_DELAY({d})', [0x9F + d])
def _s(v): return f'(uint8_t){v}' if v < 0 else str(v)
def VOL(v):    return (f'ATM_VOL({v})', [0x40, v])
def SLV(v):    return (f'ATM_SL_VOL({_s(v)})', [0x41, v & 0xFF])
def SLF(v):    return (f'ATM_SL_FRQ({_s(v)})', [0x44, v & 0xFF])
def SETTRA(v): return (f'ATM_SET_TRA({_s(v)})', [0x4C, v & 0xFF])
def TEMPOc(v): return (f'ATM_SET_TEMPO({v})', [0x9D, v])
def RET():     return ('ATM_RETURN', [0xFE])
def GOTO(t):   return ('GOTO', t)
def REPEAT(r, t): return ('REPEAT', r, t)

TR, ORDER = {}, []
def track(name, cmds): TR[name] = cmds; ORDER.append(name)
def n_(name, d): return [NOTE(name), DELAY(d)]

# ---- CH3 drums (track 0: CH3's entry, never called)
track('drums', [
    REPEAT(2, 'dr_bar'), GOTO('dr_fill'),          # bars 1-4
    REPEAT(2, 'dr_bar'), GOTO('dr_fill'),          # bars 5-8
    GOTO('drums'),
])
track('dr_a', [VOL(14), SLV(-7), DELAY(4), VOL(12), DELAY(4), VOL(26), SLV(-3), DELAY(8), RET()])   # hat, hat, open hat
track('dr_b', [VOL(44), SLV(-5), DELAY(8), VOL(26), SLV(-3), DELAY(8), RET()])                      # snare, open hat
track('dr_bar', [GOTO('dr_a'), GOTO('dr_b'), GOTO('dr_a'), GOTO('dr_b'), RET()])
roll = [SLV(-9)]
for v in range(22, 51, 4): roll += [VOL(v), DELAY(2)]                                               # 8 steps of 2 ticks
track('dr_fill', [GOTO('dr_a'), GOTO('dr_b'), GOTO('dr_a')] + roll + [RET()])

# ---- CH1 kick
track('kick', [
    SLF(-127),
    REPEAT(30, 'kick_beat'),                       # 31 beats
    VOL(30), NOTE('D#3'), DELAY(4), VOL(0), DELAY(4),
    VOL(30), NOTE('D#3'), DELAY(4), VOL(0), DELAY(4),   # double kick on the last beat of bar 8
    GOTO('kick'),
])
track('kick_beat', [VOL(30), NOTE('D#3'), DELAY(4), VOL(0), DELAY(12), RET()])

# ---- CH2 bass: one bar in D, transposed per chord
track('bass', [
    SLV(-5),
    SETTRA(0), REPEAT(1, 'bass_bar'),              # Dm Dm
    SETTRA(-4), GOTO('bass_bar'),                  # Bb
    SETTRA(-2), GOTO('bass_bar'),                  # C
    SETTRA(0), REPEAT(1, 'bass_bar'),              # Dm Dm
    SETTRA(3), GOTO('bass_bar'),                   # F
    SETTRA(7), GOTO('bass_bar'),                   # A
    GOTO('bass'),
])
track('bass_beat', [VOL(0), DELAY(4), VOL(48)] + n_('D3', 4) + n_('D4', 4) + n_('D3', 4) + [RET()])
track('bass_beat4', [VOL(0), DELAY(4), VOL(48)] + n_('D4', 4) + n_('D3', 4) + n_('A3', 4) + [RET()])
track('bass_bar', [REPEAT(2, 'bass_beat'), GOTO('bass_beat4'), RET()])

# ---- CH0 unused: silent forever
track('rest', [DELAY(64), GOTO('rest')])

CH_ENTRY = ['rest', 'kick', 'bass', 'drums']
assert ORDER[0] == 'drums'

def assemble():
    idx = {name: i for i, name in enumerate(ORDER)}
    blobs = []
    for name in ORDER:
        b = []
        for c in TR[name]:
            if c[0] == 'GOTO': b += [0xFC, idx[c[1]]]
            elif c[0] == 'REPEAT': b += [0xFD, c[1], idx[c[2]]]
            else: b += c[1]
        blobs.append(b)
    offs, pos = [], 0
    for b in blobs: offs.append(pos); pos += len(b)
    song = [len(ORDER)]
    for o in offs: song += [o & 0xFF, o >> 8]
    song += [idx[e] for e in CH_ENTRY]
    for b in blobs: song += b
    return song, idx, offs, blobs

def render_text(idx, offs, blobs, total, depth):
    L_ = ['#ifndef MUSIC_H', '#define MUSIC_H', '',
          '// ---------------------------------------------------------------------------',
          f'//  DASH 45 race loop - bass and drums, D minor, 8 bars, {total} bytes',
          '//  Generated by tools/gen_music.py - do not edit (change the generator and run it again).',
          f'//  Timing : tempo {TEMPO} (set by the sketch: cia = 15625 / {TEMPO} after ATM.play, no SET_TEMPO in the song): about 40 ticks a second = 150 BPM. 1 beat = 16 ticks, 1 bar = 64 ticks,',
          '//           8 bars = 512 ticks = 12.8 s. Every channel holds exactly 512 ticks and its entry track ends with',
          '//           ATM_GOTO(itself): a self-loop with no STOP, so no silent tick at the seam.',
          '//  Chords : Dm | Dm | Bb | C | Dm | Dm | F | A   (the bass plays root and octave, so no thirds clash)',
          '//  CH0        silent 64-tick self-loop, muted: the game drives channel 0 itself (sound.h)',
          '//  CH1 SQUARE kick: four on the floor, pitch-drop kick, double kick at the end of bar 8',
          '//  CH2 SAW    bass: rolling off-beat bass ducked under the kick, one bar transposed per chord',
          '//  CH3 NOISE  drums: tempo, closed and open hats, snare on 2 and 4, snare roll ending bars 4 and 8',
          f'//  Call depth {depth} (ATM_STACK_DEPTH in ATMconfig.h). Track 0 is only CH3\'s entry and is never called.',
          '// ---------------------------------------------------------------------------', '',
          '#include <ATMcmds.h>', '', '#ifndef Song', '#define Song const uint8_t PROGMEM', '#endif', '',
          f'Song {SONG_VAR}[] = {{     // total song bytes = {total}',
          f'  0x{len(ORDER):02X},                       // Number of tracks']
    for i, name in enumerate(ORDER):
        o = offs[i]; L_.append(f'  0x{o & 0xFF:02X}, 0x{o >> 8:02X},                 // Address of track {i:<2d} {o:5d}   {name}')
    L_.append('')
    for k, e in enumerate(CH_ENTRY): L_.append(f'  0x{idx[e]:02X},                         // CH{k} entry -> track {idx[e]} ({e})')
    L_.append('')
    for i, name in enumerate(ORDER):
        L_.append(f'  //"Track {i}" {name}  [{len(blobs[i])}b]')
        for c in TR[name]:
            if c[0] == 'GOTO': L_.append(f'  ATM_GOTO({idx[c[1]]}),   // -> {c[1]}')
            elif c[0] == 'REPEAT': L_.append(f'  ATM_REPEAT({c[1]}, {idx[c[2]]}),   // {c[1] + 1}x {c[2]}')
            else: L_.append(f'  {c[0]},')
        L_.append('')
    L_ += ['};', '', '#endif', '']
    return '\n'.join(L_)

if __name__ == '__main__':
    song, idx, offs, blobs = assemble()
    total = len(song)
    print(f'tracks={len(ORDER)} total={total} bytes')
    ev, restarts, stops, maxstack, tempo = simulate(song, L * 3 + 40)
    tl = [list(t) for t in atmsim.TIMELINE]
    ok = True
    if restarts: print('FAIL: restart'); ok = False
    if stops: print('FAIL: a channel stopped', stops[:4]); ok = False
    nz = lambda r: [(v, f if v else 0) for v, f in r]
    for t in range(L, 3 * L):
        if nz(tl[t]) != nz(tl[t - L]): print(f'FAIL: tick {t} differs from tick {t - L}'); ok = False; break
    if maxstack > 7: print('FAIL: depth'); ok = False
    def loop_events(k): return [(e[0] - L * k,) + e[1:] for e in ev if L * k <= e[0] < L * (k + 1)]
    l0, l1, l2 = loop_events(0), loop_events(1), loop_events(2)
    if not (l0 == l1 == l2): print('FAIL: loops differ'); ok = False
    else: print(f'loop 0 == loop 1 == loop 2 ({len(l0)} note events each, period {L})')
    # every channel holds exactly L ticks: the first note events of channel n repeat with period L (checked above)
    for e in ev:
        if e[2] == 'note' and not (1 <= e[3] <= 63): print('FAIL: note out of range', e); ok = False
    used = sorted({e[3] for e in ev if e[2] == 'note' and e[3]})
    print('tempo', tempo, '| max call depth', maxstack, '| notes', ' '.join(note_name(n) for n in used))
    for n, nm in ((1, 'kick'), (2, 'bass')):
        print(nm)
        for bar in range(8):
            print(f'  bar {bar + 1}: ' + ' '.join(note_name(e[3]) + f'@{e[0] % 64:02d}' for e in l0 if e[1] == n and e[0] // 64 == bar))
    print('OK' if ok else 'PROBLEMS')
    if ok:
        here = os.path.dirname(os.path.abspath(__file__))
        open(os.path.join(here, '..', 'music.h'), 'w').write(render_text(idx, offs, blobs, total, maxstack))
        print('wrote music.h')
