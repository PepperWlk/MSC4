import importlib, time, traceback, sys
import wl_tex, wl_kit, wl_body, wl_people
def run(mod, name, views=('full', 'face'), force=False, fn='make'):
    t = time.time()
    try:
        m = importlib.import_module(mod)
        for x in (wl_tex, wl_kit, wl_body, wl_people, m): importlib.reload(x)
        wl_people.FORCE = force; getattr(m, fn)(); wl_people.FORCE = False
        V = dict(full=((0, .02, .98), (1.3, -3.9, 1.35), 60, (700, 1000)), back=((0, .02, .98), (-1.9, 3.6, 1.6), 60, (700, 1000)), front=((0, .02, .98), (0, -4.1, 1.1), 60, (700, 1000)),
                 face=((0, -.05, 1.62), (.35, -.75, 1.66), 70, (800, 850)), bust=((0, -.03, 1.45), (-.75, -1.35, 1.62), 60, (900, 900)))
        for v in views: wl_people.studio(name + '_' + v, *V[v])
        print('OK', round(time.time() - t, 1), 's')
    except Exception: print(traceback.format_exc()[-1800:])
def sheet(names, out, h=900):
    """Assemble plusieurs aperçus côte à côte."""
    import bpy, numpy as np, os
    P = wl_people.OUT + '\\Previews\\'; A = []
    for n in names:
        im = bpy.data.images.load(P + n + '.png', check_existing=False); w = int(im.size[0] * h / im.size[1]); im.scale(w, h)
        A.append(np.array(im.pixels[:], np.float32).reshape(h, w, 4)); bpy.data.images.remove(im)
    a = np.concatenate(A, 1); im = bpy.data.images.new('s', a.shape[1], h); im.pixels.foreach_set(a.ravel()); im.filepath_raw = P + out + '.png'; im.file_format = 'PNG'; im.save(); bpy.data.images.remove(im)

CAST = [('wl_merchant', 'Merchant', 'make'), ('wl_bandits', 'BanditBrute', 'brute'), ('wl_bandits', 'BanditRaider', 'raider'), ('wl_bandits', 'BanditGunner', 'gunner'),
        ('wl_villagers', 'VillagerScavenger', 'scavenger'), ('wl_villagers', 'VillagerMechanic', 'mechanic'), ('wl_villagers', 'VillagerWater', 'water'), ('wl_villagers', 'VillagerElder', 'elder')]
def build(names, views=('full', 'face'), force=True):
    """Fabrique, photographie et exporte ; journal filtré."""
    import io, contextlib, wl_bandits
    b = io.StringIO()
    with contextlib.redirect_stdout(b):
        for m, n, f in CAST:
            if n in names: run(m, n, views, force, f); wl_people.export(n)
    print('\n'.join(l for l in b.getvalue().splitlines() if not any(k in l for k in ('FBXElem', 'Falling', 'WARN', 'Info', 'FBX ')))[-2500:])
