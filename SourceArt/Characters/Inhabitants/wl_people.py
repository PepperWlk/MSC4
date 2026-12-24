"""Les habitants post-apo, un par fonction. Usage dans Blender : wl_people.make('Merchant')"""
import bpy, bmesh, math, os, json, random, importlib
import numpy as np
from mathutils import Vector as V, Matrix, noise
import wl_body as W, wl_kit as K, wl_tex as T, wl_face as F

OUT = W.OUT
TX = OUT + "\\Textures\\"


def cp(n, s): return os.path.join(W.user_data(), 'clothes', n, n + '_' + s + '.png')
def sk(d):
    p = os.path.join(W.user_data(), 'skins', d); return os.path.join(p, next(f for f in os.listdir(p) if f.endswith('.png')))
def tex(name, fn, *a, **k):
    if FORCE or not os.path.exists(TX + name + '.png'): fn(name, *a, **k)
    return TX + name + '.png'


FORCE = False
blue = lambda c: T.ss(.02, .10, c[..., 2] - c[..., 0])
red = lambda c: T.ss(.03, .08, c[..., 0] - c[..., 1]) * (1 - blue(c))
white = lambda c: T.ss(.55, .7, c.min(-1)) * (1 - T.ss(.06, .14, c.max(-1) - c.min(-1)))


def drop_transparent(o, path):
    """Retire la cornée (faces à texture transparente) qui assombrit l'œil."""
    a = T.load(path, 512)[..., 3]; me = o.data; l = me.uv_layers.active.data; bad = []
    for p in me.polygons:
        u = [l[i].uv for i in p.loop_indices]; x = sum(q.x for q in u) / len(u); y = sum(q.y for q in u) / len(u)
        if a[int(y * 511) % 512, int(x * 511) % 512] < .5: bad.append(p.index)
    print('oeil : faces transparentes', len(bad), '/', len(me.polygons))
    if len(bad) < len(me.polygons) * .9:
        b = bmesh.new(); b.from_mesh(me); b.faces.ensure_lookup_table(); bmesh.ops.delete(b, geom=[b.faces[i] for i in bad], context='FACES'); b.to_mesh(me); b.free()


class C:
    """Personnage en cours d'assemblage."""
    def __init__(s, name, **kw):
        W.clear(); K.MATS.clear(); random.seed(sum(map(ord, name))); s.name = name
        s.P, s.M, s.src = W.build_body(name, **kw)
        s.B = W.bone_heads(s.M); s.items = []; K.kit_materials()
        s.S = K.Surface([s.P['body']] + [o for k, o in s.P.items() if k.startswith('cloth_')])
        s._nomad = None
        for r in ('eyes', 'brows', 'lashes', 'teeth', 'hair'):
            if r in s.P: s.items.append((s.P[r], {'head': 1.0}))

    @property
    def nomad(s):
        if not s._nomad: s._nomad = K.nomad_parts(); s._nomad.hide_set(True); s._nomad.hide_render = True; s._nomad.name = 'NOMAD_SRC'
        return s._nomad

    def setmat(s, role, m, slots=None):
        o = s.P[role]
        if slots is None:
            o.data.materials.clear(); o.data.materials.append(m)
            for p in o.data.polygons: p.material_index = 0

    def skin(s, tname, src, eye='brown', hair=None, grey=None, haircol=(.05, .035, .025), lash=(.02, .015, .012), paint=(.02, .017, .015), relief=1.0, **k):
        p = tex(tname, T.wear_skin, sk(src), **k); b = tname[:-2]
        if FORCE or not os.path.exists(TX + b + '_N.png'): T.skin_relief(b, sk(src), k.get('seed', 0), wrinkle=relief)
        s.setmat('body', K.material('SK_' + s.name, p, TX + b + '_N.png', TX + b + '_R.png', rough=.62, kind='skin', paint=paint, bump=.8))
        s.setmat('eyes', K.material('WL_Eye_' + eye, os.path.join(W.user_data(), 'eyes', 'materials', eye + '_eye.png'), tint=(.50, .47, .43), rough=.12, kind='eye'))
        drop_transparent(s.P['eyes'], os.path.join(W.user_data(), 'eyes', 'materials', eye + '_eye.png'))
        ud = W.user_data()
        b = s.P['brows'].data.materials[0]; bi = next(n.image.filepath for n in b.node_tree.nodes if n.type == 'TEX_IMAGE' and n.image) if b and b.node_tree and any(n.type == 'TEX_IMAGE' for n in b.node_tree.nodes) else None
        s.setmat('brows', K.material('WL_Brows_' + s.name, bpy.path.abspath(bi) if bi else None, tint=haircol, rough=.7, kind='hair', alpha=bool(bi)))
        s.setmat('lashes', K.material('WL_Lashes', os.path.join(ud, 'eyelashes', 'eyelashes02', 'eyelashes02.png'), tint=lash, kind='hair', alpha=True))
        s.setmat('teeth', K.material('WL_Teeth', os.path.join(ud, 'teeth', 'teeth_base', 'teeth.png'), tint=(.72, .62, .42), rough=.35, kind='eye'))
        if hair:
            hp = os.path.join(ud, 'hair', hair, hair + '_diffuse.png')
            if grey: hp = tex('T_WL_Hair_' + s.name, T.grey_hair, hp, grey)
            s.setmat('hair', K.material('WL_Hair_' + s.name, hp, tint=(1, 1, 1) if grey else haircol, rough=.75, kind='hair', alpha=True))

    def cloth(s, role, tname, src, tint, normal=True, ao=True, rough=.92, **k):
        p = tex(tname, T.wear_cloth, cp(src, 'diffuse'), tint, ao=cp(src, 'ao') if ao and os.path.exists(cp(src, 'ao')) else None, **k)
        n = cp(src, 'normal'); s.setmat(role, K.material('CL_' + s.name + '_' + src, p, n if normal and os.path.exists(n) else None, rough=rough, bump=1.3))

    def add(s, o, w='auto'):
        if isinstance(o, (list, tuple)): o = K.join(list(o), o[0].name)
        s.items.append((o, w)); return o

    # ---------------------------------------------------------------- équipement courant
    def belt(s, z=None, w=.045, m='WL_Leather', tilt=0.0, off=.004, buckle=True, maxr=.26):
        z = z or s.B['pelvis'].z + .075
        b = K.Band(s.S, (0, -.005, z), (1, 0, tilt), (0, 1, 0), maxr, off); o = b.ribbon('Belt', m, w, .005)
        s.add(o, {'pelvis': .65, 'spine_01': .35})
        if buckle:
            p, n = b.at(270); k = K.place(K.buckle(w * 1.05, w * 1.15), p + n * .006, n); s.add(k, {'pelvis': .65, 'spine_01': .35})
        return b

    def on_belt(s, band, deg, o, off=.002, dz=0.0, w=None, roll=0.0):
        p, n = band.at(deg); n = V((n.x, n.y, 0)).normalized(); K.place(o, p + n * off + V((0, 0, dz)), n, roll=roll)
        leg = 'thigh_l' if p.x > .05 else 'thigh_r' if p.x < -.05 else None
        s.add(o, w or ({'pelvis': .82, leg: .18} if leg else {'pelvis': 1.0})); return o

    def sash(s, side=1, w=.055, m='WL_LeatherDark', off=.006, maxr=.27, top=None, low=None):
        """Bandoulière de l'épaule (side=+1 gauche du perso) à la hanche opposée."""
        a = V((side * .115, 0, s.B['upperarm_l'].z + .07)); b = V((-side * .165, 0, s.B['pelvis'].z + .10)); u = (a - b).normalized()
        c = (a + b) / 2 + V((0, .0, 0)); bd = K.Band(s.S, c, u, (0, 1, 0), .44, off, 110)
        s.S.add(s.add(bd.ribbon('Sash', m, w, .005))); return bd

    def limb_band(s, a, b, t, w, m, off=.003, maxr=.12, thick=.004, bone=None):
        A, D = s.B[a], s.B[b]; ax = (D - A).normalized(); c = A + (D - A) * t; u = ax.cross(V((0, 1, 0))).normalized(); v = ax.cross(u)
        bd = K.Band(s.S, c, u, v, maxr, off, 44); s.add(bd.ribbon('LBand', m, w, thick), {bone or a: 1.0}); return bd

    def wraps(s, a, b, t0, t1, m='WL_Wraps', n=5, bone=None, maxr=.11, w=.035, off=.002):
        """Bandelettes enroulées de travers sur un membre."""
        A, D = s.B[a], s.B[b]; ax = (D - A).normalized()
        for i in range(n):
            t = t0 + (t1 - t0) * i / max(1, n - 1); c = A + (D - A) * t; u = ax.cross(V((0, 1, 0))).normalized(); q = random.uniform(-.32, .32)
            u = (u + ax * q).normalized(); v = (ax.cross(u) + ax * random.uniform(-.25, .25)).normalized()
            bd = K.Band(s.S, c, u, v, maxr, off + random.uniform(0, .004), 44); s.add(bd.ribbon('Wrap', m, w * random.uniform(.85, 1.2), .0035, wob=.012, uv=.22), {bone or a: 1.0})

    def goggles(s, dz=0.0, dy=0.0, rx=0.0, strap='WL_LeatherDark', lens='WL_LensAmber', scale=1.0, y=None, z=None, metal='WL_Brass'):
        """Lunettes de soudeur : deux coques, verres, nez, sangle."""
        O = []
        for sx in (1, -1):
            c = V((sx * .034, 0, 0))
            cup = K.lathe('Cup', [(.031, .012), (.030, 0), (.0275, -.014), (.029, -.016), (.029, -.021), (.0245, -.022), (.0235, -.017)], metal, 20, 'Y', sharp=40)
            cup.data.transform(Matrix.Translation(c)); O.append(cup)
            pad = K.lathe('Pad', [(.030, .020), (.034, .016), (.034, .008), (.030, .004)], 'WL_Rubber', 20, 'Y'); pad.data.transform(Matrix.Translation(c)); O.append(pad)
            L = K.lathe('Lens', [(0, -.0195), (.013, -.0190), (.0238, -.0172)], lens, 20, 'Y'); L.data.transform(Matrix.Translation(c)); O.append(L)
        O.append(K.tube('Nose', [(-.012, -.010, .004), (0, -.014, .007), (.012, -.010, .004)], .004, metal, 6))
        g = K.join(O, 'Goggles'); g.data.transform(Matrix.Rotation(math.pi, 4, 'Z') @ Matrix.Scale(scale, 4)); return g

    # ---------------------------------------------------------------- fin
    def finish(s, beard=None, paint=None, dust=.32):
        for k, o in s.P.items():
            if k == 'body': s.items.append((o, 'auto'))
            elif k.startswith('cloth_'): s.items.append((o, 'auto'))
        objs = []
        for o, w in s.items:
            o.data.update()
            for m in list(o.modifiers): o.modifiers.remove(m)
            if o.data.uv_layers:
                for l in list(o.data.uv_layers)[1:]: o.data.uv_layers.remove(l)
                o.data.uv_layers[0].name = 'UVMap'
            else: K.box_uv(o)
            if o is not s.P['body'] and w != 'auto' and (o in (s.P.get('brows'), s.P.get('lashes')) or o.name.startswith(F.FOLLOW)): F.follow(o, s.P['body'])
            elif o is s.P.get('teeth'): F.follow(o, s.P['body'], 'teeth')
            K.dust_colors(o, amount=dust, skin=beard if o == s.P['body'] else None, paint=paint if o == s.P['body'] else None, seed=len(objs) if o not in s.P.values() else 0)
            if w == 'auto': W.transfer(o, s.src)
            elif isinstance(w, tuple) and w[0] == 'legs':
                o.vertex_groups.clear(); G = {b: o.vertex_groups.new(name=b) for b in ('pelvis', 'thigh_l', 'thigh_r')}
                for v in o.data.vertices:
                    k = float(T.ss(0, .38, w[1] - v.co.z)) * w[2]; l = max(0, min(1, .5 + v.co.x / .16))
                    for b, x in (('pelvis', 1 - k), ('thigh_l', k * l), ('thigh_r', k * (1 - l))):
                        if x > .001: G[b].add([v.index], x, 'REPLACE')
            else: W.rigid(o, w)
            objs.append(o)
        o = K.join(objs, 'SK_' + s.name); o.data.name = o.name
        bpy.ops.object.vertex_group_limit_total(group_select_mode='ALL', limit=4); bpy.ops.object.vertex_group_normalize_all(lock_active=False)
        # une seule entrée par matière
        used = {}; ren = {}
        for i, m in enumerate(o.data.materials): ren[i] = used.setdefault(m.name, len(used))
        idx = [ren[p.material_index] for p in o.data.polygons]; o.data.materials.clear()
        for n in used: o.data.materials.append(bpy.data.materials[n])
        o.data.polygons.foreach_set('material_index', idx)
        F.to_keys(o)
        if s._nomad: bpy.data.objects.remove(s._nomad)
        o.parent = s.M; o.matrix_parent_inverse = s.M.matrix_world.inverted(); a = o.modifiers.new('Armature', 'ARMATURE'); a.object = s.M
        un = sum(1 for v in o.data.vertices if not any(g.weight > .01 for g in v.groups))
        print(s.name, 'sommets', len(o.data.vertices), 'triangles', sum(len(p.vertices) - 2 for p in o.data.polygons), 'sans poids', un, 'matières', len(used))
        s.o = o; json.dump({k: v for k, v in K.MATS.items() if k in used}, open(f'{OUT}\\{s.name}_materials.json', 'w'), indent=1)
        return s


def export(name):
    M = bpy.data.objects['root']; S = bpy.data.objects['SK_' + name]; src = bpy.data.objects.get('WEIGHT_SRC')
    if src: bpy.data.objects.remove(src)
    for pb in M.pose.bones: pb.matrix_basis = Matrix.Identity(4)
    M.hide_set(False); W.sel(M); S.select_set(True); M.data.name = 'root'
    f = f'{OUT}\\SK_{name}.fbx'
    bpy.ops.export_scene.fbx(filepath=f, use_selection=True, object_types={'ARMATURE', 'MESH'}, add_leaf_bones=False, bake_anim=False, mesh_smooth_type='FACE',
                             use_armature_deform_only=False, apply_unit_scale=True, global_scale=1.0, axis_forward='-Y', axis_up='Z', path_mode='STRIP', embed_textures=False, colors_type='LINEAR')
    try: bpy.ops.outliner.orphans_purge(do_recursive=True)
    except RuntimeError: pass
    try: bpy.ops.wm.save_as_mainfile(filepath=f'{OUT}\\{name}.blend', copy=True)
    except RuntimeError as e: print('blend :', os.path.exists(f'{OUT}\\{name}.blend'), str(e)[:120])
    print('export', os.path.getsize(f) / 1e6)


def beard_mask(lo=1.50, jaw=.065, k=1.0, lips=(1.583, 1.603)):
    """Barbe de trois jours : mâchoire, menton, moustache (repères tête Manny)."""
    def f(p, n):
        if p.z > 1.655 or p.z < 1.47 or p.y > -.01: return 0
        ax = abs(p.x); a = T.ss(1.655, 1.60, p.z) if ax > .045 else T.ss(1.628, 1.618, p.z)
        a = float(a) * float(T.ss(1.485, 1.52, p.z)) * float(T.ss(-.0, -.03, p.y))
        return a * k
    return f


def studio(name, target=(0, -.05, 1.62), pos=(.35, -.75, 1.66), lens=70, res=(900, 1000), samples=32):
    """Rendu de contrôle, lumière de désert."""
    sc = bpy.context.scene
    for n in ('Sun', 'Fill', 'Cam'):
        o = bpy.data.objects.get('ST_' + n)
        if o: bpy.data.objects.remove(o)
    d = bpy.data.lights.new('s', 'SUN'); d.energy = 3.6; d.angle = .03; d.color = (1, .87, .7); o = bpy.data.objects.new('ST_Sun', d); o.rotation_euler = (math.radians(48), 0, math.radians(38)); sc.collection.objects.link(o)
    d = bpy.data.lights.new('f', 'SUN'); d.energy = .8; d.color = (.7, .8, 1); o = bpy.data.objects.new('ST_Fill', d); o.rotation_euler = (math.radians(65), 0, math.radians(-100)); sc.collection.objects.link(o)
    w = sc.world or bpy.data.worlds.new('w'); sc.world = w; w.use_nodes = True
    bg = next((n for n in w.node_tree.nodes if n.type == 'BACKGROUND'), None)
    if bg: bg.inputs[0].default_value = (.42, .36, .29, 1); bg.inputs[1].default_value = .75
    cd = bpy.data.cameras.new('c'); cd.lens = lens; cam = bpy.data.objects.new('ST_Cam', cd); sc.collection.objects.link(cam); cam.location = pos
    cam.rotation_euler = (V(target) - V(pos)).to_track_quat('-Z', 'Y').to_euler(); sc.camera = cam
    try: sc.render.engine = 'BLENDER_EEVEE'
    except TypeError: pass
    sc.eevee.taa_render_samples = samples; sc.render.resolution_x, sc.render.resolution_y = res; sc.render.resolution_percentage = 100
    p = f'{OUT}\\Previews'; os.makedirs(p, exist_ok=True); sc.render.filepath = f'{p}\\{name}.png'; sc.render.image_settings.file_format = 'PNG'
    for o in bpy.data.objects:
        if o.name in ('WEIGHT_SRC', 'NOMAD_SRC', 'root'): o.hide_render = True
    bpy.ops.render.render(write_still=True); return sc.render.filepath


def beard_edge(q, base, noise_amp=.006):
    """Longueur du poil près du contour haut de la barbe : courte et irrégulière, pour un bord fondu."""
    ax = abs(q.x); lim = base + max(0, ax - .040) * 1.5 + noise_amp * noise.noise(q * 90)
    if q.z > 1.602 and ax < .036: return 1.0
    return .22 + .78 * float(T.ss(-.002, .026, lim - q.z)) * float(T.ss(-.024, -.050, q.y))


def fuzz(name, tint, rough=.7):
    """Matière de poil avec dégradé racine-pointe."""
    if not os.path.exists(TX + 'T_WL_Strand_D.png'): T.strand_tex()
    return K.material(name, TX + 'T_WL_Strand_D.png', tint=tuple(min(1, x * 1.35) for x in tint), rough=rough, kind='strand')
