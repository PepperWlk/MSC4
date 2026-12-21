# Procedural animations for the Grazer. Run inside Blender after build_rig.py.
# Legs: 2-bone IK (upperarm/forearm, thigh/shin) to the carpus/hock, then a damped track
# of the cannon bone to the fetlock target. Everything is baked to plain FK keys.
import bpy, math
from mathutils import Vector, Matrix, Euler

sc = bpy.context.scene; vl = bpy.context.view_layer
A = bpy.data.objects['Armature']; P = A.pose.bones; BN = A.data.bones
POLE = {'forearm_l': 105, 'forearm_r': 75, 'shin_l': -75, 'shin_r': -105}

def emp(n, loc):
    e = bpy.data.objects.get(n) or bpy.data.objects.new(n, None)
    if e.name not in sc.collection.objects: sc.collection.objects.link(e)
    e.empty_display_size = 0.06; e.location = loc; return e

LEGS = {}
for sd in 'lr':
    for kind, upper, mid, cannon in (('F', f'upperarm_{sd}', f'forearm_{sd}', f'hand_{sd}'), ('H', f'thigh_{sd}', f'shin_{sd}', f'foot_{sd}')):
        key = kind + sd
        joint = emp('IK_' + mid, BN[mid].tail_local.copy())
        fet = emp('FT_' + key, BN[cannon].tail_local.copy())
        pole = emp('POLE_' + mid, BN[mid].head_local + Vector((0, 1.0 if kind == 'F' else -1.0, 0)))
        pm = P[mid]
        for c in list(pm.constraints): pm.constraints.remove(c)
        c = pm.constraints.new('IK'); c.target = joint; c.pole_target = pole; c.chain_count = 2; c.use_tail = True
        c.pole_angle = math.radians(POLE[mid])
        pc = P[cannon]
        for c2 in list(pc.constraints): pc.constraints.remove(c2)
        d = pc.constraints.new('DAMPED_TRACK'); d.target = fet; d.track_axis = 'TRACK_Y'
        LEGS[key] = dict(joint=joint, fet=fet, pole=pole, mid=mid, cannon=cannon,
                         rest_fet=BN[cannon].tail_local.copy(), clen=BN[cannon].length,
                         rest_pole=pole.location.copy())

ORDER = []
def _walk(b):
    ORDER.append(b)
    for c in b.children: _walk(c)
_walk(BN['root'])

def reset():
    for p in P:
        p.rotation_mode = 'XYZ'; p.rotation_euler = (0, 0, 0); p.location = (0, 0, 0); p.scale = (1, 1, 1)
    for L in LEGS.values():
        L['fet'].location = L['rest_fet']; L['pole'].location = L['rest_pole']
        for c in P[L['mid']].constraints: c.influence = 1
        for c in P[L['cannon']].constraints: c.influence = 1

def place_leg(key, off=Vector(), flex=0.0, body=Matrix()):
    """off: fetlock offset from rest (armature space). flex: cannon angle (rad) about X, + = hoof goes back."""
    L = LEGS[key]
    f = L['rest_fet'] + off
    v = Euler((flex, 0, 0)).to_matrix() @ Vector((0, 0, -L['clen']))
    L['fet'].location = f
    L['joint'].location = f - v
    L['pole'].location = body @ L['rest_pole']

def R(b, x=0, y=0, z=0):
    P[b].rotation_euler = (math.radians(x), math.radians(y), math.radians(z))

def bake(name, n, posefn, loop=True):
    frames = []
    for f in range(n):
        reset(); posefn(f, n); vl.update()
        frames.append({p.name: p.matrix.copy() for p in P})
    # mute constraints and convert to local FK keys
    for L in LEGS.values():
        for c in P[L['mid']].constraints: c.influence = 0
        for c in P[L['cannon']].constraints: c.influence = 0
    act = bpy.data.actions.get(name)
    if act: bpy.data.actions.remove(act)
    act = bpy.data.actions.new(name); act.use_fake_user = True
    A.animation_data_create(); A.animation_data.action = act
    for p in P: p.rotation_mode = 'QUATERNION'
    for i, M in enumerate(frames + ([frames[0]] if loop else [])):
        for b in ORDER:
            pb = P[b.name]; Rr = b.matrix_local
            if b.parent:
                Rp = b.parent.matrix_local; Mp = M[b.parent.name]
                basis = Rr.inverted() @ Rp @ Mp.inverted() @ M[b.name]
            else:
                basis = Rr.inverted() @ M[b.name]
            loc, rot, scl = basis.decompose()
            pb.location = loc; pb.rotation_quaternion = rot; pb.scale = (1, 1, 1)
            pb.keyframe_insert('location', frame=i + 1, group=b.name)
            pb.keyframe_insert('rotation_quaternion', frame=i + 1, group=b.name)
    act.frame_range = (1, len(frames) + (1 if loop else 0))
    for L in LEGS.values():
        for c in P[L['mid']].constraints: c.influence = 1
        for c in P[L['cannon']].constraints: c.influence = 1
    A.animation_data.action = None
    return act

TAU = 2 * math.pi
def ease(s): return 0.5 - 0.5 * math.cos(math.pi * s)

def gait(f, n, stride, lift, duty, phases, bob, nod, fflex=1.1, hflex=-0.5):
    t = f / n
    P['pelvis'].location = (0, 0, 0)
    body_z = -bob * (0.5 + 0.5 * math.cos(TAU * 2 * t))
    P['root'].location = (0, 0, body_z)
    body = Matrix.Translation((0, 0, body_z))
    R('pelvis', 2.0 * math.sin(TAU * t), 0, 2.5 * math.sin(TAU * t))
    R('spine_02', 0, 1.5 * math.sin(TAU * t + 1), -2 * math.sin(TAU * t))
    R('neck_01', 4 + nod * math.sin(TAU * 2 * t + 0.6))
    R('head', -2 - nod * 0.6 * math.sin(TAU * 2 * t + 1.2))
    R('tail_01', 5, 0, 12 * math.sin(TAU * t)); R('tail_02', 5, 0, 15 * math.sin(TAU * t - 0.8)); R('tail_03', 0, 0, 18 * math.sin(TAU * t - 1.6))
    R('ear_l', 0, 0, 6 * math.sin(TAU * t)); R('ear_r', 0, 0, -6 * math.sin(TAU * t + 0.5))
    for key, ph in phases.items():
        p = (t + ph) % 1.0
        if p < duty:
            s = p / duty
            off = Vector((0, stride * (s - 0.5), 0)); flex = 0.0
        else:
            s = (p - duty) / (1 - duty); e = ease(s)
            off = Vector((0, stride * (0.5 - e), lift * math.sin(math.pi * s)))
            flex = (fflex if key[0] == 'F' else hflex) * math.sin(math.pi * s)
        place_leg(key, off + Vector((0, 0, -body_z * 0)), flex, body)

def walk(f, n):
    gait(f, n, 0.9, 0.16, 0.66, {'Hl': 0.0, 'Fl': 0.75, 'Hr': 0.5, 'Fr': 0.25}, 0.03, 5)

def run(f, n):
    # rotary gallop-ish: pairs offset, short stance
    t = f / n
    gait(f, n, 1.7, 0.3, 0.4, {'Hl': 0.0, 'Hr': 0.1, 'Fl': 0.5, 'Fr': 0.6}, 0.09, 10, fflex=1.6, hflex=-0.9)
    R('spine_01', 5 * math.sin(TAU * t), 0, 0); R('spine_02', -6 * math.sin(TAU * t))
    R('ear_l', -25, 0, 0); R('ear_r', -25, 0, 0)

def idle(f, n):
    t = f / n
    br = math.sin(TAU * 2 * t)  # two breaths per loop
    P['root'].location = (0, 0, -0.008 * br)
    R('spine_02', 1.2 * br); R('spine_01', -0.6 * br)
    R('neck_01', 6 + 3 * math.sin(TAU * t), 0, 6 * math.sin(TAU * t + 0.4))
    R('head', 2 * math.sin(TAU * t + 1.0), 0, 5 * math.sin(TAU * t + 0.9))
    R('jaw', -2 - 2 * max(0, math.sin(TAU * 6 * t)) * (t > 0.5))
    flick = math.exp(-((t - 0.3) / 0.02) ** 2) - math.exp(-((t - 0.72) / 0.02) ** 2)
    R('ear_l', 0, 0, 25 * flick); R('ear_r', 0, 0, -25 * math.exp(-((t - 0.55) / 0.02) ** 2))
    R('tail_01', 5, 0, 18 * math.sin(TAU * t)); R('tail_02', 5, 0, 22 * math.sin(TAU * t - 0.9)); R('tail_03', 0, 0, 25 * math.sin(TAU * t - 1.8))
    body = Matrix.Translation((0, 0, -0.008 * br))
    for key in LEGS: place_leg(key, Vector(), 0, body)

def graze(f, n):
    t = f / n
    P['root'].location = (0, -0.05, -0.04)
    body = Matrix.Translation((0, -0.05, -0.04))
    R('spine_02', 6); R('spine_01', 2)
    R('neck_01', 45 + 3 * math.sin(TAU * t)); R('neck_02', -10, 0, 6 * math.sin(TAU * t))
    R('head', -10 + 4 * math.sin(TAU * 2 * t), 0, 8 * math.sin(TAU * t + 0.5))
    R('jaw', -4 - 8 * max(0, math.sin(TAU * 8 * t)))   # chewing / tearing
    R('ear_l', 10, 0, 15 + 8 * math.sin(TAU * 3 * t)); R('ear_r', 10, 0, -15)
    R('tail_01', 5, 0, 12 * math.sin(TAU * t)); R('tail_02', 3, 0, 15 * math.sin(TAU * t - 0.9)); R('tail_03', 0, 0, 20 * math.sin(TAU * t - 1.8))
    for key in LEGS:
        off = Vector((0, -0.12 if key[0] == 'F' else 0.05, 0)) if key in ('Fl',) else Vector((0, 0.04 if key[0] == 'F' else 0, 0))
        place_leg(key, off, 0, body)

def death(f, n):
    t = f / (n - 1)
    k = ease(min(1, t / 0.5))                        # legs buckle, body sinks
    k2 = ease(max(0, min(1, (t - 0.35) / 0.4)))      # rolls onto its left flank
    drop = 0.6 * k
    # rotate the whole body about the bottom of its flank, in armature space
    pivot = Vector((-0.48, 0, 1.45 - 0.6 - 0.45))
    rot = Matrix.Rotation(math.radians(-80 * k2), 4, 'Y')
    Mw = Matrix.Translation((0, 0, -drop + 0.2 * k2)) @ Matrix.Translation(pivot) @ rot @ Matrix.Translation(-pivot)
    Rr = BN['root'].matrix_local
    P['root'].matrix_basis = Rr.inverted() @ Mw @ Rr
    R('neck_01', 15 * k - 25 * k2, 0, -20 * k2); R('neck_02', 10 * k); R('head', 15 * k - 25 * k2, 0, -15 * k2)
    R('jaw', -18 * k2)
    R('tail_01', -10 * k2); R('ear_l', 30 * k2); R('ear_r', 30 * k2)
    w = 1 - k2
    for L in LEGS.values():
        for c in P[L['mid']].constraints: c.influence = w
        for c in P[L['cannon']].constraints: c.influence = w
    for key in LEGS:
        place_leg(key, Vector((0, (0.15 if key[0] == 'F' else -0.15) * k, 0)), (0.9 if key[0] == 'F' else -0.6) * k, Mw)
    for sd in 'lr':
        R(f'upperarm_{sd}', -30 * k2); R(f'forearm_{sd}', 60 * k2); R(f'hand_{sd}', 30 * k2)
        R(f'thigh_{sd}', 25 * k2); R(f'shin_{sd}', -35 * k2); R(f'foot_{sd}', 20 * k2)

sc.render.fps = 30
acts = [bake('Grazer_Idle', 120, idle), bake('Grazer_Walk', 40, walk), bake('Grazer_Run', 20, run),
        bake('Grazer_Graze', 120, graze), bake('Grazer_Death', 70, death, loop=False)]
reset()
# baked keys are quaternions; the IK rig is only a baking tool, so mute it for export
for p in P:
    p.rotation_mode = 'QUATERNION'
    for c in p.constraints: c.mute = True
vl.update()
print([(a.name, tuple(a.frame_range)) for a in acts])
