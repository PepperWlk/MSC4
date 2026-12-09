"""Effets d'ambiance de la ville (fûts enflammés, fumées, étincelles, poussière, lumières).

Rejouable : supprime tout ce qui porte le tag CityVFX puis reconstruit.
S'appuie sur les props générés par city_generator.py (tag CityGen).
"""
import math
import random
import unreal

SEED = 4242
CX, CY, R = 45000.0, 45000.0, 8500.0
TAG = "CityVFX"

EX = "/Game/Fab/NiagaraExamples/"
OWN = "/Game/__Game/VFX/"
FIRE = OWN + "NS_KL_BarrelFire"
SMOKE_BLACK = OWN + "NS_KL_SmokePlume"
CHIMNEY = OWN + "NS_KL_ChimneySmoke"
SPARKS = EX + "FX_Sparks/NS_Spark_Impact_Looping"
DUST = OWN + "NS_KL_DustDrift"
MOTES = OWN + "NS_KL_DustMotes"
LOGS = "/Game/Fab/NiagaraExamples/Gallery/StaticMesh/SM_FireplaceLogs"
ROCKS = ["/Game/Fab/JustBStudios/PostApo/Meshes/SM_Rock_0%d" % i for i in range(1, 7)]

actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
rng = random.Random(SEED)


def clear():
    n = 0
    for a in actors.get_all_level_actors():
        if a.actor_has_tag(TAG):
            actors.destroy_actor(a)
            n += 1
    return n


def city_props():
    out = {}
    for a in actors.get_all_level_actors():
        if not a.actor_has_tag("CityGen"):
            continue
        if isinstance(a, unreal.StaticMeshActor):
            m = a.static_mesh_component.static_mesh
            key = m.get_name() if m else None
        else:
            key = a.get_class().get_name()
        out.setdefault(key, []).append(a)
    return out


def top_of(a):
    origin, ext = a.get_actor_bounds(False)
    return unreal.Vector(origin.x, origin.y, origin.z + ext.z)


def ground(x, y):
    hit = unreal.SystemLibrary.line_trace_single(
        unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world(),
        unreal.Vector(x, y, 20000), unreal.Vector(x, y, -20000),
        unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, False, [], unreal.DrawDebugTrace.NONE, True)
    if hit:
        return hit.to_tuple()[4].z  # impact_point
    return None


def niagara(path, loc, folder, scale=1.0, rot=None, floats=None, colors=None):
    a = actors.spawn_actor_from_class(unreal.NiagaraActor, loc, rot or unreal.Rotator(0, 0, 0))
    comp = a.niagara_component
    comp.set_asset(unreal.load_asset(path))
    for k, v in (floats or {}).items():
        comp.set_variable_float(k, v)
    for k, v in (colors or {}).items():
        comp.set_variable_linear_color(k, unreal.LinearColor(*v))
    a.set_actor_scale3d(unreal.Vector(scale, scale, scale))
    a.tags = [TAG]
    a.set_folder_path("City/VFX/" + folder)
    return a


def light(loc, folder, intensity, radius, color=(255, 150, 80)):
    a = actors.spawn_actor_from_class(unreal.PointLight, loc, unreal.Rotator(0, 0, 0))
    c = a.point_light_component
    c.set_intensity(intensity)
    c.set_attenuation_radius(radius)
    c.set_light_color(unreal.LinearColor(color[0] / 255, color[1] / 255, color[2] / 255, 1))
    c.set_editor_property("cast_shadows", False)
    a.tags = [TAG]
    a.set_folder_path("City/VFX/" + folder)
    return a


def campfire(loc, where):
    """Feu de camp : bûches au centre, cercle de pierres. Renvoie le nombre d'acteurs créés."""
    cls = unreal.load_class(None, "/Script/KenshiLike.KLCampfire")
    f = actors.spawn_actor_from_class(cls, loc, unreal.Rotator(0, 0, rng.uniform(0, 360)))
    f.base.set_static_mesh(unreal.load_asset(LOGS))
    f.fire.set_relative_scale3d(unreal.Vector(1.1, 1.1, 1.1))
    f.set_editor_property("light_intensity", 160.0)
    f.light.set_attenuation_radius(2200)
    f.tags = [TAG]
    f.set_folder_path("City/VFX/Campfires/" + where)
    f.set_actor_label("Campfire_" + where)
    n = 1
    for k in range(9):
        a = k / 9 * 2 * math.pi
        rp = unreal.Vector(loc.x + math.cos(a) * 75, loc.y + math.sin(a) * 75, loc.z)
        r = actors.spawn_actor_from_object(unreal.load_asset(rng.choice(ROCKS)), rp, unreal.Rotator(rng.uniform(0, 360), 0, rng.uniform(0, 360)))
        o, ext = r.get_actor_bounds(False)
        s = 22.0 / max(ext.x, ext.y, ext.z, 1.0)
        r.set_actor_scale3d(unreal.Vector(s, s, s * 0.7))
        r.static_mesh_component.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
        r.tags = [TAG]
        r.set_folder_path("City/VFX/Campfires/" + where)
        n += 1
    return n


def upright(a):
    r = a.get_actor_rotation()
    return abs(r.pitch) < 12 and abs(r.roll) < 12


def run():
    removed = clear()
    props = city_props()
    made = 0

    # Fûts enflammés : tous ceux des portes et du marché, une partie des autres
    barrels = [b for b in props.get("SM_Barrel", []) if upright(b)]
    gate_market = [b for b in barrels if str(b.get_folder_path()) in ("City/Gates", "City/Market")]
    others = [b for b in barrels if b not in gate_market]
    rng.shuffle(others)
    for b in gate_market + others[:8]:
        p = top_of(b)
        # NS_Fire émet depuis un disque (SM_Disk ~100 uu) : échelle 0.55 = diamètre du fût
        niagara(FIRE, unreal.Vector(p.x, p.y, p.z + 2), "Fire", 0.55,
                floats={"Flame Scale": 0.9, "Smoke Spawn Scale": 0.3,
                        "Base Light Intentsity": 4.0, "Base Light Attenuation Radius": 900})
        made += 1

    # Épaves de voitures : fumée noire, et quelques-unes en feu
    cars = [c for c in props.get("SM_Car", []) if str(c.get_folder_path()) == "City/Props"]
    rng.shuffle(cars)
    for i, c in enumerate(cars[:6]):
        p = top_of(c)
        niagara(SMOKE_BLACK, unreal.Vector(p.x, p.y, p.z - 40), "Smoke", 0.8)
        if i < 3:
            niagara(FIRE, unreal.Vector(p.x, p.y, p.z - 30), "Fire", 1.6,
                    floats={"Flame Scale": 1.3, "Smoke Spawn Scale": 0.6,
                            "Base Light Intentsity": 8.0, "Base Light Attenuation Radius": 1400})
        made += 1

    # Cheminées / fumées domestiques sur une partie des bâtiments
    buildings = [b for k, v in props.items() if k and k.startswith("BP_Building") for b in v]
    rng.shuffle(buildings)
    for b in buildings[:14]:
        p = top_of(b)
        o, ext = b.get_actor_bounds(False)
        x = o.x + rng.uniform(-0.4, 0.4) * ext.x
        y = o.y + rng.uniform(-0.4, 0.4) * ext.y
        niagara(CHIMNEY, unreal.Vector(x, y, p.z - 20), "Smoke", rng.uniform(0.7, 1.1))
        made += 1

    # Étincelles sur les armoires électriques et quelques poteaux
    cabinets = props.get("SM_Electric_Cabinet", [])
    poles = props.get("SM_Electric_Pole_01", [])
    rng.shuffle(cabinets)
    rng.shuffle(poles)
    for c in cabinets[:4]:
        o, ext = c.get_actor_bounds(False)
        niagara(SPARKS, unreal.Vector(o.x, o.y, o.z + ext.z * 0.5), "Sparks", 0.6)
        made += 1
    for pl in poles[:3]:
        p = top_of(pl)
        niagara(SPARKS, unreal.Vector(p.x, p.y, p.z - 60), "Sparks", 0.8)
        made += 1

    # Poussière qui traîne dans les rues
    world_pts = 0
    tries = 0
    while world_pts < 22 and tries < 200:
        tries += 1
        ang = rng.uniform(0, 2 * math.pi)
        d = math.sqrt(rng.uniform(0.02, 1.0)) * (R - 600)
        x, y = CX + math.cos(ang) * d, CY + math.sin(ang) * d
        z = ground(x, y)
        if z is None:
            continue
        niagara(DUST, unreal.Vector(x, y, z + 40), "Dust", rng.uniform(0.9, 1.4))
        world_pts += 1
        made += 1

    # Lumières chaudes du marché (guirlandes / lampes) et des postes de garde
    for i in range(6):
        ang = i / 6 * 2 * math.pi + rng.uniform(-0.2, 0.2)
        x, y = CX + math.cos(ang) * 900, CY + math.sin(ang) * 900
        z = ground(x, y)
        if z is not None:
            light(unreal.Vector(x, y, z + 380), "Lights", 45, 1500, (255, 170, 95))
            made += 1

    # Poussière en suspension dans la lumière (rues et places)
    for i in range(14):
        ang = rng.uniform(0, 2 * math.pi)
        d = math.sqrt(rng.uniform(0.0, 1.0)) * (R - 900)
        x, y = CX + math.cos(ang) * d, CY + math.sin(ang) * d
        z = ground(x, y)
        if z is not None:
            niagara(MOTES, unreal.Vector(x, y, z + 260), "Motes", rng.uniform(0.8, 1.3))
            made += 1

    # Feux de camp : allumés la nuit, les habitants viennent s'asseoir autour (AKLCampfire)
    spots = []
    for i in range(4):  # dans la ville
        ang = i / 4 * 2 * math.pi + rng.uniform(-0.5, 0.5)
        spots.append((ang, rng.uniform(1700, R - 1400), "City"))
    for i in range(3):  # campements isolés hors des remparts
        ang = rng.uniform(0, 2 * math.pi)
        spots.append((ang, R + rng.uniform(2500, 6000), "Outside"))
    for ang, d, where in spots:
        x, y = CX + math.cos(ang) * d, CY + math.sin(ang) * d
        z = ground(x, y)
        if z is None:
            continue
        made += campfire(unreal.Vector(x, y, z), where)

    # Feux de camp dans les villes habitées (ATownZone) : c'est là que les PNJ viennent s'asseoir la nuit
    for t in actors.get_all_level_actors():
        if not isinstance(t, unreal.TownZone):
            continue
        o, ext = t.get_actor_bounds(False)
        # Hauteur du sol de référence : la plus basse d'un échantillon (évite de poser le feu sur un toit)
        samples = [ground(o.x + i * ext.x * 0.3, o.y + j * ext.y * 0.3) for i in (-1, 0, 1) for j in (-1, 0, 1)]
        samples = [z for z in samples if z is not None]
        if not samples:
            continue
        floor_z = min(samples)
        for k in range(2):
            for _ in range(40):
                x = o.x + rng.uniform(-0.4, 0.4) * ext.x
                y = o.y + rng.uniform(-0.4, 0.4) * ext.y
                z = ground(x, y)
                near_stall = any(isinstance(m, unreal.NPCBase) and m.get_editor_property("npc_role") == unreal.NPCRole.MERCHANT
                                 and (m.get_actor_location() - unreal.Vector(x, y, m.get_actor_location().z)).length() < 600
                                 for m in actors.get_all_level_actors())
                if z is not None and abs(z - floor_z) < 120 and not near_stall:
                    made += campfire(unreal.Vector(x, y, z), "Town")
                    break

    # Météo (brume du matin, nuit claire, chaleur, sable à l'écran) : un seul acteur
    w = actors.spawn_actor_from_class(unreal.load_class(None, "/Script/KenshiLike.KLWeather"), unreal.Vector(CX, CY, 500))
    w.set_actor_label("KL_Weather")
    w.tags = [TAG]
    w.set_folder_path("Environment")
    made += 1

    print("removed", removed, "spawned", made)


run()
