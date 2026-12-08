# Post-apocalyptic walled city generator for Lvl_ThirdPerson.
# Run inside the Unreal Editor (Python Editor Script Plugin).
# Re-running deletes every actor tagged TAG and rebuilds the city from SEED.
# North = +X, South = -X.
import unreal, math, random, time

SEED = 20261208
CX, CY = 45000.0, 45000.0      # map centre
R = 8500.0                     # mean wall radius (uu)
TAG = 'CityGen'
PA = '/Game/Fab/JustBStudios/PostApo/Meshes/'
OW = '/Game/Fab/OldWest/VOL7/Meshes/'
BPP = '/Game/Fab/JustBStudios/PostApo/Blueprints/'

rnd = random.Random(SEED)
t0 = time.time()
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()

# ------------------------------------------------------------------ cleanup
old = [a for a in eas.get_all_level_actors() if TAG in [str(t) for t in a.tags]]
if old:
    eas.destroy_actors(old)
print('removed', len(old))

# ------------------------------------------------------------------ ground
TERRAIN = ('SM_DesertMesh', 'BP_MapGenerator')

def trace_ground(x, y):
    ignore = []
    for _ in range(4):
        h = unreal.SystemLibrary.line_trace_single(
            world, unreal.Vector(x, y, 20000), unreal.Vector(x, y, -20000),
            unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, False, ignore,
            unreal.DrawDebugTrace.NONE, True)
        if isinstance(h, tuple):
            h = h[-1]
        if h is None:
            return None
        t = h.to_tuple()
        if not t[0]:
            return None
        act = t[9]
        if act is None or act.get_actor_label().startswith(TERRAIN):
            return t[4].z
        ignore.append(act)
    return None

STEP = 250.0
HALF = 12500.0
N = int(2 * HALF / STEP) + 1
X0, Y0 = CX - HALF, CY - HALF
HM = []
last = 0.0
for i in range(N):
    row = []
    for j in range(N):
        z = trace_ground(X0 + i * STEP, Y0 + j * STEP)
        if z is None:
            z = last
        last = z
        row.append(z)
    HM.append(row)

def ground(x, y):
    fx = min(max((x - X0) / STEP, 0.0), N - 1.001)
    fy = min(max((y - Y0) / STEP, 0.0), N - 1.001)
    i, j = int(fx), int(fy)
    ax, ay = fx - i, fy - j
    return (HM[i][j] * (1 - ax) * (1 - ay) + HM[i + 1][j] * ax * (1 - ay)
            + HM[i][j + 1] * (1 - ax) * ay + HM[i + 1][j + 1] * ax * ay)

print('heightmap ok %.1fs' % (time.time() - t0))

# ------------------------------------------------------------------ spawn helpers
_cache = {}
def asset(p):
    if p not in _cache:
        _cache[p] = unreal.load_asset(p)
        if _cache[p] is None:
            raise RuntimeError('missing asset ' + p)
    return _cache[p]

COUNT = {}
def finish(a, folder):
    a.set_editor_property('tags', [unreal.Name(TAG)])
    a.set_folder_path(unreal.Name('City/' + folder))
    COUNT[folder] = COUNT.get(folder, 0) + 1

def drop(a, sink=10.0):
    o, e = a.get_actor_bounds(False)
    g = min(ground(o.x + sx * e.x, o.y + sy * e.y) for sx in (-1, 0, 1) for sy in (-1, 0, 1))
    loc = a.get_actor_location()
    loc.z += (g - sink) - (o.z - e.z)
    a.set_actor_location(loc, False, False)

def sm(name, x, y, yaw=0.0, pitch=0.0, roll=0.0, s=1.0, folder='Props', z=None, sink=8.0):
    path = name if name.startswith('/') else PA + name
    if isinstance(s, (int, float)):
        s = (s, s, s)
    a = eas.spawn_actor_from_object(asset(path), unreal.Vector(x, y, z if z is not None else ground(x, y)),
                                    unreal.Rotator(roll=roll, pitch=pitch, yaw=yaw))
    a.set_actor_scale3d(unreal.Vector(*s))
    if z is None:
        drop(a, sink)
    finish(a, folder)
    return a

def ow(name, *args, **kw):
    return sm(OW + name, *args, **kw)

BSIZE = {'BP_Building_01': (287, 461), 'BP_Building_02': (310, 334), 'BP_Building_03': (874, 1550),
         'BP_Building_04': (641, 313), 'BP_Building_05': (954, 594), 'BP_Building_06': (577, 610),
         'BP_Building_07': (553, 285), 'BP_Building_08': (560, 565)}
BWEIGHT = [('BP_Building_01', 2.0), ('BP_Building_02', 2.0), ('BP_Building_04', 1.5), ('BP_Building_05', 1.0),
           ('BP_Building_06', 1.2), ('BP_Building_07', 1.6), ('BP_Building_08', 1.2)]

def pick_building():
    tot = sum(w for _, w in BWEIGHT)
    v = rnd.uniform(0, tot)
    for k, w in BWEIGHT:
        v -= w
        if v <= 0:
            return k
    return BWEIGHT[-1][0]

def brad(kind, s):
    w, d = BSIZE[kind]
    return 0.5 * math.hypot(w, d) * s * 0.85

def building(kind, x, y, yaw, s=1.0):
    cls = asset(BPP + kind).generated_class()
    a = eas.spawn_actor_from_class(cls, unreal.Vector(x, y, ground(x, y)), unreal.Rotator(roll=0, pitch=0, yaw=yaw))
    a.set_actor_scale3d(unreal.Vector(s, s, s))
    o, e = a.get_actor_bounds(False)
    loc = a.get_actor_location()
    loc.x += x - o.x
    loc.y += y - o.y
    a.set_actor_location(loc, False, False)
    drop(a, 18.0)
    finish(a, 'Buildings')
    return a

OCC = []   # (x, y, r, isBuilding)
def free(x, y, r):
    for ox, oy, orr, _ in OCC:
        if (x - ox) ** 2 + (y - oy) ** 2 < (r + orr) ** 2:
            return False
    return True

# ------------------------------------------------------------------ wall shape
P1, P2, P3 = rnd.uniform(0, 6.28), rnd.uniform(0, 6.28), rnd.uniform(0, 6.28)
def wr(th):
    return R * (1 + 0.075 * math.sin(3 * th + P1) + 0.05 * math.sin(5 * th + P2) + 0.025 * math.sin(11 * th + P3))

def wp(th):
    r = wr(th)
    return CX + r * math.cos(th), CY + r * math.sin(th)

def wtan(th):
    a, b = wp(th - 0.001), wp(th + 0.001)
    dx, dy = b[0] - a[0], b[1] - a[1]
    l = math.hypot(dx, dy)
    return dx / l, dy / l

def inside(x, y, margin):
    th = math.atan2(y - CY, x - CX)
    return math.hypot(x - CX, y - CY) < wr(th) - margin

def deg(rad):
    return math.degrees(rad)

GATES = [0.0, math.pi]
GW = 760.0   # half opening along the wall
def angdist(a, b):
    d = (a - b) % (2 * math.pi)
    return min(d, 2 * math.pi - d)
def in_gate(th, extra=0.0):
    return any(angdist(th, g) * wr(g) < GW + extra for g in GATES)

# ------------------------------------------------------------------ roads (kept clear)
ROADS = []   # (points, half width)
def add_road(pts, hw):
    ROADS.append((pts, hw))

def road_clear(x, y):
    best = 1e9
    for pts, hw in ROADS:
        for px, py in pts:
            d = math.hypot(x - px, y - py) - hw
            if d < best:
                best = d
    return best

gN, gS = wp(0.0), wp(math.pi)
ph = rnd.uniform(0, 6.28)
main = []
n = int((gN[0] - gS[0]) / 150)
for k in range(n + 1):
    s = k / n
    x = gN[0] + (gS[0] - gN[0]) * s
    y = CY + math.sin(math.pi * s) * (1100 * math.sin(2.3 * math.pi * s + ph) + 350)
    main.append((x, y))
add_road(main, 420)

def heading_at(pts, k):
    a, b = pts[max(k - 1, 0)], pts[min(k + 1, len(pts) - 1)]
    return math.atan2(b[1] - a[1], b[0] - a[0])

kp = int(len(main) * 0.47)
PX, PY = main[kp]          # plaza centre
PR = 1500.0

def alley(x, y, h, length, bias):
    pts = [(x, y)]
    for _ in range(int(length / 150)):
        h += bias + rnd.uniform(-0.05, 0.05)
        x += 150 * math.cos(h)
        y += 150 * math.sin(h)
        if not inside(x, y, 1000):
            break
        pts.append((x, y))
    return pts

hm = heading_at(main, kp)
add_road(alley(PX, PY, hm + math.pi / 2 + rnd.uniform(-0.3, 0.3), 6500, 0.012), 280)
add_road(alley(PX, PY, hm - math.pi / 2 + rnd.uniform(-0.3, 0.3), 6500, -0.010), 280)
k2 = int(len(main) * 0.2)
add_road(alley(*main[k2], heading_at(main, k2) - math.pi / 2 - 0.4, 5500, 0.015), 260)
k3 = int(len(main) * 0.76)
add_road(alley(*main[k3], heading_at(main, k3) + math.pi / 2 + 0.3, 5500, -0.014), 260)

def ok_spot(x, y, r, wall_margin=550, road_mult=0.6):
    if not inside(x, y, r + wall_margin):
        return False
    if math.hypot(x - PX, y - PY) < PR + r:
        return False
    if road_clear(x, y) < r * road_mult:
        return False
    return free(x, y, r)

# ================================================================== WALL
def wall_plate(x, y, yaw, tx, ty, nx, ny, ds, hmin=2.1, hmax=2.7):
    big = rnd.choice(['SM_MetalPlate_06', 'SM_MetalPlate_07'])
    sz = rnd.uniform(hmin, hmax)
    a = sm(big, x, y, yaw + rnd.uniform(-4, 4), rnd.uniform(-2, 2), rnd.uniform(-4, 4),
           (ds / 207.0 * 1.18, 2.0, sz), 'Walls', sink=45)
    small = rnd.choice(['SM_MetalPlate_01', 'SM_MetalPlate_02', 'SM_MetalPlate_03', 'SM_MetalPlate_04',
                        'SM_MetalPlate_10', 'SM_MetalPlate_11', 'SM_MetalPlate_12', 'SM_MetalPlate_09'])
    ox, oy = x + tx * ds * 0.5 - nx * 24, y + ty * ds * 0.5 - ny * 24
    sm(small, ox, oy, yaw + rnd.uniform(-6, 6), rnd.uniform(-3, 3), rnd.uniform(-5, 5),
       (rnd.uniform(2.1, 2.7), 2.0, rnd.uniform(1.6, 2.3)), 'Walls', sink=45)
    if rnd.random() < 0.3:
        p = rnd.choice(['SM_MetalPlate_05', 'SM_MetalPlate_08', 'SM_MetalPlate_13'])
        sm(p, x + nx * 14 + tx * rnd.uniform(-120, 120), y + ny * 14 + ty * rnd.uniform(-120, 120),
           yaw, rnd.uniform(-25, 25), 0, rnd.uniform(1.4, 2.2), 'Walls',
           z=ground(x, y) + rnd.uniform(90, 320))
    return a

def wall_top_wire(a, x, y, yaw, tx, ty, ds):
    o, e = a.get_actor_bounds(False)
    top = o.z + e.z - 12
    sx, sy = x - tx * ds * 0.6, y - ty * ds * 0.6
    sm('SM_BarbedWire', sx, sy, yaw + rnd.uniform(-3, 3), rnd.uniform(-2, 2), 0, (ds * 1.2 / 100.0, 1, 3), 'Walls', z=top)

def brace(x, y, nx, ny):
    ang = deg(math.atan2(ny, nx))
    bx, by = x - nx * 120, y - ny * 120
    sm('SM_Plank_06', bx, by, ang + rnd.uniform(-8, 8), 52 + rnd.uniform(-6, 6), 0, (1.35, 1.6, 1.6), 'Walls',
       z=ground(bx, by) + 150)

def junk_outside(x, y, yaw, tx, ty, nx, ny):
    r = rnd.random()
    if r < 0.35:
        roll = 180 if rnd.random() < 0.15 else rnd.uniform(-10, 10)
        sm('SM_Car', x + nx * 230, y + ny * 230, yaw + rnd.uniform(-15, 15), rnd.uniform(-4, 4), roll, 1.0, 'Walls', sink=25)
    elif r < 0.6:
        for k in range(rnd.randint(2, 4)):
            off = (k - 1.5) * 130 + rnd.uniform(-20, 20)
            sm('SM_ConcreteBarrier', x + nx * 140 + tx * off, y + ny * 140 + ty * off,
               yaw + rnd.uniform(-12, 12), 0, rnd.uniform(-3, 3), 1.3, 'Walls', sink=6)
    elif r < 0.8:
        for k in range(rnd.randint(2, 5)):
            bx = x + nx * rnd.uniform(90, 260) + tx * rnd.uniform(-180, 180)
            by = y + ny * rnd.uniform(90, 260) + ty * rnd.uniform(-180, 180)
            if rnd.random() < 0.5:
                sm('SM_Barrel', bx, by, rnd.uniform(0, 360), 0, 90 if rnd.random() < 0.3 else 0, 1.0, 'Walls')
            else:
                sm('SM_Wheel', bx, by, rnd.uniform(0, 360), 0, 90, 1.6, 'Walls', sink=2)
    else:
        sm(rnd.choice(['SM_DryBush_02', 'SM_DryBush_01_Short', 'SM_DryGrass_01_1']),
           x + nx * rnd.uniform(150, 400), y + ny * rnd.uniform(150, 400), rnd.uniform(0, 360), s=rnd.uniform(0.8, 1.3), folder='Vegetation')

TOWERS = [0.62, 1.47, 2.31, 3.97, 4.69, 5.58]
TOWERS = [t + rnd.uniform(-0.08, 0.08) for t in TOWERS]
tower_done = set()

th = 0.0
step_i = 0
run_left, run_type = 0, 'plates'
while th < 2 * math.pi:
    ds = rnd.uniform(330, 390)
    th += ds / wr(th)
    if th >= 2 * math.pi:
        break
    if in_gate(th, 220):
        continue
    step_i += 1
    if run_left <= 0:
        v = rnd.random()
        run_type = 'plates' if v < 0.45 else 'palisade' if v < 0.65 else 'junk' if v < 0.85 else 'rock'
        run_left = rnd.randint(3, 9)
        run_first = True
    else:
        run_first = False
    run_left -= 1
    x, y = wp(th)
    tx, ty = wtan(th)
    nx, ny = ty, -tx
    yaw = deg(math.atan2(ty, tx))

    if run_type == 'palisade':
        a = sm('SM_Planks_01', x, y, yaw + rnd.uniform(-4, 4), rnd.uniform(-2, 2), rnd.uniform(-5, 5),
               (ds / 296.0 * 1.22, 2.0, rnd.uniform(1.9, 2.4)), 'Walls', sink=40)
        px_, py_ = x - nx * 30 + tx * ds * 0.5, y - ny * 30 + ty * ds * 0.5
        sm('SM_Plank_06', px_, py_, yaw, 88 + rnd.uniform(-4, 4), 0, (1.65, 1.8, 1.8), 'Walls',
           z=ground(px_, py_) + 200)
        if rnd.random() < 0.6:
            small = rnd.choice(['SM_MetalPlate_01', 'SM_MetalPlate_02', 'SM_MetalPlate_10', 'SM_MetalPlate_12'])
            sm(small, x - nx * 22 + tx * ds * 0.3, y - ny * 22 + ty * ds * 0.3, yaw + rnd.uniform(-6, 6), 0,
               rnd.uniform(-5, 5), (rnd.uniform(2.0, 2.6), 2.0, rnd.uniform(1.5, 2.0)), 'Walls', sink=45)
    else:
        a = wall_plate(x, y, yaw, tx, ty, nx, ny, ds,
                       1.7 if run_type == 'rock' else 2.1, 2.2 if run_type == 'rock' else 2.7)
        if run_type == 'junk':
            junk_outside(x, y, yaw, tx, ty, nx, ny)
        if run_type == 'rock' and run_first:
            rk = rnd.choice(['SM_Rock_04', 'SM_Rock_06', 'SM_Rock_02'])
            sc = 0.55 if rk == 'SM_Rock_02' else rnd.uniform(0.9, 1.2)
            sm(rk, x + nx * 230, y + ny * 230, rnd.uniform(0, 360), rnd.uniform(-5, 5), rnd.uniform(-5, 5), sc, 'Walls', sink=120)
    if rnd.random() < 0.45:
        wall_top_wire(a, x, y, yaw, tx, ty, ds)
    if step_i % 3 == 0:
        brace(x, y, nx, ny)
    for i, tt in enumerate(TOWERS):
        if i not in tower_done and th >= tt:
            tower_done.add(i)
            twx, twy = x - nx * 170, y - ny * 170
            sm('SM_WaterTankMerged', twx, twy, rnd.uniform(0, 360), 0, 0, rnd.uniform(1.0, 1.2), 'Walls', sink=20)
            OCC.append((twx, twy, 260, False))
            if rnd.random() < 0.6:
                sm('SM_Stairs_03', twx - nx * 260, twy - ny * 260, deg(math.atan2(-ny, -nx)) + 90, 0, 0, 1.0, 'Walls', sink=10)

print('wall ok %.1fs' % (time.time() - t0))

# ================================================================== GATES
def gate_frame(th):
    x, y = wp(th)
    tx, ty = wtan(th)
    nx, ny = ty, -tx
    return x, y, tx, ty, nx, ny, deg(math.atan2(ty, tx))

def chicane(x, y, tx, ty, nx, ny, yaw, rows):
    for r_i, (dist, side) in enumerate(rows):
        for k in range(rnd.randint(3, 4)):
            off = side * (250 + k * 128) + rnd.uniform(-15, 15)
            sm('SM_ConcreteBarrier', x + nx * dist + tx * off, y + ny * dist + ty * off,
               yaw + rnd.uniform(-10, 10), 0, rnd.uniform(-3, 3), 1.35, 'Gates', sink=6)
        wx, wy = x + nx * (dist + 90) + tx * side * 300, y + ny * (dist + 90) + ty * side * 300
        sm('SM_BarbedWire', wx, wy, yaw + rnd.uniform(-10, 10), 0, 0, (5.5, 1, 4), 'Gates', z=ground(wx, wy) + 40)

# ---- North gate: two tank towers, two open leaves, crooked banner, chicane
x, y, tx, ty, nx, ny, yaw = gate_frame(0.0)
hw = GW - 90
for side in (-1, 1):
    twx, twy = x + tx * side * (GW + 60) - nx * 60, y + ty * side * (GW + 60) - ny * 60
    sm('SM_WaterTankMerged', twx, twy, rnd.uniform(0, 360), 0, 0, 1.15, 'Gates', sink=20)
    OCC.append((twx, twy, 280, False))
hA = (x - tx * hw, y - ty * hw)
hB = (x + tx * hw, y + ty * hw)
sm('SM_Gate_01', hA[0], hA[1], yaw + 72, 0, 0, (1.6, 1.5, 1.8), 'Gates', sink=4)
sm('SM_Gate_01', hB[0], hB[1], yaw + 180 - 85, 0, 2, (1.6, 1.5, 1.8), 'Gates', sink=4)
bz = ground(x, y) + 600
sm('SM_MetalPlate_14', x - nx * 40, y - ny * 40, yaw, 4, 0, ((2 * GW + 250) / 506.0, 2.0, 1.3), 'Gates', z=bz)
sm('SM_MetalPlate_09', x - nx * 52 + tx * 180, y - ny * 52 + ty * 180, yaw, -9, 0, 1.4, 'Gates', z=bz + 30)
chicane(x, y, tx, ty, nx, ny, yaw, [(650, -1), (1050, 1), (1450, -1)])
for k in range(5):
    bx, by = x + nx * rnd.uniform(250, 600) + tx * rnd.choice([-1, 1]) * rnd.uniform(650, 900), \
             y + ny * rnd.uniform(250, 600) + ty * rnd.choice([-1, 1]) * rnd.uniform(650, 900)
    sm('SM_Barrel', bx, by, rnd.uniform(0, 360), 0, 0, 1.0, 'Gates')
gpx, gpy = x - nx * 900 + tx * 1100, y - ny * 900 + ty * 1100
building('BP_Building_07', gpx, gpy, yaw + 180 + rnd.uniform(-8, 8), 1.0)
OCC.append((gpx, gpy, brad('BP_Building_07', 1.0), True))
for k in range(4):
    sm(rnd.choice(['SM_PaletteBoxes_01', 'SM_Box_01', 'SM_Box_03', 'SM_PaletteBoxes_02']),
       gpx - tx * 450 + rnd.uniform(-120, 120), gpy - ty * 450 + rnd.uniform(-120, 120), rnd.uniform(0, 360), folder='Gates')

# ---- South gate: one tank tower, car stack, sliding trailer, poles with sign
x, y, tx, ty, nx, ny, yaw = gate_frame(math.pi)
twx, twy = x - tx * (GW + 60) - nx * 60, y - ty * (GW + 60) - ny * 60
sm('SM_WaterTankMerged', twx, twy, rnd.uniform(0, 360), 0, 0, 1.1, 'Gates', sink=20)
OCC.append((twx, twy, 280, False))
cx_, cy_ = x + tx * (GW + 200) - nx * 40, y + ty * (GW + 200) - ny * 40
c1 = sm('SM_Car', cx_, cy_, deg(math.atan2(ny, nx)) + 8, 0, 0, 1.0, 'Gates', sink=20)
o, e = c1.get_actor_bounds(False)
sm('SM_Car', cx_ + rnd.uniform(-30, 30), cy_ + rnd.uniform(-30, 30), deg(math.atan2(ny, nx)) - 6, 2, 7, 1.0, 'Gates', z=o.z + e.z + 95)
sm('SM_Car', cx_ + tx * 260, cy_ + ty * 260, deg(math.atan2(ny, nx)) + 95, 0, 180, 1.0, 'Gates', sink=20)
OCC.append((cx_, cy_, 380, False))
trx, try_ = x + tx * 420 - nx * 330, y + ty * 420 - ny * 330
sm('SM_Trailer', trx, try_, yaw + rnd.uniform(-4, 4), 0, 0, 1.0, 'Gates', sink=10)
OCC.append((trx, try_, 400, False))
sm('SM_Gate_01', x - tx * (GW - 90), y - ty * (GW - 90), yaw - 105, 0, 5, (1.6, 1.5, 1.8), 'Gates', sink=4)
for side in (-1, 1):
    px_, py_ = x + tx * side * (GW - 120) + nx * 60, y + ty * side * (GW - 120) + ny * 60
    sm('SM_Electric_Pole_01', px_, py_, yaw + 90 + rnd.uniform(-6, 6), 0, side * 2, 1.0, 'Gates', sink=30)
sm('SM_MetalPlate_14', x + nx * 60, y + ny * 60, yaw, -6, 0, ((2 * GW - 120) / 506.0, 2.0, 1.1), 'Gates', z=ground(x, y) + 640)
for k in range(5):
    side = -1 if k % 2 else 1
    d = 500 + k * 260
    for j in range(3):
        off = side * (420 - k * 55) + j * 125 * side
        sm('SM_ConcreteBarrier', x + nx * d + tx * off, y + ny * d + ty * off,
           yaw + side * 25 + rnd.uniform(-8, 8), 0, rnd.uniform(-3, 3), 1.3, 'Gates', sink=6)
for k in range(6):
    sm(rnd.choice(['SM_PaletteBoxes_01', 'SM_PaletteBoxes_02', 'SM_Barrel', 'SM_Box_02']),
       x - nx * rnd.uniform(500, 900) + tx * rnd.choice([-1, 1]) * rnd.uniform(700, 1000),
       y - ny * rnd.uniform(500, 900) + ty * rnd.choice([-1, 1]) * rnd.uniform(700, 1000), rnd.uniform(0, 360), folder='Gates')

print('gates ok %.1fs' % (time.time() - t0))

# ================================================================== BUILDINGS
BUILT = []
def try_building(kind, x, y, yaw, s, road_mult=0.6):
    r = brad(kind, s)
    if not ok_spot(x, y, r, road_mult=road_mult):
        return False
    building(kind, x, y, yaw, s)
    OCC.append((x, y, r, True))
    BUILT.append((x, y, r, yaw))
    return True

# landmarks: tall Building_03 by the plaza and in the west quarter
for (lx, ly) in [(PX + math.cos(hm + math.pi / 2) * (PR + 900), PY + math.sin(hm + math.pi / 2) * (PR + 900)),
                 (CX + math.cos(4.0) * R * 0.55, CY + math.sin(4.0) * R * 0.55)]:
    for _ in range(25):
        if try_building('BP_Building_03', lx + rnd.uniform(-400, 400), ly + rnd.uniform(-400, 400),
                        rnd.uniform(0, 360), 1.0):
            break

# along roads
for pts, rw in ROADS:
    k = 2
    while k < len(pts) - 2:
        h = heading_at(pts, k)
        for side in (-1, 1):
            if rnd.random() < 0.85:
                kind = pick_building()
                s = rnd.uniform(1.0, 1.25)
                r = brad(kind, s)
                off = rw + r * 0.75 + rnd.uniform(60, 260)
                bx = pts[k][0] + math.cos(h + side * math.pi / 2) * off
                by = pts[k][1] + math.sin(h + side * math.pi / 2) * off
                yaw = deg(h) + rnd.choice([0, 90, 180, 270]) + rnd.uniform(-12, 12)
                try_building(kind, bx, by, yaw, s)
        k += max(1, int(rnd.uniform(650, 1100) / 150))

# clustered fill
attempts = 0
while len(BUILT) < 135 and attempts < 3000:
    attempts += 1
    kind = pick_building()
    s = rnd.uniform(1.0, 1.25)
    r = brad(kind, s)
    if BUILT and rnd.random() < 0.65:
        bx0, by0, br0, byaw0 = rnd.choice(BUILT)
        a = rnd.uniform(0, 2 * math.pi)
        d = br0 + r + rnd.uniform(60, 380)
        bx, by = bx0 + math.cos(a) * d, by0 + math.sin(a) * d
        yaw = byaw0 + rnd.choice([0, 90, 180, 270]) + rnd.uniform(-20, 20)
    else:
        a = rnd.uniform(0, 2 * math.pi)
        d = R * 0.95 * math.sqrt(rnd.random())
        bx, by = CX + math.cos(a) * d, CY + math.sin(a) * d
        yaw = rnd.uniform(0, 360)
    try_building(kind, bx, by, yaw, s)

print('buildings', len(BUILT), '%.1fs' % (time.time() - t0))

# ================================================================== PROPS
SMALL = ['SM_Barrel', 'SM_Barrel', 'SM_Box_01', 'SM_Box_02', 'SM_Box_03', 'SM_Box_04', 'SM_PaletteBoxes_01',
         'SM_PaletteBoxes_02', 'SM_Rubbish_01', 'SM_Rubbish_02', 'SM_Rubbish_03', 'SM_Rubbish_Bin',
         'SM_AirConditioner', 'SM_Electric_Cabinet', 'SM_Wheel', 'SM_Satellite_01', 'SM_Pipe_03', 'SM_Pipe_05']

def small_prop(x, y):
    if not (free(x, y, 55) and inside(x, y, 500) and road_clear(x, y) > 40):
        return
    name = rnd.choice(SMALL)
    roll = 0
    if name == 'SM_Barrel' and rnd.random() < 0.25:
        roll = 90
    if name == 'SM_Wheel':
        roll = 90 if rnd.random() < 0.6 else 0
    sm(name, x, y, rnd.uniform(0, 360), 0, roll, rnd.uniform(0.95, 1.15))
    OCC.append((x, y, 55, False))

for bx, by, br, byaw in list(BUILT):
    if rnd.random() < 0.6:
        a0 = rnd.uniform(0, 2 * math.pi)
        for _ in range(rnd.randint(2, 6)):
            a = a0 + rnd.uniform(-0.6, 0.6)
            d = br + rnd.uniform(20, 220)
            small_prop(bx + math.cos(a) * d, by + math.sin(a) * d)

def big_prop(name, r, n, s=(1.0, 1.0), sink=15, roll_flip=0.0):
    placed = 0
    for _ in range(n * 40):
        if placed >= n:
            break
        if BUILT and rnd.random() < 0.7:
            bx0, by0, br0, _ = rnd.choice(BUILT)
            a = rnd.uniform(0, 2 * math.pi)
            d = br0 + r + rnd.uniform(30, 250)
            x, y = bx0 + math.cos(a) * d, by0 + math.sin(a) * d
        else:
            a = rnd.uniform(0, 2 * math.pi)
            d = R * 0.9 * math.sqrt(rnd.random())
            x, y = CX + math.cos(a) * d, CY + math.sin(a) * d
        if not ok_spot(x, y, r, wall_margin=400, road_mult=0.3):
            continue
        roll = 180 if rnd.random() < roll_flip else rnd.uniform(-4, 4)
        sm(name, x, y, rnd.uniform(0, 360), rnd.uniform(-2, 2), roll, rnd.uniform(*s), sink=sink)
        OCC.append((x, y, r, False))
        placed += 1

big_prop('SM_WaterTankMerged', 230, 5, (0.9, 1.1))
big_prop('SM_Water_Tank_Three_Pieces', 420, 4)
big_prop('SM_WaterTankBase_01', 200, 3)
big_prop('SM_Trailer', 420, 4)

# wrecked cars along the roads, some half on the road
for _ in range(16):
    for _try in range(30):
        pts, rw = rnd.choice(ROADS)
        k = rnd.randint(2, len(pts) - 3)
        h = heading_at(pts, k)
        side = rnd.choice([-1, 1])
        off = rw * rnd.uniform(0.55, 1.3)
        x = pts[k][0] + math.cos(h + side * math.pi / 2) * off
        y = pts[k][1] + math.sin(h + side * math.pi / 2) * off
        if math.hypot(x - PX, y - PY) < PR or not inside(x, y, 700) or not free(x, y, 320):
            continue
        roll = 180 if rnd.random() < 0.12 else rnd.uniform(-7, 7)
        sm('SM_Car', x, y, deg(h) + rnd.uniform(-30, 30) + rnd.choice([0, 180]), rnd.uniform(-3, 3), roll, 1.0, sink=22)
        OCC.append((x, y, 320, False))
        break

# electric poles along the main road
k = 3
while k < len(main) - 3:
    h = heading_at(main, k)
    x = main[k][0] + math.cos(h + math.pi / 2) * 560
    y = main[k][1] + math.sin(h + math.pi / 2) * 560
    if free(x, y, 70) and inside(x, y, 600):
        sm('SM_Electric_Pole_01', x, y, deg(h) + 90 + rnd.uniform(-8, 8), 0, rnd.uniform(-3, 3), 1.0, sink=40)
        OCC.append((x, y, 70, False))
    k += 9

# solar farms
for _ in range(3):
    for _try in range(60):
        a = rnd.uniform(0, 2 * math.pi)
        d = R * rnd.uniform(0.35, 0.8)
        fx, fy = CX + math.cos(a) * d, CY + math.sin(a) * d
        fyaw = rnd.uniform(0, 360)
        if not ok_spot(fx, fy, 520, road_mult=0.3):
            continue
        OCC.append((fx, fy, 520, False))
        ca, sa = math.cos(math.radians(fyaw)), math.sin(math.radians(fyaw))
        for i in range(3):
            for j in range(5):
                if rnd.random() < 0.12:
                    continue
                lx, ly = (j - 2) * 140, (i - 1) * 220
                sm('SM_Solar_Panel', fx + lx * ca - ly * sa, fy + lx * sa + ly * ca, fyaw + rnd.uniform(-5, 5), 0, 0, 1.0)
        sm('SM_Electric_Cabinet', fx + 420 * ca, fy + 420 * sa, fyaw + 90)
        break

print('props ok %.1fs' % (time.time() - t0))

# ================================================================== MARKET (plaza)
mh = deg(hm)
for i in range(10):
    a = hm + (i + 0.5) * 2 * math.pi / 10 + rnd.uniform(-0.1, 0.1)
    if min(angdist(a, hm), angdist(a, hm + math.pi)) < 0.45:
        continue     # leave the main road through the plaza clear
    d = PR * rnd.uniform(0.6, 0.78)
    sx_, sy_ = PX + math.cos(a) * d, PY + math.sin(a) * d
    syaw = deg(a) + 90 + rnd.uniform(-10, 10)
    ca, sa = math.cos(math.radians(syaw)), math.sin(math.radians(syaw))
    for cx2, cy2 in [(-120, -120), (120, -120), (120, 120), (-120, 120)]:
        qx, qy = sx_ + cx2 * ca - cy2 * sa, sy_ + cx2 * sa + cy2 * ca
        sm('SM_Plank_06', qx, qy, syaw, 90 + rnd.uniform(-3, 3), 0, (0.95, 1.4, 1.4), 'Market', z=ground(qx, qy) + 125)
    sm(rnd.choice(['SM_Cloth_01', 'SM_Cloth_02']), sx_, sy_, syaw + rnd.uniform(-5, 5), rnd.uniform(-4, 4),
       rnd.uniform(-4, 4), 1.0, 'Market', z=ground(sx_, sy_) + 245)
    for _ in range(rnd.randint(2, 4)):
        sm(rnd.choice(['SM_PaletteBoxes_01', 'SM_PaletteBoxes_02', 'SM_Box_01', 'SM_Box_03', 'SM_Barrel']),
           sx_ + rnd.uniform(-90, 90), sy_ + rnd.uniform(-90, 90), rnd.uniform(0, 360), folder='Market')
    OCC.append((sx_, sy_, 200, False))
# a well-tower at the plaza edge
wx, wy = PX + math.cos(hm - math.pi / 2) * (PR * 0.55), PY + math.sin(hm - math.pi / 2) * (PR * 0.55)
sm('SM_Water_Tank_Three_Pieces', wx, wy, mh + 90, 0, 0, 1.0, 'Market', sink=10)

# ================================================================== VEGETATION
VEG_IN = [(OW + 'SM_Juniper_Bush_01a', 0.8, 1.1), (OW + 'SM_Juniper_Bush_03a', 0.8, 1.1), (OW + 'SM_Yucca_04a', 0.9, 1.3),
          (OW + 'SM_Yucca_05a', 0.9, 1.3), (PA + 'SM_DryBush_01_Short', 0.8, 1.3), (PA + 'SM_DryBush_02', 0.7, 1.1),
          (PA + 'SM_DryGrass_01_1', 0.8, 1.4), (PA + 'SM_WildGrass_M_02', 0.8, 1.3), (PA + 'SM_WildGrass_S_01', 0.8, 1.3)]
n_in = 0
for _ in range(1500):
    if n_in >= 110:
        break
    a = rnd.uniform(0, 2 * math.pi)
    d = R * 1.05 * math.sqrt(rnd.random())
    x, y = CX + math.cos(a) * d, CY + math.sin(a) * d
    if not inside(x, y, 300) or not free(x, y, 70) or road_clear(x, y) < 0:
        continue
    p, s0, s1 = rnd.choice(VEG_IN)
    sm(p, x, y, rnd.uniform(0, 360), s=rnd.uniform(s0, s1), folder='Vegetation', sink=6)
    OCC.append((x, y, 70, False))
    n_in += 1
for _ in range(12):
    for _try in range(40):
        a = rnd.uniform(0, 2 * math.pi)
        d = R * 0.95 * math.sqrt(rnd.random())
        x, y = CX + math.cos(a) * d, CY + math.sin(a) * d
        if ok_spot(x, y, 180, wall_margin=300, road_mult=0.2):
            ow(rnd.choice(['SM_Joshua_Tree_01a', 'SM_Joshua_Tree_03a', 'SM_Joshua_Tree_05a']), x, y, rnd.uniform(0, 360),
               s=rnd.uniform(0.9, 1.2), folder='Vegetation', sink=8)
            OCC.append((x, y, 180, False))
            break

VEG_OUT = ['SM_Joshua_Tree_01a', 'SM_Joshua_Tree_02a', 'SM_Joshua_Tree_04a', 'SM_Juniper_Bush_01b',
           'SM_Juniper_Bush_02a', 'SM_Juniper_Bush_04a', 'SM_Yucca_01a', 'SM_Yucca_02a', 'SM_Yucca_03a', 'SM_Yucca_06a']
for _ in range(80):
    th_ = rnd.uniform(0, 2 * math.pi)
    if min(angdist(th_, 0), angdist(th_, math.pi)) < 0.2:
        continue
    d = wr(th_) + rnd.uniform(700, 3200)
    ow(rnd.choice(VEG_OUT), CX + math.cos(th_) * d, CY + math.sin(th_) * d, rnd.uniform(0, 360),
       s=rnd.uniform(0.85, 1.3), folder='Vegetation', sink=8)
for _ in range(7):
    th_ = rnd.uniform(0, 2 * math.pi)
    if min(angdist(th_, 0), angdist(th_, math.pi)) < 0.3:
        continue
    d = wr(th_) + rnd.uniform(1800, 3500)
    sm(rnd.choice(['SM_Rock_01', 'SM_Rock_03', 'SM_Rock_05', 'SM_Rock_02']), CX + math.cos(th_) * d, CY + math.sin(th_) * d,
       rnd.uniform(0, 360), rnd.uniform(-4, 4), rnd.uniform(-4, 4), rnd.uniform(0.6, 0.9), 'Vegetation', sink=250)

print('DONE %.1fs' % (time.time() - t0), COUNT, 'total', sum(COUNT.values()))
