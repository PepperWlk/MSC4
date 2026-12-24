"""Expressions du visage (cibles FACS de MPFB) : calculées sur le corps, suivies par barbe, sourcils, cils, dents, foulard."""
import bpy, gzip, os, importlib
import numpy as np
from mathutils import Vector as V, kdtree
import wl_body as W

# expression : {cible MPFB: dosage}
MORPHS = {
    'Blink': {'eye-left-closure': 1, 'eye-right-closure': 1},
    'Squint': {'eye-left-slit': .8, 'eye-right-slit': .8},
    'BrowUp': {f'eyebrows-{s}-{k}': w for s in ('left', 'right') for k, w in (('up', .8), ('inner-up', .5), ('extern-up', .4))},
    'BrowDown': {'eyebrows-left-down': 1, 'eyebrows-right-down': 1, 'nose-compression': .6},
    'Smile': {'mouth-corner-puller': .75, 'eye-left-slit': .25, 'eye-right-slit': .25},
    'Frown': {'mouth-depression': .8},
    'JawOpen': {'mouth-open': .42},
    'Wide': {'mouth-retraction': .8, 'mouth-parling': .8},
    'Pucker': {'mouth-pursing': .75, 'mouth-part-later': .25},
}
FOLLOW = ('Beard', 'Bandana')


def _load(name, race):
    base = importlib.import_module(W.B + 'locationservice').LocationService.get_mpfb_data('targets')
    p = os.path.join(base, 'expression', 'units', race, name + '.target.gz')
    d = {}
    for l in gzip.open(p, 'rt'):
        q = l.split()
        if len(q) == 4 and q[0][0] != '#': d[int(q[0])] = (float(q[1]) * .1, -float(q[3]) * .1, float(q[2]) * .1)    # dm, Y en haut -> m, Z en haut
    return d


def tag(body):
    """Numérote les sommets d'origine avant que les modificateurs en retirent."""
    n = len(body.data.vertices); a = body.data.attributes.new('oi', 'INT', 'POINT'); a.data.foreach_set('value', np.arange(n, dtype=np.int32))


def store(body, R, race):
    """Écrit chaque expression en attribut vectoriel 'm_<nom>' sur le corps figé. R : rotation de la tête au calage."""
    me = body.data; n = len(me.vertices); oi = np.empty(n, np.int32); me.attributes['oi'].data.foreach_get('value', oi); me.attributes.remove(me.attributes['oi'])
    M = np.array(R)
    for k, mix in MORPHS.items():
        D = np.zeros((max(oi.max() + 1, 20000), 3), np.float32)
        for t, w in mix.items():
            for i, v in _load(t, race).items():
                if i < len(D): D[i] += np.array(v) * w
        a = me.attributes.new('m_' + k, 'FLOAT_VECTOR', 'POINT'); a.data.foreach_set('vector', (D[oi] @ M.T).astype(np.float32).ravel())


def read(me, k):
    a = np.empty(len(me.vertices) * 3, np.float32); me.attributes['m_' + k].data.foreach_get('vector', a); return a.reshape(-1, 3)


def follow(o, body, mode='near'):
    """Fait suivre la peau à une pièce du visage."""
    me = o.data; bm = body.data; n = len(me.vertices); D = {k: read(bm, k) for k in MORPHS}
    co = np.empty(n * 3, np.float32); me.vertices.foreach_get('co', co); co = co.reshape(-1, 3)
    if mode == 'teeth':
        J = D['JawOpen']; m = np.linalg.norm(J, axis=1); jaw = J[m > np.percentile(m[m > 1e-4], 85)].mean(0); par = list(range(n))
        def f(i):
            while par[i] != i: par[i] = par[par[i]]; i = par[i]
            return i
        for e in me.edges: par[f(e.vertices[0])] = f(e.vertices[1])
        r = np.array([f(i) for i in range(n)]); mid = (co[:, 2].min() + co[:, 2].max()) / 2; out = np.zeros((n, 3), np.float32)
        for g in np.unique(r):
            s = r == g
            if co[s, 2].mean() < mid: out[s] = jaw
        res = {k: out if k == 'JawOpen' else np.zeros((n, 3), np.float32) for k in MORPHS}
    else:
        st = o.get('strand', 1); src = np.arange(n) // st * st                          # une mèche suit sa racine d'un bloc
        idx = [v.index for v in bm.vertices if any(np.abs(D[k][v.index]).sum() > 0 for k in ('JawOpen',)) or v.co.z > 1.40]
        t = kdtree.KDTree(len(idx))
        for i in idx: t.insert(bm.vertices[i].co, i)
        t.balance(); I = np.zeros((n, 4), int); Wt = np.zeros((n, 4), np.float32)
        for i in np.unique(src):
            for j, (_, q, d) in enumerate(t.find_n(V(co[i]), 4)): I[i, j] = q; Wt[i, j] = 1 / (d + 1e-4)
        Wt[src] /= 1; I = I[src]; Wt = Wt[src]; Wt /= Wt.sum(1, keepdims=True); res = {k: (D[k][I] * Wt[..., None]).sum(1) for k in MORPHS}
    for k, d in res.items():
        a = me.attributes.get('m_' + k) or me.attributes.new('m_' + k, 'FLOAT_VECTOR', 'POINT'); a.data.foreach_set('vector', d.astype(np.float32).ravel())


def to_keys(o):
    """Attributs -> clés de forme, une fois tout assemblé."""
    me = o.data; n = len(me.vertices); co = np.empty(n * 3, np.float32); me.vertices.foreach_get('co', co); D = {k: read(me, k) for k in MORPHS}
    for k in MORPHS: me.attributes.remove(me.attributes['m_' + k])
    o.shape_key_add(name='Basis', from_mix=False); rep = {}
    for k, d in D.items():
        s = o.shape_key_add(name=k, from_mix=False); s.value = 0; s.data.foreach_set('co', co + d.ravel()); rep[k] = round(float(np.linalg.norm(d, axis=1).max()) * 1000, 1)
    print('expressions (mm)', rep)
