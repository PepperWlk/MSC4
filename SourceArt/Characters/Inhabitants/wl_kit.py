"""Kit post-apo : pièces d'équipement posées sur la surface du personnage (mètres, avant = -Y)."""
import bpy, bmesh, math, random
import numpy as np
from mathutils import Vector, Matrix, noise
from mathutils.bvhtree import BVHTree

V = Vector
UP = V((0, 0, 1))
NOMAD = r"D:\Program Files\GitHub\MSC4\SourceArt\Characters\Nomad\Textures"
OWN = r"D:\Program Files\GitHub\MSC4\SourceArt\Characters\Inhabitants\Textures"
MATS = {}          # nom -> description (relue par l'import Unreal)


# ------------------------------------------------------------------ matières
def img(path, data=False):
    im = bpy.data.images.load(path, check_existing=True)
    im.colorspace_settings.name = 'Non-Color' if data else 'sRGB'
    return im


def material(name, D=None, N=None, R=None, M=None, tint=(1, 1, 1), rough=.85, metal=0.0, tiling=1.0, kind='cloth', alpha=False, bump=1.0, paint=(.02, .017, .015)):
    if name in MATS and name in bpy.data.materials:
        return bpy.data.materials[name]
    MATS[name] = dict(D=D, N=N, R=R, M=M, tint=list(tint), rough=rough, metal=metal, tiling=tiling, kind=kind, alpha=alpha, bump=bump, paint=list(paint))
    m = bpy.data.materials.get(name) or bpy.data.materials.new(name)
    m.use_nodes = True
    nt = m.node_tree; nt.nodes.clear(); L = nt.links
    out = nt.nodes.new('ShaderNodeOutputMaterial'); p = nt.nodes.new('ShaderNodeBsdfPrincipled')
    L.new(p.outputs[0], out.inputs[0])
    uv = nt.nodes.new('ShaderNodeTexCoord'); mp = nt.nodes.new('ShaderNodeMapping')
    mp.inputs['Scale'].default_value = (tiling,) * 3; L.new(uv.outputs['UV'], mp.inputs[0])

    def tex(path, data):
        t = nt.nodes.new('ShaderNodeTexImage'); t.image = img(path, data); L.new(mp.outputs[0], t.inputs[0]); return t

    def mul(sock, c):
        x = nt.nodes.new('ShaderNodeMix'); x.data_type = 'RGBA'; x.blend_type = 'MULTIPLY'; x.inputs[0].default_value = 1
        L.new(sock, x.inputs[6]); x.inputs[7].default_value = (*c, 1); return x.outputs[2]
    if D:
        d = tex(D, False); col = mul(d.outputs[0], tint)
        if alpha:
            L.new(d.outputs[1], p.inputs['Alpha'])
    else:
        rgb = nt.nodes.new('ShaderNodeRGB'); rgb.outputs[0].default_value = (*tint, 1); col = rgb.outputs[0]
    vc = nt.nodes.new('ShaderNodeVertexColor'); vc.layer_name = 'Col'
    sep = nt.nodes.new('ShaderNodeSeparateColor'); L.new(vc.outputs[0], sep.inputs[0])
    mx = nt.nodes.new('ShaderNodeMix'); mx.data_type = 'RGBA'
    if kind == 'skin':          # G = barbe de trois jours
        nz = nt.nodes.new('ShaderNodeTexNoise'); nz.inputs['Scale'].default_value = 900; L.new(uv.outputs['Object'], nz.inputs[0])
        a = nt.nodes.new('ShaderNodeMath'); a.operation = 'MULTIPLY'; a.use_clamp = True
        L.new(sep.outputs[1], a.inputs[0]); L.new(nz.outputs[0], a.inputs[1])
        a2 = nt.nodes.new('ShaderNodeMath'); a2.operation = 'MULTIPLY'; a2.use_clamp = True; L.new(a.outputs[0], a2.inputs[0]); a2.inputs[1].default_value = 1.5
        L.new(a2.outputs[0], mx.inputs[0]); mx.inputs[7].default_value = (.03, .024, .02, 1)
    else:                       # R = poussière du désert
        L.new(sep.outputs[0], mx.inputs[0]); mx.inputs[7].default_value = (.25, .18, .112, 1)
    L.new(col, mx.inputs[6]); res = mx.outputs[2]
    if kind == 'skin':          # B = peinture de guerre
        mp2 = nt.nodes.new('ShaderNodeMix'); mp2.data_type = 'RGBA'; L.new(sep.outputs[2], mp2.inputs[0]); L.new(res, mp2.inputs[6]); mp2.inputs[7].default_value = (*paint, 1); res = mp2.outputs[2]
    L.new(res, p.inputs['Base Color'])
    p.inputs['Roughness'].default_value = rough; p.inputs['Metallic'].default_value = metal
    if R:
        L.new(tex(R, True).outputs[0], p.inputs['Roughness'])
    if M:
        L.new(tex(M, True).outputs[0], p.inputs['Metallic'])
    if N:
        nm = nt.nodes.new('ShaderNodeNormalMap'); nm.inputs['Strength'].default_value = bump
        L.new(tex(N, True).outputs[0], nm.inputs['Color']); L.new(nm.outputs[0], p.inputs['Normal'])
    return m


def _n(k, s): return f"{NOMAD}\\T_Nomad_{k}_{s}.png"


def kit_materials():
    n = _n
    material('WL_Leather', n('Leather', 'D'), n('Leather', 'N'), n('Leather', 'R'), tint=(.85, .78, .72))
    material('WL_LeatherDark', n('Leather', 'D'), n('Leather', 'N'), n('Leather', 'R'), tint=(.38, .33, .31))
    material('WL_LeatherRed', n('Leather', 'D'), n('Leather', 'N'), n('Leather', 'R'), tint=(1.0, .55, .42))
    material('WL_Rubber', n('Rubber', 'D'), n('Rubber', 'N'), n('Rubber', 'R'), tint=(.8, .77, .74))
    me = lambda s: OWN + "\\T_WL_Metal_" + s + ".png"
    material('WL_Rust', me('D'), me('N'), me('R'), me('M'), tint=(1.0, .92, .85), kind='metal')
    material('WL_Steel', me('D'), me('N'), None, None, tint=(1.25, 1.25, 1.25), rough=.40, metal=.85, kind='metal', bump=.6)
    material('WL_Brass', me('D'), me('N'), None, None, tint=(2.1, 1.35, .55), rough=.36, metal=.9, kind='metal', bump=.5)
    material('WL_Canvas', n('Canvas', 'D'), n('Canvas', 'N'), tint=(.85, .8, .7), rough=.92)
    material('WL_CanvasGreen', n('Canvas', 'D'), n('Canvas', 'N'), tint=(.45, .5, .33), rough=.92)
    material('WL_Wraps', n('Wraps', 'D'), n('Wraps', 'N'), tint=(.78, .72, .62), rough=.95)
    for k, t in dict(Sand=(1.75, 1.5, 1.12), Ochre=(2.1, 1.22, .55), Rust=(1.75, .62, .36), Grey=(1.0, .97, .92), Blue=(.70, .88, .98), Olive=(.95, .95, .55), Dark=(.42, .37, .34)).items():
        material('WL_Cloth' + k, n('Cloth', 'D'), n('Cloth', 'N'), tint=t, rough=.95)
    p, pm = OWN + r"\T_WL_Paint_D.png", OWN + r"\T_WL_Paint_M.png"
    for k, t in dict(Yellow=(.92, .50, .08), Red=(.52, .065, .035), White=(.80, .74, .62), Green=(.17, .25, .16), Blue=(.10, .20, .29)).items():
        material('WL_Paint' + k, p, me('N'), None, pm, tint=t, rough=.55, kind='metal', bump=.6)
    material('WL_Lens', None, tint=(.02, .025, .02), rough=.06, metal=.0, kind='glass')
    material('WL_LensAmber', None, tint=(.22, .08, .01), rough=.08, metal=.0, kind='glass')
    material('WL_Bone', None, tint=(.52, .44, .31), rough=.7)


def mat(n): return bpy.data.materials[n]


# ------------------------------------------------------------------ outils mesh
def obj(name, bm, material_name, smooth=True, uv=.35, sharp=None):
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    me = bpy.data.meshes.new(name); bm.to_mesh(me); bm.free()
    o = bpy.data.objects.new(name, me); bpy.context.scene.collection.objects.link(o)
    me.materials.append(mat(material_name))
    for p in me.polygons: p.use_smooth = smooth
    if smooth and sharp:
        me.set_sharp_from_angle(angle=math.radians(sharp))
    if uv: box_uv(o, uv)
    return o


def box_uv(o, size=.35):
    """UV par projection cubique : tous les 'size' mètres la texture se répète."""
    me = o.data
    l = me.uv_layers.active or me.uv_layers.new(name='UVMap')
    off = V((random.random(), random.random()))
    for p in me.polygons:
        n = p.normal; a = max(range(3), key=lambda i: abs(n[i]))
        i, j = [(1, 2), (0, 2), (0, 1)][a]
        for li in p.loop_indices:
            c = me.vertices[me.loops[li].vertex_index].co
            l.data[li].uv = (c[i] / size + off.x, c[j] / size + off.y)


def apply_mods(o):
    dg = bpy.context.evaluated_depsgraph_get(); dg.update()
    me = bpy.data.meshes.new_from_object(o.evaluated_get(dg)); old = o.data
    o.modifiers.clear(); o.data = me; bpy.data.meshes.remove(old)
    return o


def solid(o, t, offset=1.0, bevel=0.0, smooth_iter=0):
    if smooth_iter:
        s = o.modifiers.new('s', 'SMOOTH'); s.iterations = smooth_iter
    m = o.modifiers.new('S', 'SOLIDIFY'); m.thickness = t; m.offset = offset; m.use_even_offset = False
    if bevel:
        b = o.modifiers.new('B', 'BEVEL'); b.width = bevel; b.segments = 1; b.limit_method = 'ANGLE'
    return apply_mods(o)


def frame(out, up=UP):
    out = out.normalized(); r = up.cross(out)
    if r.length < 1e-4: r = V((1, 0, 0)).cross(out)
    r.normalize(); u = out.cross(r).normalized()
    return r, u, out


def place(o, pos, out, up=UP, roll=0.0):
    """Pose un objet modélisé avec X=droite, Y=vers l'extérieur, Z=haut."""
    r, u, n = frame(out, up)
    m = Matrix((r, n, u)).transposed()
    if m.determinant() < 0: m = Matrix((-r, n, u)).transposed()
    m = m @ Matrix.Rotation(roll, 3, 'Y')
    o.data.transform(Matrix.Translation(pos) @ m.to_4x4())
    o.data.update(); return o


def box(name, w, d, h, m, bev=.004, seg=2, dent=0.0, taper=0.0, sub=0):
    b = bmesh.new(); bmesh.ops.create_cube(b, size=1)
    for v in b.verts:
        k = 1 + taper * v.co.z
        v.co = V((v.co.x * w * k, v.co.y * d * k, v.co.z * h))
    if sub: bmesh.ops.subdivide_edges(b, edges=b.edges, cuts=sub, use_grid_fill=True)
    if bev and not sub: bmesh.ops.bevel(b, geom=b.edges[:], offset=bev, segments=seg, affect='EDGES', profile=.6)
    if dent:
        s = V((random.random() * 9,) * 3)
        for v in b.verts: v.co += noise.noise_vector(v.co * 14 + s) * dent
    return obj(name, b, m, sharp=40)


def lathe(name, prof, m, seg=20, axis='Z', dent=0.0, sharp=35):
    """prof : liste (rayon, hauteur)."""
    b = bmesh.new(); rings = []
    for r, z in prof:
        rings.append([b.verts.new((r * math.cos(2 * math.pi * i / seg), r * math.sin(2 * math.pi * i / seg), z)) for i in range(seg)] if r > 1e-5 else [b.verts.new((0, 0, z))])
    for a, c in zip(rings, rings[1:]):
        for i in range(seg):
            j = (i + 1) % seg
            q = [a[i % len(a)], a[j % len(a)], c[j % len(c)], c[i % len(c)]]
            u = []
            for x in q:
                if x not in u: u.append(x)
            if len(u) > 2: b.faces.new(u)
    if axis == 'X': bmesh.ops.rotate(b, verts=b.verts, matrix=Matrix.Rotation(math.pi / 2, 3, 'Y'))
    if axis == 'Y': bmesh.ops.rotate(b, verts=b.verts, matrix=Matrix.Rotation(-math.pi / 2, 3, 'X'))
    if dent:
        s = V((random.random() * 9,) * 3)
        for v in b.verts: v.co += noise.noise_vector(v.co * 12 + s) * dent
    return obj(name, b, m, sharp=sharp)


def tube(name, pts, r, m, seg=8, closed=False, rfn=None, ridges=0, uv=.35):
    """Tuyau/câble le long de points."""
    pts = [V(p) for p in pts]; n = len(pts); b = bmesh.new(); rings = []; ref = None
    for i, p in enumerate(pts):
        t = (pts[(i + 1) % n] - pts[i - 1]) if closed else (pts[min(i + 1, n - 1)] - pts[max(i - 1, 0)])
        t.normalize()
        if ref is None: ref = t.orthogonal().normalized()
        ref = (ref - t * ref.dot(t)).normalized(); s = t.cross(ref)
        rr = r * (rfn(i / max(1, n - 1)) if rfn else 1) * (1 + (.18 if ridges and i % 2 else 0))
        rings.append([b.verts.new(p + (ref * math.cos(a) + s * math.sin(a)) * rr) for a in (2 * math.pi * k / seg for k in range(seg))])
    for i in range(n if closed else n - 1):
        A, C = rings[i], rings[(i + 1) % n]
        for k in range(seg): b.faces.new((A[k], A[(k + 1) % seg], C[(k + 1) % seg], C[k]))
    if not closed:
        b.faces.new(rings[0][::-1]); b.faces.new(rings[-1])
    return obj(name, b, m, uv=uv, sharp=50)


def curve(pts, n=24):
    """Catmull-Rom."""
    P = [V(p) for p in pts]; P = [P[0] * 2 - P[1]] + P + [P[-1] * 2 - P[-2]]; o = []
    k = len(P) - 3
    for i in range(n):
        t = i / (n - 1) * k; j = min(int(t), k - 1); t -= j; a, b, c, d = P[j:j + 4]
        o.append(.5 * ((2 * b) + (c - a) * t + (2 * a - 5 * b + 4 * c - d) * t * t + (3 * b - a - 3 * c + d) * t ** 3))
    return o


# ------------------------------------------------------------------ surface du personnage
class Surface:
    """Surface extérieure (corps + vêtements) sur laquelle on pose l'équipement."""
    def __init__(self, objs):
        self.objs = list(objs); self.build()

    def build(self):
        vs, fs = [], []
        for o in self.objs:
            k = len(vs); vs += [o.matrix_world @ v.co for v in o.data.vertices]; fs += [[k + i for i in p.vertices] for p in o.data.polygons]
        self.t = BVHTree.FromPolygons(vs, fs)

    def add(self, *o): self.objs += o; self.build()

    def far(self, c, d, maxr):
        """Dernier point touché en partant du centre."""
        d = d.normalized(); o = c.copy(); best = None; run = 0
        while run < maxr:
            h = self.t.ray_cast(o, d, maxr - run)
            if h[0] is None: break
            run = (h[0] - c).length
            if run > maxr: break
            best = run; o = h[0] + d * 1e-4; run += 1e-4
        return best

    def cast(self, p, d, dist=1.0):
        h = self.t.ray_cast(p, d.normalized(), dist)
        return h[0], h[1]

    def near(self, p):
        h = self.t.find_nearest(p); return h[0], h[1]


class Band:
    """Sangle tendue autour du corps (enveloppe convexe de la section)."""
    def __init__(self, S, c, u, v, maxr, offset=.004, n=80, squash=1.0, hull=True):
        c = V(c); u = V(u).normalized(); v = V(v); v = (v - u * v.dot(u)).normalized()
        self.c, self.u, self.v, self.ax, self.n = c, u, v, u.cross(v).normalized(), n
        P = []; last = maxr * .5
        for i in range(n):
            a = 2 * math.pi * i / n; r = S.far(c, u * math.cos(a) + v * math.sin(a), maxr) or last; last = r
            P.append((r * math.cos(a), r * math.sin(a)))
        if hull:
            H = self._hull(P); R = []
            for i in range(n):
                a = 2 * math.pi * i / n; d = (math.cos(a), math.sin(a)); r = 0
                for (x1, y1), (x2, y2) in zip(H, H[1:] + H[:1]):
                    ex, ey = x2 - x1, y2 - y1; den = d[0] * ey - d[1] * ex
                    if abs(den) < 1e-12: continue
                    t = (x1 * ey - y1 * ex) / den; s = (x1 * d[1] - y1 * d[0]) / den
                    if t > 0 and -1e-6 <= s <= 1 + 1e-6: r = max(r, t)
                R.append(r)
        else:
            R = [math.hypot(*p) for p in P]
        for _ in range(2): R = [(R[i - 1] + 2 * R[i] + R[(i + 1) % n]) / 4 for i in range(n)]
        self.pts = [c + (u * math.cos(2 * math.pi * i / n) + v * math.sin(2 * math.pi * i / n)) * (R[i] + offset) for i in range(n)]
        self.out = []
        for i in range(n):
            t = (self.pts[(i + 1) % n] - self.pts[i - 1]).normalized(); o = t.cross(self.ax)
            if o.dot(self.pts[i] - c) < 0: o = -o
            self.out.append(o.normalized())

    @staticmethod
    def _hull(P):
        P = sorted(set(P))
        def half(P):
            h = []
            for p in P:
                while len(h) > 1 and (h[-1][0] - h[-2][0]) * (p[1] - h[-2][1]) - (h[-1][1] - h[-2][1]) * (p[0] - h[-2][0]) <= 0: h.pop()
                h.append(p)
            return h
        a, b = half(P), half(P[::-1]); return a[:-1] + b[:-1]

    def ribbon(self, name, m, w=.04, t=.004, a0=0, a1=360, wob=.0, uv=.35):
        n = self.n; i0 = int(a0 / 360 * n); i1 = int(a1 / 360 * n); closed = i1 - i0 >= n
        idx = [i % n for i in range(i0, i0 + n if closed else i1 + 1)]; b = bmesh.new(); rings = []
        for i in idx:
            p, o = self.pts[i], self.out[i]; s = self.ax * noise.noise(p * 9) * wob
            prof = [(-w / 2, 0), (-w / 2 + t * .3, t), (0, t * 1.12), (w / 2 - t * .3, t), (w / 2, 0)]
            rings.append([b.verts.new(p + s + self.ax * x + o * y) for x, y in prof])
        k = len(rings)
        for i in range(k if closed else k - 1):
            A, C = rings[i], rings[(i + 1) % k]
            for j in range(5): b.faces.new((A[j], A[(j + 1) % 5], C[(j + 1) % 5], C[j]))
        if not closed: b.faces.new(rings[0]); b.faces.new(rings[-1][::-1])
        return obj(name, b, m, uv=uv, sharp=45)

    def at(self, deg):
        i = int(deg / 360 * self.n) % self.n; return self.pts[i].copy(), self.out[i].copy()


def plate(S, name, c, out, w, h, m, t=.003, off=.008, up=UP, nx=18, ny=18, corner=.25, jag=.0, dent=.003, smooth=6, seed=0, reach=.25, tight=1.0, shape=None, rib=0.0):
    """Tôle cintrée qui épouse la surface : grille projetée, lissée, découpée, épaissie."""
    c = V(c); r, u, n = frame(V(out), up); G = np.full((ny, nx), np.nan)
    for j in range(ny):
        for i in range(nx):
            s, q = (i / (nx - 1) - .5) * w, (j / (ny - 1) - .5) * h
            p, _ = S.cast(c + r * s + u * q + n * reach, -n, reach * 2)
            if p is not None: G[j, i] = (p - c).dot(n)
    if np.isnan(G).all(): raise ValueError('plate hors surface ' + name)
    lo = np.nanmin(G); hi = np.nanmax(G)
    G = np.where(np.isnan(G), max(lo, hi - .09), G); G = np.maximum(G, hi - .11); base = G.copy()
    for _ in range(smooth * 4):
        P = np.pad(G, 1, mode='edge'); G = np.maximum((P[:-2, 1:-1] + P[2:, 1:-1] + P[1:-1, :-2] + P[1:-1, 2:]) / 4, base * tight + G.min() * (1 - tight))
    b = bmesh.new(); g = {}; sd = V((seed * 3.1, seed * 1.7, 0))
    for j in range(ny):
        for i in range(nx):
            x, y = 2 * i / (nx - 1) - 1, 2 * j / (ny - 1) - 1
            # coins arrondis (superellipse) et bord irrégulier
            e = 1.0
            if corner:
                k = (abs(x) ** (2 / corner) + abs(y) ** (2 / corner)) ** (corner / 2)
                e = min(1.0, max(abs(x), abs(y)) / k) if k > 1e-6 else 1
            if shape: sx, sy = shape(x, y)
            else: sx, sy = x * e, y * e
            if jag and max(abs(x), abs(y)) > .98:
                q = noise.noise(V((x * 3, y * 3, seed))) * jag; sx *= 1 + q; sy *= 1 + q
            fi, fj = (sx + 1) / 2 * (nx - 1), (sy + 1) / 2 * (ny - 1)
            fi = min(max(fi, 0), nx - 1.001); fj = min(max(fj, 0), ny - 1.001); a, bb = int(fi), int(fj); fx, fy = fi - a, fj - bb
            z = (G[bb, a] * (1 - fx) + G[bb, a + 1] * fx) * (1 - fy) + (G[bb + 1, a] * (1 - fx) + G[bb + 1, a + 1] * fx) * fy
            z += off + dent * noise.noise(V((sx * 2.2, sy * 2.2, 0)) + sd)
            if rib: z += rib * (.5 + .5 * math.cos(sx * math.pi * 5))
            g[i, j] = b.verts.new(c + r * sx * w / 2 + u * sy * h / 2 + n * z)
    for j in range(ny - 1):
        for i in range(nx - 1): b.faces.new((g[i, j], g[i + 1, j], g[i + 1, j + 1], g[i, j + 1]))
    # orienté vers l'extérieur
    b.normal_update()
    if sum((f.normal.dot(n) for f in b.faces)) < 0: bmesh.ops.reverse_faces(b, faces=b.faces)
    o = obj_raw(name, b, m); solid(o, t, 1.0); o.data.set_sharp_from_angle(angle=math.radians(42)); box_uv(o, .3)
    o['grid'] = 1
    return o


def obj_raw(name, b, m):
    me = bpy.data.meshes.new(name); b.to_mesh(me); b.free(); o = bpy.data.objects.new(name, me); bpy.context.scene.collection.objects.link(o)
    me.materials.append(mat(m))
    for p in me.polygons: p.use_smooth = True
    return o


def on(S, p, out, back=.2):
    """Point de la surface en visant depuis l'extérieur."""
    p = V(p); out = V(out).normalized(); h, n = S.cast(p + out * back, -out, back * 2)
    return (h, n) if h is not None else (p, out)


def rivets(S, pts, out, r=.005, m='WL_Steel', off=0.0):
    b = bmesh.new()
    for p in pts:
        q, n = on(S, p, out); n = n if n.dot(V(out)) > 0 else -n
        M = Matrix.Translation(q + n * (off + r * .15)) @ n.to_track_quat('Z', 'Y').to_matrix().to_4x4()
        bmesh.ops.create_uvsphere(b, u_segments=8, v_segments=5, radius=r, matrix=M @ Matrix.Diagonal((1, 1, .55, 1)))
    return obj('Rivets', b, m, uv=.1)


def spike(p, d, l=.05, r=.011, m='WL_Steel', bend=.0):
    p, d = V(p), V(d).normalized(); s = d.orthogonal()
    pts = [p + d * l * t + s * bend * l * t * t for t in (0, .12, .14, .55, .85, 1)]
    prof = [1.25, 1.25, .92, .62, .28, .03]
    b = bmesh.new(); rings = []; x = d.orthogonal().normalized(); y = d.cross(x)
    for q, k in zip(pts, prof): rings.append([b.verts.new(q + (x * math.cos(a) + y * math.sin(a)) * r * k) for a in (2 * math.pi * i / 8 for i in range(8))])
    for A, C in zip(rings, rings[1:]):
        for i in range(8): b.faces.new((A[i], A[(i + 1) % 8], C[(i + 1) % 8], C[i]))
    return obj('Spike', b, m, uv=.12, sharp=40)


def tire(name, c, ax, a0, a1, R=.115, w=.12, side=.045, m='WL_Rubber', start=UP, squash=1.0, na=54, nw=16):
    """Portion de pneu : bande de roulement sculptée + flancs."""
    c, ax = V(c), V(ax).normalized(); s0 = V(start); s0 = (s0 - ax * s0.dot(ax)).normalized(); s1 = ax.cross(s0)
    b = bmesh.new(); G = []
    prof = []
    for k in range(nw + 1):
        t = k / nw * 2 - 1
        if abs(t) > .72: e = (abs(t) - .72) / .28; prof.append((math.copysign(w / 2 * (1 + .06 * math.sin(e * 3.1)), t), -side * e, 0))
        else: prof.append((t / .72 * w / 2, -.012 * (abs(t) / .72) ** 3, 1))
    for i in range(na + 1):
        a = math.radians(a0 + (a1 - a0) * i / na); d = s0 * math.cos(a) + s1 * math.sin(a); row = []
        for k, (x, y, tr) in enumerate(prof):
            h = 0
            if tr:
                u = i * .5 + abs(x) / w * 5; h = .0085 if (u % 2) < 1.35 else 0
                if abs(abs(x) / (w / 2) - .38) < .09: h = 0
            row.append(b.verts.new(c + ax * x + d * (R + y + h) * squash))
        G.append(row)
    for A, C in zip(G, G[1:]):
        for k in range(nw): b.faces.new((A[k], A[k + 1], C[k + 1], C[k]))
    b.normal_update()
    if sum(f.normal.dot(f.calc_center_median() - c) for f in b.faces) < 0: bmesh.ops.reverse_faces(b, faces=b.faces)
    o = obj_raw(name, b, m); solid(o, .007, -1.0); o.data.set_sharp_from_angle(angle=math.radians(38)); box_uv(o, .25); return o


def pouch(w=.09, h=.11, d=.045, m='WL_Leather', flap=.45, strap='WL_LeatherDark'):
    """Sacoche : dos à y=0, ouverture vers +Y."""
    A = box('Pouch', w, d, h, m, sub=5); me = A.data
    for v in me.vertices:
        x, y, z = v.co; k = 1 - .10 * (abs(z) / (h / 2)) ** 4; bulge = 1 + .28 * (1 - (2 * x / w) ** 2) * (1 - (2 * z / h) ** 2)
        v.co = V((x * k, y * (bulge if y > 0 else 1) * (1 - .15 * (z / h + .5)) + d / 2, z)) + noise.noise_vector(v.co * 30) * .0025
    s = A.modifiers.new('b', 'BEVEL'); s.width = .006; s.segments = 2; s.limit_method = 'ANGLE'; apply_mods(A)
    b = bmesh.new(); G = []
    for j in range(9):
        t = j / 8; row = []
        for i in range(7):
            x = (i / 6 - .5) * w * 1.06
            if t < .3: y, z = d * (t / .3) * 1.1, h / 2 + .006 + .004 * math.sin(t / .3 * 3.1)
            else: q = (t - .3) / .7; y, z = d * 1.12 + .012 * math.sin(q * 2.4), h / 2 + .002 - q * h * flap * (1 - .22 * abs(x / w * 2) ** 3)
            row.append(b.verts.new((x, y, z)))
        G.append(row)
    for a, c in zip(G, G[1:]):
        for i in range(6): b.faces.new((a[i], a[i + 1], c[i + 1], c[i]))
    F = obj_raw('Flap', b, m); solid(F, .0035, 0); box_uv(F, .3)
    S1 = box('PStrap', w * .16, .004, h * .5, strap, bev=.001); S1.data.transform(Matrix.Translation((0, d * 1.12 + .012, h * .08)))
    B = box('PBuckle', w * .24, .006, w * .2, 'WL_Brass', bev=.0015); B.data.transform(Matrix.Translation((0, d * 1.12 + .0165, 0)))
    for o in (S1, B): box_uv(o, .2)
    return join([A, F, S1, B], 'Pouch')


def join(objs, name):
    objs = [o for o in objs if o]
    with_ctx = bpy.context
    for x in bpy.context.scene.objects: x.select_set(False)
    for o in objs: o.hide_set(False); o.select_set(True)
    bpy.context.view_layer.objects.active = objs[0]
    if len(objs) > 1: bpy.ops.object.join()
    o = bpy.context.view_layer.objects.active; o.name = name; return o


def buckle(w=.05, h=.05, m='WL_Brass'):
    b = bmesh.new(); outer = [(-w / 2, -h / 2), (w / 2, -h / 2), (w / 2, h / 2), (-w / 2, h / 2)]
    o = tube('Buckle', [V((x, .004, z)) for x, z in [(-w / 2, -h / 2), (0, -h / 2), (w / 2, -h / 2), (w / 2, 0), (w / 2, h / 2), (0, h / 2), (-w / 2, h / 2), (-w / 2, 0)]], .0035, m, 6, True)
    q = tube('Pin', [(0, .008, -h / 2), (0, .009, 0), (0, .008, h / 2)], .002, m, 5); b.free()
    return join([o, q], 'Buckle')


def strands(name, roots, m, length=.05, width=.0022, seg=4, droop=.4, jitter=.35, seed=0, curl=0.0, clump=.0, per=22):
    """Mèches (barbe, crête, fourrure). roots : (point, direction, longueur relative)."""
    r = random.Random(seed); b = bmesh.new(); uvl = b.loops.layers.uv.new('UVMap'); G = None
    if clump:                   # mèches : chaque poil se referme sur le guide le plus proche
        from mathutils import kdtree
        gi = r.sample(range(len(roots)), max(1, len(roots) // per)); G = kdtree.KDTree(len(gi)); GD = {}
        for i in gi:
            G.insert(roots[i][0], i); GD[i] = (roots[i][1].normalized() + V((r.gauss(0, 1), r.gauss(0, 1), r.gauss(0, 1))) * jitter * .35).normalized()
        G.balance()
    for p, d, k in roots:
        d = (d.normalized() + V((r.gauss(0, 1), r.gauss(0, 1), r.gauss(0, 1))) * jitter * .5).normalized()
        L = length * k * r.uniform(.65, 1.2); side = d.cross(V((r.gauss(0, 1), r.gauss(0, 1), r.gauss(0, 1)))).normalized()
        ph = r.random() * 6; pts = []; un = r.random(); g = G.find(p) if G else None; cl = clump * r.uniform(.55, 1.1)
        for i in range(seg + 1):
            t = i / seg; q = p + d * L * t - UP * droop * L * t * t + side * curl * L * math.sin(t * 5 + ph) * t
            if g: q = q.lerp(g[0] + GD[g[1]] * L * t - UP * droop * L * t * t, min(.95, cl * t ** 1.3))
            pts.append((q, width * (1 - t) ** .6 * r.uniform(.9, 1.1) + .00012))
        L0 = None
        for q, w in pts:
            a = (b.verts.new(q - side * w), b.verts.new(q + side * w))
            if L0:
                f = b.faces.new((L0[0], L0[1], a[1], a[0])); v1 = len(pts) and k1 + 1; e = .004
                for lp, uv in zip(f.loops, ((un - e, k1 / seg), (un + e, k1 / seg), (un + e, v1 / seg), (un - e, v1 / seg))): lp[uvl].uv = (.01 + uv[0] * .98, .02 + uv[1] * .96)
                k1 += 1
            else: k1 = 0
            L0 = a
    me = bpy.data.meshes.new(name); b.to_mesh(me); b.free(); o = bpy.data.objects.new(name, me); bpy.context.scene.collection.objects.link(o)
    me.materials.append(mat(m)); o['strand'] = 2 * (seg + 1)
    for p in me.polygons: p.use_smooth = True
    return o


def scatter(o, pred, n, seed=0):
    """Points au hasard sur les faces acceptées : (position, normale)."""
    r = random.Random(seed); me = o.data; F = []; A = []
    for p in me.polygons:
        k = pred(p.center, p.normal)
        if k > 0: F.append(p); A.append(p.area * k)
    out = []
    for p in r.choices(F, A, k=n):
        vs = [me.vertices[i] for i in p.vertices]; i = r.randrange(1, len(vs) - 1); a, c = r.random(), r.random()
        if a + c > 1: a, c = 1 - a, 1 - c
        q = vs[0].co + (vs[i].co - vs[0].co) * a + (vs[i + 1].co - vs[0].co) * c
        out.append((q, p.normal.copy()))
    return out


def shell(name, src, pred, off, m, thick=.003, smooth=3, wrinkle=0.0, scale=14, uv=.35, subdiv=0, cuts=()):
    """Couche de tissu/cuir copiée du corps ou d'un vêtement et décollée."""
    b = bmesh.new(); b.from_mesh(src.data); b.normal_update()
    bmesh.ops.delete(b, geom=[f for f in b.faces if not pred(f.calc_center_median(), f.normal)], context='FACES')
    bmesh.ops.delete(b, geom=[v for v in b.verts if not v.link_faces], context='VERTS')
    bmesh.ops.remove_doubles(b, verts=b.verts, dist=1e-5)
    for co, no in cuts:         # bord net : on garde le côté opposé à la normale
        bmesh.ops.bisect_plane(b, geom=b.verts[:] + b.edges[:] + b.faces[:], plane_co=V(co), plane_no=V(no), clear_outer=True)
    if subdiv: bmesh.ops.subdivide_edges(b, edges=b.edges, cuts=subdiv, use_grid_fill=True, smooth=.3)
    b.normal_update(); f = off if callable(off) else (lambda c, n: off)
    for v in b.verts: v.tag = v.is_boundary
    P = [(v, v.co + v.normal * (f(v.co, v.normal) + wrinkle * noise.noise(v.co * scale))) for v in b.verts]
    for v, q in P: v.co = q
    for _ in range(smooth):
        bmesh.ops.smooth_vert(b, verts=b.verts, factor=.5, use_axis_x=True, use_axis_y=True, use_axis_z=True)
    for l in list(b.loops.layers.uv): b.loops.layers.uv.remove(l)
    o = obj_raw(name, b, m); o.data.materials.clear(); o.data.materials.append(mat(m))
    for p in o.data.polygons: p.material_index = 0
    for g in list(o.vertex_groups): o.vertex_groups.remove(g)
    if thick: solid(o, thick, 1.0)
    box_uv(o, uv); return o


# ------------------------------------------------------------------ étoffes drapées
def drape(name, verts, faces, m, colliders, frames=45, pins=(), thick=.004, stiff=8, dist=.008, uv=None, tatter=.0, seed=0, sub=1, uvsize=.4, mass=.35, gravity=1.0, shrink=0.0):
    """Simule la chute d'une étoffe sur le personnage puis fige le résultat."""
    b = bmesh.new(); vs = [b.verts.new(v) for v in verts]
    for f in faces: b.faces.new([vs[i] for i in f])
    o = obj_raw(name, b, m); box_uv(o, uvsize)
    sc = bpy.context.scene; cm = []
    for c in colliders:
        if not any(x.type == 'COLLISION' for x in c.modifiers):
            c.modifiers.new('Coll', 'COLLISION'); cm.append(c)
        c.collision.thickness_outer = .006; c.collision.cloth_friction = 20
    if pins:
        g = o.vertex_groups.new(name='PIN'); g.add(list(pins), 1.0, 'REPLACE')
    k = o.modifiers.new('Cloth', 'CLOTH'); s = k.settings
    s.quality = 8; s.mass = mass; s.tension_stiffness = 25; s.compression_stiffness = 25; s.shear_stiffness = 10; s.bending_stiffness = stiff * .1
    s.tension_damping = 12; s.compression_damping = 12; s.air_damping = 2; s.effector_weights.gravity = gravity; s.shrink_min = shrink
    if pins: s.vertex_group_mass = 'PIN'
    k.collision_settings.distance_min = dist; k.collision_settings.collision_quality = 4
    k.collision_settings.use_self_collision = True; k.collision_settings.self_distance_min = .006
    k.point_cache.frame_start = 1; k.point_cache.frame_end = frames
    sc.frame_start = 1; sc.frame_end = max(frames, sc.frame_end)
    for f in range(1, frames + 1): sc.frame_set(f)
    dg = bpy.context.evaluated_depsgraph_get(); me = bpy.data.meshes.new_from_object(o.evaluated_get(dg))
    o.modifiers.clear(); o.vertex_groups.clear(); old = o.data; o.data = me; bpy.data.meshes.remove(old)
    for c in cm: c.modifiers.remove(c.modifiers['Coll'])
    sc.frame_set(1)
    if sub:
        q = o.modifiers.new('sub', 'SUBSURF'); q.levels = sub; q.render_levels = sub; apply_mods(o)
    if tatter: tear(o, tatter, seed)
    if thick: solid(o, thick, 0)
    for p in o.data.polygons: p.use_smooth = True
    return o


def tear(o, depth, seed=0):
    """Bords effilochés : on ronge les faces proches du bord selon un bruit."""
    b = bmesh.new(); b.from_mesh(o.data); b.verts.ensure_lookup_table()
    D = {v: 0.0 for v in b.verts if v.is_boundary}; fr = list(D)
    while fr:
        nx = []
        for v in fr:
            for e in v.link_edges:
                w = e.other_vert(v); d = D[v] + e.calc_length()
                if d < depth * 1.4 and d < D.get(w, 9): D[w] = d; nx.append(w)
        fr = nx
    s = V((seed * 7.7, seed * 3.3, seed))
    kill = []
    for f in b.faces:
        d = min((D.get(v, 9) for v in f.verts)); c = f.calc_center_median()
        n = .5 + .5 * noise.noise(c * 22 + s) + .35 * noise.noise(c * 70 + s)
        if d < depth * (n - .30) * 1.4: kill.append(f)
        elif noise.noise(c * 17 + s * 2) > .66: kill.append(f)                 # quelques trous
    bmesh.ops.delete(b, geom=kill, context='FACES')
    # îlots détachés
    seen = set(); isl = []
    for f in b.faces:
        if f in seen: continue
        st = [f]; seen.add(f); I = []
        while st:
            x = st.pop(); I.append(x)
            for e in x.edges:
                for y in e.link_faces:
                    if y not in seen: seen.add(y); st.append(y)
        isl.append(I)
    if isl:
        isl.sort(key=len, reverse=True); bmesh.ops.delete(b, geom=[f for I in isl[1:] if len(I) < .15 * len(isl[0]) for f in I], context='FACES')
    bmesh.ops.delete(b, geom=[v for v in b.verts if not v.link_faces], context='VERTS')
    b.to_mesh(o.data); b.free(); o.data.update()


def poncho_grid(c, rx, ry, hole, nr=26, na=64, z=0.0, cone=.15, y_off=0.0):
    """Couronne ovale percée pour la tête ; renvoie (verts, faces, indices du col)."""
    c = V(c); vs = []; fs = []
    for i in range(nr + 1):
        t = i / nr
        for k in range(na):
            a = 2 * math.pi * k / na; ca, sa = math.cos(a), math.sin(a)
            sq = 1 / max(abs(ca), abs(sa)) ** .55
            rxi = hole + (rx * sq - hole) * t; ryi = hole + (ry * sq - hole) * t
            vs.append(c + V((ca * rxi, sa * ryi + y_off * t, z - cone * t)))
    for i in range(nr):
        for k in range(na): a, b = i * na + k, i * na + (k + 1) % na; fs.append((a, b, b + na, a + na))
    return vs, fs, list(range(na))


def scarf(S, c, r0, m, turns=3, w=.045, z0=0.0, rise=.02, seed=0, thick=.02, rx=1.0, ry=1.1, tilt=.25, maxr=.2):
    """Chèche : boudins de tissu plissé enroulés autour du cou."""
    r = random.Random(seed); out = []
    for k in range(turns):
        cc = V(c) + V((r.uniform(-.006, .006), r.uniform(-.006, .006), z0 + rise * (k - (turns - 1) / 2)))
        n = 72; seg = 22; b = bmesh.new(); R = []; ph = r.random() * 9; tl = tilt * r.uniform(.6, 1.3); ts = r.uniform(-.12, .12)
        for i in range(n):
            a = 2 * math.pi * i / n; d = V((math.cos(a), math.sin(a), 0)); rr = S.far(cc, d, maxr) or r0
            rad = max(r0, min(rr, r0 * 1.7)) + thick * .75 + .004 * k
            p = cc + V((d.x * rad * rx, d.y * rad * ry, d.y * tl * .1 + d.x * ts * .1 + .006 * math.sin(a * 2 + ph)))
            row = []
            wi = w * (1 + .22 * math.sin(a * 3 + ph))
            for j in range(seg):
                q = 2 * math.pi * j / seg; fold = 1 + .20 * math.sin(q * 5 + a * 2.0 + ph) + .10 * math.sin(q * 9 - a * 3)
                row.append((d * math.cos(q) * thick * fold, UP * math.sin(q) * wi * .5 * fold, p))
            R.append(row)
        for _ in range(2):   # lisse la trajectoire
            R = [[(R[i][j][0], R[i][j][1], (R[i - 1][j][2] + 2 * R[i][j][2] + R[(i + 1) % n][j][2]) / 4) for j in range(seg)] for i in range(n)]
        W = [[b.verts.new(p + x + y) for x, y, p in row] for row in R]
        for i in range(n):
            for j in range(seg): b.faces.new((W[i][j], W[i][(j + 1) % seg], W[(i + 1) % n][(j + 1) % seg], W[(i + 1) % n][j]))
        out.append(obj('Scarf%d' % k, b, m, uv=.25))
    return join(out, 'Scarf')


# ------------------------------------------------------------------ pièces du nomade réutilisées
def nomad_parts():
    """Charge le nomade et renvoie {matière: [(objet, min, max)]} découpé en morceaux (mètres)."""
    path = r"D:\Program Files\GitHub\MSC4\SourceArt\Characters\Nomad\Nomad_MannyRig.blend"
    with bpy.data.libraries.load(path) as (a, b): b.objects = ['SK_Nomad']
    o = b.objects[0]; bpy.context.scene.collection.objects.link(o)
    mw = o.matrix_world.copy(); o.parent = None; o.modifiers.clear(); o.matrix_world = Matrix.Identity(4); o.data.transform(Matrix.Scale(.01, 4) @ mw); o.vertex_groups.clear()
    return o


def harvest(nomad, matname, test, name, m):
    """Copie les morceaux de matière `matname` dont la boîte (min,max) passe `test`."""
    if not hasattr(harvest, 'cache') or harvest.key != nomad.name:
        me = nomad.data; n = len(me.vertices); par = np.arange(n)
        e = np.empty(len(me.edges) * 2, np.int32); me.edges.foreach_get('vertices', e); e = e.reshape(-1, 2)
        co = np.empty(n * 3, np.float32); me.vertices.foreach_get('co', co); co = co.reshape(-1, 3)
        while True:
            a, b = par[e[:, 0]], par[e[:, 1]]; lo = np.minimum(a, b); q = par.copy()
            np.minimum.at(q, a, lo); np.minimum.at(q, b, lo); q = q[q]
            if (q == par).all(): break
            par = q
        harvest.cache = (par, co, {}); harvest.key = nomad.name
        fm = harvest.cache[2]
        for p in me.polygons: fm.setdefault((nomad.material_slots[p.material_index].material.name.split('.')[0], par[p.vertices[0]]), []).append(p.index)
        harvest.box = {}
        for r in np.unique(par): c = co[par == r]; harvest.box[r] = (c.min(0), c.max(0))
    par, co, fm = harvest.cache; F = []
    for (mn, r), fs in fm.items():
        if mn == matname and test(*harvest.box[r]): F += fs
    if not F: raise ValueError('rien trouvé ' + name)
    b = bmesh.new(); b.from_mesh(nomad.data); b.faces.ensure_lookup_table(); keep = set(F)
    bmesh.ops.delete(b, geom=[f for f in b.faces if f.index not in keep], context='FACES')
    bmesh.ops.delete(b, geom=[v for v in b.verts if not v.link_faces], context='VERTS')
    o = obj_raw(name, b, m); o.data.materials.clear(); o.data.materials.append(mat(m))
    for p in o.data.polygons: p.material_index = 0
    return o


def xform(o, M):
    o.data.transform(M); o.data.update(); return o


def dust_colors(o, lo=.05, hi=.75, amount=.75, base=.06, seed=0, skin=None, paint=None):
    """Couleurs de sommets : R = poussière (forte en bas), G = barbe naissante."""
    me = o.data
    for a in list(me.color_attributes): me.color_attributes.remove(a)
    c = me.color_attributes.new('Col', 'BYTE_COLOR', 'CORNER'); n = len(me.vertices); d = np.zeros((n, 4), np.float32); d[:, 3] = 1
    for i, v in enumerate(me.vertices):
        p = o.matrix_world @ v.co; k = max(0, min(1, (hi - p.z) / (hi - lo)))
        f = .5 + .9 * noise.noise(p * 11 + V((seed, 0, 0))); d[i, 0] = min(.85, max(0, amount * k * k * (.55 + .6 * f) + base * f + .10 * max(0, v.normal.z) * f))
        if skin: d[i, 1] = skin(p, v.normal)
        if paint: d[i, 2] = max(0, min(1, paint(p, v.normal)))
    idx = np.empty(len(me.loops), np.int32); me.loops.foreach_get('vertex_index', idx)
    c.data.foreach_set('color', d[idx].ravel()); me.color_attributes.active_color = c
