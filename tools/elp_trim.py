"""Truncates ELP/MPP02 (DE405 fit) for 1900-2100 and writes the asset app/src/main/assets/moon/elpmpp02.txt.
    python -I tools/elp_trim.py <folder with Liu's 14 data files> <out file> [angle threshold in arcsec] [distance threshold in km]"""
import math, random, sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import elp
d, out = sys.argv[1], sys.argv[2]
ath = float(sys.argv[3]) if len(sys.argv) > 3 else 0.005
rth = float(sys.argv[4]) if len(sys.argv) > 4 else 0.05
TMAX = 1.0   # |T| ≤ 1: 1900–2100
full = elp.load(d, 1)
asec = ath * elp.SEC
pw = {'longT0': 0, 'longT1': 1, 'longT2': 2, 'longT3': 3, 'latT0': 0, 'latT1': 1, 'latT2': 2, 'distT0': 0, 'distT1': 1, 'distT2': 2, 'distT3': 3}
tr = {'p': full['p']}
for k in ['main_long', 'main_lat', 'main_dist']:
    th = rth if k == 'main_dist' else asec
    tr[k] = [t for t in full[k] if abs(t[1]) >= th]
for k, n in pw.items():
    th = rth if k.startswith('dist') else asec
    tr[k] = [t for t in full[k] if abs(t[1]) * TMAX ** n >= th]
N = sum(len(tr[k]) for k in tr if k != 'p'); NF = sum(len(full[k]) for k in full if k != 'p')
print("terms", N, "of", NF)
random.seed(1)
worst = [0, 0, 0]; sq = [0, 0, 0]; M = 150
for _ in range(M):
    T = random.uniform(-0.2, 1.0)
    a = elp.xyz(T, full); b = elp.xyz(T, tr)
    ra = math.sqrt(sum(x * x for x in a)); rb = math.sqrt(sum(x * x for x in b))
    lon = lambda v: math.atan2(v[1], v[0]); lat = lambda v, r: math.asin(v[2] / r)
    dl = (lon(a) - lon(b)) / elp.SEC * math.cos(lat(a, ra)); db = (lat(a, ra) - lat(b, rb)) / elp.SEC; dr = ra - rb
    for i, v in enumerate((dl, db, dr)):
        worst[i] = max(worst[i], abs(v)); sq[i] += v * v
print("max dlon\" %.4f dlat\" %.4f dr km %.3f" % tuple(worst), " rms %.4f %.4f %.3f" % tuple(math.sqrt(s / M) for s in sq))
with open(out, 'w') as f:
    f.write("# ELP/MPP02 (Chapront & Francou 2003), parameters fitted to DE405/DE406, truncated for 1900-2100 by tools/elp_trim.py\n")
    f.write("# angle threshold %g arcsec, distance threshold %g km; %d of %d terms; vs the full series: max %.3f\" lon, %.3f\" lat, %.2f km\n" % (ath, rth, N, NF, worst[0], worst[1], worst[2]))
    f.write("# main series: 'M <series> i_D i_F i_l i_l' A' (rad or km, A already combined with the B corrections)\n")
    f.write("# perturbations: 'P <series> 13 multipliers (D F l l' Me Ve EM Ma Ju Sa Ur Ne zeta) A phase'\n")
    for k in ['main_long', 'main_lat', 'main_dist']:
        for i, A in tr[k]:
            f.write("M %s %s %r\n" % (k[5:], " ".join(map(str, i)), A))
    for k in pw:
        for i, A, ph in tr[k]:
            f.write("P %s %s %r %r\n" % (k, " ".join(map(str, i)), A, ph))
print("written", out, os.path.getsize(out))
