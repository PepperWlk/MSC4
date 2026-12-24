"""Passe qualité des créatures (squelette, poids et animations inchangés).
blender -b <X>/<X>.blend -P cr_upgrade.py -- Grazer|Reaper|Worm   -> SK_*.fbx, <X>_v2.blend, Textures, Previews
Couleurs de sommets : teinte multipliée par 2 (0,5 = neutre)."""
import bpy, bmesh, sys, os, math, random
import numpy as np
from mathutils import Vector as V, kdtree, noise
ROOT = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, os.path.join(ROOT, '..', 'Characters', 'Inhabitants'))
import wl_tex as T, wl_kit as K
N = sys.argv[sys.argv.index('--') + 1]; TX = f'{ROOT}\\{N}\\Textures'; T.OUT = TX; random.seed(4)
o = next(x for x in bpy.data.objects if x.type == 'MESH' and x.name.startswith('SK_')); arm = o.modifiers[0].object; ss = T.ss
arm.data.pose_position = 'REST'; bpy.context.view_layer.update()


NEWTEX = 'tex' in sys.argv or not os.path.exists(f'{TX}\\.v2')      # textures : recalculées seulement sur demande
if not NEWTEX:
    T.fbm = lambda n, *a, **k: np.zeros((8, 8), np.float32); T.cells = lambda n, *a: (np.zeros((8, 8), np.float32),) * 3; T.save = lambda *a, **k: None; T.normal_from = lambda *a, **k: None


def coords(me):
    n = len(me.vertices); c = np.empty(n * 3, np.float32); q = c.copy(); me.vertices.foreach_get('co', c); me.vertices.foreach_get('normal', q); return c.reshape(-1, 3), q.reshape(-1, 3)
def setco(me, c): me.vertices.foreach_set('co', c.astype(np.float32).ravel()); me.update()
def nz(c, f, seed=0): return np.array([noise.noise(V(p) * f + V((seed, seed * 2.3, 0))) for p in c], np.float32)
def fb(c, f, seed=0): return nz(c, f, seed) * .6 + nz(c, f * 2.3, seed + 5) * .3 + nz(c, f * 5, seed + 9) * .15
def vmask(me, names):
    """Sommets utilisés par ces matières."""
    ix = [i for i, m in enumerate(me.materials) if m.name in names]; k = np.zeros(len(me.vertices), bool)
    for p in me.polygons:
        if p.material_index in ix: k[list(p.vertices)] = True
    return k
def edges(me): e = np.empty(len(me.edges) * 2, np.int32); me.edges.foreach_get('vertices', e); return e.reshape(-1, 2)
def lap(x, e, n):
    s = np.zeros((n,) + x.shape[1:], np.float32); d = np.zeros(n, np.float32)
    np.add.at(s, e[:, 0], x[e[:, 1]]); np.add.at(s, e[:, 1], x[e[:, 0]]); np.add.at(d, e.ravel(), 1); d = np.maximum(d, 1); return s / (d[:, None] if x.ndim > 1 else d)
def cavity(me, it=8):
    """Creux positifs, arêtes négatives, à l'échelle de `it` arêtes."""
    c, n = coords(me); e = edges(me); s = c
    for _ in range(it): s = s * .4 + lap(s, e, len(c)) * .6
    k = ((s - c) * n).sum(1); k /= np.percentile(np.abs(k), 96) + 1e-9; return np.clip(k, -1.5, 1.5)
def weights(me, names):
    ix = {o.vertex_groups[n].index for n in names if n in o.vertex_groups}; return np.array([sum(g.weight for g in v.groups if g.group in ix) for v in me.vertices], np.float32)
def put_colors(ob, col):
    me = ob.data
    for a in list(me.color_attributes): me.color_attributes.remove(a)
    a = me.color_attributes.new('Col', 'BYTE_COLOR', 'CORNER'); li = np.empty(len(me.loops), np.int32); me.loops.foreach_get('vertex_index', li)
    a.data.foreach_set('color', np.column_stack([np.clip(col, 0, 1), np.ones(len(col))]).astype(np.float32)[li].ravel()); me.color_attributes.active_color = a
def mixc(a, b, t): return a + (np.asarray(b, np.float32) - a) * np.clip(t, 0, 1)[:, None]


def material(m, D, Nn=None, tint=(1, 1, 1), rough=.7, tiling=1.0, bump=1.0):
    m = bpy.data.materials.get(m) or bpy.data.materials.new(m); m.use_nodes = True; nt = m.node_tree; nt.nodes.clear(); L = nt.links; W = nt.nodes.new
    out = W('ShaderNodeOutputMaterial'); p = W('ShaderNodeBsdfPrincipled'); L.new(p.outputs[0], out.inputs[0]); uv = W('ShaderNodeTexCoord'); mp = W('ShaderNodeMapping'); mp.inputs['Scale'].default_value = (tiling,) * 3; L.new(uv.outputs['UV'], mp.inputs[0])
    def mul(a, b):
        x = W('ShaderNodeMix'); x.data_type = 'RGBA'; x.blend_type = 'MULTIPLY'; x.clamp_result = False; x.inputs[0].default_value = 1
        for s, q in ((6, a), (7, b)):
            if isinstance(q, tuple): x.inputs[s].default_value = (*q, 1)
            else: L.new(q, x.inputs[s])
        return x.outputs[2]
    def tex(f, data):
        t = W('ShaderNodeTexImage'); t.image = bpy.data.images.load(f'{TX}\\{f}.png', check_existing=True); t.image.reload(); t.image.colorspace_settings.name = 'Non-Color' if data else 'sRGB'; L.new(mp.outputs[0], t.inputs[0]); return t.outputs[0]
    vc = W('ShaderNodeVertexColor'); vc.layer_name = 'Col'; col = mul(vc.outputs[0], tuple(2 * x for x in tint))
    if D: col = mul(tex(D, False), col)
    L.new(col, p.inputs['Base Color']); p.inputs['Roughness'].default_value = rough
    if Nn: nm = W('ShaderNodeNormalMap'); nm.inputs[0].default_value = bump; L.new(tex(Nn, True), nm.inputs['Color']); L.new(nm.outputs[0], p.inputs['Normal'])
    return m


def attach(parts, src):
    """Soude des poils au modèle : poids de la peau sous la racine, couleur fournie par sommet."""
    me = src.data; t = kdtree.KDTree(len(me.vertices))
    for v in me.vertices: t.insert(v.co, v.index)
    t.balance(); names = [g.name for g in src.vertex_groups]
    for ob in parts:
        st = ob['strand']; G = {}
        for i in range(0, len(ob.data.vertices), st):
            _, q, _ = t.find(ob.data.vertices[i].co)
            for g in me.vertices[q].groups:
                if g.weight > .01: (G.get(g.group) or G.setdefault(g.group, ob.vertex_groups.new(name=names[g.group]))).add(range(i, i + st), g.weight, 'REPLACE')
        ob.data.uv_layers[0].name = src.data.uv_layers[0].name
    for x in bpy.context.scene.objects: x.select_set(False)
    for ob in parts: ob.select_set(True)
    src.select_set(True); bpy.context.view_layer.objects.active = src; bpy.ops.object.join()


def fur_color(ob, root, tip, var=.25):
    st = ob['strand']; n = len(ob.data.vertices); t = np.repeat(np.arange(st // 2), 2)[np.arange(n) % st] / (st // 2 - 1); r = np.repeat(np.random.default_rng(1).uniform(1 - var, 1 + var, n // st + 1), st)[:n]
    put_colors(ob, mixc(np.tile(np.array(root, np.float32), (n, 1)), tip, t.astype(np.float32)) * r[:, None])


def modifier(kind, **k):
    m = o.modifiers.new('tmp', kind)
    for a, b in k.items(): setattr(m, a, b)
    for x in bpy.context.scene.objects: x.select_set(False)
    o.hide_set(False); o.select_set(True); bpy.context.view_layer.objects.active = o; bpy.ops.object.modifier_move_to_index(modifier=m.name, index=0); bpy.ops.object.modifier_apply(modifier=m.name)


# ====================================================================== BROUTEUR
def grazer():
    n = 2048 if NEWTEX else 8                                    # cuir d'éléphant : grands plis, pavage de petites écailles, grain
    f = T.fbm(n, 5, 7, 3); a, e, i = T.cells(n, 15, 5); a2, e2, i2 = T.cells(n, 46, 6); a3, e3, i3 = T.cells(n, 120, 7); g = T.fbm(n, 60, 4, 8); w = T.fbm(n, 3, 4, 9)
    big = ss(.10, .0, e) * (.35 + .65 * ss(.35, .6, w)); mid = ss(.16, .0, e2); sm = ss(.22, .0, e3)
    T.normal_from('T_Grazer_Hide_N', -big * 1.0 - mid * .55 - sm * .22 + (1 - a2) * .30 + g * .15 + f * .5, 3.2)
    L = .50 + .16 * (f - .5) + .10 * (i2 - .5) + .06 * (i3 - .5) + .08 * (g - .5) - .13 * big - .10 * mid - .04 * sm
    c = np.dstack([L * 1.0, L * .86, L * .70]); c = T.lerp(c, np.dstack([L * .92, L * .84, L * .76]), ss(.4, .7, T.fbm(n, 4, 5, 11))); T.save('T_Grazer_Hide_D', c.astype(np.float32))
    s = 512 if NEWTEX else 8; yy, xx = np.mgrid[0:s, 0:s].astype(np.float32) / s - .5; r = np.hypot(xx, yy); th = np.arctan2(yy, xx); fi = .5 + .5 * np.sin(th * 46 + 5 * np.sin(th * 9)) * np.sin(th * 23 + r * 60)
    ir = np.array([.46, .25, .07]) * (.55 + .7 * fi * ss(.05, .3, r))[..., None]; ir *= (1 - .75 * ss(.23, .30, r))[..., None]; sc = np.array([.20, .13, .09]) * (1 - .5 * ss(.35, .5, r))[..., None]
    ey = T.lerp(ir, np.broadcast_to(sc, ir.shape), ss(.285, .31, r)); pu = 1 - ss(.0, .02, np.maximum(np.abs(xx) - .175, np.abs(yy) - .055 * np.sqrt(np.clip(1 - (xx / .2) ** 2, .05, 1)))); T.save('T_Grazer_Eye_D', T.lerp(ey, np.zeros_like(ey) + .008, pu).astype(np.float32))
    # yeux : un peu plus gros, projetés à plat sur l'iris
    me = o.data; k = vmask(me, ['M_GrazerEye']); c, nn = coords(me); uv = me.uv_layers.active.data
    for sx in (1, -1):
        s_ = k & (c[:, 0] * sx > 0); ce = (c[s_].max(0) + c[s_].min(0)) / 2; R = (c[s_].max(0) - c[s_].min(0)).max() / 2; ax = V((sx * .93, -.36, .12)).normalized(); up = (V((0, .25, 1)) - ax * ax.dot(V((0, .25, 1)))).normalized(); rt = up.cross(ax)
        c[s_] = ce + (c[s_] - ce) * 1.10 - np.array(ax) * .0035; ids = set(np.nonzero(s_)[0])
        for p in me.polygons:
            if p.vertices[0] in ids:
                for l in p.loop_indices: d = V(c[me.loops[l].vertex_index] - ce) / (R * 1.10); q = (.5 + d.dot(rt) * .40, .5 + d.dot(up) * .40) if d.dot(ax) > 0 else (.02, .02); uv[l].uv = q
    # bourrelets et muscles : plis du cou, côtes, omoplates, peau lâche
    h = vmask(me, ['M_GrazerHide']) & ~k; x, y, z = c.T; f1 = fb(c, 4, 1); side = ss(.10, .30, np.abs(x))
    neck = ss(.35, .0, np.abs(y + .82)); d = neck * .013 * np.sin(y * 62 + z * 16 + f1 * 7) + side * ss(1.0, .9, z * 0 + np.abs(y - .25) * 1.6) * ss(.95, 1.15, z) * ss(1.75, 1.5, z) * .011 * np.sin(y * 34 + z * 5 + f1 * 2)
    d += .012 * fb(c, 9, 3) + ss(.75, .45, z) * .004 * np.sin(z * 95 + f1 * 9); far = ss(.05, .13, np.linalg.norm(np.abs(c) * [1, 0, 0] + c * [0, 1, 1] - np.array([.2, -1.28, 1.2]), axis=1))
    setco(me, c + nn * (d * h * far)[:, None])
    modifier('DECIMATE', ratio=.52, use_collapse_triangulate=False)
    me = o.data; c, nn = coords(me); x, y, z = c.T; H = vmask(me, ['M_GrazerHide']); cv = cavity(me, 10); f1 = fb(c, 2.2, 1); f2 = fb(c, 8, 4)
    col = np.tile(np.array([.40, .37, .33], np.float32), (len(c), 1)); up = nn[:, 2]
    col = mixc(col, (.17, .135, .11), ss(1.35, 2.0, z + .22 * f1) * .85 * ss(-.3, .5, up + .5)); col = mixc(col, (.62, .54, .43), ss(.1, -.7, up) * ss(.7, 1.0, z) * ss(-.9, -.6, y) * .75)      # dos sombre, ventre clair
    col = mixc(col, (.15, .12, .10), ss(.80, .42, z + .12 * f1) * .8 * (np.abs(x) > .2)); col = mixc(col, (.60, .47, .31), ss(.45, .10, z + .1 * f2) * .55)                                       # bas de pattes sombres puis poussiéreux
    st = ss(.55, .85, np.sin(y * 13 + z * 3.2 + f1 * 3.4) * .5 + .5) * ss(-.55, -.2, y) * ss(1.45, 1.1, y) * ss(.9, 1.1, z) * ss(1.85, 1.55, z); col = mixc(col, (.16, .12, .095), st * .55)      # rayures estompées du flanc
    head = np.linalg.norm(c - np.array([0, -1.62, .82]), axis=1); col = mixc(col, (.13, .095, .085), ss(.34, .14, head + .05 * f2) * .9)                                                        # mufle
    eye = np.linalg.norm(np.stack([np.abs(x) - .20, y + 1.28, z - 1.2], 1), axis=1); col = mixc(col, (.09, .07, .06), ss(.12, .06, eye) * .9)
    col *= (1 - .55 * ss(.15, 1.1, cv) + .30 * ss(-.15, -1.1, cv))[:, None] * (1 + .35 * f2)[:, None]
    ho = vmask(me, ['M_GrazerHorn']); r = np.abs(x); tip = ss(.25, .60, r) * (z > 1.2); hc = mixc(np.tile(np.array([.46, .40, .32], np.float32), (len(c), 1)), (.08, .065, .055), np.where(ho, tip, 0)) * (1 - .5 * ss(.1, 1, cv))[:, None]; col[ho] = hc[ho]
    col[vmask(me, ['M_GrazerHoof'])] = (.22, .19, .17); col[vmask(me, ['M_GrazerEye'])] = .5; put_colors(o, col)
    material('M_GrazerHide', 'T_Grazer_Hide_D', 'T_Grazer_Hide_N', rough=.82, tiling=1.6); material('M_GrazerHorn', 'T_Grazer_Horn_D', 'T_Grazer_Horn_N', rough=.5, tiling=3); material('M_GrazerHoof', 'T_Grazer_Horn_D', 'T_Grazer_Horn_N', rough=.6, tiling=2); material('M_GrazerEye', 'T_Grazer_Eye_D', tint=(.42, .36, .36), rough=.05); material('M_GrazerFur', None, rough=.85)
    # crinière du front au garrot, barbiche, fanon, touffe de queue, poil ras sur la bosse
    hide = me.materials.find('M_GrazerHide'); HF = {p.index for p in me.polygons if p.material_index == hide}
    class Src: pass
    S = Src(); S.data = Src(); S.data.vertices = me.vertices; S.data.polygons = [p for p in me.polygons if p.index in HF]; P = []
    def grow(name, pred, cnt, dr, ln, wd, root, tip, droop=.6, jit=.35, clump=.75, per=16, seg=4, lf=lambda q: 1):
        R = [(q - m * .004, dr(q, m), lf(q)) for q, m in K.scatter(S, pred, cnt, len(P) + 1)]; ob = K.strands(name, R, 'M_GrazerFur', ln, wd, seg, droop, jit, len(P) + 3, .06, clump, per); fur_color(ob, root, tip); P.append(ob); print(name, len(ob.data.vertices))
    dk, lt = (.030, .020, .015), (.17, .115, .070)
    grow('Mane', lambda p, m: ss(.13, .05, abs(p.x)) * (m.z > .15) * (-1.22 < p.y < .15) * (p.z > 1.3), 5200, lambda q, m: m * .55 + V((q.x * 5, .55, .10)), .20, .0022, dk, lt, .75, lf=lambda q: .45 + .6 * float(ss(-1.2, -.7, q.y)) * float(ss(.15, -.25, q.y)))
    grow('Dewlap', lambda p, m: 1 * (abs(p.x) < .07 and m.z < -.1 and -1.35 < p.y < -.55 and p.z > .7), 2000, lambda q, m: V((q.x * 2, .25, -1)), .17, .0020, dk, lt, .2, .3)
    grow('Ridge', lambda p, m: ss(.10, .03, abs(p.x)) * (m.z > .6) * (.15 <= p.y < 1.4), 1500, lambda q, m: m * .35 + V((0, .8, 0)), .085, .0019, dk, lt, .4)
    grow('Tail', lambda p, m: 1 * (p.y > 1.45 and p.z < 1.12), 900, lambda q, m: m * .25 + V((0, .1, -1)), .30, .0022, dk, lt, .1, .22)
    attach(P, o)


# ====================================================================== FAUCHEUR
def reaper():
    n = 2048 if NEWTEX else 8
    f = T.fbm(n, 5, 7, 21); f2 = T.fbm(n, 18, 6, 22); a, e, i = T.cells(n, 34, 23); a2, e2, i2 = T.cells(n, 150, 24); g = T.fbm(n, 90, 3, 25); tub = ss(.28, .05, a) * (i > .45); pit = ss(.33, .08, a2) * (i2 > .35)
    yy, xx = np.mgrid[0:n, 0:n].astype(np.float32) / n; gr = .5 + .5 * np.sin((yy + .012 * np.roll(f, 300, 1) + .006 * f2) * 2 * np.pi * 70)
    T.normal_from('T_Chitin_N', f * .9 + tub * .55 - pit * .30 + gr * .16 + g * .10 - ss(.05, 0, e) * .35, 3.0)
    k = np.clip(f * .55 + f2 * .45, 0, 1); c = T.lerp(np.broadcast_to(np.array([.36, .20, .085]), (n, n, 3)), np.broadcast_to(np.array([.60, .39, .17]), (n, n, 3)), ss(.25, .75, k)); c = T.lerp(c, np.broadcast_to(np.array([.13, .065, .035]), c.shape), ss(.62, .80, f2) * .75)
    c = T.lerp(c, np.broadcast_to(np.array([.70, .52, .28]), c.shape), tub * .45); c = c * (1 - .45 * pit - .30 * ss(.05, 0, e) + .12 * (gr - .5) + .25 * (g - .5))[..., None]; T.save('T_Chitin_D', c.astype(np.float32))
    modifier('SUBSURF', levels=1, uv_smooth='PRESERVE_CORNERS'); me = o.data; c, nn = coords(me); ch = vmask(me, ['M_Chitin', 'M_ChitinDark']) & ~vmask(me, ['M_ReaperEye']); U = np.full(len(c), -1, np.float32); A = np.zeros(len(c), np.float32); new = c.copy()
    for b in arm.data.bones:                    # pattes : fini les saucisses, galbe + nervures en long
        if not (b.name.startswith('leg') or b.name.startswith('scythe')) or b.name not in o.vertex_groups: continue
        w = weights(me, [b.name]) > .6; s = w & ch
        if s.sum() < 20: continue
        h, t = np.array(b.head_local), np.array(b.tail_local); ax = (t - h) / np.linalg.norm(t - h); u = ((c[s] - h) @ ax) / np.linalg.norm(t - h); q = h + np.outer(u * np.linalg.norm(t - h), ax); r = c[s] - q
        e1 = np.cross(ax, [0, 1, 0] if abs(ax[1]) < .9 else [1, 0, 0]); e1 /= np.linalg.norm(e1); e2 = np.cross(ax, e1); an = np.arctan2(r @ e2, r @ e1); U[s] = u; A[s] = an
        if b.name.startswith('leg') and not b.name.endswith('_0'):
            pr = 1.02 - .34 * ss(.10, .55, u) + .12 * ss(.72, .97, u); new[s] = q + r * (pr * (1 + .085 * np.abs(np.cos(an * 2.5)) ** 3 * ss(.02, .15, u) * ss(1, .85, u) - .03))[:, None]
    f1 = nz(c, 26, 2); soft = vmask(me, ['M_ReaperSoft']); body = (U < 0) & ch
    new += nn * ((.0045 * f1 + .004 * nz(c, 9, 7)) * body)[:, None]; setco(me, new); c, nn = coords(me); cv = cavity(me, 5); f2 = fb(c, 6, 3); ln = o.data
    dark = vmask(me, ['M_ChitinDark']); col = np.tile(np.array([.34, .40, .50], np.float32), (len(c), 1)); up = nn[:, 2]
    col = mixc(col, (.15, .10, .085), ss(-.1, .75, up + .35 * f2) * body * .72); col = mixc(col, (.58, .62, .66), ss(-.2, -.8, up) * body * .6)
    leg = U >= 0; bd = np.maximum(ss(.22, .0, U), ss(.80, 1.0, U)) * leg; col = mixc(col, (.10, .065, .055), bd * .85); col = mixc(col, (.16, .10, .08), (ss(.45, .80, np.sin(U * 24 + f2 * 3) * .5 + .5) * leg * ~dark) * .45)
    col[dark] *= (.42, .36, .34); col = mixc(col, (.50, .50, .50), (weights(me, ['scythe_l_2', 'scythe_r_2']) > .5) * ss(.35, 1.0, U) * .0 + ss(-.5, -1.2, cv) * .30)
    tipm = np.zeros(len(c), np.float32)
    for s_ in 'lr': tipm = np.maximum(tipm, weights(me, [f'scythe_{s_}_2', f'mand_{s_}']) > .5)
    col = mixc(col, (.055, .035, .03), tipm * .8); col[soft] = (.20, .12, .10); col = mixc(col, (.60, .48, .33), ss(.40, .02, c[:, 2] + .08 * f2) * .5)
    col *= (1 - .62 * ss(.10, 1.0, cv))[:, None] * (1 + .30 * f2)[:, None]; ey = vmask(me, ['M_ReaperEye']); col[ey] = .5; put_colors(o, col)
    material('M_Chitin', 'T_Chitin_D', 'T_Chitin_N', rough=.42, tiling=1.0); material('M_ChitinDark', 'T_Chitin_D', 'T_Chitin_N', rough=.34, tiling=1.0); material('M_ReaperSoft', 'T_Chitin_D', 'T_Chitin_N', rough=.75, tiling=2); material('M_ReaperEye', 'T_ReaperEye_D', 'T_ReaperEye_N', tint=(.22, .16, .18), rough=.08, tiling=4); material('M_ReaperHair', None, rough=.6)
    chi = {i for i, m in enumerate(me.materials) if m.name in ('M_Chitin', 'M_ReaperSoft')}
    class Src: pass
    S = Src(); S.data = Src(); S.data.vertices = me.vertices; S.data.polygons = [p for p in me.polygons if p.material_index in chi]; vu = U; P = []
    kd = kdtree.KDTree(len(c)); [kd.insert(q, j) for j, q in enumerate(c)]; kd.balance(); dn = {b.name: (b.tail_local - b.head_local).normalized() for b in arm.data.bones}; gn = [g.name for g in o.vertex_groups]
    def axis(q): v = me.vertices[kd.find(q)[1]]; return dn.get(gn[max(v.groups, key=lambda g: g.weight).group], V((0, 0, -1)))
    def hair(name, pred, cnt, ln, wd, lean, jit=.45):
        R = [(q - m * .002, m + axis(q) * lean, 1) for q, m in K.scatter(S, pred, cnt, len(P) + 5)]; ob = K.strands(name, R, 'M_ReaperHair', ln, wd, 3, .12, jit, len(P) + 2); fur_color(ob, (.020, .012, .009), (.16, .085, .04)); P.append(ob); print(name, len(ob.data.vertices))
    isleg = lambda p: abs(p.x) > .42
    hair('Setae', lambda p, m: 1.0 if isleg(p) else 0, 5200, .055, .0011, .9); hair('LongSetae', lambda p, m: 1.0 if isleg(p) else 0, 700, .13, .0016, .6)
    hair('BodyHair', lambda p, m: .5 + .5 * (m.z < .2) if not isleg(p) and p.y < .5 else 0, 3200, .040, .0010, .2); hair('Rump', lambda p, m: 1 if p.y > 1.0 else 0, 1500, .07, .0013, .8)
    attach(P, o)


# ====================================================================== VER
def worm():
    n = 2048 if NEWTEX else 8; f = T.fbm(n, 5, 6, 31); f2 = T.fbm(n, 16, 6, 32); w = T.fbm(n, 6, 5, 33); v1 = 1 - np.abs(T.fbm(n, 7, 6, 34) * 2 - 1); vein = ss(.93, .995, v1); a, e, i = T.cells(n, 60, 35); bump = ss(.5, .1, a); yy = np.mgrid[0:n, 0:n][0].astype(np.float32) / n; fold = .5 + .5 * np.sin((yy + .03 * w) * 2 * np.pi * 26)
    T.normal_from('T_Worm_Flesh_N', fold * .75 + bump * .28 + vein * .55 + f * .6, 3.2); c = T.lerp(np.broadcast_to(np.array([.40, .10, .085]), (n, n, 3)), np.broadcast_to(np.array([.62, .27, .22]), (n, n, 3)), ss(.25, .75, f * .5 + fold * .5)); c = T.lerp(c, np.broadcast_to(np.array([.24, .045, .075]), c.shape), vein * .75); c = c * (.86 + .28 * f2 + .10 * bump)[..., None]; T.save('T_Worm_Flesh_D', c.astype(np.float32))
    me = o.data; c, nn = coords(me); hide, flesh, tooth, plate = (vmask(me, [m]) for m in ('M_WormHide', 'M_WormFlesh', 'M_WormTooth', 'M_WormPlate2')); f1 = fb(c, 3, 1); f3 = fb(c, 10, 2)
    d = (.020 * f3 + .012 * np.sin(c[:, 0] * 9 + f1 * 5)) * plate * ~hide + (.010 * f3) * (hide & ~plate & ~flesh); setco(me, c + nn * d[:, None]); c, nn = coords(me); cv = cavity(me, 6); up = nn[:, 2]; ang = np.arctan2(c[:, 0], c[:, 2])
    col = np.tile(np.array([.44, .39, .33], np.float32), (len(c), 1)); col = mixc(col, (.24, .17, .125), ss(-.2, .5, c[:, 2] + .2 * f1) * .65); col = mixc(col, (.74, .64, .50), ss(-.05, -.45, c[:, 2]) * .7)
    pc = mixc(np.tile(np.array([.26, .19, .14], np.float32), (len(c), 1)), (.085, .062, .055), ss(.45, .80, np.sin(c[:, 1] * 5.2 + f1 * 3) * .5 + .5) * .75); pc = mixc(pc, (.62, .50, .34), ss(.1, .75, f1 + .4 * up) * .55); col[plate] = pc[plate]
    col = mixc(col, (.17, .07, .06), ss(.35, -.35, c[:, 1]) * hide * ss(.2, -.4, up + f3) * .5); col *= (1 - .60 * ss(.1, 1.0, cv) + .35 * ss(-.2, -1.1, cv))[:, None]
    dep = ss(-.7, 1.2, c[:, 1]); fl = mixc(np.tile(np.array([.29, .40, .42], np.float32), (len(c), 1)), (.10, .045, .055), dep * .9) * (1 - .45 * ss(.1, 1, cv))[:, None]; col[flesh] = fl[flesh]
    kd = kdtree.KDTree(int(flesh.sum())); [kd.insert(c[j], j) for j in np.nonzero(flesh)[0]]; kd.balance(); ti = np.nonzero(tooth)[0]; ds = np.array([kd.find(c[j])[2] for j in ti], np.float32); tc = mixc(np.tile(np.array([.20, .10, .06], np.float32), (len(ti), 1)), (.40, .35, .27), ss(.004, .11, ds)) * (1 + .3 * f3[ti])[:, None]; col[ti] = tc
    col *= (1 + .28 * f3)[:, None]; put_colors(o, col)
    material('M_WormHide', 'T_Worm_Hide_D', 'T_Worm_Hide_N', rough=.78, tiling=2.6, bump=1.3); material('M_WormPlate2', 'T_Worm_Hide_D', 'T_Worm_Hide_N', rough=.55, tiling=1.5, bump=1.5); material('M_WormFlesh', 'T_Worm_Flesh_D', 'T_Worm_Flesh_N', rough=.24, tiling=1.6); material('M_WormTooth', None, rough=.35); material('M_WormBristle', None, rough=.6)
    pi = [i for i, m in enumerate(me.materials) if m.name == 'M_WormPlate2'] ; hi = [i for i, m in enumerate(me.materials) if m.name == 'M_WormHide']
    class Src: pass
    P = []
    for nm, ix, pred, cnt, ln, wd, lean in (('Bristle', pi, lambda p, m: 1.0 * (m.z > .1), 1500, .17, .0045, .9), ('SideCilia', hi, lambda p, m: ss(-.25, -.05, p.z) * ss(.30, .10, p.z) * (abs(p.x) > .25) * (p.y > .5), 3800, .13, .0030, .5), ('Lips', hi, lambda p, m: 1.0 * (p.y < -.05), 1500, .10, .0030, -.9)):
        S = Src(); S.data = Src(); S.data.vertices = me.vertices; S.data.polygons = [p for p in me.polygons if p.material_index in ix]
        ob = K.strands(nm, [(q - m * .004, m + V((0, lean, 0)), 1) for q, m in K.scatter(S, pred, cnt, len(P) + 2)], 'M_WormBristle', ln, wd, 3, .10, .45, len(P), .05, .5, 6); fur_color(ob, (.035, .022, .017), (.24, .16, .09)); P.append(ob); print(nm, len(ob.data.vertices))
    attach(P, o)


dict(Grazer=grazer, Reaper=reaper, Worm=worm)[N](); me = o.data; open(f'{TX}\\.v2', 'w').close()
for p in me.polygons: p.use_smooth = True
bpy.ops.object.vertex_group_limit_total(group_select_mode='ALL', limit=4); bpy.ops.object.vertex_group_normalize_all(lock_active=False)
print('BILAN', N, 'sommets', len(me.vertices), 'tris', sum(len(p.vertices) - 2 for p in me.polygons), 'sans poids', sum(not v.groups for v in me.vertices), [m.name for m in me.materials])
fbx = f'{ROOT}\\{N}\\SK_{dict(Worm="SandWorm").get(N, N)}.fbx'; act = arm.animation_data and arm.animation_data.action
if arm.animation_data: arm.animation_data.action = None
for x in bpy.context.scene.objects: x.select_set(False)
arm.hide_set(False); arm.select_set(True); o.select_set(True); bpy.context.view_layer.objects.active = arm
bpy.ops.export_scene.fbx(filepath=fbx, use_selection=True, object_types={'ARMATURE', 'MESH'}, add_leaf_bones=False, bake_anim=False, mesh_smooth_type='FACE', use_armature_deform_only=False, axis_forward='-Y', axis_up='Z', path_mode='STRIP', colors_type='LINEAR',
                         apply_scale_options='FBX_SCALE_UNITS' if N == 'Grazer' else 'FBX_SCALE_NONE')
arm.data.pose_position = 'POSE'
if arm.animation_data and act: arm.animation_data.action = act
bpy.ops.wm.save_as_mainfile(filepath=f'{ROOT}\\{N}\\{N}_v2.blend', copy=True)
# --- aperçus
arm.data.pose_position = 'REST'; sc = bpy.context.scene
for x in bpy.data.objects:
    if x.type in ('LIGHT', 'CAMERA') or x.name == 'Ground': x.hide_render = True
def sun(e, c, r): d = bpy.data.lights.new('s', 'SUN'); d.energy = e; d.color = c; q = bpy.data.objects.new('s', d); q.rotation_euler = [math.radians(a) for a in r]; sc.collection.objects.link(q)
sun(3.6, (1, .87, .7), (48, 0, 38)); sun(.8, (.7, .8, 1), (65, 0, -100)); w = bpy.data.worlds.new('w'); sc.world = w; w.use_nodes = True; b = next(q for q in w.node_tree.nodes if q.type == 'BACKGROUND'); b.inputs[0].default_value = (.42, .36, .29, 1); b.inputs[1].default_value = .75
sc.render.engine = 'BLENDER_EEVEE'; sc.eevee.taa_render_samples = 24; sc.render.resolution_x, sc.render.resolution_y = 1000, 750; sc.render.resolution_percentage = 100; sc.render.image_settings.file_format = 'PNG'; cd = bpy.data.cameras.new('c'); cd.lens = 50; cam = bpy.data.objects.new('c', cd); sc.collection.objects.link(cam); sc.camera = cam
SH = dict(Grazer=[((0, -.1, 1.1), (.8, -1, .2), 5.2), ((.05, -1.35, 1.1), (.85, -1, .12), 1.9)], Reaper=[((0, .2, .85), (.75, -1, .25), 5.0), ((0, -.75, 1.05), (.6, -1, .2), 2.1)], Worm=[((0, 3.6, 0), (.9, -1, .35), 13), ((0, .3, .1), (.55, -1, .2), 4.2)])[N]
for (t, d, k), g in zip(SH, ('full', 'head')): t = V(t); p = t + V(d).normalized() * k; cam.location = p; cam.rotation_euler = (t - p).to_track_quat('-Z', 'Y').to_euler(); sc.render.filepath = f'{ROOT}\\Previews\\{N}_{g}.png'; bpy.ops.render.render(write_still=True)
