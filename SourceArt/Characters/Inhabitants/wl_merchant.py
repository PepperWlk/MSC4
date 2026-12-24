from wl_people import *
import wl_people as P


def make():
    c = P.C('Merchant', macro={'gender': 1.0, 'age': .80, 'muscle': .5, 'weight': .62, 'proportions': .5, 'height': .5, 'cupsize': .5, 'firmness': .5, 'race': {'asian': .05, 'caucasian': .85, 'african': .10}},
            details={'nose-hump-incr': .55, 'nose-scale-vert-incr': .3, 'asym-nose-1-l': .5, 'asym-brown-1-r': .5, 'l-eye-bag-incr': .5, 'r-eye-bag-incr': .5},
            skin='old_caucasian_male', brows='eyebrow010', clothes=['male_casualsuit05', 'shoes03'])
    grey = (.105, .09, .078)
    c.skin('T_WL_Merchant_Skin_D', 'old_caucasian_male', eye='lightblue', haircol=(.16, .13, .11), tan=(.72, .60, .51), dirt=.75, seed=4, desat=.28)
    c.cloth('cloth_male_casualsuit05', 'T_WL_Jacket_D', 'male_casualsuit05', (.36, .295, .205), seed=3, desat=.95, dirt=.85, patches=11, regions=[(blue, (.27, .235, .20)), (red, (.40, .22, .14))])
    c.cloth('cloth_shoes03', 'T_WL_Boots_D', 'shoes03', (.13, .095, .07), seed=8, desat=.9, dirt=.8, patches=0, rough=.75)
    S, B, body = c.S, c.B, c.P['body']; add = c.add
    # --- barbe grise fournie
    def pb(p, n):
        ax = abs(p.x)
        if p.y > -.028 or p.z < 1.515 or p.z > 1.628: return 0
        if ax < .031 and 1.578 < p.z < 1.606: return 0            # bouche
        if p.z > 1.603 and ax < .036: return 1.6 if p.z < 1.621 else 0  # moustache
        lim = 1.592 + max(0, (ax - .040)) * 1.5
        return 1.0 if p.z < min(lim, 1.628) else 0
    R = []
    for q, n in K.scatter(body, pb, 11000, 2):
        m = q.z > 1.602
        d = (n * .5 + V((0, -.12, -.95))) if not m else (n * .55 + V((math.copysign(.75, q.x), 0, -.65)))
        low = max(0, min(1, (1.60 - q.z) / .07))
        R.append((q - n * .001, d, (.55 + 1.0 * low * (1.15 - min(1, abs(q.x) / .07))) * beard_edge(q, 1.592) if not m else .52))
    fuzz('WL_Beard_Merchant', grey, .7)
    add(K.strands('Beard', R, 'WL_Beard_Merchant', .044, .00048, 4, .34, .26, 3, .10, clump=.8, per=26), {'head': 1.0})
    # --- bonnet d'aviateur en cuir + lunettes de soudeur relevées
    def cap(p, n):
        if p.z > 1.722: return True
        if p.y > .045 and p.z > 1.60: return True
        return abs(p.x) > .062 and p.y > -.055 + max(0, 1.66 - p.z) * .35 and p.z > 1.575
    h = K.shell('Cap', body, cap, .0085, 'WL_Leather', .0035, 5, .0015, 30, subdiv=2); add(h, {'head': 1.0}); S.add(h)
    for a in (0, ):                                             # couture centrale
        pts = [on for on in (K.on(S, (0, .0 + .11 * math.sin(t), 1.69 + .11 * math.cos(t)), (0, math.sin(t), math.cos(t)))[0] for t in [x * .12 - .95 for x in range(24)])]
        add(K.tube('Seam', pts, .0035, 'WL_LeatherDark', 6), {'head': 1.0})
    gb = K.Band(S, (0, -.005, 1.728), (1, 0, 0), (0, 1, .16), .16, .003, 60); add(gb.ribbon('GStrap', 'WL_LeatherDark', .022, .003), {'head': 1.0})
    p, n = gb.at(270); add(K.place(c.goggles(scale=1.0), p + n * .008, n + V((0, 0, .25))), {'head': 1.0})
    # --- chèche ocre, et pan qui pend
    sc = K.scarf(S, B['neck_01'] + V((0, -.012, -.012)), .066, 'WL_ClothOchre', 3, .052, rise=.022, seed=4, thick=.017); add(sc); S.add(sc)
    # --- ceinture, sacoches, bandoulière de bouteilles
    b1 = c.belt(m='WL_LeatherDark', w=.05); b2 = c.belt(z=B['pelvis'].z + .035, m='WL_Leather', w=.035, tilt=.10, off=.010, buckle=False)
    for d, w, hh, dd, m in [(222, .085, .10, .042, 'WL_Leather'), (312, .10, .12, .05, 'WL_CanvasGreen'), (352, .07, .095, .04, 'WL_LeatherRed'), (182, .10, .13, .055, 'WL_Canvas'), (140, .08, .10, .045, 'WL_Leather')]:
        c.on_belt(b2, d, K.pouch(w, hh, dd, m), dz=-.045)
    sh = c.sash(-1, .062, 'WL_LeatherDark'); S.add(c.items[-1][0])
    for i in range(9):                                           # cartouches et fioles sur la bandoulière
        p, n = sh.at(286 + i * 6.2 if False else 238 + i * 8)
        if n.y > -.15: continue
        o = K.lathe('Shell', [(0, -.032), (.0085, -.032), (.0098, -.029), (.0085, -.026), (.0085, .018), (.0062, .026), (0, .03)], 'WL_Brass' if i % 3 else 'WL_PaintRed', 12)
        K.place(o, p + n * .014, n, up=sh.ax); add(o)
    # --- épaulière en pneu (gauche) + sangle, plaque de panneau routier (droite)
    u = B['upperarm_l']
    add(K.tire('TirePad', u + V((-.012, -.018, -.045)), (0, 1, 0), -30, 88, R=.122, w=.15, side=.035), {'clavicle_l': .45, 'upperarm_l': .55})
    c.limb_band('upperarm_l', 'lowerarm_l', .42, .03, 'WL_LeatherDark', maxr=.12)
    k = K.plate(S, 'Sign', (-.07, -.10, 1.265), (-.12, -1, .05), .17, .17, 'WL_PaintYellow', corner=.18, dent=.003, off=.010, seed=2, reach=.16); add(k, {'spine_05': .6, 'spine_04': .4})
    add(K.rivets(S, [(-.07 + x, -.1, 1.265 + z) for x in (-.068, .068) for z in (-.068, .068)], (-.12, -1, .05), .0055, off=.014), {'spine_05': .6, 'spine_04': .4})
    # --- mains bandées, genouillère, molletières
    for s in 'lr':
        c.wraps('lowerarm_' + s, 'hand_' + s, .70, 1.0, n=5, maxr=.075, w=.030); c.wraps('calf_' + s, 'foot_' + s, .55, .92, n=6, maxr=.12, w=.045, m='WL_Wraps')
    kn = K.plate(S, 'Knee', B['calf_r'] + V((0, -.06, .005)), (0, -1, 0), .125, .15, 'WL_Rust', corner=.5, dent=.004, off=.008, seed=5); add(kn, {'calf_r': .6, 'thigh_r': .4})
    # --- hotte de ferrailleur
    pack(c)
    c.finish(beard_mask(k=.9)); return c


def pack(c):
    S, B, add = c.S, c.B, c.add; w = {'spine_05': .7, 'spine_04': .3}; O = []; J = O.append
    y0 = max(S.far(V((0, 0, z)), V((0, 1, 0)), .3) or .1 for z in (1.05, 1.15, 1.25, 1.35, 1.42)) + .012
    for x in (-.155, .155): J(K.tube('Rail', K.curve([(x, y0 + .02, .98), (x, y0 + .012, 1.2), (x * .98, y0 + .012, 1.5), (x * .9, y0 + .03, 1.66)], 16), .011, 'WL_Rust', 8))
    for z in (1.0, 1.2, 1.4, 1.62): J(K.tube('Rung', [(-.155, y0 + .012, z), (0, y0 + .016, z), (.155, y0 + .012, z)], .009, 'WL_Rust', 8))
    J(K.tube('Shelf', K.curve([(-.155, y0 + .02, .985), (-.15, y0 + .20, .98), (0, y0 + .22, .98), (.15, y0 + .20, .98), (.155, y0 + .02, .985)], 18), .010, 'WL_Rust', 8))
    # gros sac de toile
    s = K.box('Sack', .29, .19, .42, 'WL_Canvas', sub=9)
    for v in s.data.vertices:
        x, y, z = v.co.x / .145, v.co.y / .095, v.co.z / .21
        r = (abs(x) ** 4 + abs(z) ** 5) ** .25; k = 1 / max(1, (abs(x) ** 5 + abs(y) ** 5 + abs(z) ** 7) ** .2) * (1 + .06 * noise.noise(v.co * 11))
        v.co = V((v.co.x * k, v.co.y * k * (1.15 - .15 * z), v.co.z * k)) + V((0, 0, 0)) + noise.noise_vector(v.co * 26) * .006
    K.apply_mods(s) if s.modifiers else None
    s.data.transform(Matrix.Translation((0, y0 + .125, 1.205))); K.box_uv(s, .35); J(s)
    for z in (1.12, 1.30):                                       # sangles autour du sac
        J(K.tube('PStr', [(x, y, z + .004 * math.sin(i)) for i, (x, y) in enumerate([(-.15, y0 + .02), (-.152, y0 + .12), (-.13, y0 + .225), (0, y0 + .238), (.13, y0 + .225), (.152, y0 + .12), (.15, y0 + .02)])], .008, 'WL_LeatherDark', 6))
    # couchage roulé
    for i, (x, r, m, z, y) in enumerate([(.40, .072, 'WL_ClothRust', 1.505, .10), (.36, .050, 'WL_CanvasGreen', 1.60, .075)]):
        o = K.lathe('Roll', [(0, -x / 2 + .012), (r * .55, -x / 2 + .004), (r * .6, -x / 2 + .012), (r * .92, -x / 2)] + [(r * (1 + .03 * math.sin(k * 2.1)), -x / 2 + .02 + k * (x - .04) / 12) for k in range(13)] + [(r * .92, x / 2), (r * .6, x / 2 - .012), (r * .55, x / 2 - .004), (0, x / 2 - .012)], m, 22, 'X', .006)
        o.data.transform(Matrix.Translation((0, y0 + y, z))); J(o)
        for q in (-.11, .11): J(K.tube('RStr', [(q, y0 + y + (r + .004) * math.cos(a), z + (r + .004) * math.sin(a)) for a in [k * math.pi / 9 for k in range(18)]], .005, 'WL_LeatherDark', 6, True))
    # marmite, poêle, jerrican, lampe, câble, tuyaux, pancarte
    pot = K.lathe('Pot', [(0, -.055), (.060, -.055), (.068, -.047), (.070, .045), (.076, .05), (.073, .053), (.066, .046), (.062, -.045), (0, -.048)], 'WL_Steel', 24, 'Y', .003); pot.data.transform(Matrix.Translation((.045, y0 + .285, 1.16))); J(pot)
    pan = K.lathe('Pan', [(0, -.006), (.075, -.006), (.092, .018), (.094, .017), (.077, -.010), (0, -.010)], 'WL_Rust', 24, 'Y', .002); pan.data.transform(Matrix.Translation((-.07, y0 + .245, 1.30))); J(pan)
    J(K.tube('PanH', [(-.07, y0 + .25, 1.39), (-.072, y0 + .25, 1.46), (-.07, y0 + .245, 1.52)], .008, 'WL_Rust', 8))
    j = K.box('Jerry', .085, .16, .23, 'WL_PaintRed', .012, 3); j.data.transform(Matrix.Translation((.215, y0 + .10, 1.12))); J(j)
    J(K.tube('JHandle', K.curve([(.215, y0 + .05, 1.235), (.215, y0 + .055, 1.265), (.215, y0 + .13, 1.265), (.215, y0 + .135, 1.235)], 10), .008, 'WL_PaintRed', 8))
    for a, b in ((1, 1), (-1, 1)): J(K.tube('JX', [(.259, y0 + .10 - a * .055, 1.05), (.261, y0 + .10, 1.12), (.259, y0 + .10 + a * .055, 1.19)], .006, 'WL_PaintRed', 6))
    lam = K.lathe('Lamp', [(0, 0), (.042, 0), (.046, .012), (.036, .022), (.030, .024), (.036, .05), (.030, .078), (.034, .082), (.038, .09), (.018, .112), (.010, .12), (0, .12)], 'WL_Brass', 18, 'Z', .001); lam.data.transform(Matrix.Translation((-.225, y0 + .07, 1.10))); J(lam)
    J(K.tube('LampH', K.curve([(-.262, y0 + .07, 1.13), (-.266, y0 + .07, 1.20), (-.225, y0 + .07, 1.26), (-.184, y0 + .07, 1.20), (-.188, y0 + .07, 1.13)], 16), .003, 'WL_Steel', 6))
    for k in range(4): J(K.tube('Cable', [(-.20 + .010 * k + .004 * math.sin(a * 3), y0 + .11 + (.066 + .004 * k) * math.cos(a), 1.38 + (.066 + .004 * k) * math.sin(a)) for a in [i * math.pi / 14 for i in range(28)]], .0062, 'WL_Rubber', 6, True))
    J(K.tube('Pipe1', [(.13, y0 + .06, 1.25), (.15, y0 + .07, 1.60), (.17, y0 + .075, 1.93)], .013, 'WL_Rust', 10)); J(K.tube('Pipe2', [(.10, y0 + .10, 1.3), (.085, y0 + .11, 1.65), (.075, y0 + .115, 1.86)], .009, 'WL_Brass', 10))
    J(K.tube('Pole', [(-.13, y0 + .05, 1.2), (-.14, y0 + .06, 1.65), (-.155, y0 + .07, 2.08)], .008, 'WL_Steel', 8))
    b = bmesh.new(); G = [[b.verts.new((-.155 + .22 * i / 12 * .95, y0 + .07 + .028 * math.sin(i * .8 + j * .3) * i / 12, 2.06 - .115 * j / 6 - .035 * (i / 12) ** 2)) for i in range(13)] for j in range(7)]
    for a, d in zip(G, G[1:]):
        for i in range(12): b.faces.new((a[i], a[i + 1], d[i + 1], d[i]))
    f = K.obj_raw('Flag', b, 'WL_ClothRust'); K.solid(f, .002, 0); K.box_uv(f, .3); J(f)
    sg = K.box('Plate', .24, .004, .16, 'WL_PaintGreen', .002, 1); 
    sg.data.transform(Matrix.Translation((.02, y0 + .262, 1.40)) @ Matrix.Rotation(.18, 4, 'Y')); J(sg)
    wh = K.lathe('Gear', [(.018, -.006), (.075, -.006), (.075, .006), (.018, .006), (.018, -.006)], 'WL_Rust', 40, 'Y', 0, 30)
    for v in wh.data.vertices:
        r = math.hypot(v.co.x, v.co.z)
        if r > .06: a = math.atan2(v.co.z, v.co.x); k = 1.13 if math.sin(a * 10) > 0 else 1; v.co.x *= k; v.co.z *= k
    wh.data.transform(Matrix.Translation((-.085, y0 + .25, 1.10))); J(wh)
    add(O, w)
    # bretelles
    for sx in (1, -1):
        bd = K.Band(S, (sx * .118, .0, 1.27), (0, 0, 1), (0, 1, 0), .30, .010, 80); add(bd.ribbon('Bretelle', 'WL_Leather', .048, .007))
