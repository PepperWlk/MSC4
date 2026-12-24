"""Branche les habitants post-apo dans les Blueprints et la ville."""
import unreal
EAL = unreal.EditorAssetLibrary; SDS = unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem); LIB = unreal.SubobjectDataBlueprintFunctionLibrary
MESH = '/Game/Characters/Inhabitants/Wasteland/Meshes/SK_'
EN = '/Game/__Game/Blueprints/Enemy/Enemy/'


def find(name):
    r = unreal.AssetRegistryHelpers.get_asset_registry(); return [str(a.package_name) for a in r.get_assets_by_path('/Game/__Game', True) if str(a.asset_name) == name]


def cdo(bp): return unreal.get_default_object(bp.generated_class())


def comps(bp):
    out = []
    for h in SDS.k2_gather_subobject_data_for_blueprint(bp):
        d = SDS.k2_find_subobject_data_from_handle(h); o = LIB.get_object(d)
        if o: out.append((str(LIB.get_variable_name(d)), h, o))
    return out


def dump(path):
    bp = unreal.load_asset(path); print('==', path)
    for n, h, o in comps(bp):
        s = ''
        if isinstance(o, unreal.PrimitiveComponent): s = f"visible={o.get_editor_property('visible')} hidden={o.get_editor_property('hidden_in_game')} col={o.get_collision_profile_name()}"
        if isinstance(o, unreal.StaticMeshComponent): s += ' ' + str(o.static_mesh and o.static_mesh.get_name())
        if isinstance(o, unreal.SceneComponent): s += f" loc={o.get_editor_property('relative_location').to_tuple()} rot={o.get_editor_property('relative_rotation').to_tuple()} sc={o.get_editor_property('relative_scale3d').to_tuple()}"
        print('  ', n, o.get_class().get_name(), s)


def remove(bp, names):
    H = SDS.k2_gather_subobject_data_for_blueprint(bp); k = [h for n, h, o in comps(bp) if n in names]
    if k: print('retirés', SDS.delete_subobjects(H[0], k, bp), names)


def dress(bp, who):
    m = cdo(bp).mesh; sk = unreal.load_asset(MESH + who)
    m.set_editor_property('override_materials', []); m.set_skeletal_mesh_asset(sk); m.set_editor_property('override_materials', [])


def child(path, parent):
    if EAL.does_asset_exist(path): return unreal.load_asset(path)
    f = unreal.BlueprintFactory(); f.set_editor_property('parent_class', parent.generated_class()); d, n = path.rsplit('/', 1)
    return unreal.AssetToolsHelpers.get_asset_tools().create_asset(n, d, unreal.Blueprint, f)


def done(bp):
    unreal.BlueprintEditorLibrary.compile_blueprint(bp); EAL.save_loaded_asset(bp); m = cdo(bp).mesh; print(bp.get_name(), m.get_skeletal_mesh_asset() and m.get_skeletal_mesh_asset().get_name(), len(m.get_editor_property('override_materials')))


LINES = {
    'Scavenger': ('Fouilleur', ['On trouve encore du cuivre dans les carcasses, à l\'est. Faut juste y arriver avant les brigands.', 'Tout ce que tu vois sur mon dos, quelqu\'un l\'a jeté un jour. Drôle d\'époque.', 'Si le vent tourne au rouge, oublie le butin et cours.', 'J\'ai creusé trois jours pour une batterie. Morte, évidemment.']),
    'Mechanic': ('Mécano', ['Une pompe, deux courroies et beaucoup de jurons : voilà ce qui fait tenir cette ville.', 'Touche à rien. Ce qui a l\'air cassé est cassé, le reste tient par la rouille.', 'Le sable finit toujours par gagner. Moi, je le fais juste patienter.', 'Ramène-moi de la ferraille propre et on pourra causer.']),
    'Water': ('Porteuse d\'eau', ['Deux jerricans le matin, deux le soir. L\'eau ne vient pas toute seule.', 'Bois avant d\'avoir soif. Après, il est déjà trop tard.', 'Le puits du sud a un goût de métal. On le boit quand même.', 'J\'ai vu le sable bouger hier, là où il n\'y avait pas de vent. J\'ai fait demi-tour.']),
    'Elder': ('L\'Ancienne', ['J\'ai connu des gens qui avaient connu la pluie. Tu te rends compte ?', 'Les capsules autour de mon cou ? Une par ville où j\'ai vécu. Il n\'en reste qu\'une.', 'Les brigands étaient des gosses d\'ici, avant. La faim fait le reste.', 'Assieds-toi près du feu ce soir. La nuit, le désert écoute.']),
}


def bandits():
    A = [unreal.load_asset('/Game/Characters/Mannequins/Anims/Unarmed/Attack/' + n) for n in ('MM_Attack_01', 'MM_Attack_02', 'MM_Attack_03')]
    me = unreal.load_asset(EN + 'BP_EnemyMelee'); ra = unreal.load_asset(EN + 'BP_EnemyRange')
    remove(ra, ['BowRoot', 'BowGrip', 'BowLimbUp', 'BowLimbDown', 'BowString'])
    dress(me, 'BanditBrute'); done(me); dress(ra, 'BanditGunner'); done(ra)
    w = child(EN + 'BP_EnemyRaider', me); dress(w, 'BanditRaider'); c = cdo(w)
    for k, v in dict(max_health=55.0, attack_damage=9.0, attack_cooldown=.9, melee_run_speed=float(cdo(me).get_editor_property('melee_run_speed')) * 1.15).items(): c.set_editor_property(k, v)
    done(w)


def anims():
    """Après compilation du C++ (AttackAnims)."""
    L = unreal.load_asset; A = [L('/Game/Characters/Mannequins/Anims/Unarmed/Attack/' + n) for n in ('MM_Attack_01', 'MM_Attack_02', 'MM_Attack_03')]; F = [L('/Game/Characters/Mannequins/Anims/Pistol/MM_Pistol_DryFire')]
    for n, a, r in (('BP_EnemyMelee', A, 1.1), ('BP_EnemyRaider', A, 1.4), ('BP_EnemyRange', F, 1.0)):
        bp = L(EN + n); c = cdo(bp); c.set_editor_property('attack_anims', a); c.set_editor_property('attack_montage_rate', r); done(bp); print([x.get_name() for x in cdo(bp).get_editor_property('attack_anims') if x])


def people():
    base = find('BP_NPC')[0]; mer = unreal.load_asset(find('BP_NPC_Merchant')[0]); dress(mer, 'Merchant'); done(mer); b = unreal.load_asset(base)
    for k, (name, lines) in LINES.items():
        bp = child(base.rsplit('/', 1)[0] + '/BP_NPC_' + k, b); dress(bp, 'Villager' + k); c = cdo(bp); c.set_editor_property('display_name', name); c.set_editor_property('dialogue_lines', []); c.set_editor_property('random_lines', lines); done(bp)


def town():
    for a in unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors():
        if a.get_class().get_name() == 'TownZone':
            base = find('BP_NPC')[0].rsplit('/', 1)[0]; R = []; tot = sum(r.get_editor_property('count') for r in a.get_editor_property('residents')); print(a.get_actor_label(), [(r.get_editor_property('npc_class').get_name(), r.get_editor_property('count')) for r in a.get_editor_property('residents')])
            for i, k in enumerate(LINES):
                r = unreal.TownResident(); r.set_editor_property('npc_class', unreal.load_asset(base + '/BP_NPC_' + k).generated_class()); r.set_editor_property('count', tot // 4 + (1 if i < tot % 4 else 0)); R.append(r)
            a.modify(); a.set_editor_property('residents', R); print('->', [(r.get_editor_property('npc_class').get_name(), r.get_editor_property('count')) for r in a.get_editor_property('residents')]); print(EAL.save_loaded_asset(a.get_package()) if False else unreal.EditorLoadingAndSavingUtils.save_packages([a.get_outermost()], True))
