# DASH 45 tracks: the source. Run: python3 tools/pack_tracks.py  (writes tracks.h)
# A track is a few sine waves for the turn and a few for the climb; the game adds them up per node (no table).
# A wave is (amplitude, frequency, phase, modulation):
#   value at node i = amplitude * sin(2 pi (frequency * i + phase) / 65536) * (sin(2 pi modulation * i / 65536) if modulation)
#   frequency 182 is about one wave per lap (65536 / 360); the last 20 nodes of a lap blend into the start of the next.
#   turn amplitude: angle units per node (65536 = a full turn), at most 2040
#   climb amplitude: height per node in Q7 (128 = 1 unit), at most 127
#   modulation: 0 (none) to 255
# corkscrew: (first node, even; length in nodes; radius in Q7, a multiple of 4)
TRACKS = [
    ('MESA RUN',    (108, 44, 320), [(730, 469, 0, 0), (417, 1147, 10430, 0)],  [(45, 626, 20861, 0)]),
    ('NEON CANYON', (292, 44, 320), [(1043, 730, 0, 0), (522, 1773, 0, 0)],    [(64, 417, 0, 0), (26, 1356, 0, 0)]),
    ('ICE SPINE',   (282, 36, 320), [(365, 313, 0, 0), (939, 2086, 5215, 209)], [(32, 1043, 0, 0)]),
]
