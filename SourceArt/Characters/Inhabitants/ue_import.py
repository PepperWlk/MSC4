"""Import Unreal des habitants post-apo. Dans l'éditeur : exec(open(r'...ue_import.py', encoding='utf-8').read()) puis textures(), masters(), instances(), meshes()."""
import unreal, json, os, glob

SRC = r"D:\Program Files\GitHub\MSC4\SourceArt\Characters\Inhabitants"
ROOT = '/Game/Characters/Inhabitants/Wasteland'
TEX, MAT, MESH = ROOT + '/Textures', ROOT + '/Materials', ROOT + '/Meshes'
CAST = ['Merchant', 'BanditBrute', 'BanditRaider', 'BanditGunner', 'VillagerScavenger', 'VillagerMechanic', 'VillagerWater', 'VillagerElder']
EAL = unreal.EditorAssetLibrary; MEL = unreal.MaterialEditingLibrary; AT = unreal.AssetToolsHelpers.get_asset_tools()

DESC = {}
for n in CAST: DESC.update(json.load(open(f'{SRC}\\{n}_materials.json')))


def tex_asset(path):
    n = os.path.splitext(os.path.basename(path))[0]
    if n.startswith('T_Nomad_'): return '/Game/Characters/Nomad/Textures/' + n
    return TEX + '/' + (n if n.startswith('T_WL_') else 'T_WL_' + n)


def imp(files, dest):
    T = []
    for f, name in files:
        t = unreal.AssetImportTask(); t.filename = f; t.destination_path = dest; t.destination_name = name
        t.automated = True; t.replace_existing = True; t.save = True; T.append(t)
    AT.import_asset_tasks(T); return T


def stale(png):
    """Texture absente d'Unreal, ou PNG régénéré depuis son dernier import."""
    a = tex_asset(png)
    if not EAL.does_asset_exist(a): return True
    u = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir()) + a.replace('/Game/', '', 1).split('.')[0] + '.uasset'
    return os.path.exists(u) and os.path.getmtime(png if os.path.isabs(png) else os.path.join(SRC, png)) > os.path.getmtime(u)


def textures(only=None):
    kinds = {}
    for d in DESC.values():
        for c in 'DNRM':
            if d[c]: kinds.setdefault(d[c], c)
    todo = [(p, tex_asset(p).split('/')[-1]) for p in kinds if 'T_Nomad_' not in p and (only is None or only in p) and (only or stale(p))]
    imp(todo, TEX); bad = []
    for p, c in kinds.items():
        t = unreal.load_asset(tex_asset(p))
        if not t: bad.append(p); continue
        if 'T_Nomad_' in p: continue
        if c == 'N':
            t.set_editor_property('compression_settings', unreal.TextureCompressionSettings.TC_NORMALMAP); t.set_editor_property('srgb', False); t.set_editor_property('flip_green_channel', True)
        elif c in 'RM':
            t.set_editor_property('compression_settings', unreal.TextureCompressionSettings.TC_DEFAULT); t.set_editor_property('srgb', False)
        EAL.save_loaded_asset(t)
    print('textures', len(todo), 'manquantes', bad)


def E(m, cls, x, y, **k):
    e = MEL.create_material_expression(m, cls, x, y)
    for a, b in k.items(): e.set_editor_property(a, b)
    return e


def master(name, kind):
    p = MAT + '/' + name
    # jamais vider un matériau déjà en service : delete_all_material_expressions fait planter l'éditeur (assert !IsRooted). Changer de nom à la place.
    if EAL.does_asset_exist(p): return unreal.load_asset(p)
    m = AT.create_asset(name, MAT, unreal.Material, unreal.MaterialFactoryNew())
    MP = unreal.MaterialProperty; con = MEL.connect_material_expressions; prop = MEL.connect_material_property
    ST = unreal.MaterialSamplerType
    W = unreal.load_asset('/Engine/EngineResources/WhiteSquareTexture'); FN = unreal.load_asset('/Engine/EngineMaterials/DefaultNormal')
    tint = E(m, unreal.MaterialExpressionVectorParameter, -900, 200, parameter_name='Tint', default_value=unreal.LinearColor(1, 1, 1, 1))
    vc = E(m, unreal.MaterialExpressionVertexColor, -900, 400)
    if True:                        # les poils ont aussi un dégradé racine-pointe (texture blanche par défaut)
        d = E(m, unreal.MaterialExpressionTextureSampleParameter2D, -1200, 0, parameter_name='Diffuse', texture=W)
        mu = E(m, unreal.MaterialExpressionMultiply, -650, 100); con(d, 'RGB', mu, 'A'); con(tint, '', mu, 'B'); col = (mu, '')
    if kind in ('surf', 'strand'):
        du = E(m, unreal.MaterialExpressionConstant3Vector, -650, 300, constant=unreal.LinearColor(.25, .18, .112, 1))
        l = E(m, unreal.MaterialExpressionLinearInterpolate, -400, 100); con(col[0], '', l, 'A'); con(du, '', l, 'B'); con(vc, 'R', l, 'Alpha'); col = (l, '')
    if kind == 'skin':
        st = E(m, unreal.MaterialExpressionConstant3Vector, -650, 300, constant=unreal.LinearColor(.045, .032, .026, 1)); k = E(m, unreal.MaterialExpressionMultiply, -650, 420, const_b=.55); con(vc, 'G', k, 'A')
        l = E(m, unreal.MaterialExpressionLinearInterpolate, -400, 100); con(col[0], '', l, 'A'); con(st, '', l, 'B'); con(k, '', l, 'Alpha')
        pa = E(m, unreal.MaterialExpressionVectorParameter, -400, 300, parameter_name='Paint', default_value=unreal.LinearColor(.02, .017, .015, 1))
        l2 = E(m, unreal.MaterialExpressionLinearInterpolate, -200, 100); con(l, '', l2, 'A'); con(pa, '', l2, 'B'); con(vc, 'B', l2, 'Alpha'); col = (l2, '')
    prop(col[0], col[1], MP.MP_BASE_COLOR)
    r = E(m, unreal.MaterialExpressionScalarParameter, -650, 600, parameter_name='Roughness', default_value=.85)
    if kind == 'surf':
        for nm, pn, dv, y in (('Rough', 'Roughness', None, 600), ('Metal', 'Metallic', 0.0, 900)):
            s = r if nm == 'Rough' else E(m, unreal.MaterialExpressionScalarParameter, -650, y, parameter_name=pn, default_value=dv)
            t = E(m, unreal.MaterialExpressionTextureSampleParameter2D, -1200, y, parameter_name=nm + 'Map', texture=W, sampler_type=ST.SAMPLERTYPE_COLOR)
            u = E(m, unreal.MaterialExpressionScalarParameter, -650, y + 100, parameter_name='Use' + nm + 'Map', default_value=0.0)
            l = E(m, unreal.MaterialExpressionLinearInterpolate, -300, y); con(s, '', l, 'A'); con(t, 'R', l, 'B'); con(u, '', l, 'Alpha'); prop(l, '', MP.MP_ROUGHNESS if nm == 'Rough' else MP.MP_METALLIC)
        n = E(m, unreal.MaterialExpressionTextureSampleParameter2D, -1200, 1200, parameter_name='Normal', texture=FN, sampler_type=ST.SAMPLERTYPE_NORMAL); prop(n, 'RGB', MP.MP_NORMAL)
    elif kind == 'skin':            # relief (pores, rides) et brillance variable
        t = E(m, unreal.MaterialExpressionTextureSampleParameter2D, -1200, 600, parameter_name='RoughMap', texture=W, sampler_type=ST.SAMPLERTYPE_COLOR)
        u = E(m, unreal.MaterialExpressionScalarParameter, -650, 700, parameter_name='UseRoughMap', default_value=0.0)
        l = E(m, unreal.MaterialExpressionLinearInterpolate, -300, 600); con(r, '', l, 'A'); con(t, 'R', l, 'B'); con(u, '', l, 'Alpha'); prop(l, '', MP.MP_ROUGHNESS)
        n = E(m, unreal.MaterialExpressionTextureSampleParameter2D, -1200, 1200, parameter_name='Normal', texture=FN, sampler_type=ST.SAMPLERTYPE_NORMAL); prop(n, 'RGB', MP.MP_NORMAL)
    else:
        prop(r, '', MP.MP_ROUGHNESS)
    if kind == 'skin':
        m.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_SUBSURFACE_PROFILE)
        o = E(m, unreal.MaterialExpressionConstant, -300, 800, r=.6); prop(o, '', MP.MP_OPACITY)
    if kind == 'hair':
        m.set_editor_property('blend_mode', unreal.BlendMode.BLEND_MASKED); m.set_editor_property('opacity_mask_clip_value', .33); prop(d, 'A', MP.MP_OPACITY_MASK)
    sp = E(m, unreal.MaterialExpressionScalarParameter, -300, 1000, parameter_name='Specular', default_value={'skin': .35, 'surf': .4}.get(kind, .25)); prop(sp, '', MP.MP_SPECULAR)
    m.set_editor_property('two_sided', kind != 'skin')
    m.set_editor_property('used_with_skeletal_mesh', True)
    MEL.recompile_material(m); EAL.save_loaded_asset(m); return m


def masters():
    # les masques gris importés en TC_MASKS demandent le bon type d'échantillonneur : l'instance remplace la texture blanche
    for t in ('T_WL_Metal_R', 'T_WL_Metal_M', 'T_WL_Paint_M'):
        x = unreal.load_asset(TEX + '/' + t); x.set_editor_property('compression_settings', unreal.TextureCompressionSettings.TC_DEFAULT); x.set_editor_property('srgb', False); EAL.save_loaded_asset(x)
    for n, k in (('M_WL_Surface', 'surf'), ('M_WL_SkinDetail', 'skin'), ('M_WL_Hair', 'hair'), ('M_WL_StrandDetail', 'strand')): master(n, k)
    print('masters ok')


PARENT = dict(cloth='Surface', metal='Surface', glass='Surface', eye='Surface', skin='SkinDetail', hair='Hair', strand='StrandDetail')


def instances():
    for k, d in DESC.items():
        n = 'MI_' + k; p = MAT + '/' + n
        mi = unreal.load_asset(p) if EAL.does_asset_exist(p) else AT.create_asset(n, MAT, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
        kind = d['kind'] if not (d['kind'] == 'hair' and not d['D']) else 'strand'
        MEL.set_material_instance_parent(mi, unreal.load_asset(f"{MAT}/M_WL_{PARENT[kind]}"))
        S = MEL.set_material_instance_scalar_parameter_value; T = MEL.set_material_instance_texture_parameter_value; C = MEL.set_material_instance_vector_parameter_value
        C(mi, 'Tint', unreal.LinearColor(*d['tint'], 1)); S(mi, 'Roughness', d['rough'])
        if d['D']: T(mi, 'Diffuse', unreal.load_asset(tex_asset(d['D'])))
        if PARENT[kind] == 'Surface':
            S(mi, 'Metallic', d['metal'])
            if d['N']: T(mi, 'Normal', unreal.load_asset(tex_asset(d['N'])))
            for c, q in (('R', 'Rough'), ('M', 'Metal')):
                S(mi, f'Use{q}Map', 1.0 if d[c] else 0.0)
                if d[c]: T(mi, f'{q}Map', unreal.load_asset(tex_asset(d[c])))
        if kind == 'skin':
            T(mi, 'Normal', unreal.load_asset(tex_asset(d['N']))); T(mi, 'RoughMap', unreal.load_asset(tex_asset(d['R']))); S(mi, 'UseRoughMap', 1.0); C(mi, 'Paint', unreal.LinearColor(*d['paint'], 1))
        MEL.update_material_instance(mi); EAL.save_loaded_asset(mi)
    print('instances', len(DESC))


def meshes(names=CAST):
    skel = unreal.load_asset('/Game/Characters/Mannequins/Meshes/SK_Mannequin')
    for n in names:
        o = unreal.FbxImportUI()
        for a, b in dict(import_mesh=True, import_as_skeletal=True, skeleton=skel, import_materials=False, import_textures=False, import_animations=False, create_physics_asset=False, automated_import_should_detect_type=False, mesh_type_to_import=unreal.FBXImportType.FBXIT_SKELETAL_MESH).items(): o.set_editor_property(a, b)
        s = o.skeletal_mesh_import_data
        for a, b in dict(vertex_color_import_option=unreal.VertexColorImportOption.REPLACE, normal_import_method=unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS, import_morph_targets=True, update_skeleton_reference_pose=False).items():
            try: s.set_editor_property(a, b)
            except Exception as e: print(a, e)
        # un réimport reprend les réglages enregistrés dans l'asset, pas ceux de `o` : on les corrige à la source
        if EAL.does_asset_exist(f'{MESH}/SK_{n}'):
            for q in unreal.load_asset(f'{MESH}/SK_{n}').get_editor_property('asset_import_data').get_pipelines():
                if isinstance(q, unreal.InterchangeGenericAssetsPipeline): q.get_editor_property('mesh_pipeline').set_editor_property('import_morph_targets', True)
        t = unreal.AssetImportTask(); t.filename = f'{SRC}\\SK_{n}.fbx'; t.destination_path = MESH; t.destination_name = 'SK_' + n; t.automated = True; t.replace_existing = True; t.save = True; t.options = o
        AT.import_asset_tasks([t]); assign(n)


def assign(n):
    m = unreal.load_asset(f'{MESH}/SK_{n}')
    if not m: print('ECHEC', n); return
    L = m.get_editor_property('materials'); miss = []; out = []
    for x in L:
        k = str(x.get_editor_property('material_slot_name')); mi = unreal.load_asset(f'{MAT}/MI_{k}') if EAL.does_asset_exist(f'{MAT}/MI_{k}') else None
        if mi: x.set_editor_property('material_interface', mi)
        else: miss.append(k)
        out.append(x)
    m.set_editor_property('materials', out); EAL.save_loaded_asset(m); b = m.get_bounds()
    print(n, 'slots', len(out), 'manque', miss, 'squelette', m.skeleton.get_name(), 'demi-hauteur', round(b.box_extent.z, 1), 'centre', round(b.origin.z, 1))


def lods(path, count=4):
    m = unreal.load_asset(path); S = unreal.get_editor_subsystem(unreal.SkeletalMeshEditorSubsystem); S.regenerate_lod(m, count, True, False); EAL.save_loaded_asset(m)
    print(m.get_name(), 'LOD', [S.get_num_verts(m, i) for i in range(S.get_lod_count(m))], 'expressions', len(m.get_editor_property('morph_targets')))


def queue(steps, label='WLIMP'):
    """Une étape à la fois, éditeur réactif. Le verrou évite l'imbrication : un import fait lui-même avancer la boucle Slate."""
    st = dict(busy=False, wait=0, h=None); steps = list(steps)
    def tick(dt):
        if st['busy']: return
        st['wait'] += 1
        if st['wait'] < 20: return
        st['wait'] = 0
        if not steps:
            unreal.unregister_slate_post_tick_callback(st['h']); unreal.log(label + ' FINI'); return
        st['busy'] = True
        try: steps.pop(0)()
        except Exception as e: unreal.log(label + ' ECHEC ' + repr(e))
        finally: st['busy'] = False
    st['h'] = unreal.register_slate_post_tick_callback(tick)
