# Procedural build of the Grazer (Brouteur) body. Run inside Blender.
import bpy, bmesh, math
import numpy as np
from mathutils import Vector, Matrix, noise

sc = bpy.context.scene
vl = bpy.context.view_layer

for o in list(sc.objects):
    if o.type == 'MESH':
        bpy.data.objects.remove(o)

HX = Matrix.Translation((0, -1.0, 1.32)) @ Matrix.Rotation(math.radians(38), 4, 'X')
def L(x, y, z):
    return HX @ Vector((x, y, z))


def _link(name, b, m=None, smooth=True):
    bmesh.ops.recalc_face_normals(b, faces=b.faces)
    me = bpy.data.meshes.new(name); b.to_mesh(me); b.free()
    o = bpy.data.objects.new(name, me); sc.collection.objects.link(o)
    if m: me.materials.append(m)
    if smooth:
        for p in me.polygons: p.use_smooth = True
    return o


def loft(name, st, ring=48, sub=8, e=2.2, xf=Matrix()):
    S = []
    for i in range(len(st) - 1):
        a, c = st[i], st[i + 1]
        for k in range(sub):
            u = k / sub; s = u * u * (3 - 2 * u) * 0.5 + u * 0.5
            S.append(tuple(a[j] + (c[j] - a[j]) * s for j in range(len(a))))
    S.append(st[-1])
    b = bmesh.new(); rings = []
    for (y, zc, w, t, bt) in S:
        rr = []
        for j in range(ring):
            ang = 2 * math.pi * j / ring; cx = math.cos(ang); sz = math.sin(ang)
            x = w * math.copysign(abs(cx) ** (2 / e), cx)
            z = (t if sz > 0 else bt) * math.copysign(abs(sz) ** (2 / e), sz)
            rr.append(b.verts.new(xf @ Vector((x, y, zc + z))))
        rings.append(rr)
    for i in range(len(rings) - 1):
        for j in range(ring):
            b.faces.new((rings[i][j], rings[i][(j + 1) % ring], rings[i + 1][(j + 1) % ring], rings[i + 1][j]))
    for rr in (rings[0], rings[-1]):
        c = b.verts.new(sum((v.co for v in rr), Vector()) / len(rr))
        for j in range(ring): b.faces.new((rr[j], rr[(j + 1) % ring], c))
    return _link(name, b)


def tube(name, pts, ring=24, sub=6, rmod=0.0, m=None, cap_tip=False, flat=None):
    """pts: [(Vector, r)] or [(Vector, rx, ry)]."""
    P = []
    for i in range(len(pts) - 1):
        a, c = pts[i], pts[i + 1]
        for k in range(sub):
            u = k / sub
            P.append((Vector(a[0]).lerp(Vector(c[0]), u),) + tuple(a[j] + (c[j] - a[j]) * u for j in range(1, len(a))))
    P.append((Vector(pts[-1][0]),) + tuple(pts[-1][1:]))
    b = bmesh.new(); rings = []
    for i, q in enumerate(P):
        p = q[0]; rx = q[1]; ry = q[2] if len(q) > 2 else q[1]
        d = (P[min(i + 1, len(P) - 1)][0] - P[max(i - 1, 0)][0]).normalized()
        x = Vector((1, 0, 0)) if abs(d.x) < 0.9 else Vector((0, 0, 1))
        x = (x - d * d.dot(x)).normalized(); yv = d.cross(x)
        mod = 1 + rmod * math.sin(i * 2.2)
        rings.append([b.verts.new(p + (x * math.cos(2 * math.pi * j / ring) * rx + yv * math.sin(2 * math.pi * j / ring) * ry) * mod) for j in range(ring)])
    for i in range(len(rings) - 1):
        for j in range(ring):
            b.faces.new((rings[i][j], rings[i][(j + 1) % ring], rings[i + 1][(j + 1) % ring], rings[i + 1][j]))
    c = b.verts.new(sum((v.co for v in rings[0]), Vector()) / ring)
    for j in range(ring): b.faces.new((rings[0][j], rings[0][(j + 1) % ring], c))
    if cap_tip:
        tip = b.verts.new(P[-1][0] + (P[-1][0] - P[-2][0]).normalized() * P[-1][1] * 1.5)
    else:
        tip = b.verts.new(sum((v.co for v in rings[-1]), Vector()) / ring)
    for j in range(ring): b.faces.new((rings[-1][j], rings[-1][(j + 1) % ring], tip))
    return _link(name, b, m)


def mat(name, col, rough, coat=0.0):
    m = bpy.data.materials.get(name) or bpy.data.materials.new(name); m.use_nodes = True
    bs = next(n for n in m.node_tree.nodes if n.type == 'BSDF_PRINCIPLED')
    bs.inputs['Base Color'].default_value = (*col, 1); bs.inputs['Roughness'].default_value = rough
    try: bs.inputs['Coat Weight'].default_value = coat
    except Exception: pass
    return m

mHide = mat('M_GrazerHide', (0.25, 0.15, 0.09), 0.8)
mHorn = mat('M_GrazerHorn', (0.18, 0.14, 0.10), 0.45)
mEye = mat('M_GrazerEye', (0.03, 0.02, 0.015), 0.05, coat=1.0)
mHoof = mat('M_GrazerHoof', (0.05, 0.04, 0.035), 0.5)

# ---------------- body (one remeshed skin) ----------------
torso = [(1.42, 1.45, 0.10, 0.10, 0.12), (1.3, 1.47, 0.26, 0.24, 0.3), (1.05, 1.47, 0.41, 0.34, 0.44), (0.7, 1.42, 0.46, 0.30, 0.44),
         (0.3, 1.42, 0.50, 0.38, 0.52), (-0.1, 1.48, 0.49, 0.52, 0.6), (-0.4, 1.52, 0.46, 0.66, 0.62), (-0.65, 1.48, 0.40, 0.56, 0.6),
         (-0.85, 1.42, 0.31, 0.38, 0.5), (-1.0, 1.36, 0.26, 0.28, 0.38), (-1.1, 1.3, 0.24, 0.24, 0.32)]
parts = [loft('G_Torso', torso)]
head = [(0.0, 0.0, 0.25, 0.26, 0.30), (-0.15, 0.02, 0.24, 0.25, 0.26), (-0.3, 0.03, 0.22, 0.22, 0.2), (-0.42, 0.02, 0.2, 0.19, 0.17),
        (-0.55, 0.0, 0.16, 0.15, 0.15), (-0.68, -0.02, 0.14, 0.13, 0.14), (-0.78, -0.03, 0.15, 0.12, 0.13), (-0.86, -0.04, 0.14, 0.1, 0.11),
        (-0.9, -0.04, 0.09, 0.06, 0.07)]
parts.append(loft('G_Head', head, xf=HX))
jaw = [(-0.2, -0.18, 0.17, 0.06, 0.08), (-0.5, -0.16, 0.13, 0.05, 0.07), (-0.78, -0.15, 0.11, 0.05, 0.06), (-0.84, -0.14, 0.07, 0.03, 0.04)]
parts.append(loft('G_Jaw', jaw, xf=HX))
# dewlap: hanging skin under the throat
parts.append(tube('G_Dewlap', [(Vector((0, -1.12, 1.12)), 0.07, 0.12), (Vector((0, -0.95, 0.98)), 0.08, 0.16), (Vector((0, -0.7, 1.0)), 0.06, 0.12)]))
for s in (1, -1):
    parts.append(tube(f'G_Brow{s}', [(L(s * 0.12, -0.26, 0.17), 0.06), (L(s * 0.18, -0.35, 0.12), 0.05)]))
    parts.append(tube(f'G_Cheek{s}', [(L(s * 0.15, -0.2, -0.08), 0.08), (L(s * 0.14, -0.42, -0.08), 0.06)]))
    parts.append(tube(f'G_Lid{s}', [(L(s * 0.17, -0.26, 0.085), 0.022), (L(s * 0.2, -0.3, 0.1), 0.026), (L(s * 0.17, -0.34, 0.085), 0.022)], sub=4))
    # legs start inside the body so the shoulder/thigh blend in
    parts.append(tube(f'G_FL{s}', [(Vector((s * 0.2, -0.4, 1.45)), 0.2, 0.26), (Vector((s * 0.3, -0.44, 1.12)), 0.17, 0.22), (Vector((s * 0.33, -0.45, 0.9)), 0.13, 0.15),
                                   (Vector((s * 0.34, -0.44, 0.66)), 0.1, 0.11), (Vector((s * 0.34, -0.43, 0.55)), 0.095, 0.1), (Vector((s * 0.34, -0.43, 0.25)), 0.07, 0.075),
                                   (Vector((s * 0.34, -0.44, 0.2)), 0.085, 0.09), (Vector((s * 0.34, -0.47, 0.1)), 0.075, 0.08)]))
    parts.append(tube(f'G_HL{s}', [(Vector((s * 0.18, 0.95, 1.45)), 0.26, 0.34), (Vector((s * 0.3, 0.85, 1.1)), 0.21, 0.28), (Vector((s * 0.32, 0.82, 0.92)), 0.16, 0.2),
                                   (Vector((s * 0.33, 0.9, 0.72)), 0.11, 0.13), (Vector((s * 0.33, 1.06, 0.52)), 0.08, 0.1), (Vector((s * 0.33, 1.04, 0.25)), 0.07, 0.075),
                                   (Vector((s * 0.33, 1.02, 0.2)), 0.085, 0.09), (Vector((s * 0.33, 0.99, 0.1)), 0.075, 0.08)]))
parts.append(tube('G_Tail', [(Vector((0, 1.38, 1.62)), 0.07), (Vector((0, 1.55, 1.4)), 0.05), (Vector((0, 1.62, 1.05)), 0.03), (Vector((0, 1.63, 0.95)), 0.045)]))
for x in sc.objects: x.select_set(False)
for p in parts: p.select_set(True)
B = parts[0]; vl.objects.active = B; bpy.ops.object.join()
r = B.modifiers.new('Remesh', 'REMESH'); r.mode = 'VOXEL'; r.voxel_size = 0.013
sm = B.modifiers.new('Smooth', 'SMOOTH'); sm.iterations = 14; sm.factor = 0.5
for m in list(B.modifiers): bpy.ops.object.modifier_apply(modifier=m.name)
B.name = 'Grazer_Body'
me = B.data; me.materials.clear(); me.materials.append(mHide)
for p in me.polygons: p.use_smooth = True

# ---------------- surface detail (numpy) ----------------
n = len(me.vertices)
co = np.empty(n * 3, np.float32); me.vertices.foreach_get('co', co); co = co.reshape(-1, 3)
nr = np.empty(n * 3, np.float32); me.vertices.foreach_get('normal', nr); nr = nr.reshape(-1, 3)
def dent(c, rad, depth):
    d = np.linalg.norm(co - np.array(c), axis=1)
    f = np.exp(-(d / (rad * 0.5)) ** 2) * (d < rad)
    return -nr * (depth * f)[:, None]
off = np.zeros_like(co)
for s in (1, -1):
    off += dent(L(s * 0.2, -0.3, 0.07), 0.08, 0.03)    # eye sockets
    off += dent(L(s * 0.07, -0.9, -0.02), 0.05, 0.03)  # nostrils
    off += dent(L(s * 0.15, -0.66, -0.12), 0.18, 0.01) # mouth corner
y, z = co[:, 1], co[:, 2]
# irregular neck folds
wn = np.exp(-((y + 0.9) / 0.25) ** 2) * (z < 1.65)
ph = np.array([noise.noise(Vector(p) * 3.0) for p in co[::1]], np.float32)
off += nr * (wn * 0.012 * np.sin(y * 48 + z * 10 + ph * 4))[:, None]
# knee/elbow skin creases and general lumpiness
lump = np.array([noise.noise(Vector(p) * 5.0) for p in co], np.float32)
off += nr * (0.007 * lump)[:, None]
co += off
me.vertices.foreach_set('co', co.ravel()); me.update()

# ---------------- dorsal osteoderms (the "extraordinary" touch) ----------------
plates = []
ys = np.linspace(-0.85, 1.1, 15)
for i, yy in enumerate(ys):
    # find top of the back at this y
    sel = np.abs(co[:, 1] - yy) < 0.02
    zt = co[sel, 2].max() if sel.any() else 1.8
    h = 0.06 + 0.1 * math.exp(-((yy + 0.35) / 0.45) ** 2)
    for s in ((0,) if i % 2 == 0 else (1, -1)):
        base = Vector((s * 0.09, yy, zt - 0.03))
        plates.append(tube(f'Osteo{i}{s}', [(base, 0.05, 0.035), (base + Vector((s * 0.02, 0.03, h * 0.6)), 0.035, 0.022), (base + Vector((s * 0.03, 0.06, h)), 0.008, 0.006)], ring=12, sub=3, m=mHorn))

# ---------------- horns, tusks, ears, eyes, hooves ----------------
extras = []
for s in (1, -1):
    base = L(s * 0.13, -0.12, 0.22)
    extras.append(tube(f'Horn{s}', [(base, 0.075), (base + Vector((s * 0.16, 0.04, 0.06)), 0.065), (base + Vector((s * 0.33, 0.02, 0.12)), 0.05),
                                     (base + Vector((s * 0.44, -0.08, 0.24)), 0.035), (base + Vector((s * 0.46, -0.2, 0.36)), 0.02)], sub=8, rmod=0.06, m=mHorn, cap_tip=True))
    # short forward tusks from the lower jaw (grubbing roots out of the sand)
    tb = L(s * 0.1, -0.7, -0.17)
    extras.append(tube(f'Tusk{s}', [(tb, 0.025), (tb + Vector((s * 0.04, -0.08, 0.02)), 0.02), (tb + Vector((s * 0.07, -0.14, 0.08)), 0.01)], ring=12, sub=4, m=mHorn, cap_tip=True))
    eb = L(s * 0.2, -0.05, 0.12)
    e = tube(f'Ear{s}', [(eb, 0.035, 0.012), (eb + Vector((s * 0.12, 0.02, -0.03)), 0.05, 0.015), (eb + Vector((s * 0.22, 0.03, -0.07)), 0.02, 0.008)], m=mHide)
    extras.append(e)
    bpy.ops.mesh.primitive_uv_sphere_add(radius=0.036, location=L(s * 0.183, -0.3, 0.07), segments=24, ring_count=16)
    ey = vl.objects.active; ey.name = f'Eye{s}'; ey.data.materials.append(mEye); bpy.ops.object.shade_smooth(); extras.append(ey)
for (x, yh) in [(0.34, -0.47), (-0.34, -0.47), (0.33, 0.99), (-0.33, 0.99)]:
    bpy.ops.mesh.primitive_cylinder_add(radius=0.088, depth=0.1, location=(x, yh - 0.01, 0.05), vertices=24)
    h = vl.objects.active; h.name = 'Hoof'
    for v in h.data.vertices:
        if v.co.z > 0: v.co.x *= 0.9; v.co.y *= 0.9
        if v.co.y < 0: v.co.y *= 1.15
    h.data.materials.append(mHoof); bpy.ops.object.shade_smooth(); extras.append(h)
for o in sc.objects: o.select_set(False)
print('verts', len(me.vertices), 'plates', len(plates), 'extras', len(extras))
