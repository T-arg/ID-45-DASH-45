#!/usr/bin/env python3
# builds index.html from template.html: logo from ../track-editor/index.html, default pods from ../DASH_AB
import re, json, os
here = os.path.dirname(os.path.abspath(__file__))
root = os.path.join(here, '..')
t = open(os.path.join(here, 'template.html'), encoding='utf-8').read()
te = open(os.path.join(root, 'track-editor', 'index.html'), encoding='utf-8').read()
logo = re.search(r'data:image/gif;base64,[A-Za-z0-9+/=]+', te).group(0)
mh = open(os.path.join(root, 'DASH_AB', 'models.h')).read()
rh = open(os.path.join(root, 'DASH_AB', 'race.h')).read()
def lst(s): return [int(x) for x in s.split(',') if x.strip()]
vs = {int(a): lst(b) for a, b in re.findall(r'mdl(\d+)_v\[\]\s*=\s*\{([^}]*)\}', mh)}
fs = {int(a): lst(b) for a, b in re.findall(r'mdl(\d+)_f\[\]\s*=\s*\{([^}]*)\}', mh)}
stats = [lst(g) for g in re.findall(r'\{([^}]*)\}', re.search(r'podStat\[POD_COUNT\]\s*=\s*\{(.*?)\};', rh, re.S).group(1))]
strs = dict(re.findall(r'const char (\w+)\[\]\s*PROGMEM\s*=\s*"([^"]+)"', rh))
ids = [x.strip() for x in re.search(r'podName\[POD_COUNT\]\s*=\s*\{([^}]*)\}', rh).group(1).split(',')]
pods = []
for i in sorted(vs):
    a = vs[i]
    if 'MDL_OX' not in mh: a = [c + o for c, o in zip(a, [55, 20, 56] * 99)]   # old signed file: shift to the unsigned format
    V = [a[k:k+3] for k in range(0, len(a), 3)]
    f = fs[i]
    def walk(extra):
        out = []; p = 0
        while p < len(f):
            n = f[p] & 15
            if n < 3: return None
            L = f[p+1:p+1+n]
            if len(L) < n or any(x >= len(V) for x in L): return None
            out.append({'v': L, 'ds': (f[p] >> 4) & 1}); p += n + 1 + extra
        return out if p == len(f) else None
    F = (walk(0) if ('MDL_OX' in mh and 'MDL_NBIAS' not in mh) else (walk(3) or walk(0)))
    s = stats[i]
    pods.append({'name': strs[ids[i]], 'stats': dict(vmax=s[0], acc=s[1], hdl=s[2], arm=s[3]), 'V': V, 'F': F})
data = 'var DEFAULT_PROJECT=' + json.dumps({'pods': pods, 'cur': 0}, separators=(',', ':')) + ';'
open(os.path.join(here, 'index.html'), 'w', encoding='utf-8').write(t.replace('{{LOGO}}', logo).replace('{{DATA}}', data))
print('ok', len(pods), 'pods')
