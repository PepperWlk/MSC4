from wl_people import *
import wl_people as P


def saw(r=.085, t=.004, teeth=18, m='WL_Steel'):
    """Lame de scie circulaire, axe X."""
    b = bmesh.new(); top = []; bot = []; n = teeth * 4
    for i in range(n):
        a = 2 * math.pi * i / n; k = [1.0, 1.0, 1.06, 1.18][i % 4]
        for L, x in ((top, t / 2), (bot, -t / 2)): L.append(b.verts.new((x * (.3 if k > 1.1 else 1), math.cos(a) * r * k, math.sin(a) * r * k)))
    b.faces.new(top); b.faces.new(bot[::-1])
    for i in range(n): b.faces.new((top[i], bot[i], bot[(i + 1) % n], top[(i + 1) % n]))
    o = K.obj('Saw', b, m, uv=.2, sharp=30); h = K.lathe('Hub', [(0, -.010), (.020, -.010), (.022, -.004), (.022, .004), (.020, .010), (0, .010)], 'WL_Rust', 8, 'X'); return K.join([o, h], 'Saw')


def bracer(c, s, m='WL_Rust', t0=.30, t1=.86, spikes=0, dirv=None):
    """Canon d'avant-bras en tôle boulonnée."""
    B = c.B; a, b = B['lowerarm_' + s], B['hand_' + s]; ax = (b - a).normalized(); mid = a + (b - a) * (t0 + t1) / 2; L = (b - a).length * (t1 - t0)
    out = ax.cross(V((0, -1, 0))) * (1 if s == 'l' else -1); out = (out if out.z > 0 or abs(out.x) > .1 else -out).normalized()
    if out.x * (1 if s == 'l' else -1) < 0: out = -out
    o = K.plate(c.S, 'Bracer', mid, out, .115, L, m, up=-ax, off=.007, corner=.2, dent=.003, reach=.09, seed=3); c.add(o, {'lowerarm_' + s: 1})
    for t in (t0 + .08, t1 - .08): c.limb_band('lowerarm_' + s, 'hand_' + s, t, .020, 'WL_LeatherDark', maxr=.08, off=.006)
    for i in range(spikes):
        p, n = K.on(c.S, a + (b - a) * (t0 + (t1 - t0) * (i + .5) / spikes), out, .09); c.add(K.spike(p + out * .010, out + ax * .25, .055, .009), {'lowerarm_' + s: 1})
    return mid, out, ax


def pauldron(c, s, R=.128, spikes=5, a=(-28, 92), w=.16):
    sg = 1 if s == 'l' else -1; u = c.B['upperarm_' + s] + V((-.012 * sg, -.016, -.045)); wt = {'clavicle_' + s: .45, 'upperarm_' + s: .55}
    c.add(K.tire('Tire', u, (0, sg, 0), a[0], a[1], R=R, w=w, side=.04), wt)
    for i in range(spikes):
        t = math.radians(a[0] + 18 + (a[1] - a[0] - 26) * i / max(1, spikes - 1)); d = V((math.sin(t) * sg, 0, math.cos(t)))
        for y in ((-.035, .035) if i % 2 else (0,)): c.add(K.spike(u + d * (R + .001) + V((0, y, 0)), d, .055, .011), wt)
    c.limb_band('upperarm_' + s, 'lowerarm_' + s, .40, .028, 'WL_LeatherDark', maxr=.12)


def brute():
    c = P.C('BanditBrute', macro={'gender': 1.0, 'age': .48, 'muscle': .95, 'weight': .72, 'proportions': .55, 'height': .6, 'cupsize': .5, 'firmness': .5, 'race': {'asian': .1, 'caucasian': .75, 'african': .15}},
            details={'asym-nose-1-r': 1.0, 'nose-width1-incr': .5, 'nose-compression-compress': .4, 'head-square': .5, 'asym-brown-2-l': .6, 'forehead-trans-backward': .3},
            skin='middleage_caucasian_male', brows='eyebrow004', clothes=['male_casualsuit06', 'shoes03'])
    c.skin('T_WL_Brute_Skin_D', 'middleage_caucasian_male', eye='ice', haircol=(.05, .035, .025), tan=(.72, .58, .49), dirt=1.0, seed=14, desat=.22, paint=(.035, .012, .010))
    c.cloth('cloth_male_casualsuit06', 'T_WL_Brute_Cloth_D', 'male_casualsuit06', (.24, .205, .17), seed=23, desat=.96, dirt=1.0, patches=9, regions=[(blue, (.24, .20, .16))])
    c.cloth('cloth_shoes03', 'T_WL_Boots_D', 'shoes03', (.13, .095, .07), seed=8, desat=.9, dirt=.8, patches=0, rough=.75)
    S, B, body, add = c.S, c.B, c.P['body'], c.add
    # crête rouge
    R = []
    for q, n in K.scatter(body, lambda p, n: 1.0 if abs(p.x) < .017 and p.z > 1.70 and p.y > -.10 or (abs(p.x) < .014 and p.y > .06 and p.z > 1.64) else 0, 4200, 3):
        R.append((q - n * .002, n + V((0, .30, .35)) - V((q.x * 8, 0, 0)), .75 + .55 * max(0, min(1, (q.z - 1.64) / .12))))
    fuzz('WL_Mohawk', (.24, .035, .018), .65); add(K.strands('Mohawk', R, 'WL_Mohawk', .085, .0008, 4, .05, .20, 3, clump=.55, per=18), {'head': 1})
    # muselière de tôle : plaque de mâchoire à grille + rivets + sangles
    jaw = K.plate(S, 'Jaw', (0, -.13, 1.575), (0, -1, .02), .15, .098, 'WL_Rust', corner=.42, off=.012, dent=.002, smooth=8, nx=28, ny=18, reach=.12, t=.004); add(jaw, {'head': 1}); S.add(jaw)
    for i in range(6):
        x = (i - 2.5) * .0135; pts = [K.on(S, (x, -.13, 1.575 + z), (0, -1, 0), .1)[0] + V((0, -.004, 0)) for z in (-.024, -.012, 0, .012, .024)]; add(K.tube('Bar', pts, .0036, 'WL_Steel', 6), {'head': 1})
    add(K.rivets(S, [(x, -.13, z) for x in (-.056, .056) for z in (1.545, 1.575, 1.603)] + [(x, -.13, 1.537) for x in (-.03, 0, .03)], (0, -1, 0), .0045, off=.001), {'head': 1})
    for z, tl in ((1.592, .06), (1.553, .55)):
        bd = K.Band(S, (0, -.005, z + .02 * (tl > .2)), (1, 0, 0), (0, 1, tl), .15, .003, 60); add(bd.ribbon('HStrap', 'WL_LeatherDark', .020, .003, -65, 245), {'head': 1})
    # harnais, plaque de poitrine, chaîne de clavicule
    c.sash(1, .06, 'WL_LeatherDark'); c.sash(-1, .06, 'WL_LeatherDark', off=.011)
    ch = K.plate(S, 'Chest', (0, -.12, 1.30), (0, -1, .08), .27, .20, 'WL_Rust', corner=.35, off=.016, dent=.006, seed=7, nx=24, ny=18, reach=.16, t=.004); add(ch, {'spine_05': .6, 'spine_04': .4}); S.add(ch)
    add(K.rivets(S, [(x, -.12, z) for x in (-.115, -.06, 0, .06, .115) for z in (1.225, 1.375)], (0, -1, .08), .006, off=.001), {'spine_05': .6, 'spine_04': .4})
    pl = K.plate(S, 'Belly', (.02, -.12, 1.115), (0, -1, 0), .20, .115, 'WL_PaintRed', corner=.2, off=.012, dent=.005, seed=9, reach=.16); add(pl, {'spine_02': .5, 'spine_03': .5})
    # épaulières-pneus à pointes, col de fourrure
    pauldron(c, 'l', .134, 5); pauldron(c, 'r', .134, 4)
    n0 = B['neck_01']; R = []
    for i in range(5200):
        a = random.uniform(0, 2 * math.pi); rad = random.uniform(.085, .135); p = V((n0.x + math.cos(a) * rad * 1.35, n0.y - .005 + math.sin(a) * rad, 1.62)); h, n = S.cast(p, V((0, 0, -1)), .4)
        if h is None or h.z > 1.56: continue
        R.append((h, n * .8 + V((math.cos(a) * .7, math.sin(a) * .7, -.05)), 1))
    fuzz('WL_Fur', (.085, .055, .034), .9); add(K.strands('Fur', R, 'WL_Fur', .065, .0010, 3, .55, .42, 8, clump=.75, per=14))
    # avant-bras : scie circulaire à droite, pointes à gauche
    mid, out, ax = bracer(c, 'r'); sb = saw(.082); K.place(sb, V((0, 0, 0)), out, up=ax)
    sb.data.transform(Matrix.Translation(mid + out * .062 + ax * .035)); add(sb, {'lowerarm_r': 1})
    for k in (-1, 1):
        pr = V(ax).cross(out) * .016 * k; add(K.tube('Fork', [mid + ax * .035 + pr + out * .02, mid + ax * .035 + pr + out * .066], .006, 'WL_Rust', 6), {'lowerarm_r': 1})
    bracer(c, 'l', 'WL_PaintYellow', spikes=4)
    for s in 'lr':
        c.wraps('hand_' + s, 'middle_01_' + s, .05, .8, n=4, maxr=.065, w=.024, bone='hand_' + s)
        kn = K.plate(S, 'Knee', B['calf_' + s] + V((0, -.06, .01)), (0, -1, 0), .135, .17, 'WL_Rust' if s == 'l' else 'WL_PaintWhite', corner=.5, dent=.005, off=.010, seed=ord(s)); add(kn, {'calf_' + s: .6, 'thigh_' + s: .4})
        sh = K.plate(S, 'Shin', B['calf_' + s].lerp(B['foot_' + s], .5) + V((0, -.05, 0)), (0, -1, 0), .11, .23, 'WL_Rust', corner=.25, dent=.004, off=.010, seed=ord(s) + 1); add(sh, {'calf_' + s: 1})
        for t in (.32, .68): c.limb_band('calf_' + s, 'foot_' + s, t, .025, 'WL_LeatherDark', maxr=.12, off=.013)
        c.limb_band('thigh_' + s, 'calf_' + s, .45, .035, 'WL_Leather', maxr=.14)
    # ceinture large, pagne de lanières de cuir, crochets
    bt = c.belt(w=.075, m='WL_LeatherDark', off=.006); c.on_belt(bt, 205, K.pouch(.09, .11, .05, 'WL_LeatherRed'), dz=-.05)
    for i, d in enumerate(range(236, 306, 10)):
        p, n = bt.at(d); L = random.uniform(.20, .34); w = .034; g = bmesh.new(); G = []
        t = V((0, 0, 1)).cross(n).normalized()
        for j in range(9):
            q = j / 8; pt = p + n * (.007 + .012 * math.sin(q * 2)) + V((0, 0, -.02 - L * q)); h, _ = K.on(S, pt, n, .12)
            pt = pt if (pt - h).dot(n) > .008 else h + n * .010; e = 1 - .25 * max(0, q - .8) / .2
            G.append((g.verts.new(pt - t * w / 2 * e), g.verts.new(pt + t * w / 2 * e)))
        for a, b in zip(G, G[1:]): g.faces.new((a[0], a[1], b[1], b[0]))
        o = K.obj_raw('Lap', g, 'WL_Leather' if i % 2 else 'WL_LeatherDark'); K.solid(o, .004, 0); K.box_uv(o, .3)
        side = 'thigh_l' if p.x > 0 else 'thigh_r'
        o.vertex_groups.clear(); add(o, {'pelvis': .6, side: .4})
    def paint(p, n):      # bande noire-rouge sur les yeux
        if p.y > -.03 or not 1.45 < p.z < 1.75: return 0
        k = float(T.ss(1.632, 1.642, p.z) * T.ss(1.690, 1.680, p.z)); drip = 1 if abs((p.x * 55 + .3) % 1 - .5) < .2 and p.z > 1.60 and abs(p.x) > .015 else 0
        return max(k * .92, drip * .8 * float(T.ss(1.60, 1.63, p.z)) * float(T.ss(1.69, 1.68, p.z)))
    c.finish(beard_mask(k=1.0), paint); return c


def raider():
    c = P.C('BanditRaider', female=True, macro={'gender': 0.0, 'age': .42, 'muscle': .72, 'weight': .42, 'proportions': .7, 'height': .55, 'cupsize': .45, 'firmness': .6, 'race': {'asian': .25, 'caucasian': .65, 'african': .10}},
            details={'l-cheek-bones-incr': .5, 'r-cheek-bones-incr': .5, 'l-eye-corner2-up': .3, 'r-eye-corner2-up': .3, 'asym-brown-1-l': .4}, skin='young_caucasian_female', brows='eyebrow006', hair='braid01', clothes=['female_casualsuit01', 'shoes03'])
    c.skin('T_WL_Raider_Skin_D', 'young_caucasian_female', eye='green', hair='braid01', haircol=(1.0, .55, .34), tan=(.74, .58, .48), dirt=.55, seed=31, desat=.18, paint=(.022, .012, .010))
    c.cloth('cloth_female_casualsuit01', 'T_WL_Raider_Cloth_D', 'female_casualsuit01', (.24, .10, .07), seed=37, desat=.97, dirt=.95, patches=10, erase_logo=(.79, .769, .085, -.20), regions=[(lambda q: T.ss(.38, .5, T.lum(q)) * 0 + jeans(q), (.17, .145, .125))])
    c.cloth('cloth_shoes03', 'T_WL_Boots_D', 'shoes03', (.13, .095, .07), seed=8, desat=.9, dirt=.8, patches=0, rough=.75)
    S, B, body, add = c.S, c.B, c.P['body'], c.add; cl = c.P['cloth_female_casualsuit01']
    hz = B['head'].z - 1.626                                     # décalage de la tête par rapport à Manny
    # foulard sur le bas du visage
    def bandana(p, n): return p.z > B['neck_01'].z - .03 and p.z - hz < 1.66
    bn = K.shell('Bandana', body, bandana, lambda p, n: .009 + .012 * max(0, min(1, (1.60 + hz - p.z) / .08)), 'WL_ClothRust', .0025, 12, .012, 26, uv=.22, subdiv=2,
                 cuts=[((0, -.10, 1.628 + hz), (0, .22, 1)), ((0, 0, 1.505 + hz), (0, .25, -1))]); add(bn, {'head': 1}); S.add(bn)
    # gilet de cuir court + épaulière panneau bleu + pointes
    z0, z1 = B['spine_03'].z - .01, B['neck_01'].z - .035
    vs = K.shell('Vest', cl, lambda p, n: z0 < p.z < z1 and abs(p.x) < .185 and not (p.y < 0 and abs(p.x) < .030 + max(0, p.z - 1.25) * .22), .013, 'WL_LeatherDark', .005, 3, .003, 20); add(vs); S.add(vs)
    u = B['upperarm_l']; pd = K.plate(S, 'SignPad', u + V((.035, -.005, .0)), V((.75, -.1, .65)), .19, .20, 'WL_PaintBlue', corner=.30, off=.012, dent=.006, seed=3, reach=.2, t=.004); w = {'clavicle_l': .4, 'upperarm_l': .6}; add(pd, w); S.add(pd)
    for a in (-.05, 0, .05):
        p, n = K.on(S, u + V((.05, a, .03)), V((.75, 0, .65)), .2); add(K.spike(p, n + V((.3, 0, .3)), .050, .010), w)
    pauldron_strap = c.limb_band('upperarm_l', 'lowerarm_l', .42, .026, 'WL_LeatherDark', maxr=.10)
    c.sash(-1, .045, 'WL_Leather')
    # bras : bandelettes, lame de tondeuse sur l'avant-bras droit
    c.wraps('lowerarm_l', 'hand_l', .25, 1.0, n=8, maxr=.075, w=.034); c.wraps('lowerarm_r', 'hand_r', .62, 1.0, n=4, maxr=.075, w=.03); c.wraps('upperarm_r', 'lowerarm_r', .50, .72, n=3, maxr=.09, w=.03, m='WL_ClothRust')
    mid, out, ax = bracer(c, 'r', 'WL_Rust', .18, .72)
    g = bmesh.new(); prof = [(-.12, 0, .004), (.10, 0, .006), (.27, .004, .005), (.355, .030, .001), (.29, .044, .001), (.10, .040, .001), (-.05, .036, .001), (-.12, .030, .002)]
    side = ax.cross(out).normalized(); T0 = []; B0 = []
    for x, y, t in prof:
        q = mid + ax * x + out * (.020 + y); T0.append(g.verts.new(q + side * t)); B0.append(g.verts.new(q - side * t))
    g.faces.new(T0); g.faces.new(B0[::-1])
    for i in range(len(prof)): j = (i + 1) % len(prof); g.faces.new((T0[i], B0[i], B0[j], T0[j]))
    add(K.obj('Blade', g, 'WL_Steel', uv=.2, sharp=20), {'lowerarm_r': 1})
    # hanches : deux ceintures, sacoches, couteau de cuisse, jupe d'étoffe en lambeaux
    b1 = c.belt(z=B['pelvis'].z + .085, w=.05, m='WL_LeatherDark'); b2 = c.belt(z=B['pelvis'].z + .045, w=.032, m='WL_LeatherRed', tilt=-.14, off=.010, buckle=False)
    c.on_belt(b2, 205, K.pouch(.075, .09, .04, 'WL_Leather'), dz=-.04); c.on_belt(b2, 322, K.pouch(.07, .085, .036, 'WL_LeatherRed'), dz=-.04)
    skirt(c, b1, 'WL_ClothDark', 28, 205, .34, 9)
    for t in (.28, .46): c.limb_band('thigh_r', 'calf_r', t, .026, 'WL_LeatherDark', maxr=.13)
    p, n = K.on(S, B['thigh_r'].lerp(B['calf_r'], .36) + V((-.06, -.01, 0)), (-1, -.1, 0), .2)
    sh = K.box('Sheath', .032, .014, .17, 'WL_Leather', .004); K.place(sh, p + n * .014, n); hd = K.lathe('Grip', [(0, 0), (.011, 0), (.009, .04), (.012, .085), (.008, .092), (0, .093)], 'WL_Wraps', 10); hd.data.transform(Matrix.Translation(p + n * .014 + V((0, 0, .085)))); add([sh, hd], {'thigh_r': 1})
    for s in 'lr':
        kn = K.plate(S, 'Knee', B['calf_' + s] + V((0, -.05, .01)), (0, -1, 0), .115, .14, 'WL_Rubber', corner=.5, dent=.002, off=.010, seed=ord(s), rib=.004); add(kn, {'calf_' + s: .6, 'thigh_' + s: .4}); c.wraps('calf_' + s, 'foot_' + s, .55, .95, n=6, maxr=.11, w=.04)
    def paint(p, n):      # bande de suie sur les yeux
        z = p.z - hz
        return 0 if p.y > -.02 else .9 * float(T.ss(1.628, 1.640, z) * T.ss(1.684, 1.672, z))
    c.finish(None, paint); return c


def jeans(q):
    """Zone jean d'une tenue tee-shirt bleu + jean : bleu peu saturé."""
    mx, mn = q.max(-1), q.min(-1); s = (mx - mn) / np.maximum(mx, .02); return T.ss(.66, .58, s) * T.ss(.02, .06, q[..., 2])


def skirt(c, band, m, a0, a1, L, seed=0, out=.03, w=None):
    """Pan d'étoffe accroché à la ceinture, simulé puis effiloché. Angles : 0 = gauche, 90 = dos."""
    n = max(8, int((a1 - a0) / 5)); k = int(L / .022); vs = []; fs = []
    for j in range(k + 1):
        for i in range(n + 1):
            p, o = band.at((a0 + (a1 - a0) * i / n) % 360); o = V((o.x, o.y, 0)).normalized(); f = .010 * math.sin(i * 1.7) * min(1, j / 4)
            vs.append(p + o * (.007 + (out * j / k) + f) - V((0, 0, .015 + L * j / k)))
    for j in range(k):
        for i in range(n): q = j * (n + 1) + i; fs.append((q, q + 1, q + n + 2, q + n + 1))
    o = K.drape('Skirt', vs, fs, m, [x for x in c.S.objs[:4]], 35, list(range(n + 1)), .003, 3, tatter=.05, seed=seed, uvsize=.35)
    legs(c, o); return o


def legs(c, o, top=None, k=.75):
    """Poids d'un pan : bassin en haut, cuisses vers le bas."""
    z1 = top or c.B['pelvis'].z + .05; c.items.append((o, ('legs', z1, k)))


def gunner():
    c = P.C('BanditGunner', macro={'gender': 1.0, 'age': .4, 'muscle': .55, 'weight': .42, 'proportions': .6, 'height': .5, 'cupsize': .5, 'firmness': .5, 'race': {'asian': .2, 'caucasian': .6, 'african': .2}},
            skin='young_caucasian_male', brows='eyebrow004', clothes=['male_casualsuit03', 'shoes03'])
    c.skin('T_WL_Gunner_Skin_D', 'young_caucasian_male', eye='brown', haircol=(.04, .03, .022), tan=(.70, .56, .46), dirt=1.0, seed=44, desat=.2)
    c.cloth('cloth_male_casualsuit03', 'T_WL_Gunner_Cloth_D', 'male_casualsuit03', (.28, .25, .18), seed=47, desat=.95, contrast=.45, dirt=1.0, patches=10, regions=[(blue, (.23, .195, .155))])
    c.cloth('cloth_shoes03', 'T_WL_Boots_D', 'shoes03', (.13, .095, .07), seed=8, desat=.9, dirt=.8, patches=0, rough=.75)
    S, B, body, add = c.S, c.B, c.P['body'], c.add; nm = c.nomad; H = {'head': 1}
    # masque à gaz du nomade, recalé
    zmin = 1.525
    g = K.harvest(nm, 'M_Nomad_Rubber', lambda a, b: a[2] > 1.52 and b[2] < 1.74 and b[0] - a[0] > .05 and a[1] > -.17, 'GasRubber', 'WL_Rubber')
    g.data.transform(Matrix.Translation((0, -.004, 0))); add(g, H); S.add(g); O = []
    for sx in (1, -1):                                          # hublots cerclés, vissés sur le caoutchouc
        p, n = K.on(S, (sx * .034, -.12, 1.655), (sx * .22, -1, .02), .12); d = V((sx * .22, -1, .02)).normalized()
        rim = K.lathe('Rim', [(.034, -.016), (.036, -.004), (.036, .010), (.031, .014), (.027, .013), (.026, .004)], 'WL_Steel', 26, 'Y', sharp=40)
        lens = K.lathe('GLens', [(.0275, .006), (.018, .010), (0, .0115)], 'WL_LensAmber', 24, 'Y')
        for o in (rim, lens): K.place(o, p + d * .008, d); O.append(o)
    p, n = K.on(S, (0, -.13, 1.578), (0, -1, 0), .12); d = V((0, -1, -.35)).normalized()
    can = K.lathe('Can', [(.024, -.030), (.026, 0), (.041, .004), (.043, .010), (.043, .020), (.040, .023), (.040, .040), (.043, .043), (.043, .054), (.038, .060), (.030, .058), (0, .055)], 'WL_PaintGreen', 26, 'Y', sharp=35); K.place(can, p, d); O.append(can)
    for i in range(5): O.append(K.tube('Vent', [p + d * .060 + V((x, 0, (i - 2) * .010)) for x in (-.022, 0, .022)], .0022, 'WL_Rust', 5))
    add(O, H)
    for z, tl in ((1.70, .05), (1.60, .20)):
        bd = K.Band(S, (0, -.005, z), (1, 0, 0), (0, 1, tl), .16, .002, 60); add(bd.ribbon('MStrap', 'WL_LeatherDark', .018, .003, -40, 220), H)
    # cagoule de toile + capuche
    def hood(p, n): return (p.z > 1.49 and not (p.y < -.045 and p.z < 1.690) and not (p.y < -.02 and p.z < 1.57))
    hd = K.shell('Hood', body, hood, lambda p, n: .018 + .020 * max(0, min(1, (p.z - 1.66) / .1)) + .012 * max(0, min(1, p.y / .1)), 'WL_ClothOlive', .004, 9, .012, 16, uv=.3, subdiv=2); add(hd, {'head': .8, 'neck_02': .2}); S.add(hd)
    # chasuble en lambeaux
    drape_poncho(c, 'WL_ClothOlive', .43, .40, .105, tatter=.07, seed=6)
    sc = K.scarf(S, B['neck_01'] + V((0, -.008, .000)), .074, 'WL_ClothDark', 2, .05, rise=.022, seed=9, thick=.016); add(sc)
    # cartouchière, ceinture, sacoches
    b1 = c.belt(z=B['pelvis'].z + .07, w=.05, m='WL_LeatherDark')
    for d, w, h, dd, m in [(215, .08, .10, .045, 'WL_Leather'), (325, .08, .10, .045, 'WL_CanvasGreen'), (5, .09, .13, .05, 'WL_Canvas'), (120, .11, .12, .05, 'WL_CanvasGreen')]: c.on_belt(b1, d, K.pouch(w, h, dd, m), dz=-.05)
    for s in 'lr':
        c.wraps('lowerarm_' + s, 'hand_' + s, .30, 1.0, n=7, maxr=.08, w=.036); c.wraps('calf_' + s, 'foot_' + s, .35, .95, n=8, maxr=.12, w=.045)
        c.wraps('hand_' + s, 'middle_01_' + s, .1, .7, n=3, maxr=.065, w=.024, bone='hand_' + s)
    kn = K.plate(S, 'Knee', B['calf_l'] + V((0, -.06, .005)), (0, -1, 0), .125, .15, 'WL_PaintGreen', corner=.4, dent=.004, off=.009, seed=5); add(kn, {'calf_l': .6, 'thigh_l': .4})
    pipe_gun(c)
    c.finish(beard_mask(k=.6)); return c


def drape_poncho(c, m, rx, ry, hole, tatter=.06, seed=0, z=None, frames=48, sub=1, extra=(), yo=.0, stiff=4, uvsize=.45):
    S, B = c.S, c.B; n0 = B['neck_01']; z = z or n0.z + .055
    vs, fs, col = K.poncho_grid((n0.x, n0.y + yo, z), rx, ry, hole, 24, 60, cone=.03)
    o = K.drape('Poncho', vs, fs, m, [x for x in S.objs if len(x.data.vertices) > 600][:6], frames, (), .0035, stiff, dist=.010, tatter=tatter, seed=seed, sub=sub, uvsize=uvsize)
    c.add(o); S.add(o); return o


def pipe_gun(c, bone='hand_r'):
    """Fusil court bricolé : tuyau, crosse de bois ficelée, chargeur. Tenu dans la main droite."""
    B = c.B; h, m1, ix, pk = B['hand_r'], B['middle_01_r'], B['index_01_r'], B['pinky_01_r']; th = B['thumb_02_r']
    f = (m1 - h).normalized(); knuck = (ix - pk).normalized(); palm = f.cross(knuck).normalized()
    if (B['thumb_03_r'] - m1).dot(palm) < 0: palm = -palm                 # vers l'intérieur de la main
    grip = m1.lerp(h, .10) + palm * .034
    # le canon prolonge l'avant-bras, la crosse descend du côté de l'auriculaire
    fw = (f * .92 + palm * .10).normalized(); up = (knuck - fw * knuck.dot(fw)).normalized(); rt = fw.cross(up); O = []
    M = Matrix((rt, fw, up)).transposed().to_4x4(); M.translation = grip + up * .055
    def A(o): O.append(o); return o
    def L(prof, m, z=0, y=0, seg=14, dent=0): o = K.lathe('p', prof, m, seg, 'Y', dent); o.data.transform(Matrix.Translation((0, y, z))); return A(o)
    # l'axe Y de lathe : hauteur -> +Y
    L([(0, -.06), (.017, -.06), (.017, .40), (.012, .40), (.012, .36), (0, .36)], 'WL_Rust', .012)
    L([(0, .08), (.0235, .08), (.0235, .13), (.0, .13)], 'WL_Steel', .012); L([(0, .33), (.025, .33), (.027, .345), (.027, .375), (.025, .39), (.013, .39)], 'WL_Steel', .012)
    L([(0, -.02), (.010, -.02), (.010, .33), (0, .33)], 'WL_Brass', -.020, 0, 10)
    r = A(K.box('Recv', .036, .17, .05, 'WL_Rust', .004)); r.data.transform(Matrix.Translation((0, .0, .004)))
    g = A(K.box('Grip', .030, .040, .115, 'WL_LeatherDark', .010, 3)); g.data.transform(Matrix.Translation((0, -.012, -.062)) @ Matrix.Rotation(-.22, 4, 'X'))
    for z in (-.035, -.055, -.075, -.095): w = A(K.tube('w', [(math.cos(a) * .019, -.012 + (z + .062) * -.22 + math.sin(a) * .024, z) for a in [i * math.pi / 6 for i in range(12)]], .004, 'WL_Wraps', 5, True))
    s = A(K.box('Stock', .028, .13, .055, 'WL_Leather', .008, 2, taper=.0)); s.data.transform(Matrix.Translation((0, -.14, -.010)))
    mg = A(K.box('Mag', .024, .038, .12, 'WL_Steel', .003)); mg.data.transform(Matrix.Translation((0, .075, -.07)) @ Matrix.Rotation(.18, 4, 'X'))
    A(K.tube('Trig', K.curve([(0, .010, -.02), (0, .018, -.045), (0, .045, -.045), (0, .052, -.02)], 8), .003, 'WL_Steel', 6))
    for y in (.16, .24, .30): A(K.tube('Wire', [(math.cos(a) * .020, y + .003 * math.sin(a * 2), -.004 + math.sin(a) * .036) for a in [i * math.pi / 6 for i in range(12)]], .0035, 'WL_Wraps' if y == .24 else 'WL_Steel', 5, True))
    sc = L([(0, -.05), (.013, -.05), (.013, -.03), (.009, -.02), (.009, .06), (.016, .075), (.016, .095), (0, .092)], 'WL_Brass', .058)
    for y in (-.01, .05): b = A(K.box('SM', .010, .012, .03, 'WL_Rust', .002)); b.data.transform(Matrix.Translation((0, y, .042)))
    o = K.join(O, 'PipeGun'); o.data.transform(M); c.add(o, {bone: 1})
