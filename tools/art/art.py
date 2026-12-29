"""Every picture of Flapperz, modelled and lit in Blender.   blender -b -P tools/art/art.py -- <name> [<name> ...] [--fast]
1 unit = 100 screen pixels. The camera is flat (orthographic) and looks down a little, so strips that repeat every 12.8 units have no seam:
only suns light them, never lamps."""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from kit import *
A = sys.argv[sys.argv.index('--') + 1:]; FAST = '--fast' in A; TILT = math.radians(8); W = 12.8
#           pipe                collar             grass              grass 2            earth              hill far           hill near          sun (colour, k)      sky light
THEME = [dict(pipe=(.04, .46, .01), rim=(1, .78, .42), grass=(.22, .62, .10), g2=(.42, .78, .13), earth=(.62, .30, .13), far=(.26, .62, .52), near=(.20, .60, .24), sun=((1, .93, .80), 2.5), sky=(.62, .80, 1), k=.48, wall=(1, .86, .66), roof=(.92, .22, .12), lit=0),
         dict(pipe=(.03, .50, .03), rim=(1, .60, .30), grass=(.55, .40, .06), g2=(.86, .52, .10), earth=(.36, .10, .13), far=(.52, .16, .36), near=(.56, .20, .17), sun=((1, .62, .34), 2.7), sky=(.85, .50, .72), k=.45, wall=(1, .70, .48), roof=(.50, .06, .22), lit=2.5),
         dict(pipe=(.02, .50, .05), rim=(.55, 1, .30), grass=(.03, .27, .28), g2=(.05, .42, .38), earth=(.06, .07, .20), far=(.05, .09, .30), near=(.03, .15, .27), sun=((.62, .74, 1), 1.9), sky=(.25, .32, .75), k=.45, wall=(.28, .30, .55), roof=(.16, .09, .36), lit=7)]


def scene(w, h, t=None, clear=True, tilt=TILT, n=96):
    """w x h screen pixels, drawn at twice that; the middle of the picture is the origin."""
    q = 1 if FAST else 2; s = start(w * q, h * q, 16 if FAST else n, clear, ortho=max(w, h) / 100); c = s.camera; c.location = (0, 30 * math.sin(tilt), 30 * math.cos(tilt)); c.rotation_euler = (-tilt, 0, 0)
    q = t or THEME[0]; world(q['sky'], q['k']); sun(q['sun'][0], q['sun'][1], (-.55, .95, .9)); return s
def sun(col, k, frm, soft=.12):
    l = bpy.data.lights.new('s', 'SUN'); l.energy = k; l.color = col; l.angle = soft; o = bpy.data.objects.new('s', l); bpy.context.scene.collection.objects.link(o); o.rotation_euler = Vector(frm).to_track_quat('Z', 'Y').to_euler()
def render(name): bpy.context.scene.render.filepath = OUT + '/' + name + '.png'; bpy.ops.render.render(write_still=True)
def copyto(o, loc, rot=None, scale=None):
    c = o.copy(); bpy.context.scene.collection.objects.link(c); c.location = loc
    if rot: c.rotation_euler = rot
    if scale: c.scale = scale if isinstance(scale, tuple) else (scale,) * 3
    return c
def round3(o_, loc): return [copyto(o, tuple(Vector(o.location) + Vector((d, 0, 0)))) for o in o_ for d in (-W, W)]


# --- the bird ---------------------------------------------------------------------------------------------------------
def bird(parent, wing=0.0, tail=0.0, hurt=False, scale=1.0):
    """Looks to the right. wing -1 (down) .. 1 (up)."""
    e = empty((0, 0, 0), (0, -.30, 0), scale); e.parent = parent if parent else None
    yellow = mat((1, .56, .02), .34, coat=.5, sss=.3, emit=(1, .5, .02), k=.10); cream = mat((1, .84, .55), .4, coat=.3, sss=.3); orange = mat((1, .20, .02), .25, coat=.8, emit=(1, .2, 0), k=.1); red = mat((.86, .02, .05), .42, coat=.3)
    white = mat((1, 1, 1), .1, coat=1, emit=(1, 1, 1), k=.25); dark = mat((.012, .008, .02), .08, coat=1); pink = mat((1, .25, .18), .5)
    ball(1, yellow, (0, 0, 0), (1.02, .90, .86), e, 64); ball(.86, cream, (.20, -.24, .10), (.92, .74, .86), e, 64)
    for s in (1, -1):                                              # eyes, then the far one just peeks out
        ball(.36, white, (.50, .24, .60 * s), (.86, 1.08, .62), e)
        if hurt:
            if s > 0:
                for r in (.8, -.8): o = slab(.42, .10, .08, .04, dark, (.60, .24, .92), .02, parent=e); o.rotation_euler = (0, .35, r)
        else: ball(.20, dark, (.66, .22, .76 * s), (.8, 1.12, .55), e); ball(.065, white, (.76, .32, .86 * s), parent=e, seg=20)
        ball(.14, pink, (.42, -.13, .77 * s), (1.1, .7, .35), e, 24)
    # beak: two soft cones, open when hurt
    for y, r, a, l in ((.02, .25, .10, .62), (-.15, .19, -.22 if not hurt else -.55, .46)):
        b = empty((.84, y, .08), (0, 0, a)); b.parent = e; o = lathe([(0, r), (.10, r * .98), (l * .5, r * .66), (l * .85, r * .24), (l * .96, r * .10), (l, 0)], orange, 'X', b, 40); o.scale = (1, .72, 1.05)
    # headband with a knot and two flying ends
    bpy.ops.mesh.primitive_torus_add(major_radius=.80, minor_radius=.10, major_segments=80, minor_segments=20, location=(-.05, .55, 0), rotation=(math.pi / 2 + .0, .10, 0)); o = bpy.context.object; o.scale = (.98, .92, 1.25); o.data.materials.append(red); o.parent = e; smooth(o)
    ball(.14, red, (-.86, .60, .12), (1, 1, 1), e, 24)
    for k, (dy, l) in enumerate(((.14, .62), (-.12, .52))):
        v, f = [], []; n = 14
        for i in range(n + 1):
            t = i / n; x = -.90 - l * t; y = .60 + dy * t * 1.8 + .10 * math.sin(4.2 * t + tail * 6.28 + k) * t; w = .07 + .09 * t
            v += [(x, y + w, .14 + .1 * k), (x, y - w, .14 + .1 * k)]
        for i in range(n): f.append((2 * i, 2 * i + 1, 2 * i + 3, 2 * i + 2))
        o = add(v, f, red, parent=e); m = o.modifiers.new('s', 'SOLIDIFY'); m.thickness = .07; m.offset = 0; b = o.modifiers.new('b', 'BEVEL'); b.width = .02; b.segments = 3
    for i, (y, a) in enumerate(((-.02, .15), (-.20, -.10), (.14, .42))):       # tail
        o = ball(.30, orange if i == 0 else yellow, (-1.08, y, 0), (1.25, .42, .5), e, 32); o.rotation_euler = (0, 0, -a)
    # wing: three feathers on a round shoulder
    for s in (1, -1):
        p = empty((-.16, .02, .80 * s), (-.62 * wing * s, .12 * s, -.25 * wing)); p.parent = e
        for i, (x, y, l, a) in enumerate(((-.42, .10, .60, .10), (-.36, -.10, .54, .36), (-.24, -.26, .44, .66))):
            o = ball(l, cream if i % 2 == 0 else yellow, (x, y + .16 * wing, .10 + .03 * i), (1, .40, .22), p, 40); o.rotation_euler = (0, 0, a - wing * .75)
        ball(.30, yellow, (0, 0, .06), (1.1, .9, .5), p, 32)
    return e


def job_bird():
    """12 slopes across, 4 wing positions down; the last row: the bird that hit something, turning over."""
    c = 3.4; s = scene(132 * 12, 132 * 5); s.camera.data.ortho_scale = 12 * c; lamp((-9, 10, 14), 6, 700, (1, .97, .9)); lamp((9, -7, 10), 6, 220, (.6, .8, 1))
    sc = bpy.context.scene
    for r in range(5):
        g = bpy.data.collections.new('b%d' % r); had = set(sc.collection.objects); bird(None, (1, .1, -.9, .1, .7)[r], r / 4, r == 4, .93)
        for o in set(sc.collection.objects) - had: sc.collection.objects.unlink(o); g.objects.link(o)
        for i in range(12): e = empty(((i - 5.5) * c, (2 - r) * c / math.cos(TILT), 0), (0, 0, math.radians(-i * 30 if r == 4 else 28 - i * 9.8))); e.instance_type = 'COLLECTION'; e.instance_collection = g
    render('bird')
def job_hero():
    s = scene(420 * 4, 420); s.camera.data.ortho_scale = 4 * 3.3; lamp((-9, 10, 14), 6, 800, (1, .97, .9)); lamp((9, -7, 10), 6, 260, (.6, .8, 1))
    for i in range(4): bird(empty(((i - 1.5) * 3.3, 0, 0), (0, 0, .16)), (1, .1, -.9, .1)[i], i / 4)
    render('hero')


# --- the world --------------------------------------------------------------------------------------------------------
def pipe_body(m, r, y0, y1, seam):
    p = []; y = y0
    while y < y1: p += [(y, r), (y + .02, r + .035), (y + .10, r + .035), (y + .12, r)]; y += seam
    p += [(y1, r)]; return lathe(p, m, 'Y', None, 96)
def job_pipes(k):
    """Bottom pipe and top pipe, 140 px apart, each 128 x 720; the opening is 10 px from its end."""
    t = THEME[k]; s = scene(300, 740, t); m = mat(t['pipe'], .16, coat=1, emit=t['pipe'], k=(.12, .24, .3)[k]); rim = mat(t['rim'], .22, coat=1, emit=t['rim'], k=.08 if k < 2 else 1.3); inside = mat(tuple(c * .12 for c in t['pipe']), .7); bolt = mat(tuple(c * .8 for c in t['pipe']), .2, .3, coat=1)
    lamp((-6, 3, 9), 3, 260, t['sun'][0], (0, 0, 0)); lamp((7, -1, 5), 4, 150 if k < 2 else 260, (.6, .85, 1), (0, 0, 0))
    for x, d in ((-.75, 1), (.75, -1)):                            # d 1: stands on the ground, its mouth at the top
        e = empty((x, 3.52 * d, 0)); q = pipe_body(m, .47, -8, -.46, 1.5); q.parent = e
        r = [(-.60, .47), (-.60, .54), (-.57, .575), (-.10, .575), (-.05, .56), (0, .53), (0, .44), (-.05, .42), (-1.4, .40)]; o = lathe(r[:7], m, 'Y', e, 96); lathe(r[5:] + [(-1.4, 0)], inside, 'Y', e, 96)
        lathe([(-.40, .57), (-.39, .60), (-.36, .612), (-.26, .612), (-.23, .60), (-.22, .57)], rim, 'Y', e, 96)
        for a in range(-80, 81, 32): b = math.radians(a); ball(.035, bolt, (.60 * math.sin(b), -.50, .585 * math.cos(b)), (1, 1, .7), e, 16)
        if d < 0: e.rotation_euler = (math.pi, 0, 0)
    render('pipes%d' % k)


def tuft(m, loc, n, h, rnd):
    for i in range(n):
        a = rnd.uniform(-.6, .6); l = h * rnd.uniform(.6, 1); x = loc[0] + rnd.uniform(-.12, .12); v = [(x - .035, loc[1], loc[2]), (x + .035, loc[1], loc[2]), (x + l * math.sin(a) * .5 + .02, loc[1] + l * .6, loc[2] + .02), (x + l * math.sin(a), loc[1] + l, loc[2] + .05), (x + l * math.sin(a) * .5 - .03, loc[1] + l * .6, loc[2] + .02)]
        for d in (-W, 0, W): add([(p[0] + d, p[1], p[2]) for p in v], [(0, 1, 2, 3, 4)], m, sm=False)
def job_ground(k):
    """1280 x 150. The edge the pipes stand on is 40 px from the top."""
    t = THEME[k]; rnd = random.Random(11); s = scene(1280, 150, t); g = mat(t['grass'], .7, sss=.1); g2 = mat(t['g2'], .6, sss=.1, emit=t['g2'], k=.03); earth = mat(t['earth'], .9); st = [mat(tuple(min(1, c * f + .02) for c in t['earth']), .75) for f in (.55, 1.5, 2.1)]
    top = .32; add([(-20, -3, .3), (20, -3, .3), (20, top - .2, .3), (-20, top - .2, .3)], [(0, 1, 2, 3)], earth, sm=False)
    # a soft carpet that hangs over the front edge in scallops
    slab(40, .60, 3.0, .1, g, (0, top - .30, .62), .08, 5)
    n = 16
    for i in range(-n // 2 - 2, n // 2 + 3): r = (.42, .50, .38, .47)[i % 4]; ball(r, g2 if i % 2 else g, (i * W / n + .1, top - .46, .44 + .34 * (i % 2)), (1.15, .82, .40))
    rows = []
    for i in range(46):                                            # stones in the earth
        x, y, r = rnd.uniform(-6.4, 6.4), rnd.uniform(-.95, -.42), rnd.uniform(.04, .12); m = rnd.choice(st)
        for d in (-W, 0, W): ball(r, m, (x + d, y, .32), (1.3, .85, .6), None, 20)
    for i in range(34): tuft(g2, (rnd.uniform(-6.4, 6.4), top - .06, rnd.uniform(-.6, .5)), 5, .26, rnd)
    petals = [mat(c, .5, emit=c, k=.15 if k < 2 else .9) for c in (((1, .85, .9), (1, .25, .3), (1, .75, .1)), ((1, .8, .5), (1, .3, .2), (1, .5, .6)), ((.3, .9, 1), (.75, .4, 1), (.4, 1, .7)))[k]]; mid = mat((1, .7, .1), .5)
    for i in range(15):
        x, z = -6.2 + i * .85 + rnd.uniform(-.2, .2), rnd.uniform(.25, .62); m = rnd.choice(petals)
        for d in (-W, 0, W):
            c = Vector((x + d, top - .02 + .0 * z, z + .1))
            for a in range(5): ball(.052, m, c + Vector((.066 * math.cos(a * 1.257), .066 * math.sin(a * 1.257), 0)), (1, 1, .5), None, 12)
            ball(.04, mid, c + Vector((0, 0, .03)), (1, 1, .6), None, 12)
    render('ground%d' % k)


def tree(kind, x, y, z, h, leaf, trunk):
    for d in (-W, 0, W):
        X = x + d
        lathe([(0, .055), (h * .5, .04)], trunk, 'Y', empty((X, y, z)), 12)
        if kind == 0: ball(h * .34, leaf, (X, y + h * .72, z), (1, 1.12, 1), None, 32)
        elif kind == 1:
            for j in range(3): r = h * (.33 - .075 * j); lathe([(0, 0), (0, r), (.03, r * 1.02), (h * .36, r * .12), (h * .37, 0)], leaf, 'Y', empty((X, y + h * (.24 + .22 * j), z)), 28)
        else:
            for a, b, r in ((-.16, .60, .22), (.17, .64, .23), (0, .84, .24)): ball(h * r, leaf, (X + a * h, y + h * b, z), (1, 1, 1), None, 28)
def job_hills(k):
    """1280 x 250, its lower edge runs behind the ground."""
    t = THEME[k]; rnd = random.Random(4 + k); s = scene(1280, 250, t); far = mat(t['far'], .8); near = mat(t['near'], .75); trunk = mat(tuple(c * .5 for c in t['earth']), .8)
    leaves = [mat(tuple(min(1, c * f) for c in b), .65, sss=.1) for b in (t['near'], t['far'], t['g2']) for f in (.75, 1.1)]
    for x, r, h, z, m in ((-5.2, 2.2, 1.55, -3, far), (-1.6, 2.9, 1.9, -3.2, far), (2.6, 2.3, 1.5, -3, far), (5.6, 2.6, 1.9, -3.1, far), (-3.6, 2.4, 1.02, -1, near), (.6, 2.6, 1.15, -2.0, near), (4.4, 2.5, .95, -1, near)):
        for d in (-W, 0, W): ball(1, m, (x + d, -1.45, z), (r, h, 1.0), None, 72)
    slab(40, 1.0, 1, .1, near, (0, -1.62, -.9), .05)
    def on(x, z):                                                  # height of the near hills there
        y = -.95
        for cx, r, h in ((-3.6, 2.4, 1.02), (.6, 2.6, 1.15), (4.4, 2.5, .95)):
            for d in (-W, 0, W): u = (x - cx - d) / r; y = max(y, -1.45 + h * math.sqrt(max(0, 1 - u * u)))
        return y
    for i in range(24):
        x = -6.3 + i * .53 + rnd.uniform(-.12, .12)
        if any(abs(x - q) < .42 for q in (-3.3, 1.25, 4.9)): continue
        tree(rnd.randrange(3), x, on(x, 0) - .06, (-1.75 if -1.45 < x < 2.35 else -.75) + rnd.uniform(-.1, .1), rnd.uniform(.38, .74), rnd.choice(leaves), trunk)
    wall = mat(t['wall'], .6); roof = mat(t['roof'], .5, coat=.3); lampm = mat((1, .75, .3), .5, emit=(1, .62, .2), k=t['lit']) if t['lit'] else mat((.10, .22, .34), .2, coat=1); sail = mat((1, .95, .88), .6)
    for x, kind in ((-3.3, 1), (1.25, 0), (4.9, 1)):
        y = on(x, 0) - .05
        for d in (-W, 0, W):
            X = x + d; Z = -1.6 if kind == 0 else -.6
            if kind == 0:                                          # a small windmill
                lathe([(0, .21), (.62, .14)], wall, 'Y', empty((X, y, Z)), 32); lathe([(.60, .17), (.80, 0)], roof, 'Y', empty((X, y, Z)), 32); ball(.04, roof, (X, y + .60, Z + .2), seg=16); slab(.09, .13, .05, .03, lampm, (X, y + .30, Z + .2), .01)
                for a in range(4): o = slab(.10, .42, .03, .02, sail, (X - .27 * math.sin(a * 1.571 + .5), y + .60 + .27 * math.cos(a * 1.571 + .5), Z + .24), .01); o.rotation_euler = (0, 0, a * 1.571 + .5)
            else:                                                  # two houses
                for hx, hw, hh in ((-.17, .30, .26), (.17, .26, .36)):
                    slab(hw, hh, .4, .02, wall, (X + hx, y + hh / 2, -.5), .01); a = hw / 2 + .05; add([(X + hx - a, y + hh, -.45), (X + hx + a, y + hh, -.45), (X + hx, y + hh + .20, -.45), (X + hx - a, y + hh, -.95), (X + hx + a, y + hh, -.95), (X + hx, y + hh + .20, -.95)], [(0, 1, 2), (0, 2, 5, 3), (1, 4, 5, 2)], roof, sm=False)
                    slab(.09, .10, .03, .02, lampm, (X + hx, y + hh * .55, -.48), .01)
    render('hills%d' % k)


def puffs(rnd, w, h, m, at, n=16):
    """A clay cloud: balls melted together, flat below."""
    ob = []
    for i in range(n): u = (i + .5) / n * 2 - 1; r = h * (.30 + .34 * (1 - abs(u)) * rnd.uniform(.75, 1.15)); ob.append(ball(r, m, (at[0] + u * w / 2 * .82, at[1] + r * .62 + rnd.uniform(0, h * .30) * (1 - abs(u)), at[2] + rnd.uniform(-.25, .25)), (1.15, 1, .9), None, 24))
    [setattr(o, 'data', o.data.copy()) for o in ob]; bpy.ops.object.select_all(action='DESELECT'); [o.select_set(True) for o in ob]; bpy.context.view_layer.objects.active = ob[0]; bpy.ops.object.join(); o = bpy.context.object
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True); q = o.modifiers.new('r', 'REMESH'); q.mode = 'VOXEL'; q.voxel_size = .035; q.use_smooth_shade = True; z = o.modifiers.new('s', 'SMOOTH'); z.iterations = 7; z.factor = .7; return o
CLOUD = [((1, .97, .95), (1, .95, .92), .10), ((1, .66, .62), (1, .45, .40), .12), ((.20, .24, .52), (.2, .3, .8), .07)]
def job_clouds(k):
    """Three clouds side by side, 300 x 150 each."""
    t = THEME[k]; s = scene(900, 150, t); c, e, q = CLOUD[k]; m = mat(c, .9, sss=.4, emit=e, k=q); rnd = random.Random(3)
    for i, (w, h) in enumerate(((2.5, .95), (1.9, .78), (2.75, .72))): puffs(rnd, w, h, m, ((i - 1) * 3, -.52, 0))
    render('clouds%d' % k)
def job_far(k):
    """Behind everything: banks of cloud low on the sky and snow mountains, 1280 x 800, see-through."""
    t = THEME[k]; s = scene(1280, 800, t); c, e, q = CLOUD[k]; rnd = random.Random(9 + k); m = mat(c, .9, sss=.4, emit=e, k=q * 1.6)
    rock = mat(tuple(a * .45 + b * .5 for a, b in zip(t['far'], ((.55, .72, .95), (.85, .40, .55), (.12, .16, .45))[k])), .85); snow = mat(((1, 1, 1), (1, .72, .62), (.45, .52, .95))[k], .7)
    for x, h, w in ((-5.4, 2.5, 2.7), (-3.3, 3.5, 3.1), (-.9, 2.3, 2.7), (3.1, 2.7, 2.8), (5.3, 3.9, 3.3)):
        n = 44; v, f = [], []; seed = rnd.uniform(0, 9)
        for j in range(26):
            u = j / 25
            for i in range(n): a = i / n * 6.283; r = w * .62 * u ** .9 * (1 + .16 * math.sin(3 * a + seed) + .09 * math.sin(7 * a + seed * 2 + 5 * u) + .05 * math.sin(13 * a + 9 * u)); v.append((x + r * math.cos(a), -2.6 + h * (1 - u) + .05 * math.sin(9 * a + seed + u * 14) * min(1, u * 4), -7 + r * math.sin(a) * .7))
        for j in range(25):
            for i in range(n): f.append((j * n + i, j * n + (i + 1) % n, (j + 1) * n + (i + 1) % n, (j + 1) * n + i))
        o = add(v, f, rock, sm=False); o.data.materials.append(snow)
        for p in o.data.polygons:
            y = sum(o.data.vertices[z].co.y for z in p.vertices) / 4; a = math.atan2(p.center.z + 7, p.center.x - x)
            if y > -2.6 + h * (.66 + .09 * math.sin(6 * a + seed) + .05 * math.sin(11 * a)): p.material_index = 1
    for x, y, w, h in ((-5.2, -2.6, 4.6, 1.2), (-1.4, -2.75, 4.4, 1.0), (2.2, -2.65, 4.6, 1.15), (5.6, -2.7, 4.4, 1.25)): puffs(rnd, w, h, m, (x, y, -4), 20)
    for x, y, w, h in (((-4.3, 1.7, 2.7, .8), (4.6, .9, 2.2, .7)), ((-4.8, .9, 2.8, .6), (3.4, 2.1, 2.4, .6)), ((-4.6, 1.3, 2.4, .6), (1.2, .5, 2.2, .5)))[k]: puffs(rnd, w, h, m, (x, y, -6))
    render('far%d' % k)


# --- letters, numbers, buttons, medals ----------------------------------------------------------------------------------
def studio(k=1.0): lamp((-7, 9, 12), 5, 900 * k, (1, .98, .94)); lamp((8, -4, 9), 5, 260 * k, (.7, .85, 1)); lamp((0, 11, 4), 9, 420 * k, shape=2)
def job_logo():
    s = scene(1000, 270, tilt=.05); world((.8, .88, 1), .5); studio(1.0); navy = mat((.012, .020, .085), .35, coat=.6); y = mat((1, .52, .01), .20, coat=1, emit=(1, .45, 0), k=.22, sss=.1); 
    x = -4.62
    for i, ch in enumerate('FLAPPERZ'):
        dy = .12 * math.sin(i * 1.05 + .3); r = .05 * math.cos(i * 1.6); w = (1.08, 1.02, 1.24, 1.16, 1.16, 1.10, 1.24, 1.16)[i]
        for m, z, d, b, o in ((navy, -.25, .20, .13, (.05, -.07)), (y, .22, .20, .05, (0, 0))): t = words(ch, 1.92, m, (x + w / 2 + o[0], dy + o[1], z), d, b, rot=(0, 0, r)); t.data.shear = .14
        x += w
    render('logo')
def job_digits():
    s = scene(80 * 10, 110, tilt=.05); world((.8, .88, 1), .6); studio(.9); navy = mat((.012, .020, .085), .4, coat=.5); w = mat((1, .95, .86), .22, coat=1, emit=(1, .95, .85), k=.12)
    for i in range(10): X = (i - 4.5) * .8; words(str(i), .92, navy, (X + .02, -.03, -.1), .10, .072); words(str(i), .92, w, (X, 0, .16), .12, .02)
    render('digits')
BUTTON = [(.78, .045, .03), (1, .46, .01), (.0, .20, .27), (.022, .045, .16)]
def job_buttons():
    """Four colours down; 460 x 116 on the left, 220 x 88 on the right. Then a big sheet for the pages."""
    s = scene(760, 560, tilt=.0); world((.8, .88, 1), .38); studio(.55)
    for i, c in enumerate(BUTTON):
        y = 2.8 - .7 - i * 1.4; m = mat(c, .24, coat=1, emit=c, k=.12); base = mat(tuple(q * .28 for q in c), .4, coat=.5)
        for x, w, h in ((-1.35, 4.6, 1.16), (2.45, 2.2, .88)): slab(w, h, .3, .34, base, (x, y - .05, -.05), .06); slab(w - .04, h - .12, .34, .32, m, (x, y + .04, .30), .13, 10)
    render('buttons')
def job_panel():
    s = scene(960, 640, tilt=.0); world((.8, .88, 1), .35); studio(.55); wood = mat((1, .50, .10), .35, coat=.8); face = mat((.018, .035, .115), .5, coat=.35); edge = mat((.42, .13, .03), .5, coat=.4)
    slab(9.0, 5.9, .4, .50, edge, (0, -.10, -.1), .08); slab(8.96, 5.82, .5, .48, wood, (0, 0, .3), .14, 10, hole=(8.36, 5.22, .26)); slab(8.7, 5.5, .1, .3, face, (0, 0, .02), .02)
    render('panel')
def job_medals():
    s = scene(200 * 4, 240, tilt=.0); world((.75, .82, 1), .7); studio(1.0); cols = [((.72, .28, .10), (.82, .05, .06)), ((.78, .82, .90), (.05, .28, .78)), ((1, .62, .10), (.80, .04, .10)), ((.62, .95, 1), (.42, .10, .75))]
    for i, (c, r) in enumerate(cols):
        X = (i - 1.5) * 2.0; m = mat(c, .22, 1.0, coat=.6, emit=c, k=.12); d = mat(tuple(q * .72 for q in c), .3, 1.0, emit=c, k=.05); rb = mat(r, .55, emit=r, k=.05); wh = mat((1, .95, .88), .6)
        for sx in (-1, 1):
            o = slab(.42, 1.0, .06, .03, rb, (X + .27 * sx, .78, -.15), .01); o.rotation_euler = (0, 0, .42 * sx); o = slab(.12, 1.0, .07, .02, wh, (X + .27 * sx, .78, -.13), .01); o.rotation_euler = (0, 0, .42 * sx)
        c0 = empty((X, -.30, 0), (math.pi / 2, 0, 0)); lathe([(-.1, 0), (-.1, .76), (-.05, .80), (.05, .80), (.10, .76), (.10, .66), (.04, .62), (.04, 0)], m, 'Y', c0, 96)
        for a in range(24): t = a / 24 * 6.283; ball(.045, m, (X + .80 * math.cos(t), -.30 + .80 * math.sin(t), 0), seg=14)
        w = empty((X, -.30, .02), scale=.36); w.parent = None                       # a small bird in relief
        for loc, sc in (((0, 0, .1), (1, .86, .5)), ((-1.0, .1, .1), (.42, .2, .3)), ((-.25, -.05, .55), (.62, .34, .2))): ball(1, d if sc[0] < .7 and sc[0] > .5 else m, loc, sc, w, 32)
        b = empty((.86, .02, .1)); b.parent = w; lathe([(0, .26), (.3, .16), (.6, 0)], m, 'X', b, 24); ball(.20, d, (.45, .25, .5), (1, 1, .5), w, 20)
    render('medals')


for a in A:
    if a == '--fast': continue
    f = globals()['job_' + a.rstrip('012')]; f(int(a[-1])) if a[-1] in '012' else f()
