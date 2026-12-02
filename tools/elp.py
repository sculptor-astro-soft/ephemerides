"""ELP/MPP02 (Chapront & Francou 2003) in plain Python, after Yuk Tung Liu's C++ version. Data files are read as data."""
import math, os
PI = math.pi
SEC = PI / 648000.0
DEG = PI / 180.0

def mod2pi(x): return x - 2 * PI * math.floor((x + PI) / (2 * PI))

def params(corr):
    if corr == 0:
        p = dict(Dw1_0=-0.10525, Dw2_0=0.16826, Dw3_0=-0.10760, Deart_0=-0.04012, Dperi=-0.04854, Dw1_1=-0.32311, Dgam=0.00069,
                 De=0.00005, Deart_1=0.01442, Dep=0.00226, Dw2_1=0.08017, Dw3_1=-0.04317, Dw1_2=-0.03794, Dw1_3=0.0, Dw1_4=0.0,
                 Dw2_2=0.0, Dw2_3=0.0, Dw3_2=0.0, Dw3_3=0.0)
    else:
        p = dict(Dw1_0=-0.07008, Dw2_0=0.20794, Dw3_0=-0.07215, Deart_0=-0.00033, Dperi=-0.00749, Dw1_1=-0.35106, Dgam=0.00085,
                 De=-0.00006, Deart_1=0.00732, Dep=0.00224, Dw2_1=0.08017, Dw3_1=-0.04317, Dw1_2=-0.03743, Dw1_3=-0.00018865,
                 Dw1_4=-0.00001024, Dw2_2=0.00470602, Dw2_3=-0.00025213, Dw3_2=-0.00261070, Dw3_3=-0.00010712)
    am = 0.074801329; alpha = 0.002571881; dtsm = 2 * alpha / (3 * am); xa = 2 * alpha / 3
    bp = [[0.311079095, -0.103837907], [-0.004482398, 0.000668287], [-0.001102485, -0.001298072],
          [0.001056062, -0.000178028], [0.000050928, -0.000037342]]
    w11 = (1732559343.73604 + p['Dw1_1']) * SEC
    w21 = (14643420.3171 + p['Dw2_1']) * SEC
    w31 = (-6967919.5383 + p['Dw3_1']) * SEC
    x2 = w21 / w11; x3 = w31 / w11
    y2 = am * bp[0][0] + xa * bp[4][0]; y3 = am * bp[0][1] + xa * bp[4][1]
    d21 = x2 - y2; d22 = w11 * bp[1][0]; d23 = w11 * bp[2][0]; d24 = w11 * bp[3][0]; d25 = y2 / am
    d31 = x3 - y3; d32 = w11 * bp[1][1]; d33 = w11 * bp[2][1]; d34 = w11 * bp[3][1]; d35 = y3 / am
    p['Cw2_1'] = d21 * p['Dw1_1'] + d25 * p['Deart_1'] + d22 * p['Dgam'] + d23 * p['De'] + d24 * p['Dep']
    p['Cw3_1'] = d31 * p['Dw1_1'] + d35 * p['Deart_1'] + d32 * p['Dgam'] + d33 * p['De'] + d34 * p['Dep']
    delnu_nu = (0.55604 + p['Dw1_1']) * SEC / w11
    dele = (0.01789 + p['De']) * SEC
    delg = (-0.08066 + p['Dgam']) * SEC
    delnp_nu = (-0.06424 + p['Deart_1']) * SEC / w11
    delep = (-0.12879 + p['Dep']) * SEC
    f = dict(fB1=-am * delnu_nu + delnp_nu, fB2=delg, fB3=dele, fB4=delep, fB5=-xa * delnu_nu + dtsm * delnp_nu, fA=1 - 2.0 / 3.0 * delnu_nu)
    return p, f

def read_main(path, fA, f):
    lines = open(path).read().split('\n')
    n = int(lines[0]); out = []
    for l in lines[1:n + 1]:
        v = l.split()
        i = list(map(int, v[:4])); A, B1, B2, B3, B4, B5, B6 = map(float, v[4:11])
        out.append((i, fA * A + f['fB1'] * B1 + f['fB2'] * B2 + f['fB3'] * B3 + f['fB4'] * B4 + f['fB5'] * B5))
    return out

def read_pert(path):
    lines = open(path).read().split('\n')
    n = int(lines[0]); out = []
    for l in lines[1:n + 1]:
        v = l.split()
        out.append((list(map(int, v[:13])), float(v[13]), float(v[14])))
    return out

def load(d, corr):
    p, f = params(corr)
    c = {'p': p,
         'main_long': read_main(os.path.join(d, 'elp_main.long'), 1.0, f),
         'main_lat': read_main(os.path.join(d, 'elp_main.lat'), 1.0, f),
         'main_dist': read_main(os.path.join(d, 'elp_main.dist'), f['fA'], f)}
    for s in ['longT0', 'longT1', 'longT2', 'longT3', 'latT0', 'latT1', 'latT2', 'distT0', 'distT1', 'distT2', 'distT3']:
        c[s] = read_pert(os.path.join(d, 'elp_pert.' + s))
    return c

def args(T, p):
    T2 = T * T; T3 = T * T2; T4 = T2 * T2
    w10 = (-142.0 + 18.0 / 60.0 + (59.95571 + p['Dw1_0']) / 3600.0) * DEG
    w11 = mod2pi((1732559343.73604 + p['Dw1_1']) * T * SEC)
    w12 = mod2pi((-6.8084 + p['Dw1_2']) * T2 * SEC)
    w13 = mod2pi((0.006604 + p['Dw1_3']) * T3 * SEC)
    w14 = mod2pi((-3.169e-5 + p['Dw1_4']) * T4 * SEC)
    w20 = (83.0 + 21.0 / 60.0 + (11.67475 + p['Dw2_0']) / 3600.0) * DEG
    w21 = mod2pi((14643420.3171 + p['Dw2_1'] + p['Cw2_1']) * T * SEC)
    w22 = mod2pi((-38.2631 + p['Dw2_2']) * T2 * SEC)
    w23 = mod2pi((-0.045047 + p['Dw2_3']) * T3 * SEC)
    w24 = mod2pi(0.00021301 * T4 * SEC)
    w30 = (125.0 + 2.0 / 60.0 + (40.39816 + p['Dw3_0']) / 3600.0) * DEG
    w31 = mod2pi((-6967919.5383 + p['Dw3_1'] + p['Cw3_1']) * T * SEC)
    w32 = mod2pi((6.359 + p['Dw3_2']) * T2 * SEC)
    w33 = mod2pi((0.007625 + p['Dw3_3']) * T3 * SEC)
    w34 = mod2pi(-3.586e-5 * T4 * SEC)
    Ea0 = (100.0 + 27.0 / 60.0 + (59.13885 + p['Deart_0']) / 3600.0) * DEG
    Ea1 = mod2pi((129597742.293 + p['Deart_1']) * T * SEC)
    Ea2 = mod2pi(-0.0202 * T2 * SEC); Ea3 = mod2pi(9e-6 * T3 * SEC); Ea4 = mod2pi(1.5e-7 * T4 * SEC)
    p0 = (102.0 + 56.0 / 60.0 + (14.45766 + p['Dperi']) / 3600.0) * DEG
    p1 = mod2pi(1161.24342 * T * SEC); p2 = mod2pi(0.529265 * T2 * SEC); p3 = mod2pi(-1.1814e-4 * T3 * SEC); p4 = mod2pi(1.1379e-5 * T4 * SEC)
    Me = (-108.0 + 15.0 / 60.0 + 3.216919 / 3600.0) * DEG + mod2pi(538101628.66888 * T * SEC)
    Ve = (-179.0 + 58.0 / 60.0 + 44.758419 / 3600.0) * DEG + mod2pi(210664136.45777 * T * SEC)
    EM = (100.0 + 27.0 / 60.0 + 59.13885 / 3600.0) * DEG + mod2pi(129597742.293 * T * SEC)
    Ma = (-5.0 + 26.0 / 60.0 + 3.642778 / 3600.0) * DEG + mod2pi(68905077.65936 * T * SEC)
    Ju = (34.0 + 21.0 / 60.0 + 5.379392 / 3600.0) * DEG + mod2pi(10925660.57335 * T * SEC)
    Sa = (50.0 + 4.0 / 60.0 + 38.902495 / 3600.0) * DEG + mod2pi(4399609.33632 * T * SEC)
    Ur = (-46.0 + 3.0 / 60.0 + 4.354234 / 3600.0) * DEG + mod2pi(1542482.57845 * T * SEC)
    Ne = (-56.0 + 20.0 / 60.0 + 56.808371 / 3600.0) * DEG + mod2pi(786547.897 * T * SEC)
    W1 = w10 + w11 + w12 + w13 + w14; W2 = w20 + w21 + w22 + w23 + w24; W3 = w30 + w31 + w32 + w33 + w34
    Ea = Ea0 + Ea1 + Ea2 + Ea3 + Ea4; pomp = p0 + p1 + p2 + p3 + p4
    return dict(W1=mod2pi(W1), D=mod2pi(W1 - Ea + PI), F=mod2pi(W1 - W3), L=mod2pi(W1 - W2), Lp=mod2pi(Ea - pomp),
                zeta=mod2pi(W1 + 0.02438029560881907 * T), Me=mod2pi(Me), Ve=mod2pi(Ve), EM=mod2pi(EM), Ma=mod2pi(Ma),
                Ju=mod2pi(Ju), Sa=mod2pi(Sa), Ur=mod2pi(Ur), Ne=mod2pi(Ne))

ORDER = ['D', 'F', 'L', 'Lp', 'Me', 'Ve', 'EM', 'Ma', 'Ju', 'Sa', 'Ur', 'Ne', 'zeta']

def main_sum(terms, a, cosine):
    s = 0.0
    for i, A in terms:
        ph = i[0] * a['D'] + i[1] * a['F'] + i[2] * a['L'] + i[3] * a['Lp']
        s += A * (math.cos(ph) if cosine else math.sin(ph))
    return s

def pert_sum(terms, a):
    s = 0.0
    v = [a[k] for k in ORDER]
    for i, A, ph in terms:
        s += A * math.sin(ph + sum(i[k] * v[k] for k in range(13)))
    return s

def xyz(T, c):
    a = args(T, c['p'])
    T2 = T * T; T3 = T2 * T; T4 = T2 * T2; T5 = T2 * T3
    long = a['W1'] + main_sum(c['main_long'], a, False) + pert_sum(c['longT0'], a) + mod2pi(pert_sum(c['longT1'], a) * T) + \
        mod2pi(pert_sum(c['longT2'], a) * T2) + mod2pi(pert_sum(c['longT3'], a) * T3)
    lat = main_sum(c['main_lat'], a, False) + pert_sum(c['latT0'], a) + mod2pi(pert_sum(c['latT1'], a) * T) + mod2pi(pert_sum(c['latT2'], a) * T2)
    ra0 = 384747.961370173 / 384747.980674318
    r = ra0 * (main_sum(c['main_dist'], a, True) + pert_sum(c['distT0'], a) + pert_sum(c['distT1'], a) * T +
               pert_sum(c['distT2'], a) * T2 + pert_sum(c['distT3'], a) * T3)
    x0 = r * math.cos(long) * math.cos(lat); y0 = r * math.sin(long) * math.cos(lat); z0 = r * math.sin(lat)
    P = 0.10180391e-4 * T + 0.47020439e-6 * T2 - 0.5417367e-9 * T3 - 0.2507948e-11 * T4 + 0.463486e-14 * T5
    Q = -0.113469002e-3 * T + 0.12372674e-6 * T2 + 0.12654170e-8 * T3 - 0.1371808e-11 * T4 - 0.320334e-14 * T5
    sq = math.sqrt(1 - P * P - Q * Q)
    X = (1 - 2 * P * P) * x0 + 2 * P * Q * y0 + 2 * P * sq * z0
    Y = 2 * P * Q * x0 + (1 - 2 * Q * Q) * y0 - 2 * Q * sq * z0
    Z = -2 * P * sq * x0 + 2 * Q * sq * y0 + (1 - 2 * P * P - 2 * Q * Q) * z0
    return X, Y, Z

if __name__ == '__main__':
    import sys
    d = sys.argv[1]
    for corr, cases in [(0, [(2444269.5, -186813.01288, 349310.13512, -19003.33883), (2452270.3, 252208.00739, 294433.40162, -21940.36333)]),
                        (1, [(2521835.67, -184108.21468, 345893.25529, 30395.06868), (1496978.31, -403018.01560, -2639.93889, -28463.89733)])]:
        c = load(d, corr)
        for jd, X, Y, Z in cases:
            x = xyz((jd - 2451545.0) / 36525.0, c)
            print(corr, jd, ["%.5f" % (a - b) for a, b in zip(x, (X, Y, Z))])
