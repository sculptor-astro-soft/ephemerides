"""VSOP87A (heliocentric rectangular, ecliptic and equinox J2000) read as data from vsop87-multilang's Python file."""
import math, re
LINE = re.compile(r'^\s*(\w+)_([xyz])_(\d)\+=\s*([-\d.eE]+)\s*\*\s*math\.cos\(\s*([-\d.eE]+)\s*\+\s*([-\d.eE]+)\s*\*t\)')

def load(path):
    terms = {}
    for l in open(path):
        m = LINE.match(l)
        if not m: continue
        body, c, k, a, b, f = m.group(1), m.group(2), int(m.group(3)), float(m.group(4)), float(m.group(5)), float(m.group(6))
        terms.setdefault((body, c), {}).setdefault(k, []).append((a, b, f))
    return terms

def xyz(terms, body, t):
    out = []
    for c in 'xyz':
        s = 0.0
        for k, lst in terms[(body, c)].items():
            s += sum(a * math.cos(b + f * t) for a, b, f in lst) * t ** k
        out.append(s)
    return out

def trim(terms, th, tmax=0.1):
    return {key: {k: [x for x in lst if abs(x[0]) * tmax ** k >= th] for k, lst in d.items()} for key, d in terms.items()}
