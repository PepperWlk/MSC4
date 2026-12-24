"""Vieillissement des textures : délavé, crasse, coulures, pièces cousues, rouille."""
import bpy, os
import numpy as np

OUT = r"D:\Program Files\GitHub\MSC4\SourceArt\Characters\Inhabitants\Textures"
NOMAD = r"D:\Program Files\GitHub\MSC4\SourceArt\Characters\Nomad\Textures"
os.makedirs(OUT, exist_ok=True)


def load(path, size=2048):
    im = bpy.data.images.load(path, check_existing=False)
    if im.size[0] != size or im.size[1] != size:
        im.scale(size, size)
    a = np.empty(size * size * 4, np.float32)
    im.pixels.foreach_get(a)
    bpy.data.images.remove(im)
    return a.reshape(size, size, 4).copy()


def save(name, a, alpha=False):
    """a : valeurs telles que stockées dans le PNG (sRGB pour les couleurs)."""
    h, w = a.shape[:2]
    if a.shape[2] == 3:
        a = np.dstack([a, np.ones((h, w), np.float32)])
    im = bpy.data.images.new(name, w, h, alpha=alpha)
    im.pixels.foreach_set(np.clip(a, 0, 1).astype(np.float32).ravel())
    p = os.path.join(OUT, name + '.png')
    im.filepath_raw = p; im.file_format = 'PNG'; im.save()
    bpy.data.images.remove(im)
    return p


def _up(g, n):
    k = g.shape[0]
    t = np.arange(n) * k / n
    i = t.astype(int); f = t - i; f = f * f * (3 - 2 * f)
    j = (i + 1) % k
    a = g[i][:, i] * (1 - f)[None, :] + g[i][:, j] * f[None, :]
    b = g[j][:, i] * (1 - f)[None, :] + g[j][:, j] * f[None, :]
    return a * (1 - f)[:, None] + b * f[:, None]


def fbm(n, base=4, octaves=6, seed=0, gain=0.55):
    r = np.random.default_rng(seed)
    o = np.zeros((n, n), np.float32); a = 1; s = 0
    for k in range(octaves):
        c = min(base * 2 ** k, n)
        o += a * _up(r.random((c, c)), n); s += a; a *= gain
    o /= s
    lo, hi = np.percentile(o, [1, 99])
    return np.clip((o - lo) / (hi - lo), 0, 1).astype(np.float32)


def ss(a, b, x):
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def lum(c):
    return c[..., 0] * .3 + c[..., 1] * .59 + c[..., 2] * .11


def lerp(a, b, t):
    return a + (b - a) * t[..., None]


def wear_cloth(name, diffuse, tint, ao=None, seed=0, desat=0.8, dirt=0.75, patches=6, contrast=1.0, size=2048, erase_logo=False, regions=()):
    """regions : (fonction masque(couleur d'origine)->0..1, teinte) pour retinter une partie (chemise sous veste...)."""
    src = load(diffuse, size); alpha = src[..., 3].copy(); c = src[..., :3].copy(); org = c.copy()
    if isinstance(erase_logo, tuple):     # (u, v, rayon, décalage) : recouvre le logo par le tissu voisin
        u, v, r0, du = erase_logo; yy, xx = np.mgrid[0:size, 0:size].astype(np.float32) / size
        k = 1 - ss(r0 * .92, r0, np.hypot(xx - u, yy - v)); c = lerp(c, np.roll(c, int(-du * size), 1), k); org = c.copy()
    elif erase_logo:
        m = (c[..., 0] > c[..., 2] + 0.05) & (c[..., 0] > 0.35)
        c[m] = np.array([0.16, 0.30, 0.55]) * (0.8 + 0.4 * lum(c[m]))[..., None]
    L = lum(c); ok = (alpha > .5) & (L > .04)
    for fn, _ in regions: ok &= fn(org) < .5
    mean = np.median(L[ok]) if ok.any() else L.mean()
    g = np.clip((L / max(mean, .05)) ** contrast, 0, 2.2)
    out = c * (1 - desat) + (np.array(tint)[None, None] * g[..., None]) * desat
    for fn, t in regions:
        k = fn(org)
        Lk = lum(org); mk = np.median(Lk[k > .5]) if (k > .5).any() else .5
        out = lerp(out, np.array(t)[None, None] * np.clip(Lk / max(mk, .05), .3, 1.9)[..., None], k)
    r = np.random.default_rng(seed)
    # pièces cousues
    yy, xx = np.mgrid[0:size, 0:size].astype(np.float32) / size
    pal = [(.42, .33, .22), (.30, .26, .21), (.36, .21, .15), (.27, .29, .24), (.48, .42, .32)]
    weave = 0.9 + 0.2 * ((np.sin(xx * size * 1.05) * np.sin(yy * size * 1.05)) * .5 + .5)
    for _ in range(patches):
        cx, cy = r.random(2); w, h = r.uniform(.022, .05, 2); a = r.uniform(-.5, .5)
        dx = (xx - cx) * np.cos(a) + (yy - cy) * np.sin(a); dy = -(xx - cx) * np.sin(a) + (yy - cy) * np.cos(a)
        wob = 0.0007 * np.sin(dx * 330 + r.random() * 6) + 0.0007 * np.sin(dy * 410) + .0016 * np.sin(dx * 60 + dy * 45)
        d = np.maximum(np.abs(dx) - w, np.abs(dy) - h) + wob
        m = 1 - ss(-.0012, .0012, d)
        col = np.array(pal[r.integers(len(pal))])[None, None] * (weave * (0.75 + .35 * np.clip(g, .4, 1.4)))[..., None]
        out = lerp(out, col, m * .92)
        out *= (1 - 0.5 * np.exp(-(d / .0022) ** 2))[..., None]
        along = np.where(np.abs(dx) - w > np.abs(dy) - h, dy, dx)
        st = (np.abs(d + .006) < .0013) & (np.sin(along * 900) > .1)
        out[st] = out[st] * .3 + np.array([.62, .56, .44]) * .7
    # délavé soleil, crasse, poussière, taches d'huile
    n1 = fbm(size, 3, 7, seed + 1); n2 = fbm(size, 9, 6, seed + 2); n3 = fbm(size, 40, 4, seed + 3)
    out = lerp(out, out * 1.25 + .05, ss(.55, .95, n1) * .5)
    grime = ss(.45, .85, n1 * .5 + n2 * .5) * dirt
    out = lerp(out, out * np.array([.42, .36, .29]), grime * .8)
    dust = ss(.5, .95, 1 - n2) * ss(.35, .75, n3) * dirt
    out = lerp(out, np.broadcast_to(np.array([.55, .45, .33]), out.shape), dust * .42)
    oil = ss(.80, .86, fbm(size, 7, 4, seed + 5))
    out = lerp(out, out * np.array([.28, .24, .2]), oil * .75 * min(1, dirt))
    out *= (0.9 + .2 * n3)[..., None]
    if ao:
        out *= (load(ao, size)[..., :1] * .75 + .25)
    return save(name, np.dstack([out, alpha]).astype(np.float32), alpha=True)


def wear_skin(name, diffuse, tan=(1, 1, 1), dirt=.5, seed=0, size=2048, gamma=1.0, desat=0.0):
    """Peau brûlée par le soleil et sale."""
    s = load(diffuse, size); c = s[..., :3] ** gamma
    if desat:
        c = lerp(c, np.repeat(lum(c)[..., None], 3, 2), np.full(c.shape[:2], desat, np.float32))
    c = c * np.array(tan)[None, None]
    n1 = fbm(size, 5, 7, seed); n2 = fbm(size, 14, 6, seed + 1); n3 = fbm(size, 90, 3, seed + 2)
    c = lerp(c, c * np.array([1.08, .84, .76]), ss(.5, .9, n1) * .45)                # rougeurs
    g = ss(.38, .98, n2) * (.45 + .55 * n3) * dirt
    c = lerp(c, c * np.array([.45, .38, .31]), g)                                    # crasse
    d = ss(.62, .95, 1 - n1) * ss(.4, .8, n3) * dirt
    c = lerp(c, np.broadcast_to(np.array([.60, .47, .34]), c.shape), d * .3)
    return save(name, c.astype(np.float32))


def copy_tex(name, path, size=1024):
    a = load(path, size)
    return save(name, a, alpha=True)


def painted_metal(size=1024):
    """Panneau peint, écaillé et rouillé (teinté ensuite dans la matière)."""
    rust = load(NOMAD + r"\T_Nomad_Rust_D.png", size)[..., :3]
    n1 = fbm(size, 4, 8, 11); n2 = fbm(size, 24, 5, 12); n3 = fbm(size, 5, 3, 13)
    k = n1 * .6 + n2 * .4
    paint = np.ones((size, size, 3), np.float32) * (0.62 + .2 * n3 + .08 * n2)[..., None]
    m = ss(.70, .735, k)
    edge = np.exp(-((k - .715) / .018) ** 2)
    out = lerp(paint, rust, m) * (1 - .45 * edge)[..., None]
    r = np.random.default_rng(5)
    yy, xx = np.mgrid[0:size, 0:size].astype(np.float32) / size
    for _ in range(45):                                                              # rayures
        a = r.uniform(0, 3.14); p = r.random(2); l = r.uniform(.03, .16)
        u = (xx - p[0]) * np.cos(a) + (yy - p[1]) * np.sin(a); v = -(xx - p[0]) * np.sin(a) + (yy - p[1]) * np.cos(a)
        q = (np.abs(v) < .0012) & (np.abs(u) < l)
        out[q] = out[q] * .5 + np.array([.32, .27, .24]) * .5
    save('T_WL_Paint_D', out)
    mask = np.repeat((m)[..., None], 3, 2).astype(np.float32)
    save('T_WL_Paint_M', mask)                                                       # 1 = métal nu


def grey_n(size=8):
    a = np.zeros((size, size, 3), np.float32); a[..., :] = (.5, .5, 1)
    return a


def normal_from(name, h, k=6.0):
    gx = (np.roll(h, -1, 1) - np.roll(h, 1, 1)) * k; gy = (np.roll(h, -1, 0) - np.roll(h, 1, 0)) * k
    n = np.dstack([-gx, -gy, np.ones_like(h)]); n /= np.linalg.norm(n, axis=2, keepdims=True)
    return save(name, (n * .5 + .5).astype(np.float32))


def rusted_steel(size=1024):
    """Tôle grise usée, plaques de rouille orangée, coulures, piqûres."""
    n1 = fbm(size, 4, 8, 61); n2 = fbm(size, 16, 6, 62); n3 = fbm(size, 90, 3, 63); n4 = fbm(size, 3, 4, 64)
    st = fbm(size, 64, 3, 65); steel = (.36 + .10 * n4 + .07 * n3 - .05 * n2)[..., None] * np.array([1.0, .97, .92])
    rust = lerp(np.broadcast_to(np.array([.21, .135, .095]), (size, size, 3)), np.broadcast_to(np.array([.41, .235, .135]), (size, size, 3)), ss(.3, .8, n2 * .6 + n3 * .4)) * (.75 + .5 * n3)[..., None]
    k = n1 * .62 + n2 * .28 + n3 * .10; m = ss(.44, .60, k); pit = ss(.72, .82, n3 * .5 + n2 * .5)
    out = lerp(steel, rust, m); out = lerp(out, out * .45, pit * .7); out *= (1 - .35 * np.exp(-((k - .47) / .02) ** 2))[..., None]
    r = np.random.default_rng(6); yy, xx = np.mgrid[0:size, 0:size].astype(np.float32) / size; scr = np.zeros((size, size), np.float32)
    for _ in range(90):
        a = r.uniform(0, 3.14); p = r.random(2); l = r.uniform(.02, .14); u = (xx - p[0]) * np.cos(a) + (yy - p[1]) * np.sin(a); v = -(xx - p[0]) * np.sin(a) + (yy - p[1]) * np.cos(a)
        scr[(np.abs(v) < .0009) & (np.abs(u) < l)] = 1
    out = lerp(out, np.broadcast_to(np.array([.52, .50, .47]), out.shape), scr * .6 * (1 - m * .5))
    save('T_WL_Metal_D', out.astype(np.float32))
    g = lambda a: np.repeat(np.clip(a, 0, 1)[..., None], 3, 2).astype(np.float32)
    save('T_WL_Metal_R', g(.42 + .42 * m + .12 * (n3 - .5) - .1 * scr)); save('T_WL_Metal_M', g(.9 * (1 - m)))
    normal_from('T_WL_Metal_N', n1 * .5 + n3 * .10 * (.3 + m) - pit * .10 - scr * .05, 5)


def grey_hair(name, diffuse, tint=(.62, .60, .57), size=1024):
    s = load(diffuse, size); L = lum(s[..., :3]); m = np.median(L[s[..., 3] > .5])
    return save(name, np.dstack([np.clip(L / m, .25, 1.6)[..., None] * np.array(tint), s[..., 3]]).astype(np.float32), alpha=True)


def blur(a, r):
    """Flou gaussien périodique (rayon en pixels)."""
    n, m = a.shape; fy = np.fft.fftfreq(n)[:, None]; fx = np.fft.rfftfreq(m)[None]
    return np.fft.irfft2(np.fft.rfft2(a) * np.exp(-2 * (np.pi * r) ** 2 * (fx * fx + fy * fy)), a.shape).astype(np.float32)


def cells(n, k, seed=0):
    """Bruit de Worley périodique : (distance au plus proche, écart avec le second, numéro)."""
    r = np.random.default_rng(seed); P = r.random((k, k, 2)).astype(np.float32); ID = r.random((k, k)).astype(np.float32)
    t = (np.arange(n, dtype=np.float32) + .5) * k / n; X, Y = np.meshgrid(t, t); ix, iy = X.astype(int), Y.astype(int)
    a = np.full((n, n), 9, np.float32); b = a.copy(); c = np.zeros((n, n), np.float32)
    for dy in (-1, 0, 1):
        for dx in (-1, 0, 1):
            jx, jy = ix + dx, iy + dy; q = P[jy % k, jx % k]; d = np.hypot(jx + q[..., 0] - X, jy + q[..., 1] - Y)
            m = d < a; b = np.where(m, a, np.minimum(b, d)); c = np.where(m, ID[jy % k, jx % k], c); a = np.where(m, d, a)
    return a, b - a, c


def skin_relief(name, diffuse, seed=0, size=2048, wrinkle=1.0, pores=1.0, oil=.12):
    """Relief et brillance de la peau : rides et plis tirés de la photo, pores, grain ; zones grasses et crasse mate."""
    L = lum(load(diffuse, size)); hp = blur(L, 1.2) - blur(L, 11); hp = np.clip(hp / max(1e-4, np.percentile(np.abs(hp), 97)), -1.6, 1.6)
    d, e, _ = cells(size, 230, seed); d2, _, _ = cells(size, 420, seed + 1); f = fbm(size, 9, 5, seed + 2)
    h = hp * .85 * wrinkle - ss(.34, .05, d) * .50 * pores * (.4 + .9 * f) - ss(.30, .05, d2) * .22 * pores + ss(.0, .25, e) * .16 * pores
    normal_from(name + '_N', h, .72)
    n2 = fbm(size, 30, 4, seed + 4); g = np.clip(.60 - oil * ss(.45, .8, f) + .10 * (n2 - .5) + .10 * ss(.2, -1, hp), .3, .9)
    return save(name + '_R', np.repeat(g[..., None], 3, 2).astype(np.float32))


def strand_tex(size=256):
    """Dégradé d'un poil : racine sombre, pointe délavée, teinte propre à chaque mèche (u)."""
    r = np.random.default_rng(3); u = np.repeat(r.uniform(.62, 1.25, 64), size // 64)[None, :]; t = np.linspace(0, 1, size)[:, None]      # v=0 en bas
    g = (.42 + .75 * t ** .8) * u; k = np.repeat(r.random(64), size // 64)[None, :]
    save('T_WL_Strand_D', np.dstack([g * (1 + .10 * k), g, g * (1 - .12 * k)]).astype(np.float32) * .8)
