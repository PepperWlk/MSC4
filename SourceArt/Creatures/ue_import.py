"""Réimport Unreal des créatures améliorées (squelettes et animations conservés). textures(), master(), instances(), meshes()."""
import unreal, os
SRC = r"D:\Program Files\GitHub\MSC4\SourceArt\Creatures"; R = '/Game/Creatures'; MAT = R + '/Materials'
EAL = unreal.EditorAssetLibrary; MEL = unreal.MaterialEditingLibrary; AT = unreal.AssetToolsHelpers.get_asset_tools()
DIR = dict(Grazer='Grazer', Reaper='Reaper', Worm='SandWorm'); SK = dict(Grazer='SK_Grazer', Reaper='SK_Reaper', Worm='SK_SandWorm')
TEX = dict(Grazer=['T_Grazer_Hide_D', 'T_Grazer_Hide_N', 'T_Grazer_Eye_D'], Reaper=['T_Chitin_D', 'T_Chitin_N'], Worm=['T_Worm_Flesh_D', 'T_Worm_Flesh_N'])


def textures():
    T = []
    for k, L in TEX.items():
        for n in L:
            t = unreal.AssetImportTask(); t.filename = f'{SRC}\\{k}\\Textures\\{n}.png'; t.destination_path = f'{R}/{DIR[k]}/Textures'; t.destination_name = n; t.automated = True; t.replace_existing = True; t.save = True; T.append(t)
    AT.import_asset_tasks(T)
    for k, L in TEX.items():
        for n in L:
            a = unreal.load_asset(f'{R}/{DIR[k]}/Textures/{n}')
            if n.endswith('_N'): a.set_editor_property('compression_settings', unreal.TextureCompressionSettings.TC_NORMALMAP); a.set_editor_property('srgb', False); a.set_editor_property('flip_green_channel', True)
            EAL.save_loaded_asset(a); print(n, a.blueprint_get_size_x())


def master():
    p = MAT + '/M_Beast'
    if EAL.does_asset_exist(p): return                # ne jamais vider un matériau en service (plante l'éditeur)
    m = AT.create_asset('M_Beast', MAT, unreal.Material, unreal.MaterialFactoryNew())
    MP = unreal.MaterialProperty; con = MEL.connect_material_expressions; prop = MEL.connect_material_property
    def E(c, x, y, **k):
        e = MEL.create_material_expression(m, getattr(unreal, 'MaterialExpression' + c), x, y)
        for a, b in k.items(): e.set_editor_property(a, b)
        return e
    W = unreal.load_asset('/Engine/EngineResources/WhiteSquareTexture'); FN = unreal.load_asset('/Engine/EngineMaterials/DefaultNormal')
    uv = E('TextureCoordinate', -1500, 0); ti = E('ScalarParameter', -1500, 120, parameter_name='Tiling', default_value=1.0); mu = E('Multiply', -1350, 40); con(uv, '', mu, 'A'); con(ti, '', mu, 'B')
    d = E('TextureSampleParameter2D', -1150, 0, parameter_name='Diffuse', texture=W); con(mu, '', d, 'UVs'); t = E('VectorParameter', -1150, 260, parameter_name='Tint', default_value=unreal.LinearColor(1, 1, 1, 1)); vc = E('VertexColor', -1150, 480)
    a = E('Multiply', -800, 100); con(d, 'RGB', a, 'A'); con(t, '', a, 'B'); b = E('Multiply', -600, 200); con(a, '', b, 'A'); con(vc, '', b, 'B'); g = E('Multiply', -420, 200, const_b=2.0); con(b, '', g, 'A'); prop(g, '', MP.MP_BASE_COLOR)
    r = E('ScalarParameter', -600, 500, parameter_name='Roughness', default_value=.7); de = E('Desaturation', -800, 620); con(d, 'RGB', de, ''); v = E('Multiply', -600, 620, const_b=-.22); con(de, '', v, 'A'); s = E('Add', -420, 560); con(r, '', s, 'A'); con(v, '', s, 'B'); o = E('Add', -280, 560, const_b=.08); con(s, '', o, 'A'); prop(o, '', MP.MP_ROUGHNESS)
    n = E('TextureSampleParameter2D', -1150, 800, parameter_name='Normal', texture=FN, sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL); con(mu, '', n, 'UVs'); prop(n, 'RGB', MP.MP_NORMAL)
    sp = E('ScalarParameter', -420, 760, parameter_name='Specular', default_value=.35); prop(sp, '', MP.MP_SPECULAR)
    m.set_editor_property('two_sided', True); m.set_editor_property('used_with_skeletal_mesh', True); MEL.recompile_material(m); EAL.save_loaded_asset(m); print('master ok')


# instance : (créature, diffuse, normale, teinte, rugosité, tuilage, spéculaire)
MI = dict(MI_Grazer_Hide=('Grazer', 'T_Grazer_Hide_D', 'T_Grazer_Hide_N', None, .82, 1.6, .3), MI_Grazer_Horn=('Grazer', 'T_Grazer_Horn_D', 'T_Grazer_Horn_N', None, .5, 3, .4), MI_Grazer_Hoof=('Grazer', 'T_Grazer_Horn_D', 'T_Grazer_Horn_N', None, .6, 2, .4),
          MI_Grazer_Eye=('Grazer', 'T_Grazer_Eye_D', None, (.42, .36, .36), .05, 1, .7), MI_Grazer_Fur=('Grazer', None, None, None, .85, 1, .2),
          MI_Reaper_Chitin=('Reaper', 'T_Chitin_D', 'T_Chitin_N', None, .42, 1, .5), MI_Reaper_ChitinDark=('Reaper', 'T_Chitin_D', 'T_Chitin_N', None, .34, 1, .5), MI_Reaper_Soft=('Reaper', 'T_Chitin_D', 'T_Chitin_N', None, .75, 2, .3),
          MI_Reaper_Eye=('Reaper', 'T_ReaperEye_D', 'T_ReaperEye_N', (.22, .16, .18), .08, 4, .6), MI_Reaper_Hair=('Reaper', None, None, None, .6, 1, .3),
          MI_Worm_Hide=('Worm', 'T_Worm_Hide_D', 'T_Worm_Hide_N', None, .78, 2.6, .3), MI_Worm_Plate=('Worm', 'T_Worm_Hide_D', 'T_Worm_Hide_N', None, .55, 1.5, .4), MI_Worm_Flesh=('Worm', 'T_Worm_Flesh_D', 'T_Worm_Flesh_N', None, .24, 1.6, .6), MI_Worm_Tooth=('Worm', None, None, None, .35, 1, .5), MI_Worm_Bristle=('Worm', None, None, None, .6, 1, .3))
SLOT = dict(M_GrazerHide='MI_Grazer_Hide', M_GrazerHorn='MI_Grazer_Horn', M_GrazerEye='MI_Grazer_Eye', M_GrazerHoof='MI_Grazer_Hoof', M_GrazerFur='MI_Grazer_Fur', M_Chitin='MI_Reaper_Chitin', M_ChitinDark='MI_Reaper_ChitinDark', M_ReaperSoft='MI_Reaper_Soft', M_ReaperEye='MI_Reaper_Eye', M_ReaperHair='MI_Reaper_Hair',
            M_WormHide='MI_Worm_Hide', M_WormFlesh='MI_Worm_Flesh', M_WormTooth='MI_Worm_Tooth', M_WormPlate2='MI_Worm_Plate', M_WormBristle='MI_Worm_Bristle')


def instances():
    P = unreal.load_asset(MAT + '/M_Beast'); W = unreal.load_asset('/Engine/EngineResources/WhiteSquareTexture'); FN = unreal.load_asset('/Engine/EngineMaterials/DefaultNormal')
    for n, (k, d, nn, tint, ro, til, sp) in MI.items():
        p = MAT + '/' + n; mi = unreal.load_asset(p) if EAL.does_asset_exist(p) else AT.create_asset(n, MAT, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
        MEL.clear_all_material_instance_parameters(mi); MEL.set_material_instance_parent(mi, P); S = MEL.set_material_instance_scalar_parameter_value; T = MEL.set_material_instance_texture_parameter_value; tx = f'{R}/{DIR[k]}/Textures/'
        T(mi, 'Diffuse', unreal.load_asset(tx + d) if d else W); T(mi, 'Normal', unreal.load_asset(tx + nn) if nn else FN); MEL.set_material_instance_vector_parameter_value(mi, 'Tint', unreal.LinearColor(*(tint or (1, 1, 1)), 1)); S(mi, 'Roughness', ro); S(mi, 'Tiling', til); S(mi, 'Specular', sp); MEL.update_material_instance(mi); EAL.save_loaded_asset(mi)
    print('instances', len(MI))


def meshes(only=None):
    S = unreal.get_editor_subsystem(unreal.SkeletalMeshEditorSubsystem)
    for k in (only or DIR):
        p = f'{R}/{DIR[k]}/{SK[k]}'; old = unreal.load_asset(p); b0 = old.get_bounds().box_extent; sk = old.skeleton; o = unreal.FbxImportUI()
        for a, b in dict(import_mesh=True, import_as_skeletal=True, skeleton=sk, import_materials=False, import_textures=False, import_animations=False, create_physics_asset=False, automated_import_should_detect_type=False, mesh_type_to_import=unreal.FBXImportType.FBXIT_SKELETAL_MESH).items(): o.set_editor_property(a, b)
        i = o.skeletal_mesh_import_data; i.set_editor_property('vertex_color_import_option', unreal.VertexColorImportOption.REPLACE); i.set_editor_property('normal_import_method', unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS); i.set_editor_property('update_skeleton_reference_pose', False)
        t = unreal.AssetImportTask(); t.filename = f'{SRC}\\{k}\\{SK[k]}.fbx'; t.destination_path = f'{R}/{DIR[k]}'; t.destination_name = SK[k]; t.automated = True; t.replace_existing = True; t.save = True; t.options = o; AT.import_asset_tasks([t])
        m = unreal.load_asset(p); out = []
        for x in m.get_editor_property('materials'): x.set_editor_property('material_interface', unreal.load_asset(MAT + '/' + SLOT[str(x.material_slot_name)])); out.append(x)
        m.set_editor_property('materials', out); S.regenerate_lod(m, 4, True, False); EAL.save_loaded_asset(m); b1 = m.get_bounds().box_extent
        print(k, 'avant', [round(q) for q in b0.to_tuple()], 'après', [round(q) for q in b1.to_tuple()], 'squelette', m.skeleton == sk, 'LOD', [S.get_num_verts(m, q) for q in range(S.get_lod_count(m))], [str(x.material_slot_name) for x in out])
