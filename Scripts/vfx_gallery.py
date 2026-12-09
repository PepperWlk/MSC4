# Dev helper: lays a row of Niagara systems out in an empty corner of the map to preview them.
# Usage from the editor: set GALLERY (list of asset paths) then exec this file. Tag VFXGallery; CLEAR=True removes it.
import unreal

GX, GY, SPACING = 72000.0, 14000.0, 700.0
TAG = 'VFXGallery'
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()

def ground(x, y):
    h = unreal.SystemLibrary.line_trace_single(world, unreal.Vector(x, y, 20000), unreal.Vector(x, y, -20000),
        unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, False, [], unreal.DrawDebugTrace.NONE, True)
    t = h.to_tuple() if h else None
    return t[4].z if t and t[0] else 0.0

def clear():
    old = [a for a in eas.get_all_level_actors() if TAG in [str(t) for t in a.tags]]
    if old:
        eas.destroy_actors(old)

def lay(paths, z_off=0.0, scale=1.0):
    clear()
    out = []
    for i, p in enumerate(paths):
        x, y = GX, GY + i * SPACING
        a = eas.spawn_actor_from_class(unreal.NiagaraActor, unreal.Vector(x, y, ground(x, y) + z_off))
        comp = a.get_component_by_class(unreal.NiagaraComponent)
        comp.set_asset(unreal.load_asset(p))
        a.set_actor_scale3d(unreal.Vector(scale, scale, scale))
        comp.activate(True)
        a.set_actor_label('GAL_' + p.split('/')[-1])
        a.set_editor_property('tags', [unreal.Name(TAG)])
        out.append((p.split('/')[-1], x, y))
    print(out)
    print('camera', GX - 1800, GY + (len(paths) - 1) * SPACING / 2, ground(GX, GY) + 350)
