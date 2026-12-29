"""Blender helpers for Flapperz. 1 unit = 100 screen px; the plane z = 0 lands exactly on the screen's pixels.
x to the right, y up, z towards the player. px(x, y) turns a screen position into scene units."""
import bpy, math, os, random
from mathutils import Vector, Matrix
HERE = os.path.dirname(os.path.abspath(__file__)); PROJ = os.path.abspath(HERE + '/../..'); OUT = PROJ + '/build/art'; FONTS = PROJ + '/tools/fonts'
os.makedirs(OUT, exist_ok=True)
DIST = 15.0


def px(x, y, z=0.0): return Vector(((x - 640) / 100, (400 - y) / 100, z))


def start(w, h, samples=96, transparent=False, ortho=None, dof=None):
    bpy.ops.wm.read_factory_settings(use_empty=True); BALLS.clear(); s = bpy.context.scene
    s.render.engine = 'CYCLES'; pr = bpy.context.preferences.addons['cycles'].preferences
    for b in ('OPTIX', 'CUDA'):
        try: pr.compute_device_type = b
        except TypeError: continue
        pr.get_devices()
        if any(d.type == b for d in pr.devices):
            for d in pr.devices: d.use = d.type == b
            s.cycles.device = 'GPU'; break
    s.cycles.samples = samples; s.cycles.use_denoising = True; s.cycles.max_bounces = 8; s.render.film_transparent = transparent
    s.render.resolution_x, s.render.resolution_y, s.render.resolution_percentage = w, h, 100
    s.view_settings.view_transform = 'Standard'; s.render.image_settings.file_format = 'PNG'; s.render.image_settings.color_mode = 'RGBA' if transparent else 'RGB'
    c = bpy.data.cameras.new('cam'); o = bpy.data.objects.new('cam', c); s.collection.objects.link(o); s.camera = o
    o.location = (0, 0, DIST); c.clip_end = 200
    if ortho: c.type = 'ORTHO'; c.ortho_scale = ortho
    else: c.sensor_width = 36; c.lens = 36 * DIST / 12.8
    if dof: c.dof.use_dof = True; c.dof.focus_distance = DIST; c.dof.aperture_fstop = dof
    s.world = bpy.data.worlds.new('w'); s.world.use_nodes = True
    return s


def world(col, k):
    b = bpy.context.scene.world.node_tree.nodes['Background']; b.inputs[0].default_value = (*col, 1); b.inputs[1].default_value = k


def mat(col=(.5, .5, .5), rough=.5, metal=0.0, emit=None, k=0.0, coat=0.0, trans=0.0, sss=0.0, alpha=1.0, ior=1.45):
    m = bpy.data.materials.new('m'); m.use_nodes = True; p = m.node_tree.nodes['Principled BSDF']; i = p.inputs
    i['Base Color'].default_value = (*col, 1); i['Roughness'].default_value = rough; i['Metallic'].default_value = metal; i['IOR'].default_value = ior
    i['Coat Weight'].default_value = coat; i['Coat Roughness'].default_value = .06; i['Transmission Weight'].default_value = trans; i['Alpha'].default_value = alpha
    if sss: i['Subsurface Weight'].default_value = sss; i['Subsurface Radius'].default_value = (.3, .3, .3); i['Subsurface Scale'].default_value = .5
    if emit: i['Emission Color'].default_value = (*emit, 1); i['Emission Strength'].default_value = k
    return m


def lit(col, k, core=.9, edge=.12, size=.5, rough=.38):
    """Silicone with a lamp under it: bright in the middle, deep colour at the rim."""
    m = mat(tuple(c * .5 + .004 for c in col), rough, coat=.5); t = m.node_tree; p = t.nodes['Principled BSDF']; n = t.nodes.new; l = t.links.new
    co = n('ShaderNodeTexCoord'); mp = n('ShaderNodeMapping'); mp.inputs['Scale'].default_value = (1, 1, 0); g = n('ShaderNodeVectorMath'); g.operation = 'LENGTH'
    r = n('ShaderNodeMapRange'); r.inputs[1].default_value = 0; r.inputs[2].default_value = size * 1.35; r.inputs[3].default_value = core; r.inputs[4].default_value = edge; r.interpolation_type = 'SMOOTHSTEP'
    mu = n('ShaderNodeMath'); mu.operation = 'MULTIPLY'; mu.inputs[1].default_value = k
    mx = n('ShaderNodeMix'); mx.data_type = 'RGBA'; mx.inputs[6].default_value = (*col, 1); mx.inputs[7].default_value = (*[c * .84 + .16 for c in col], 1)
    l(co.outputs['Object'], mp.inputs[0]); l(mp.outputs[0], g.inputs[0]); l(g.outputs['Value'], r.inputs[0]); l(r.outputs[0], mu.inputs[0]); l(mu.outputs[0], p.inputs['Emission Strength'])
    l(r.outputs[0], mx.inputs[0]); l(mx.outputs[2], p.inputs['Emission Color'])
    return m


def smooth(o):
    for f in o.data.polygons: f.use_smooth = True
    return o


def add(verts, faces, m, loc=(0, 0, 0), sm=True, parent=None):
    d = bpy.data.meshes.new('o'); d.from_pydata(verts, [], faces); d.update(); o = bpy.data.objects.new('o', d); bpy.context.scene.collection.objects.link(o)
    o.location = loc; d.materials.append(m)
    if parent: o.parent = parent
    return smooth(o) if sm else o


def slab(w, h, d, r, m, loc=(0, 0, 0), bevel=.05, seg=5, hole=None, parent=None):
    """A rounded plate, w x h, front face at loc.z, going back d. hole = (w, h, r) cut through its middle."""
    c = bpy.data.curves.new('c', 'CURVE'); c.dimensions = '2D'; c.fill_mode = 'BOTH'; c.extrude = d / 2 - bevel; c.bevel_depth = bevel; c.bevel_resolution = seg; c.offset = -bevel
    def ring(w, h, r, turn):
        p = []
        for cx, cy, a in ((w / 2 - r, h / 2 - r, 0), (-w / 2 + r, h / 2 - r, 90), (-w / 2 + r, -h / 2 + r, 180), (w / 2 - r, -h / 2 + r, 270)):
            for k in range(13): t = math.radians(a + k * 7.5); p.append((cx + r * math.cos(t), cy + r * math.sin(t)))
        if turn: p.reverse()
        s = c.splines.new('POLY'); s.points.add(len(p) - 1); s.use_cyclic_u = True
        for q, v in zip(s.points, p): q.co = (*v, 0, 1)
    ring(w, h, r, False)
    if hole: ring(*hole, True)
    o = bpy.data.objects.new('slab', c); bpy.context.scene.collection.objects.link(o); o.location = Vector(loc) - Vector((0, 0, d / 2)); c.materials.append(m)
    if parent: o.parent = parent
    return o


BALLS = {}
def ball(r, m, loc=(0, 0, 0), scale=(1, 1, 1), parent=None, seg=48):
    """One mesh for all balls of a kind: making thousands with bpy.ops takes minutes."""
    k = (seg, m.name, bpy.context.scene.as_pointer())
    if k not in BALLS:
        import bmesh; b = bmesh.new(); bmesh.ops.create_uvsphere(b, u_segments=seg, v_segments=seg // 2, radius=1); d = bpy.data.meshes.new('ball'); b.to_mesh(d); b.free(); d.materials.append(m)
        for f in d.polygons: f.use_smooth = True
        BALLS[k] = d
    o = bpy.data.objects.new('ball', BALLS[k]); bpy.context.scene.collection.objects.link(o); o.location = loc; o.scale = tuple(r * q for q in scale)
    if parent: o.parent = parent
    return o


def lathe(profile, m, axis='X', parent=None, seg=56):
    """profile: (along, radius) pairs, turned round the axis."""
    v, f = [], []; n = len(profile)
    for i in range(seg):
        a = 2 * math.pi * i / seg
        for x, r in profile: v.append((x, r * math.cos(a), r * math.sin(a)) if axis == 'X' else (r * math.cos(a), x, r * math.sin(a)))
    for i in range(seg):
        j = (i + 1) % seg
        for k in range(n - 1): f.append((i * n + k, i * n + k + 1, j * n + k + 1, j * n + k))
    return add(v, f, m, parent=parent)


def empty(loc=(0, 0, 0), rot=(0, 0, 0), scale=1.0):
    e = bpy.data.objects.new('e', None); bpy.context.scene.collection.objects.link(e); e.location = loc; e.rotation_euler = rot; e.scale = scale if isinstance(scale, tuple) else (scale,) * 3
    return e


def lamp(loc, size, power, col=(1, 1, 1), at=(0, 0, 0), shape=None, seen=False):
    l = bpy.data.lights.new('l', 'AREA'); l.energy = power; l.color = col; l.size = size
    if shape: l.shape = 'RECTANGLE'; l.size_y = shape
    o = bpy.data.objects.new('l', l); bpy.context.scene.collection.objects.link(o); o.location = loc; o.rotation_euler = (Vector(at) - Vector(loc)).to_track_quat('-Z', 'Y').to_euler(); o.visible_camera = seen
    return o


def words(t, size, m, loc=(0, 0, 0), depth=.12, bevel=.03, font='ArchivoBlack-Regular.ttf', parent=None, rot=(0, 0, 0), space=1.0):
    c = bpy.data.curves.new('t', 'FONT'); c.body = t; c.font = bpy.data.fonts.load(FONTS + '/' + font, check_existing=True); c.size = size; c.align_x = 'CENTER'; c.align_y = 'CENTER'
    c.space_character = space; c.extrude = depth; c.bevel_depth = bevel; c.bevel_resolution = 5; o = bpy.data.objects.new('t', c); bpy.context.scene.collection.objects.link(o); o.location = loc; o.rotation_euler = rot; c.materials.append(m)
    if parent: o.parent = parent
    return o


