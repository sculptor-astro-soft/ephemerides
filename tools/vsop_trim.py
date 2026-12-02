"""Truncates VSOP87A for 1900-2100 (|t| <= 0.1 millennium) and writes app/src/main/assets/planets/vsop87a.txt.
    python -I tools/vsop_trim.py <vsop87a_full.py read as data> <out> [threshold AU]"""
import math, os, random, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import vsop
src, out = sys.argv[1], sys.argv[2]
th = float(sys.argv[3]) if len(sys.argv) > 3 else 2e-8
full = vsop.load(src)
bodies = ['earth', 'mercury', 'venus', 'mars', 'jupiter', 'saturn', 'uranus', 'neptune']
full = {k: v for k, v in full.items() if k[0] in bodies}
# Earth carries every geocentric position: cut it finer; the giants are far, cut them coarser
scale = {'earth': 0.25, 'mercury': 0.5, 'venus': 0.5, 'mars': 0.5, 'jupiter': 2.0, 'saturn': 4.0, 'uranus': 10.0, 'neptune': 15.0}
tr = {}
for key, d in full.items():
    tr.update(vsop.trim({key: d}, th * scale[key[0]]))
n = lambda d: sum(len(l) for v in d.values() for l in v.values())
print("terms", n(tr), "of", n(full))
random.seed(2)
worst = {}
for _ in range(60):
    t = random.uniform(-0.02, 0.1)
    ef = vsop.xyz(full, 'earth', t); et = vsop.xyz(tr, 'earth', t)
    for b in bodies[1:]:
        pf = vsop.xyz(full, b, t); pt = vsop.xyz(tr, b, t)
        gf = [p - e for p, e in zip(pf, ef)]; gt = [p - e for p, e in zip(pt, et)]
        r = math.sqrt(sum(x * x for x in gf))
        err = math.sqrt(sum((a - b2) ** 2 for a, b2 in zip(gf, gt))) / r * 206264.806
        worst[b] = max(worst.get(b, 0), err)
print("max geocentric error (\"):", {k: round(v, 3) for k, v in worst.items()})
with open(out, 'w') as f:
    f.write("# VSOP87A (Bretagnon & Francou 1988), heliocentric rectangular, ecliptic and equinox J2000 (AU), t in Julian millennia TDB\n")
    f.write("# truncated for 1900-2100 by tools/vsop_trim.py: |A| t^k >= %g AU; max geocentric error vs the full series %s\n" % (th, {k: round(v, 3) for k, v in worst.items()}))
    f.write("# '<body> <coord> <power> A B C'  ->  sum A cos(B + C t) t^power\n")
    for (b, c), d in sorted(tr.items()):
        for k, lst in sorted(d.items()):
            for a, bb, cc in lst:
                f.write("%s %s %d %r %r %r\n" % (b, c, k, a, bb, cc))
print("written", os.path.getsize(out))
