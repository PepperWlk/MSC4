"""Les passants de la ville : fouilleur, mécano, porteuse d'eau, ancienne."""
from wl_people import *
import wl_people as P
from wl_bandits import drape_poncho, skirt, jeans

R = lambda a, c, f: {'asian': a, 'caucasian': c, 'african': f}
def mac(g, age, mu, we, race, h=.5): return {'gender': g, 'age': age, 'muscle': mu, 'weight': we, 'proportions': .55, 'height': h, 'cupsize': .45, 'firmness': .5, 'race': race}


def boots(c): c.cloth('cloth_shoes03', 'T_WL_Boots_D', 'shoes03', (.13, .095, .07), seed=8, desat=.9, dirt=.8, patches=0, rough=.75)


def jerry(m, w=.16, h=.23, d=.085):
    """Jerrican debout, face vers +Y."""
    O = [K.box('J', w, d, h, m, .012, 3)]
    O.append(K.tube('JH', K.curve([(-.05, 0, h / 2), (-.045, 0, h / 2 + .03), (.03, 0, h / 2 + .03), (.035, 0, h / 2)], 10), .008, m, 8))
    O.append(K.lathe('JC', [(0, h / 2 + .022), (.017, h / 2 + .022), (.017, h / 2 - .004), (0, h / 2 - .004)], 'WL_Steel', 14)); O[-1].data.transform(Matrix.Translation((w * .36, 0, 0)))
    for a in (1, -1): O.append(K.tube('JX', [(-a * w * .33, d / 2 + .001, -h * .33), (0, d / 2 + .003, 0), (a * w * .33, d / 2 + .001, h * .33)], .006, m, 6))
    return K.join(O, 'Jerry')


def on_back(c, o, z, x=0, off=.01, w=None):
    q = c.S.far(V((0, 0, z)), V((0, 1, 0)), .3) or .12; o.data.transform(Matrix.Translation((x, q + off, z))); c.add(o, w or {'spine_04': .5, 'spine_05': .5}); return q


def scavenger():
    c = P.C('VillagerScavenger', macro=mac(1, .5, .55, .45, R(.05, .15, .8)), details={'l-cheek-bones-incr': .6, 'r-cheek-bones-incr': .6, 'l-cheek-inner-decr': .5, 'r-cheek-inner-decr': .5, 'asym-jaw-1-l': .5, 'nose-width2-incr': .3}, skin='middleage_african_male', brows='eyebrow004', clothes=['male_casualsuit05', 'shoes03'])
    c.skin('T_WL_Scav_Skin_D', 'middleage_african_male', eye='brown', haircol=(.03, .024, .02), tan=(.92, .80, .72), dirt=.6, seed=54, desat=.12)
    c.cloth('cloth_male_casualsuit05', 'T_WL_Scav_Cloth_D', 'male_casualsuit05', (.20, .25, .24), seed=57, desat=.95, dirt=.9, patches=12, regions=[(blue, (.33, .27, .20)), (red, (.34, .29, .20))]); boots(c)
    S, B, add = c.S, c.B, c.add; H = {'head': 1}
    bo = K.shell('Beanie', c.P['body'], lambda p, n: p.z > 1.62 and not (p.y < -.06 and p.z < 1.69), lambda p, n: .008 + .012 * max(0, min(1, (p.z - 1.73) / .05)), 'WL_ClothRust', .003, 7, .008, 26, uv=.2, subdiv=2, cuts=[((0, -.09, 1.712), (0, -.42, -1))]); add(bo, H); S.add(bo)
    gb = K.Band(S, (0, -.005, 1.742), (1, 0, 0), (0, 1, .10), .16, .003, 60); add(gb.ribbon('GStrap', 'WL_Leather', .022, .003), H)
    p, n = gb.at(270); add(K.place(c.goggles(lens='WL_Lens', metal='WL_Steel', scale=.92), p + n * .008, n + V((0, 0, .25))), H)
    sc = K.scarf(S, B['neck_01'] + V((0, -.012, -.010)), .068, 'WL_ClothGrey', 3, .05, seed=12, thick=.017); add(sc); S.add(sc)
    c.sash(1, .05, 'WL_Leather'); bt = c.belt(m='WL_Leather')
    for d, w, h, dd, m in [(215, .10, .12, .05, 'WL_Canvas'), (330, .08, .10, .045, 'WL_LeatherRed'), (170, .11, .14, .055, 'WL_CanvasGreen')]: c.on_belt(bt, d, K.pouch(w, h, dd, m), dz=-.05)
    u = B['upperarm_r']; pd = K.plate(S, 'Pad', u + V((-.035, -.005, 0)), V((-.75, -.1, .65)), .18, .19, 'WL_PaintYellow', corner=.35, off=.012, dent=.006, seed=8, reach=.2, t=.004); add(pd, {'clavicle_r': .4, 'upperarm_r': .6})
    c.limb_band('upperarm_r', 'lowerarm_r', .42, .026, 'WL_LeatherDark', maxr=.12)
    for s in 'lr': c.wraps('lowerarm_' + s, 'hand_' + s, .72, 1.0, n=4, maxr=.075, w=.03); c.wraps('calf_' + s, 'foot_' + s, .6, .95, n=5, maxr=.12, w=.045, m='WL_ClothGrey')
    kn = K.plate(S, 'Knee', B['calf_l'] + V((0, -.06, .005)), (0, -1, 0), .125, .15, 'WL_Rubber', corner=.5, dent=.003, off=.009, seed=5, rib=.004); add(kn, {'calf_l': .6, 'thigh_l': .4})
    # sac à dos rapiécé + pelle + couverture roulée
    b = K.pouch(.29, .36, .13, 'WL_CanvasGreen'); q = on_back(c, b, 1.27, w={'spine_05': .6, 'spine_04': .4})
    roll = K.lathe('Roll', [(0, -.19), (.055, -.19), (.06, -.17), (.058, 0), (.06, .17), (.055, .19), (0, .19)], 'WL_ClothOchre', 20, 'X', .006); roll.data.transform(Matrix.Translation((0, q + .07, 1.51)))
    pole = K.tube('Shaft', [(-.19, q + .06, .92), (-.19, q + .065, 1.40)], .013, 'WL_Leather', 10)
    bl = K.box('Spade', .13, .006, .19, 'WL_Rust', .003, 1, taper=-.9); bl.data.transform(Matrix.Translation((-.19, q + .067, 1.47)))
    add([roll, pole, bl], {'spine_05': .6, 'spine_04': .4})
    for sx in (1, -1): add(K.Band(S, (sx * .115, 0, 1.27), (0, 0, 1), (0, 1, 0), .24, .008, 80).ribbon('Str', 'WL_LeatherDark', .038, .006))
    c.finish(beard_mask(k=.8)); return c


def mechanic():
    c = P.C('VillagerMechanic', macro=mac(1, .6, .7, .7, R(.1, .8, .1)), details={'nose-scale-horiz-incr': .5, 'nose-hump-incr': .35, 'asym-nose-2-r': .8, 'head-square': .5, 'asym-eye-1-l': .5, 'chin-width-incr': .4}, skin='middleage_caucasian_male', brows='eyebrow010', clothes=['male_worksuit01', 'shoes03'])
    c.skin('T_WL_Mech_Skin_D', 'middleage_caucasian_male', eye='grey', haircol=(.07, .05, .035), tan=(.76, .60, .50), dirt=1.0, seed=64, desat=.2)
    c.cloth('cloth_male_worksuit01', 'T_WL_Mech_Cloth_D', 'male_worksuit01', (.36, .30, .21), seed=67, desat=.96, dirt=1.0, patches=10, regions=[(blue, (.20, .235, .25))]); boots(c)
    S, B, body, add = c.S, c.B, c.P['body'], c.add; H = {'head': 1}
    # barbe courte brune
    def pb(p, n):
        ax = abs(p.x)
        if p.y > -.028 or p.z < 1.52 or p.z > 1.625: return 0
        if ax < .031 and 1.578 < p.z < 1.606: return 0
        if p.z > 1.603 and ax < .036: return 1.5 if p.z < 1.619 else 0
        return 1.0 if p.z < 1.588 + max(0, ax - .040) * 1.5 else 0
    Q = [(q - n * .001, n * .6 + V((0, -.05, -.8)), beard_edge(q, 1.588)) for q, n in K.scatter(body, pb, 11000, 5)]
    fuzz('WL_Beard_Mech', (.06, .038, .024), .75); add(K.strands('Beard', Q, 'WL_Beard_Mech', .019, .00046, 3, .3, .30, 4, clump=.7, per=16), H)
    # masque de soudeur relevé sur le front
    b1 = K.Band(S, (0, -.005, 1.715), (1, 0, 0), (0, 1, .12), .16, .003, 60); add(b1.ribbon('MBand', 'WL_LeatherDark', .030, .004), H)
    g = bmesh.new(); G = []
    for j in range(13):
        v = j / 12; row = []
        for i in range(19):
            a = math.radians(-78 + 156 * i / 18); r = .108 - .018 * v ** 2; row.append(g.verts.new((math.sin(a) * r, -math.cos(a) * r * 1.18, (v - .5) * -.23)))
        G.append(row)
    for a, b in zip(G, G[1:]):
        for i in range(18): g.faces.new((a[i], a[i + 1], b[i + 1], b[i]))
    m = K.obj_raw('Weld', g, 'WL_Rust'); K.solid(m, .004, 0); K.box_uv(m, .3)
    w = K.box('Win', .105, .014, .052, 'WL_Steel', .004); w.data.transform(Matrix.Translation((0, -.129, .025))); l = K.box('Gl', .086, .016, .036, 'WL_Lens', .002); l.data.transform(Matrix.Translation((0, -.1305, .025)))
    m = K.join([m, w, l], 'Weld'); m.data.transform(Matrix.Translation((0, -.012, 1.722)) @ Matrix.Rotation(math.radians(-62), 4, 'X') @ Matrix.Translation((0, .02, .02))); add(m, H)
    for sx in (1, -1): k = K.lathe('Knob', [(0, -.008), (.014, -.008), (.016, .006), (0, .008)], 'WL_Brass', 12, 'X'); p, n = b1.at(0 if sx > 0 else 180); k.data.transform(Matrix.Translation(p + V((sx * .006, 0, 0)))); add(k, H)
    # tablier de cuir taché, ceinture à outils
    bt = c.belt(w=.055, m='WL_LeatherDark', off=.012)
    skirt(c, bt, 'WL_Leather', 218, 322, .42, 5, out=.02)
    for d, w, h, dd, m in [(205, .09, .11, .045, 'WL_LeatherRed'), (338, .10, .12, .05, 'WL_Leather'), (90, .13, .11, .05, 'WL_Canvas')]: c.on_belt(bt, d, K.pouch(w, h, dd, m), dz=-.045)
    for i, d in enumerate((352, 188)):                           # clé anglaise, marteau
        p, n = bt.at(d); sh = K.box('Sh', .024, .010, .24, 'WL_Steel', .003); hd = K.lathe('Hd', [(.012, -.007), (.030, -.007), (.030, .007), (.012, .007), (.012, -.007)], 'WL_Steel', 6, 'Y') if i == 0 else K.box('Hm', .11, .034, .034, 'WL_Rust', .005)
        hd.data.transform(Matrix.Translation((0, 0, .13))); o = K.join([sh, hd], 'Tool'); K.place(o, p + n * .018 + V((0, 0, -.05)), V((n.x, n.y, 0))); add(o, {'pelvis': .85, 'thigh_l' if p.x > 0 else 'thigh_r': .15})
    sc = K.scarf(S, B['neck_01'] + V((0, -.010, -.012)), .070, 'WL_ClothRust', 2, .045, seed=15, thick=.015); add(sc)
    for s in 'lr':                                               # manchettes de cuir
        A, D = B['lowerarm_' + s], B['hand_' + s]
        for t, wd in ((.52, .05), (.66, .05), (.80, .05), (.93, .045)): c.limb_band('lowerarm_' + s, 'hand_' + s, t, wd, 'WL_Leather', maxr=.09, off=.005)
        c.wraps('hand_' + s, 'middle_01_' + s, .05, .75, n=4, maxr=.065, w=.024, m='WL_LeatherDark', bone='hand_' + s)
        kn = K.plate(S, 'Knee', B['calf_' + s] + V((0, -.06, .0)), (0, -1, 0), .13, .17, 'WL_Rubber', corner=.4, dent=.003, off=.009, seed=ord(s), rib=.004); add(kn, {'calf_' + s: .6, 'thigh_' + s: .4})
    c.finish(beard_mask(k=1)); return c


def water():
    c = P.C('VillagerWater', female=True, macro=mac(0, .42, .55, .45, R(.05, .1, .85)), details={'l-cheek-bones-incr': .5, 'r-cheek-bones-incr': .5, 'chin-prominent-incr': .2, 'asym-brown-1-l': .4}, skin='young_african_female', brows='eyebrow006', clothes=['female_casualsuit01', 'shoes03'])
    c.skin('T_WL_Water_Skin_D', 'young_african_female', eye='brown', haircol=(.02, .015, .012), tan=(.95, .84, .76), dirt=.45, seed=74, desat=.1)
    c.cloth('cloth_female_casualsuit01', 'T_WL_Water_Cloth_D', 'female_casualsuit01', (.42, .36, .26), seed=77, desat=.96, dirt=.9, patches=11, erase_logo=(.79, .769, .085, -.20), regions=[(jeans, (.24, .20, .155))]); boots(c)
    S, B, body, add = c.S, c.B, c.P['body'], c.add; H = {'head': 1}; hz = B['head'].z - 1.626
    # foulard noué sur les cheveux
    hd = K.shell('Wrap', body, lambda p, n: p.z - hz > 1.60 and not (p.y < -.06 and p.z - hz < 1.68), lambda p, n: .014 + .022 * max(0, min(1, (p.y + .02) / .1)), 'WL_ClothOchre', .003, 8, .010, 30, uv=.25, subdiv=2, cuts=[((0, -.09, 1.712 + hz), (0, -.62, -1))]); add(hd, H); S.add(hd)
    for i in range(2):
        t = K.Band(S, (0, 0, 1.700 + hz + .012 * i), (1, 0, 0), (0, 1, -.55 + .05 * i), .17, .003, 60); add(t.ribbon('Fold', 'WL_ClothOchre', .030, .007, wob=.02), H)
    p, n = K.on(S, (0, .10, 1.655 + hz), (0, 1, 0), .2); kn = K.lathe('Knot', [(0, -.022), (.018, -.016), (.024, 0), (.018, .016), (0, .022)], 'WL_ClothOchre', 14, 'X', .008); kn.data.transform(Matrix.Translation(p + V((0, .008, 0)))); add(kn, H)
    for x in (-.02, .022): K_ = K.box('Tail', .035, .004, .15, 'WL_ClothOchre', 0, sub=4); [setattr(v, 'co', v.co + V((x * (.5 - v.co.z / .15) * 1.2, .010 * math.sin(v.co.z * 40), 0))) for v in K_.data.vertices]; K_.data.transform(Matrix.Translation(p + V((x * .3, .014, -.075)))); add(K_, H)
    # masque antipoussière descendu sous le menton, écharpe
    sc = K.scarf(S, B['neck_01'] + V((0, -.010, -.008)), .056, 'WL_ClothSand', 3, .045, seed=22, thick=.015); add(sc); S.add(sc)
    vs = K.shell('Vest', c.P['cloth_female_casualsuit01'], lambda p, n: B['spine_02'].z < p.z < B['neck_01'].z - .035 and abs(p.x) < .175 and not (p.y < 0 and abs(p.x) < .035 + max(0, p.z - 1.2) * .15), .012, 'WL_CanvasGreen', .004, 4, .004, 20); add(vs); S.add(vs)
    # harnais à jerricans
    q = on_back(c, jerry('WL_PaintBlue', .17, .27, .10), 1.20, .095, .065); on_back(c, jerry('WL_PaintWhite', .17, .27, .10), 1.20, -.095, .065); O = []
    for z in (1.10, 1.31): O.append(K.tube('Bar', [(-.20, q + .010, z), (-.20, q + .125, z), (.20, q + .125, z), (.20, q + .010, z)], .008, 'WL_Rust', 8, True))
    for x in (-.20, .20): O.append(K.tube('Post', [(x, q + .010, 1.02), (x, q + .010, 1.42)], .008, 'WL_Rust', 8))
    O.append(K.tube('Hose', K.curve([(.06, q + .07, 1.36), (.10, q + .06, 1.44), (.20, q - .02, 1.40), (.205, q - .12, 1.22), (.19, q - .14, 1.08)], 26), .008, 'WL_Rubber', 8)); add(O, {'spine_04': .5, 'spine_05': .5})
    for sx in (1, -1): add(K.Band(S, (sx * .095, 0, B['spine_04'].z + .02), (0, 0, 1), (0, 1, 0), .24, .007, 80).ribbon('Str', 'WL_LeatherDark', .036, .006))
    bt = c.belt(m='WL_Leather', w=.042); skirt(c, bt, 'WL_ClothRust', 195, 285, .38, 11)
    for d in (322, 200):
        fl = K.lathe('Flask', [(0, -.06), (.030, -.06), (.034, -.05), (.034, .035), (.014, .055), (.014, .068), (.018, .068), (.018, .082), (0, .082)], 'WL_Steel' if d > 300 else 'WL_Brass', 18, 'Z', .002); p, n = bt.at(d); fl.data.transform(Matrix.Translation(p + V((n.x, n.y, 0)) * .038 + V((0, 0, -.06)))); add(fl, {'pelvis': .8, 'thigh_l' if p.x > 0 else 'thigh_r': .2})
    c.on_belt(bt, 15, K.pouch(.09, .11, .045, 'WL_Leather'), dz=-.05)
    for s in 'lr': c.wraps('lowerarm_' + s, 'hand_' + s, .45, 1.0, n=6, maxr=.075, w=.032, m='WL_ClothSand'); c.wraps('calf_' + s, 'foot_' + s, .5, .95, n=6, maxr=.11, w=.042)
    c.finish(); return c


def elder():
    c = P.C('VillagerElder', female=True, macro=mac(0, .85, .4, .55, R(.05, .9, .05), .45), details={'l-cheek-inner-decr': .6, 'r-cheek-inner-decr': .6, 'nose-hump-incr': .35, 'l-eye-bag-incr': .4, 'r-eye-bag-incr': .4, 'asym-mouth-1-l': .4}, skin='old_caucasian_female', brows='eyebrow006', hair='ponytail01', clothes=['female_casualsuit01', 'shoes03'])
    c.skin('T_WL_Elder_Skin_D', 'old_caucasian_female', eye='blue', hair='ponytail01', haircol=(.25, .23, .21), grey=(.42, .40, .375), tan=(.78, .63, .53), dirt=.6, seed=84, desat=.2)
    c.cloth('cloth_female_casualsuit01', 'T_WL_Elder_Cloth_D', 'female_casualsuit01', (.23, .22, .20), seed=87, desat=.97, dirt=.95, patches=12, erase_logo=(.79, .769, .085, -.20), regions=[(jeans, (.26, .20, .15))]); boots(c)
    S, B, add = c.S, c.B, c.add; H = {'head': 1}; hz = B['head'].z - 1.626
    # monocle de réparateur sur l'oeil droit
    b = K.Band(S, (0, 0, 1.672 + hz), (1, 0, .10), (0, 1, .12), .16, .003, 60); add(b.ribbon('EStrap', 'WL_LeatherDark', .013, .0025), H)
    e = K.on(S, (-.032, -.12, 1.655 + hz), (0, -1, 0), .12)[0]
    O = [K.lathe('Loupe', [(.024, .0), (.026, .012), (.022, .016), (.022, .034), (.025, .036), (.025, .042), (.019, .042), (.018, .034)], 'WL_Brass', 22, 'Y', sharp=35), K.lathe('LL', [(.0195, .034), (.010, .037), (0, .038)], 'WL_LensAmber', 20, 'Y')]
    for o in O: K.place(o, e - V((0, -1, 0)) * .002, V((-.10, -1, 0)))
    add(O, H)
    # châle épais et écharpe, colliers de capsules et d'écrous
    sh = drape_poncho(c, 'WL_ClothBlue', .40, .37, .088, tatter=.06, seed=16)
    sc = K.scarf(S, B['neck_01'] + V((0, -.010, .0)), .062, 'WL_ClothRust', 2, .045, seed=32, thick=.016); add(sc); S.add(sc)
    for k, (dz, r) in enumerate(((.17, .10), (.24, .12))):
        L = []; n0 = B['neck_01']
        for i in range(26):
            a = math.pi * i / 25; x = math.cos(a) * r; z = n0.z - .01 - math.sin(a) * dz; p, n = K.on(S, (x, -.15, z), (0, -1, .1), .25); L.append((p + n * .006, n))
        L = [q for q in L if q[0].y < -.02]; add(K.tube('Cord', [q[0] for q in L], .0022, 'WL_LeatherDark', 5))
        for i, (p, n) in enumerate(L[2:-2:2]):
            o = K.lathe('Cap', [(.005, -.002), (.011, -.002), (.011, .003), (.005, .003), (.005, -.002)], ['WL_Brass', 'WL_Steel', 'WL_PaintRed'][i % 3], 6 if i % 2 else 14, 'Y'); add(K.place(o, p + n * .003, n))
    bt = c.belt(m='WL_Leather', w=.045); skirt(c, bt, 'WL_ClothDark', 190, 350, .50, 21); skirt(c, bt, 'WL_ClothDark', 10, 170, .50, 23)
    for d, w, h, dd, m in [(215, .10, .12, .05, 'WL_LeatherRed'), (345, .11, .13, .055, 'WL_Canvas')]: c.on_belt(bt, d, K.pouch(w, h, dd, m), dz=-.05, off=.02)
    for s in 'lr': c.wraps('lowerarm_' + s, 'hand_' + s, .55, 1.0, n=5, maxr=.075, w=.032); c.wraps('calf_' + s, 'foot_' + s, .4, .95, n=7, maxr=.11, w=.045)
    c.finish(); return c
