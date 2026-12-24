"""Habitants post-apo : corps MPFB habillé, calé sur le squelette Manny/Quinn d'Unreal (en mètres)."""
import bpy, bmesh, importlib, os, math
import numpy as np
from mathutils import Vector

ROOT = r"D:\Program Files\GitHub\MSC4\SourceArt\Characters"
OUT = ROOT + r"\Inhabitants"
B = 'bl_ext.user_default.mpfb.services.'
FINGERS = ['index', 'middle', 'pinky', 'ring', 'thumb']


def human_service():
    return importlib.import_module(B + 'humanservice').HumanService


def user_data():
    return importlib.import_module(B + 'locationservice').LocationService.get_user_data()


def find(path, ext):
    for r, _, fs in os.walk(os.path.join(user_data(), *path.split('/'))):
        for f in fs:
            if f.endswith(ext):
                return os.path.join(r, f)
    raise FileNotFoundError(path)


def clear():
    for o in list(bpy.data.objects):
        bpy.data.objects.remove(o)
    for c in (bpy.data.meshes, bpy.data.armatures, bpy.data.materials, bpy.data.images, bpy.data.actions, bpy.data.curves):
        for d in list(c):
            if d.users == 0:
                c.remove(d)


def sel(o):
    for x in bpy.context.scene.objects:
        x.select_set(False)
    o.hide_set(False)
    bpy.context.view_layer.objects.active = o
    o.select_set(True)


def build_body(name, macro, skin, brows='eyebrow004', hair=None, clothes=(), female=False, details=None):
    """Crée le corps, l'habille, le cale sur Manny (ou Quinn) et fige le tout. Renvoie {rôle: objet}."""
    H = human_service()
    bm = H.create_human(macro_detail_dict=macro, scale=0.1)
    bm.name = name
    if details:
        T = importlib.import_module(B + 'targetservice').TargetService
        L = importlib.import_module(B + 'locationservice').LocationService
        base = L.get_mpfb_data('targets')
        for t, w in details.items():
            p = None
            for r, _, fs in os.walk(base):
                for f in fs:
                    if f.startswith(t + '.target'):
                        p = os.path.join(r, f)
            if p:
                T.load_target(bm, p, weight=w, name=t)
            else:
                print('target introuvable', t)
    H.set_character_skin(find('skins/' + skin, '.mhmat'), bm)
    rig = H.add_builtin_rig(bm, 'game_engine')
    parts = {'body': bm}
    assets = [('eyes', 'eyes/high-poly', 'Eyes'), ('brows', 'eyebrows/' + brows, 'Eyebrows'),
              ('lashes', 'eyelashes/eyelashes02', 'Eyelashes'), ('teeth', 'teeth/teeth_base', 'Teeth')]
    if hair:
        assets.append(('hair', 'hair/' + hair, 'Hair'))
    for i, c in enumerate(clothes):
        assets.append(('cloth_' + c, 'clothes/' + c, 'Clothes'))
    for role, sub, typ in assets:
        o = H.add_mhclo_asset(find(sub, '.mhclo'), bm, asset_type=typ, subdiv_levels=0)
        parts[role] = o
    # --- calage sur le squelette d'Unreal
    before = set(bpy.data.objects)
    fbx = OUT + r"\SKM_Quinn_Simple.fbx" if female else ROOT + r"\Nomad\SKM_Manny_Simple.fbx"
    bpy.ops.import_scene.fbx(filepath=fbx, use_anim=False, automatic_bone_orientation=False)
    new = [o for o in bpy.data.objects if o not in before]
    M = next(o for o in new if o.type == 'ARMATURE')
    meshes = sorted((o for o in new if o.type == 'MESH'), key=lambda o: -len(o.data.vertices))
    src = meshes[0]
    for o in new:
        if o not in (M, src) and o.type == 'MESH':
            bpy.data.objects.remove(o)
    mp = {'pelvis': ('pelvis', 'spine_02'), 'spine_01': ('spine_02', 'spine_03'), 'spine_02': ('spine_03', 'spine_04'),
          'spine_03': ('spine_04', 'spine_05'), 'neck_01': ('neck_01', 'head'), 'head': ('head', None)}
    for s in 'lr':
        for a, b in (('clavicle', 'upperarm'), ('upperarm', 'lowerarm'), ('lowerarm', 'hand'), ('hand', 'middle_01'),
                     ('thigh', 'calf'), ('calf', 'foot'), ('foot', 'ball'), ('ball', None)):
            mp[f'{a}_{s}'] = (f'{a}_{s}', f'{b}_{s}' if b else None)
        for f in FINGERS:
            mp[f'{f}_01_{s}'] = (f'{f}_01_{s}', f'{f}_02_{s}')
            mp[f'{f}_02_{s}'] = (f'{f}_02_{s}', f'{f}_03_{s}')
            mp[f'{f}_03_{s}'] = (f'{f}_03_{s}', None)
    for b in rig.data.bones:
        b.inherit_scale = 'NONE'
    rig.data.bones['head'].use_inherit_rotation = False
    for pb in rig.pose.bones:
        for c in list(pb.constraints):
            pb.constraints.remove(c)
        if pb.name not in mp:
            continue
        h, t = mp[pb.name]
        c = pb.constraints.new('COPY_LOCATION'); c.target = M; c.subtarget = h
        if t:
            c = pb.constraints.new('STRETCH_TO'); c.target = M; c.subtarget = t; c.volume = 'NO_VOLUME'; c.rest_length = 0
    bpy.context.view_layer.update()
    import wl_face
    wl_face.tag(bm); pb = rig.pose.bones['head']
    HR = (rig.matrix_world @ pb.matrix).to_3x3().normalized() @ (rig.matrix_world @ pb.bone.matrix_local).to_3x3().normalized().inverted()
    race = macro.get('race', {}); race = max(race, key=race.get) if race else 'caucasian'
    # --- on fige
    for k, o in parts.items():
        sel(o)
        mw = o.matrix_world.copy()
        bpy.ops.object.convert(target='MESH')
        o = bpy.context.view_layer.objects.active
        o.parent = None; o.matrix_world = mw
        bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
        o.vertex_groups.clear()
        o.name = f'{name}_{k}'
        if k == 'hair':                                        # chevelure : un cran de subdivision, silhouette ronde
            s = o.modifiers.new('S', 'SUBSURF'); s.levels = 1; s.uv_smooth = 'PRESERVE_CORNERS'; bpy.ops.object.modifier_apply(modifier='S')
        parts[k] = o
    wl_face.store(parts['body'], HR, race)
    bpy.data.objects.remove(rig)
    M.name = 'root'; src.name = 'WEIGHT_SRC'
    mw = M.matrix_world.copy(); M.parent = None; M.matrix_world = mw
    mw = src.matrix_world.copy(); src.parent = None; src.matrix_world = mw
    for m in list(src.modifiers):
        src.modifiers.remove(m)
    for o in list(bpy.data.objects):
        if o.type == 'EMPTY':
            bpy.data.objects.remove(o)
    src.hide_set(True); src.hide_render = True; M.hide_set(True)
    return parts, M, src


def bone_heads(M):
    return {b.name: M.matrix_world @ b.head_local for b in M.data.bones}


def transfer(o, src):
    """Poids lissés copiés depuis le mannequin."""
    o.vertex_groups.clear()
    sh = src.hide_get(); src.hide_set(False)
    m = o.modifiers.new('DT', 'DATA_TRANSFER'); m.object = src
    m.use_vert_data = True; m.data_types_verts = {'VGROUP_WEIGHTS'}; m.vert_mapping = 'POLYINTERP_NEAREST'
    m.layers_vgroup_select_src = 'ALL'; m.layers_vgroup_select_dst = 'NAME'
    sel(o)
    while o.modifiers[0].name != 'DT':
        bpy.ops.object.modifier_move_to_index(modifier='DT', index=0)
    bpy.ops.object.datalayout_transfer(modifier='DT'); bpy.ops.object.modifier_apply(modifier='DT')
    src.hide_set(sh)


def rigid(o, weights):
    o.vertex_groups.clear()
    n = range(len(o.data.vertices))
    for b, w in weights.items():
        o.vertex_groups.new(name=b).add(n, w, 'REPLACE')
