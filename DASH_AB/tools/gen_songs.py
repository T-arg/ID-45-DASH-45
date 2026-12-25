#!/usr/bin/env python3
"""
DASH 45 songs for ATMlib 2.2.2 (house rules of ATMlib/README.md): one song per track (DASH30: the title song is gone; the title plays INFINITY's).
Run from this folder:  python3 gen_songs.py   (checks every song with atm/atmsim.py, writes ../music.h)

Every song: 8 bars x 64 ticks = 512 ticks, self-looping (every channel's entry track ends with GOTO(itself) and holds
exactly 512 ticks; no STOP, no GOTO_ADV). No SET_TEMPO in the songs: the sketch sets the tempo (songCia[] in music.h,
cia = 15625 / tempo, ticks a second = tempo on the Arduboy, BPM = tempo x 3.75). Call depth at most 3 (ATM_STACK_DEPTH).
Only the effects that ATMconfig.h compiles: volume, volume slide, frequency slide, transpose. Notes C2 .. B4 only
(ATM_OCTAVE_2 .. 4), also after transposing.
  title : CH0 PULSE lead (the title has no engine sound), CH1 SQUARE kick, CH2 SAW bass, CH3 NOISE drums, full volume.
  tracks: CH0 silent (muted by the sketch: the engine and the effects), CH1 SQUARE lead riff, CH2 SAW bass,
          CH3 NOISE drums; about 60 % of the title's volume (house rule: room for the sound effects).
"""
import sys, os
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), 'atm'))
import atmsim
from atmsim import simulate, note_name

L = 512
_PC = {'C': 0, 'C#': 1, 'D': 2, 'D#': 3, 'E': 4, 'F': 5, 'F#': 6, 'G': 7, 'G#': 8, 'A': 9, 'A#': 10, 'B': 11}
_NAMES = ['C', 'C_', 'D', 'D_', 'E', 'F', 'F_', 'G', 'G_', 'A', 'A_', 'B']
def nnum(name):
    pc, o = (name[:2], name[2:]) if len(name) > 1 and name[1] == '#' else (name[0], name[1:])
    return (int(o) - 2) * 12 + _PC[pc] + 1
def NOTE(name):
    if name == '-': return ('0', [0])                      # note off (a rest: frequency 0, not transposed)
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
def RET():     return ('ATM_RETURN', [0xFE])
def GOTO(t):   return ('GOTO', t)
def REPEAT(r, t): return ('REPEAT', r, t)

def seq(s):
    """'A3:8 -:4 E4:4' -> notes and delays (a note lasts until the next one; '-' is a rest)"""
    out = []
    for tok in s.split():
        n, d = tok.split(':'); d = int(d)
        out.append(NOTE(n))
        while d > 64: out.append(DELAY(64)); d -= 64
        out.append(DELAY(d))
    return out
def ticks(cmds): return sum(c[1][0] - 0x9F for c in cmds if c[0].startswith('ATM_DELAY'))

class Song:
    def __init__(self, var, title, tempo, desc):
        self.var, self.title, self.tempo, self.desc = var, title, tempo, desc
        self.TR, self.ORDER, self.entry = {}, [], None
    def track(self, name, cmds): self.TR[name] = cmds; self.ORDER.append(name)
    def assemble(self):
        idx = {n: i for i, n in enumerate(self.ORDER)}
        blobs = []
        for n in self.ORDER:
            b = []
            for c in self.TR[n]:
                if c[0] == 'GOTO': b += [0xFC, idx[c[1]]]
                elif c[0] == 'REPEAT': b += [0xFD, c[1], idx[c[2]]]
                else: b += c[1]
            blobs.append(b)
        offs, pos = [], 0
        for b in blobs: offs.append(pos); pos += len(b)
        song = [len(self.ORDER)]
        for o in offs: song += [o & 0xFF, o >> 8]
        song += [idx[e] for e in self.entry]
        for b in blobs: song += b
        self.idx, self.offs, self.blobs, self.bytes = idx, offs, blobs, song
        return song
    def check(self):
        song = self.assemble(); ok = True
        assert self.ORDER[0] == self.entry[3], 'track 0 must be CH3 entry'
        ev, restarts, stops, maxstack, tempo = simulate(song, L * 3 + 40)
        tl = [list(t) for t in atmsim.TIMELINE]
        if restarts: print(' FAIL restart'); ok = False
        if stops: print(' FAIL stop', stops[:3]); ok = False
        nz = lambda r: [(v, f if v else 0) for v, f in r]
        for t in range(L, 3 * L):
            if nz(tl[t]) != nz(tl[t - L]): print(f' FAIL tick {t} != {t - L}'); ok = False; break
        if maxstack > 2: print(' FAIL depth', maxstack); ok = False
        for e in ev:
            if e[2] == 'note' and e[3] and not (1 <= e[3] <= 36): print(' FAIL note out of C2..B4', e); ok = False; break
        if len(song) > 250: print(' FAIL more than 250 bytes'); ok = False
        self.depth = maxstack
        used = sorted({e[3] for e in ev if e[2] == 'note' and e[3]})
        print(f'{self.var:12s} {len(song):3d} B  tempo {self.tempo}  depth {maxstack}  {note_name(used[0])}..{note_name(used[-1])}  {"OK" if ok else "PROBLEMS"}')
        return ok
    def text(self):
        o = [f'// {self.title}: {self.desc}', f'//   tempo {self.tempo} (about {self.tempo * 3.75:.0f} BPM), {len(self.bytes)} bytes, call depth {self.depth}',
             f'Song {self.var}[] = {{', f'  0x{len(self.ORDER):02X},                       // number of tracks']
        for i, n in enumerate(self.ORDER):
            of = self.offs[i]; o.append(f'  0x{of & 0xFF:02X}, 0x{of >> 8:02X},                 // track {i:<2d} {of:4d}  {n}')
        o.append('  ' + ', '.join(f'0x{self.idx[e]:02X}' for e in self.entry) + ',     // CH0 .. CH3 entry tracks')
        for i, n in enumerate(self.ORDER):
            o.append(f'  //"Track {i}" {n}  [{len(self.blobs[i])}b]')
            line = []
            for c in self.TR[n]:
                if c[0] == 'GOTO': line.append(f'ATM_GOTO({self.idx[c[1]]})')
                elif c[0] == 'REPEAT': line.append(f'ATM_REPEAT({c[1]}, {self.idx[c[2]]})')
                else: line.append(c[0])
            for k in range(0, len(line), 8): o.append('  ' + ', '.join(line[k:k + 8]) + ',')
        o.append('};'); o.append('')
        return '\n'.join(o)

# ---- shared building blocks -----------------------------------------------------------------------------------------
def drums(S, sc, style):
    """CH3: 2 bars of the beat, a fill bar ... (bars 4 and 8 end in a fill). sc scales the volumes."""
    v = lambda x: max(1, int(round(x * sc)))
    hat = {'eighth': [VOL(v(14)), SLV(-7), DELAY(8)],
           'straight': [VOL(v(14)), SLV(-7), DELAY(4), VOL(v(10)), DELAY(4)],
           'open':   [VOL(v(14)), SLV(-7), DELAY(4), VOL(v(26)), SLV(-3), DELAY(4)]}
    # a beat with the hat, a beat with the snare (a snare = loud noise with a quick fade)
    S.track('drums', [REPEAT(1, 'dr_bar'), GOTO('dr_fill'), GOTO('dr_bar'), REPEAT(1, 'dr_bar'), GOTO('dr_fill'), GOTO('dr_bar'), GOTO('drums')]
            if style == 'late' else
            [REPEAT(2, 'dr_bar'), GOTO('dr_fill'), REPEAT(2, 'dr_bar'), GOTO('dr_fill'), GOTO('drums')])
    S.track('dr_a', hat[S.hat] + hat[S.hat])
    S.TR['dr_a'].append(RET())
    S.track('dr_b', [VOL(v(44)), SLV(-5), DELAY(8)] + hat['eighth'] + [RET()])
    if S.backbeat == 'double':
        S.track('dr_bar', [GOTO('dr_a'), GOTO('dr_b'), GOTO('dr_b'), GOTO('dr_b'), RET()])
    else:
        S.track('dr_bar', [GOTO('dr_a'), GOTO('dr_b'), GOTO('dr_a'), GOTO('dr_b'), RET()])
    roll = [SLV(-9)]
    for x in (22, 32, 42, 52): roll += [VOL(v(x)), DELAY(4)]
    S.track('dr_fill', [GOTO('dr_a'), GOTO('dr_b'), GOTO('dr_a')] + roll + [RET()])
def check_bar(cmds, n=64):
    t = ticks(cmds); assert t == n, (t, cmds); return cmds

SONGS = []

# ---- title: the DASH15 loop (kick, rolling bass, drums) with a lead on CH0 -----------------------------------------
S = Song('titleSong', 'TITLE', 40, 'D minor, the race loop of DASH15 with a pulse lead on top: Dm Dm Bb C Dm Dm F A')
S.hat, S.backbeat = 'open', 'single'
S.track('drums', [REPEAT(2, 'dr_bar'), GOTO('dr_fill'), REPEAT(2, 'dr_bar'), GOTO('dr_fill'), GOTO('drums')])
S.track('dr_a', [VOL(14), SLV(-7), DELAY(4), VOL(12), DELAY(4), VOL(26), SLV(-3), DELAY(8), RET()])
S.track('dr_b', [VOL(44), SLV(-5), DELAY(8), VOL(26), SLV(-3), DELAY(8), RET()])
S.track('dr_bar', [GOTO('dr_a'), GOTO('dr_b'), GOTO('dr_a'), GOTO('dr_b'), RET()])
roll = [SLV(-9)]
for x in (22, 32, 42, 52): roll += [VOL(x), DELAY(4)]
S.track('dr_fill', [GOTO('dr_a'), GOTO('dr_b'), GOTO('dr_a')] + roll + [RET()])
S.track('kick', [SLF(-127), REPEAT(31, 'kick_beat'), GOTO('kick')])
S.track('kick_beat', [VOL(30), NOTE('D#3'), DELAY(4), VOL(0), DELAY(12), RET()])
S.track('bass', [SLV(-5), SETTRA(0), REPEAT(1, 'bass_bar'), SETTRA(-4), GOTO('bass_bar'), SETTRA(-2), GOTO('bass_bar'),
                 SETTRA(0), REPEAT(1, 'bass_bar'), SETTRA(3), GOTO('bass_bar'), SETTRA(7), GOTO('bass_bar'), GOTO('bass')])
S.track('bass_beat', [VOL(0), DELAY(4), VOL(48)] + seq('D3:4 D4:4 D3:4') + [RET()])
S.track('bass_beat4', [VOL(0), DELAY(4), VOL(48)] + seq('D4:4 D3:4 A3:4') + [RET()])
S.track('bass_bar', [REPEAT(2, 'bass_beat'), GOTO('bass_beat4'), RET()])
# the lead: a call (bars 1, 3, 5, 7) and three answers; transposed with the chords, kept under C5
S.track('lead', [VOL(26), SETTRA(0), GOTO('ld_a'), GOTO('ld_b'), SETTRA(-4), GOTO('ld_a'), SETTRA(-2), GOTO('ld_c'),
                 SETTRA(0), GOTO('ld_a'), GOTO('ld_b'), SETTRA(3), GOTO('ld_a'), SETTRA(-5), GOTO('ld_b'), GOTO('lead')])
S.track('ld_a', check_bar(seq('D4:12 A3:4 D4:8 F4:8 E4:16 D4:8 C4:8')) + [RET()])
S.track('ld_b', check_bar(seq('D4:24 -:8 A3:8 C4:8 D4:16')) + [RET()])
S.track('ld_c', check_bar(seq('E4:8 F4:8 G4:8 F4:8 E4:16 C4:16')) + [RET()])
S.entry = ['lead', 'kick', 'bass', 'drums']
# SONGS.append(S)   (DASH30: the title song is gone, for flash; the title screen plays INFINITY's song)

# ---- the race songs (DASH38): one bank of shared parts, combined per song ------------------------------------------
# Every race song's header has the same 10 track numbers ("slots"); each song's header points them at its own choice
# of parts, so a shared part that calls slot 7 plays the riff that THIS song put in slot 7:
#   0 drums   the kit's 8 bars (CH3; CH0 runs it too, muted: the game owns CH0)
#   1 ownL    the song's lead start: SET_TRA (its key), then the lead sequence (slot 5)
#   2 ownB    the song's bass start: SET_TRA (its key, octave of its own), then the bass sequence (slot 6)
#   3 bar     a drum bar            4 fill   a drum bar ending in a roll
#   5 LSEQ    a lead sequence: 8 bars of riffs A / B (slots 7, 8) over a chord progression (ADD_TRA per bar, back to 0)
#   6 BSEQ    a bass sequence: 8 bars of the bass bar (slot 9) over the same progression
#   7 RA, 8 RB  the song's two riffs     9 BS  the song's bass bar
# All riffs and bass bars are written in A minor; a song is its key, tempo and choice of parts.
RACE = 0.6
v = lambda x: max(1, int(round(x * RACE)))
def ADDTRA(x): return (f'ATM_ADD_TRA({_s(x)})', [0x4B, x & 0xFF])
SLOTS = ['drums', 'ownL', 'ownB', 'bar', 'fill', 'LSEQ', 'BSEQ', 'RA', 'RB', 'BS', 'half']
SIDX = {n: i for i, n in enumerate(SLOTS)}
LIB, LIBORDER = {}, []
def lib(name, cmds): LIB[name] = cmds; LIBORDER.append(name)
# the kit (DASH23's, at 60 %), its bars flat (fewer tracks: every track costs 2 bytes in every header)
dr_a = [VOL(v(14)), SLV(-7), DELAY(4), VOL(v(10)), DELAY(4), VOL(v(14)), DELAY(4), VOL(v(26)), SLV(-3), DELAY(4)]
dr_b = [VOL(v(44)), SLV(-5), DELAY(8), VOL(v(14)), SLV(-7), DELAY(8)]
roll = [SLV(-9)] + sum(([VOL(v(x)), DELAY(4)] for x in (22, 32, 42, 52)), [])
lib('kit', [REPEAT(2, 'bar'), GOTO('fill'), REPEAT(2, 'bar'), GOTO('fill'), GOTO('drums')])
lib('khb', check_bar(dr_a + dr_b, 32) + [RET()])                # (DASH47) half a bar, called by the bar and the fill
lib('kbar', [GOTO('half'), GOTO('half'), RET()])
lib('kfill', [GOTO('half')] + check_bar(dr_a + roll, 32) + [RET()])
# (DASH47) two more drum bars, each song picks one (slot 3); the fill bar stays the same for all
H, S2 = lambda x, d: [VOL(v(x)), DELAY(d)], lambda x, d: [VOL(v(x)), SLV(-5), DELAY(d)]
hat8 = [SLV(-7)] + H(14, 8)
lib('khalf', check_bar(hat8 + H(10, 8) + H(14, 8) + H(10, 8) + S2(44, 16) + [SLV(-7)] + H(14, 8) + [SLV(-3)] + H(26, 8)) + [RET()])   # half time: the snare on 3
lib('kbreak', check_bar([SLV(-3)] + H(26, 8) + [SLV(-7)] + H(14, 8) + S2(44, 12) + H(18, 4) + [SLV(-7)] + H(14, 4) + S2(40, 8)
                        + [SLV(-7)] + H(14, 4) + S2(44, 8) + [SLV(-7)] + H(14, 4) + H(20, 4)) + [RET()])   # a break beat
# chord progressions (semitones from the key, per bar) and riff orders
PROG = {'i-VI-VII-V': [0, 0, -4, -2, 0, 0, -4, -5],      # Am Am F G Am Am F E
        'i-VI-iv-V':  [0, 0, -4, -4, -7, -7, -5, -5],    # Am Am F F Dm Dm E E
        'i-VII-VI-VII': [0, 0, -2, -2, -4, -4, -2, -2],  # Am Am G G F F G G (DASH47)
        'i-bII':      [0, 1, 0, 1, 0, 1, -2, -5]}        # Am Bb Am Bb Am Bb G E, dark (DASH47)
def sequence(slot, prog, order, vol):
    cmds, cur, k = [VOL(vol)], 0, 0
    while k < 8:
        n = 1
        while k + n < 8 and prog[k + n] == prog[k] and order[k + n] == order[k]: n += 1
        if prog[k] != cur: cmds.append(ADDTRA(prog[k] - cur)); cur = prog[k]
        cmds.append(REPEAT(n - 1, order[k]) if n > 1 else GOTO(order[k]))
        k += n
    if cur: cmds.append(ADDTRA(-cur))
    return cmds + [GOTO(slot)]
A, B = 'RA', 'RB'
lib('lseq1', sequence('LSEQ', PROG['i-VI-VII-V'], [A, B, A, A, A, B, A, B], v(36)))
lib('lseq2', sequence('LSEQ', PROG['i-VI-VII-V'], [A, A, A, B, A, A, A, B], v(34)))
lib('lseq3', sequence('LSEQ', PROG['i-VI-iv-V'], [A, B, A, B, A, B, A, B], v(32)))
lib('bseq1', sequence('BSEQ', PROG['i-VI-VII-V'], ['BS'] * 8, v(48)))
lib('bseq2', sequence('BSEQ', PROG['i-VI-iv-V'], ['BS'] * 8, v(48)))
lib('lseq4', sequence('LSEQ', PROG['i-VII-VI-VII'], [A, B, A, B, A, B, A, A], v(34)))
lib('bseq4', sequence('BSEQ', PROG['i-VII-VI-VII'], ['BS'] * 8, v(48)))
# riffs (one bar each, A minor; the old songs' riffs moved to A)
RIFF = {'drive': 'A3:8 E4:8 A4:8 E4:8 G4:8 E4:8 D4:8 E4:8',
        'answer': 'C4:16 -:8 E4:8 A4:16 G4:8 E4:8',
        'snake': 'A3:4 C4:4 D4:4 D#4:4 E4:8 -:8 A4:8 G4:8 E4:8 C4:8',
        'unsnake': 'E4:4 D#4:4 D4:4 C4:4 A3:16 -:8 C4:8 D4:8 E4:8',
        'call': 'A3:8 C4:8 E4:8 -:8 D4:8 C4:8 B3:8 -:8',
        'wave': 'E4:8 C4:8 A3:8 C4:8 E4:8 F4:8 E4:8 C4:8',
        'hold': 'A3:24 B3:8 C4:16 B3:16',
        'pulse': 'A3:4 -:4 A3:4 -:4 C4:4 -:4 E4:8 D4:4 -:4 C4:4 -:4 B3:8 C4:8',
        'arp': 'A3:4 C4:4 E4:4 A4:4 C4:4 E4:4 A4:4 E4:4 C4:8 E4:8 A4:16',
        'stab': 'A4:4 -:12 A4:4 -:12 G4:4 -:4 E4:8 -:8 C4:8',
        'climb': 'A3:8 B3:8 C4:8 D4:8 E4:16 G4:8 E4:8'}
BASS = {'run': 'A2:4 A3:4 A2:4 A3:4 A2:4 A3:4 A2:4 A3:4 A2:4 A3:4 A2:4 A3:4 E3:4 A3:4 G3:4 E3:4',
        'snake': 'A2:8 A3:8 -:8 A2:8 C3:8 A3:8 D3:8 D#3:8',
        'sync': 'A2:12 A2:4 E3:8 A2:8 -:8 A2:8 G3:8 E3:8',
        'walk': 'A2:8 C3:8 D3:8 E3:8 G3:8 E3:8 D3:8 C3:8',
        'gallop': 'A2:4 A2:4 A3:8 A2:4 A2:4 A3:8 A2:4 A2:4 G3:8 A2:4 A2:4 E3:8',
        'pulse': 'A2:8 A2:8 A2:8 A2:8 A2:8 A2:8 C3:8 E3:8'}
for n, r in RIFF.items(): lib('r_' + n, check_bar(seq(r)) + [RET()])
for n, r in BASS.items(): lib('b_' + n, check_bar(seq(r)) + [RET()])

class Race:
    # key: the lead's SET_TRA; bkey: the bass's (its own octave)
    def __init__(self, var, title, tempo, desc, lseq, bseq, ra, rb, bs, key, bkey, kbar='kbar'):
        self.var, self.title, self.tempo, self.desc = var, title, tempo, desc
        self.map = {'drums': 'kit', 'bar': kbar, 'fill': 'kfill', 'LSEQ': lseq, 'BSEQ': bseq,
                    'RA': 'r_' + ra, 'RB': 'r_' + rb, 'BS': 'b_' + bs, 'half': 'khb', 'ownL': var + '.L', 'ownB': var + '.B'}
        self.own = {var + '.L': [SETTRA(key), GOTO('LSEQ')], var + '.B': [SETTRA(bkey), GOTO('BSEQ')]}
        self.entry = ['drums', 'ownL', 'ownB', 'drums']
RACES = [   # (DASH47: every song its own beat, chords, riffs and bass, not only its key and tempo)
    Race('songInfinity', 'INFINITY', 38, 'A minor, steady drive (the title song)', 'lseq1', 'bseq1', 'drive', 'answer', 'run', 0, 0),
    Race('songSidewinder', 'VIPER', 42, 'E minor, a snaking riff on a break beat, rising chords', 'lseq4', 'bseq4', 'snake', 'unsnake', 'snake', -5, 7, 'kbreak'),
    Race('songSwitchback', 'ZIGZAG', 40, 'G minor, arpeggios over a walking bass', 'lseq3', 'bseq2', 'arp', 'answer', 'walk', -2, -2),
    Race('songRazorback', 'RAZORBACK', 46, 'F# minor, stabs over a galloping bass, half time', 'lseq2', 'bseq1', 'stab', 'arp', 'gallop', -3, -3, 'khalf'),
    Race('songHyperloop', 'HYPERLOOP', 48, 'C minor, the fastest one, galloping on a break beat', 'lseq3', 'bseq2', 'drive', 'unsnake', 'gallop', -9, 3, 'kbreak'),
    Race('songSummit', 'SUMMIT', 36, 'D minor, a climbing riff on rising chords, half time', 'lseq4', 'bseq4', 'climb', 'hold', 'sync', -7, 5, 'khalf'),
    Race('songPulse', 'PULSE', 40, 'B minor, stabs held long over the snake bass', 'lseq1', 'bseq1', 'stab', 'hold', 'snake', 2, 2),
    Race('songSlingshot', 'SLINGSHOT', 44, 'E minor, arpeggios that climb, walking bass, half time', 'lseq4', 'bseq4', 'arp', 'climb', 'walk', -5, 7, 'khalf')]

# a silent song (DASH35: MUSIC OFF with SFX ON): one track that rests and loops, for every channel
SIL = Song('songSilent', 'SILENT', 40, 'no music: only the synth running for the sound effects')
SIL.track('quiet', [DELAY(64), GOTO('quiet')])
SIL.entry = ['quiet', 'quiet', 'quiet', 'quiet']

def enc(cmds, idx):
    b = []
    for c in cmds:
        if c[0] == 'GOTO': b += [0xFC, idx[c[1]]]
        elif c[0] == 'REPEAT': b += [0xFD, c[1], idx[c[2]]]
        else: b += c[1]
    return b
def build_bank():
    HDR = 1 + 2 * len(SLOTS) + 4
    hp = [i * HDR for i in range(len(RACES))]
    sil_hp = len(RACES) * HDR
    p = sil_hp + 1 + 2 + 4
    pos, body = {}, []
    sil_body = enc(SIL.TR['quiet'], {'quiet': 0})
    pos['quiet'] = p; body.append(('silent', 'quiet', sil_body)); p += len(sil_body)
    used = {s.map[n] for s in RACES for n in SLOTS}
    for n in LIBORDER:
        if n not in used: continue
        b = enc(LIB[n], SIDX); pos[n] = p; body.append(('lib', n, b)); p += len(b)
    for s in RACES:
        for n, c in s.own.items():
            b = enc(c, SIDX); pos[n] = p; body.append((s.var, n, b)); p += len(b)
    bank = []
    for s, h0 in zip(RACES, hp):
        base = h0 + HDR
        h = [len(SLOTS)]
        for n in SLOTS:
            o = pos[s.map[n]] - base; assert 0 <= o < 65536; h += [o & 0xFF, o >> 8]
        h += [SIDX[e] for e in s.entry]
        s.hdr, s.hp = h, h0
        bank += h
    o = pos['quiet'] - (sil_hp + 7)
    SIL.hdr, SIL.hp = [1, o & 0xFF, o >> 8, 0, 0, 0, 0], sil_hp
    bank += SIL.hdr
    for owner, n, b in body: bank += b
    return bank, body

def check_song(s, bank):
    song = bank[s.hp:]; ok = True
    ev, restarts, stops, maxstack, tempo = simulate(song, L * 3 + 40)
    tl = [list(t) for t in atmsim.TIMELINE]
    if restarts: print(' FAIL restart'); ok = False
    if stops: print(' FAIL stop', stops[:3]); ok = False
    nz = lambda r: [(v, f if v else 0) for v, f in r]
    for t in range(L, 3 * L):
        if nz(tl[t]) != nz(tl[t - L]): print(f' FAIL tick {t} != {t - L}'); ok = False; break
    if maxstack > 2: print(' FAIL depth', maxstack); ok = False
    for e in ev:
        if e[2] == 'note' and e[3] and not (1 <= e[3] <= 36): print(' FAIL note out of C2..B4', e[:4], s.var); ok = False; break
    used = sorted({e[3] for e in ev if e[2] == 'note' and e[3]}) or [0]
    s.depth = maxstack
    print(f'{s.var:15s} tempo {s.tempo}  depth {maxstack}  {note_name(used[0]) if used[0] else "-"}..{note_name(used[-1]) if used[-1] else "-"}  {"OK" if ok else "PROBLEMS"}')
    return ok

def cmdtext(cmds):
    line = []
    for c in cmds:
        if c[0] == 'GOTO': line.append(f'ATM_GOTO({SIDX.get(c[1], 0)})')
        elif c[0] == 'REPEAT': line.append(f'ATM_REPEAT({c[1]}, {SIDX[c[2]]})')
        else: line.append(c[0])
    return ['  ' + ', '.join(line[k:k + 8]) + ',' for k in range(0, len(line), 8)]

if __name__ == '__main__':
    BANK, BODY = build_bank()
    ok = all([check_song(s, BANK) for s in RACES + [SIL]])
    libb = sum(len(b) for o, n, b in BODY if o == 'lib')
    print(f'the bank: {len(BANK)} bytes (headers {len(RACES) * len(RACES[0].hdr) + 7}, shared parts {libb}, own {len(BANK) - libb - len(RACES) * len(RACES[0].hdr) - 10})')
    if not ok: print('PROBLEMS: music.h not written'); sys.exit(1)
    o = ['#ifndef MUSIC_H', '#define MUSIC_H', '',
         '// DASH 45 songs - generated by tools/gen_songs.py - do not edit (change the generator and run it again).',
         '// DASH38: one bank of shared parts. Every race song\'s header has the same 10 track numbers (slots); each header',
         '// points them at that song\'s choice of parts, so a shared sequence that calls slot 7 plays this song\'s riff A.',
         '// Slots: 0 drums, 1 the song\'s lead start (its key), 2 its bass start, 3 drum bar, 4 drum fill, 5 lead sequence,',
         '// 6 bass sequence, 7 riff A, 8 riff B, 9 bass bar. A header\'s addresses count from the end of that header.',
         '// 8 bars x 64 ticks, self-looping; no SET_TEMPO in the songs: songCia[] = 15625 / tempo (set by the sketch).',
         '// CH0 runs the drums muted (the sketch owns CH0: the engine and the effects), CH1 lead, CH2 bass, CH3 drums.', '',
         '#include <ATMcmds.h>', '', f'const uint8_t PROGMEM songBank[{len(BANK)}] = {{']
    for s in RACES:
        o.append(f'  // ---- {s.var} ({s.title}): {s.desc}; tempo {s.tempo}; ' + ', '.join(f'{n} {s.map[n]}' for n in SLOTS[3:]))
        o.append(f'  0x{s.hdr[0]:02X},  ' + ', '.join(f'0x{x:02X}' for x in s.hdr[1:-4]) + ',')
        o.append('  ' + ', '.join(f'0x{x:02X}' for x in s.hdr[-4:]) + ',   // CH0 .. CH3 entry tracks')
    o.append('  // ---- songSilent: ' + SIL.desc)
    o.append('  ' + ', '.join(f'0x{x:02X}' for x in SIL.hdr) + ',')
    for owner, n, b in BODY:
        cmds = SIL.TR['quiet'] if owner == 'silent' else LIB[n] if owner == 'lib' else next(s for s in RACES if s.var == owner).own[n]
        o.append(f'  // {n} [{len(b)}b]')
        o += cmdtext(cmds) if owner != 'silent' else ['  ATM_DELAY(64), ATM_GOTO(0),']
    o.append('};')
    o.append('')
    o.append('// one song per track (in the order of tracks.h; the title screen plays the first), then the silent one')
    o.append('static const uint8_t * const songList[] PROGMEM = { ' + ', '.join(f'songBank + {s.hp}' for s in RACES + [SIL]) + ' };')
    o.append('static const uint16_t PROGMEM songCia[] = { ' + ', '.join(str(15625 // s.tempo) for s in RACES + [SIL]) + ' };   // 15625 / tempo')
    o += ['', '#endif', '']
    # the compiled bytes must be the generator's: assemble the C text back with the ATMcmds macros
    here = os.path.dirname(os.path.abspath(__file__))
    open(os.path.join(here, '..', 'music.h'), 'w').write('\n'.join(o))
    print('wrote music.h')
