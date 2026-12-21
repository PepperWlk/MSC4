# Rig + skin the Grazer. Run inside Blender after build_grazer.py.
import bpy, math
import numpy as np
from mathutils import Vector, Matrix

sc = bpy.context.scene; vl = bpy.context.view_layer
HX = Matrix.Translation((0, -1.0, 1.32)) @ Matrix.Rotation(math.radians(38), 4, 'X')
def L(x, y, z): return HX @ Vector((x, y, z))

old = bpy.data.objects.get('Armature')
if old: bpy.data.objects.remove(old)
arm = bpy.data.armatures.new('GrazerRig')
A = bpy.data.objects.new('Armature', arm); sc.collection.objects.link(A)
for o in sc.objects: o.select_set(False)
vl.objects.active = A; A.select_set(True)
bpy.ops.object.mode_set(mode='EDIT')
eb = arm.edit_bones
def bone(n, h, t, parent=None, conn=False):
    b = eb.new(n); b.head = Vector(h); b.tail = Vector(t); b.roll = 0
    if parent: b.parent = eb[parent]; b.use_connect = conn
    return b
bone('root', (0, 0, 0), (0, -0.3, 0))
bone('pelvis', (0, 0.95, 1.5), (0, 0.5, 1.48), 'root')
bone('spine_01', (0, 0.5, 1.48), (0, 0.0, 1.5), 'pelvis', True)
bone('spine_02', (0, 0.0, 1.5), (0, -0.45, 1.6), 'spine_01', True)
bone('neck_01', (0, -0.55, 1.58), (0, -0.82, 1.46), 'spine_02')
bone('neck_02', (0, -0.82, 1.46), (0, -1.0, 1.32), 'neck_01', True)
bone('head', (0, -1.0, 1.32), tuple(L(0, -0.9, 0)), 'neck_02', True)
bone('jaw', tuple(L(0, -0.12, -0.12)), tuple(L(0, -0.82, -0.16)), 'head')
for s, sd in ((1, 'l'), (-1, 'r')):
    bone(f'ear_{sd}', tuple(L(s * 0.2, -0.05, 0.12)), tuple(L(s * 0.2, -0.05, 0.12) + Vector((s * 0.22, 0.03, -0.07))), 'head')
    bone(f'upperarm_{sd}', (s * 0.25, -0.4, 1.35), (s * 0.33, -0.45, 0.92), 'spine_02')
    bone(f'forearm_{sd}', (s * 0.33, -0.45, 0.92), (s * 0.34, -0.44, 0.6), f'upperarm_{sd}', True)
    bone(f'hand_{sd}', (s * 0.34, -0.44, 0.6), (s * 0.34, -0.43, 0.2), f'forearm_{sd}', True)
    bone(f'fhoof_{sd}', (s * 0.34, -0.43, 0.2), (s * 0.34, -0.5, 0.0), f'hand_{sd}', True)
    bone(f'thigh_{sd}', (s * 0.25, 0.95, 1.4), (s * 0.32, 0.82, 0.92), 'pelvis')
    bone(f'shin_{sd}', (s * 0.32, 0.82, 0.92), (s * 0.33, 1.06, 0.52), f'thigh_{sd}', True)
    bone(f'foot_{sd}', (s * 0.33, 1.06, 0.52), (s * 0.33, 1.02, 0.2), f'shin_{sd}', True)
    bone(f'hhoof_{sd}', (s * 0.33, 1.02, 0.2), (s * 0.33, 0.94, 0.0), f'foot_{sd}', True)
bone('tail_01', (0, 1.38, 1.62), (0, 1.55, 1.4), 'pelvis')
bone('tail_02', (0, 1.55, 1.4), (0, 1.62, 1.05), 'tail_01', True)
bone('tail_03', (0, 1.62, 1.05), (0, 1.63, 0.88), 'tail_02', True)
segs = {b.name: (np.array(b.head), np.array(b.tail)) for b in eb}
bpy.ops.object.mode_set(mode='OBJECT')

# ---------------- skin weights for the body ----------------
B = bpy.data.objects['Grazer_Body']; me = B.data
n = len(me.vertices)
co = np.empty(n * 3, np.float32); me.vertices.foreach_get('co', co); co = co.reshape(-1, 3)
deform = [k for k in segs if k != 'root']
D = np.zeros((n, len(deform)), np.float32)
for i, k in enumerate(deform):
    a, b = segs[k]; ab = b - a
    t = np.clip(((co - a) @ ab) / (ab @ ab), 0, 1)
    D[:, i] = np.linalg.norm(co - (a + t[:, None] * ab), axis=1)
x, y, z = co[:, 0], co[:, 1], co[:, 2]
big = 1e3
# region masks keep legs, tail and head from grabbing the wrong skin
leg_zone = (z < 1.15) & (np.abs(x) > 0.12)
for i, k in enumerate(deform):
    side = k[-2:]
    if k.startswith(('upperarm', 'forearm', 'hand', 'fhoof', 'thigh', 'shin', 'foot', 'hhoof')):
        wrong_side = (x < -0.02) if side == '_l' else (x > 0.02)
        D[wrong_side, i] = big
        if k.startswith(('forearm', 'hand', 'fhoof', 'shin', 'foot', 'hhoof')):
            D[~leg_zone, i] = big
    elif k in ('pelvis', 'spine_01', 'spine_02'):
        D[(z < 0.85), i] = big
    elif k.startswith('ear'):
        D[:, i] = big   # ears are separate meshes
hl = np.array([HX.inverted() @ Vector(p) for p in co])
headzone = (hl[:, 1] < -0.05) & (y < -0.9)
ij = deform.index('jaw'); ih = deform.index('head')
jawzone = headzone & (hl[:, 2] < -0.105) & (hl[:, 1] < -0.15)
D[~jawzone, ij] = big
D[jawzone, ih] = big
w = 1.0 / np.maximum(D, 1e-3) ** 6
top = np.argsort(-w, axis=1)[:, :4]
W = np.zeros_like(w); rows = np.arange(n)[:, None]
W[rows, top] = w[rows, top]
W /= W.sum(1, keepdims=True)
W[W < 0.02] = 0; W /= W.sum(1, keepdims=True)
B.vertex_groups.clear()
for i, k in enumerate(deform):
    vg = B.vertex_groups.new(name=k)
    idx = np.nonzero(W[:, i])[0]
    for v in idx: vg.add([int(v)], float(W[v, i]), 'REPLACE')
for k in ('ear_l', 'ear_r'):
    if k not in B.vertex_groups: B.vertex_groups.new(name=k)

# ---------------- rigid parts ----------------
def rigid(o, bonename):
    o.vertex_groups.clear(); vg = o.vertex_groups.new(name=bonename)
    vg.add(list(range(len(o.data.vertices))), 1.0, 'REPLACE')
for o in list(sc.objects):
    if o.type != 'MESH' or o is B: continue
    nm = o.name
    if nm.startswith(('Horn', 'Eye', 'Tusk')): rigid(o, 'jaw' if nm.startswith('Tusk') else 'head')
    elif nm.startswith('Ear'): rigid(o, 'ear_l' if o.data.vertices[0].co.x > 0 else 'ear_r')
    elif nm.startswith('Hoof'):
        c = o.matrix_world @ o.data.vertices[0].co
        o.data.transform(o.matrix_world); o.matrix_world = Matrix()
        c = sum((v.co for v in o.data.vertices), Vector()) / len(o.data.vertices)
        sd = 'l' if c.x > 0 else 'r'; rigid(o, ('fhoof_' if c.y < 0.3 else 'hhoof_') + sd)
    elif nm.startswith('Osteo'):
        c = sum((v.co for v in o.data.vertices), Vector()) / len(o.data.vertices)
        rigid(o, 'pelvis' if c.y > 0.5 else ('spine_01' if c.y > 0.0 else 'spine_02'))
# apply transforms of rigid parts (eyes/hooves were made with operators)
for o in sc.objects:
    if o.type == 'MESH' and o.matrix_world != Matrix():
        o.data.transform(o.matrix_world); o.matrix_world = Matrix()
# ---------------- join ----------------
for o in sc.objects: o.select_set(False)
meshes = [o for o in sc.objects if o.type == 'MESH']
for o in meshes: o.select_set(True)
vl.objects.active = B; bpy.ops.object.join()
B.name = 'SK_Grazer'; B.data.name = 'SK_Grazer'
B.parent = A
md = B.modifiers.new('Armature', 'ARMATURE'); md.object = A
print('bones', len(arm.bones), 'verts', len(B.data.vertices), 'mats', [m.name for m in B.data.materials])
