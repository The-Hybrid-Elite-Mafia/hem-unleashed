# HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
"""Our own big rig, drawn from numbers in Blender. No outside model, picture or brand is in it.
   python truck.py <out.hem3d> [preview.png]
X = forward, Y = left, Z = up, in meters. Written out as Y = up for the 3D engine."""
import math, struct, sys
import bpy, bmesh
import numpy as np
from mathutils import Vector, Matrix

bpy.ops.wm.read_factory_settings(use_empty=True)
PARTS = ["paint", "paint2", "chrome", "steel", "rubber", "dark", "glass", "amber", "red", "head", "trailer", "wheel_chrome", "wheel_rubber", "wheel_steel"]
MATS = {n: bpy.data.materials.new(n) for n in PARTS}
SHOW = dict(paint=(.10, .004, .06, .2, .3), paint2=(.7, .35, .06, .8, .3), chrome=(.9, .9, .92, 1, .05), steel=(.5, .5, .52, 1, .35), rubber=(.012, .012, .012, 0, .8), dark=(.02, .02, .022, 0, .5),
            glass=(.01, .012, .016, 0, .04), amber=(1, .35, .02, 0, .4), red=(1, .02, .02, 0, .4), head=(1, .95, .85, 0, .2), trailer=(.03, .03, .035, .5, .3), wheel_chrome=(.9, .9, .92, 1, .07), wheel_rubber=(.012, .012, .012, 0, .8), wheel_steel=(.5, .5, .52, 1, .35))
for n, m in MATS.items():
    r, g, b, metal, rough = SHOW[n]; m.use_nodes = True; p = next(x for x in m.node_tree.nodes if x.type == "BSDF_PRINCIPLED")
    p.inputs["Base Color"].default_value = (r, g, b, 1); p.inputs["Metallic"].default_value = metal; p.inputs["Roughness"].default_value = rough
    if n in ("amber", "red", "head"): p.inputs["Emission Color"].default_value = (r, g, b, 1); p.inputs["Emission Strength"].default_value = 6
lamps = []  # every small lamp, in the order they are numbered

def put(bm, name, mat, smooth=40, lamp=None):
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    if all(len(e.link_faces) == 2 for e in bm.edges) and bm.calc_volume(signed=True) < 0: bmesh.ops.reverse_faces(bm, faces=bm.faces)
    me = bpy.data.meshes.new(name); bm.to_mesh(me); bm.free(); me.materials.append(MATS[mat])
    o = bpy.data.objects.new(name, me); bpy.context.collection.objects.link(o)
    me.shade_smooth()
    if smooth: me.set_sharp_from_angle(angle=math.radians(smooth))
    if lamp is not None: o["lamp"] = lamp
    return o
def bevel(o, w, n=3):
    m = o.modifiers.new("b", "BEVEL"); m.width = w; m.segments = n; m.limit_method = "ANGLE"; m.angle_limit = math.radians(35); m.harden_normals = True
    return o
def box(name, mat, x, y, z, b=.01, n=2, turn=None, shape=None):
    """x, y, z are (from, to). shape moves corners: f(x, y, z) -> (x, y, z)"""
    x, y, z = sorted(x), sorted(y), sorted(z); bm = bmesh.new(); bmesh.ops.create_cube(bm, size=1)
    for v in bm.verts:
        p = [(a + c) / 2 + q * (c - a) for (a, c), q in zip((x, y, z), v.co)]
        v.co = shape(*p) if shape else p
    if turn: bmesh.ops.transform(bm, matrix=turn, verts=bm.verts)
    o = put(bm, name, mat)
    return bevel(o, b, n) if b else o
def both(f):  # the same on the left and on the right
    return f(1), f(-1)
def lathe(name, mat, profile, center, axis="Y", seg=48, lamp=None, smooth=35, cap=True):
    """profile: (radius, along) pairs, turned round the axis"""
    bm = bmesh.new(); rings = []
    for r, a in profile:
        ring = []
        for i in range(seg):
            t = 2 * math.pi * i / seg; c, s = r * math.cos(t), r * math.sin(t)
            p = {"Y": (c, a, s), "X": (a, c, s), "Z": (c, s, a)}[axis]
            ring.append(bm.verts.new(Vector(p) + Vector(center)))
        rings.append(ring)
    for a, b in zip(rings, rings[1:]):
        for i in range(seg): bm.faces.new((a[i], a[(i + 1) % seg], b[(i + 1) % seg], b[i]))
    if cap:
        for ring in (rings[0], rings[-1]):
            if (ring[0].co - ring[seg // 2].co).length > 1e-4: bm.faces.new(ring)
    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=1e-5)
    return put(bm, name, mat, smooth, lamp)
def tube(name, mat, points, r, seg=16, round_=6):
    """A pipe along points, with soft bends"""
    P = [Vector(p) for p in points]; path = [P[0]]
    for a, b, c in zip(P, P[1:], P[2:]):
        d = min((b - a).length, (c - b).length) * .45
        p, q = b + (a - b).normalized() * d, b + (c - b).normalized() * d
        path += [p.lerp(b, t).lerp(b.lerp(q, t), t) for t in [i / round_ for i in range(round_ + 1)]]
    path.append(P[-1]); bm = bmesh.new(); rings = []; side = None
    for i, p in enumerate(path):
        t = (path[min(i + 1, len(path) - 1)] - path[max(i - 1, 0)]).normalized()
        side = (side - t * side.dot(t)).normalized() if side else t.orthogonal().normalized()
        up = t.cross(side)
        rings.append([bm.verts.new(p + r * (math.cos(2 * math.pi * k / seg) * side + math.sin(2 * math.pi * k / seg) * up)) for k in range(seg)])
    for a, b in zip(rings, rings[1:]):
        for k in range(seg): bm.faces.new((a[k], a[(k + 1) % seg], b[(k + 1) % seg], b[k]))
    bm.faces.new(rings[0]); bm.faces.new(rings[-1])
    return put(bm, name, mat)
def ring_section(w, z0, z1, r_top, r_low, n=8, crown=0):
    """An outline seen from the front: round corners, a slightly arched top"""
    pts = []
    for cy, cz, r, a0 in ((w - r_top, z1 - r_top, r_top, 0), (-(w - r_top), z1 - r_top, r_top, 90), (-(w - r_low), z0 + r_low, r_low, 180), (w - r_low, z0 + r_low, r_low, 270)):
        for i in range(n + 1):
            t = math.radians(a0 + 90 * i / n); pts.append((cy + r * math.cos(t), cz + r * math.sin(t)))
        if a0 == 0: pts += [((w - r_top) * (1 - 2 * k / 8), z1) for k in range(1, 8)]
    return [(y, z + crown * (1 - (y / w) ** 2) * max(0, (z - z0) / (z1 - z0))) for y, z in pts]
def loft(name, mat, sections, smooth=40, caps=True):
    """sections: (x, outline) or (function that gives x from y and z, outline)"""
    bm = bmesh.new(); rings = [[bm.verts.new((x(y, z) if callable(x) else x, y, z)) for y, z in s] for x, s in sections]; n = len(rings[0])
    for a, b in zip(rings, rings[1:]):
        for i in range(n): bm.faces.new((a[i], a[(i + 1) % n], b[(i + 1) % n], b[i]))
    if caps: bm.faces.new(rings[0]); bm.faces.new(rings[-1])
    return put(bm, name, mat, smooth)
def lamp(mat, p, size=(.05, .028, .022), group=0):
    """A small teardrop lamp in a chrome foot. Numbered, so the music can run along them."""
    bm = bmesh.new(); bmesh.ops.create_uvsphere(bm, u_segments=12, v_segments=8, radius=1)
    for v in bm.verts: v.co = Vector((v.co.x * size[0], v.co.y * size[1], v.co.z * size[2])) + Vector(p)
    o = put(bm, "lamp", mat, 0, len(lamps)); lamps.append((p, mat, group)); return o

# ---------------------------------------------------------------- frame, drive line
FRONT, REAR, WR = 3.35, (-2.95, -4.32), .52
for s in (1, -1):
    box("rail", "dark", (-5.1, 4.1), (s * .36, s * .46), (.78, 1.04), .008)
for x in (-4.95, -3.6, -2.2, -.9, .8, 2.3): box("cross", "dark", (x - .05, x + .05), (-.4, .4), (.82, 1.0), .008)
for x in (FRONT, *REAR): lathe("axle", "dark", [(.07, -.95), (.07, -.25), (.2, -.12), (.2, .12), (.07, .25), (.07, .95)], (x, 0, WR), seg=20)
tube("shaft", "steel", [(-2.95, 0, .6), (0, 0, .8), (1.5, 0, .85)], .06)
lathe("plate", "dark", [(.46, 1.12), (.46, 1.2), (.40, 1.22), (.06, 1.22)], (-3.6, 0, 0), "Z", 40)
box("deck", "steel", (-2.25, -1.98), (-.6, .6), (1.05, 1.08), .004)

# ---------------------------------------------------------------- wheels (their own parts, because they turn)
def wheel(x, y, s, dual):
    c = (0, 0, 0); made = []
    W = .27
    def tire(off):
        a, b = off - W / 2, off + W / 2
        prof = [(.30, a + .03), (.36, a), (.44, a - .008), (.495, a + .018), (WR - .004, a + .05)]
        for k in range(5):  # grooves round the tread
            m = a + .05 + (W - .10) * (k + .5) / 5
            prof += [(WR, m - .013), (WR, m + .006), (WR - .014, m + .008), (WR - .014, m + .016), (WR, m + .018)]
        prof += [(WR - .004, b - .05), (.495, b - .018), (.44, b + .008), (.36, b), (.30, b - .03)]
        made.append(lathe("tire", "wheel_rubber", prof, c, seg=72, smooth=50, cap=False))
        for k in range(48):  # blocks across the tread
            t = 2 * math.pi * k / 48; m = Matrix.Rotation(-t, 4, "Y")
            for q in (-1, 1): made.append(box("block", "wheel_rubber", (WR - .02, WR + .004), (off + q * (W / 2 - .045) - .03, off + q * (W / 2 - .045) + .03), (-.021, .021), 0, turn=m))
        made.append(lathe("barrel", "wheel_steel", [(.302, a + .03), (.29, a + .05), (.27, off), (.29, b - .05), (.302, b - .03)], c, seg=56, cap=False))
    outer = 0
    tire(outer)
    if dual: tire(outer - s * .33)
    d = 1 if s > 0 else -1; face = outer + d * W / 2
    # polished disc: shallow at the front, deep at the back
    deep = -.10 if dual else -.015
    pr = [(.31, face - d * .005), (.297, face - d * .02), (.285, face + d * (deep * .5)), (.262, face + d * deep), (.16, face + d * (deep + .012)), (.135, face + d * (deep + .035))]
    made.append(lathe("disc", "wheel_chrome", pr, c, seg=64, cap=False))
    hub = [(.135, face + d * (deep + .035)), (.115, face + d * (deep + .06)), (.105, face + d * (deep + .12)), (.075, face + d * (deep + .15)), (.02, face + d * (deep + .16)), (0, face + d * (deep + .16))]
    made.append(lathe("hub", "wheel_chrome", hub, c, seg=40, cap=False))
    for k in range(10):
        t = 2 * math.pi * k / 10; q = (.19 * math.cos(t), 0, .19 * math.sin(t))
        made.append(lathe("nut", "wheel_chrome", [(.02, face + d * deep), (.02, face + d * (deep + .035)), (.012, face + d * (deep + .06)), (0, face + d * (deep + .062))], q, seg=6, smooth=20, cap=False))
        t += math.pi / 10; q = (.235 * math.cos(t), 0, .235 * math.sin(t))
        made.append(lathe("hole", "wheel_rubber", [(.026, face + d * (deep + .004)), (.026, face + d * (deep + .0045)), (0, face + d * (deep + .0045))], q, seg=16, cap=False))
    for o in made: o["wheel"] = 1; o.location = (x, y, WR)
WHEELS = []
for s in (1, -1):
    WHEELS.append((FRONT, s * 1.02)); wheel(FRONT, s * 1.02, s, False)
    for x in REAR: WHEELS.append((x, s * 1.09)); wheel(x, s * 1.09, s, True)
T_AX = (-13.4, -14.75)
for s in (1, -1):
    for x in T_AX: WHEELS.append((x, s * 1.09)); wheel(x, s * 1.09, s, True)
for x in T_AX: lathe("axle", "dark", [(.07, -.95), (.07, .95)], (x, 0, WR), seg=16)

# ---------------------------------------------------------------- hood, grille, bumper
def hood_at(x):  # half width and top of the hood
    t = (x - 2.02) / (4.18 - 2.02); return .73 - .15 * t, 2.17 - .20 * t - .03 * t * t
S = []
for i in range(13):
    x = 2.02 + (4.18 - 2.02) * i / 12; w, top = hood_at(x); S.append((x, ring_section(w, .98, top, .20, .03, crown=.035)))
w, top = hood_at(4.18); S.append((4.215, ring_section(w - .03, 1.0, top - .035, .18, .03, crown=.03)))
bevel(loft("hood", "paint", S), .006, 2)
box("spine", "chrome", (2.05, 4.2), (-.011, .011), (2.0, 2.02), .004, shape=lambda x, y, z: (x, y, hood_at(x)[1] + .036 + (z - 2.0)))
both(lambda s: box("hoodline", "paint2", (2.06, 4.12), (0, 0), (1.62, 1.665), 0, shape=lambda x, y, z: (x, s * (hood_at(x)[0] + .003), z - .05 * (x - 2) / 2)))
for s in (1, -1):
    for k in range(6):  # slots in the hood side
        x = 2.45 + k * .13; box("slot", "chrome", (x, x + .075), (s * (hood_at(x)[0] - .01), s * (hood_at(x)[0] + .012)), (1.36, 1.53), .008)
gw, gz0, gz1 = .545, .93, 1.93
def frame_ring(name, mat, x0, x1, w0, w1, z0a, z1a, z0b, z1b, r):
    a = ring_section(w0, z0a, z1a, r, .05); b = ring_section(w1, z0b, z1b, r * .8, .04)
    bm = bmesh.new(); R = [[bm.verts.new((x, y, z)) for y, z in q] for x, q in ((x0, a), (x1, a), (x1 + .012, [((p[0] + q[0]) / 2, (p[1] + q[1]) / 2) for p, q in zip(a, b)]), (x1, b), (x0, b))]; n = len(a)
    for p, q in zip(R, R[1:] + R[:1]):
        for i in range(n): bm.faces.new((p[i], p[(i + 1) % n], q[(i + 1) % n], q[i]))
    return put(bm, name, mat, 50)
frame_ring("grille_frame", "chrome", 4.18, 4.30, gw + .055, gw, gz0 - .05, gz1 + .06, gz0, gz1, .17)
box("grille_back", "dark", (4.19, 4.215), (-gw, gw), (gz0, gz1 - .02), .1, 5)
for k in range(17):
    y = -gw + .05 + (2 * gw - .1) * k / 16; zt = gz1 - .015 - (max(0, abs(y) - (gw - .14)) ** 2) * 5
    tube("bar", "chrome", [(4.255, y, gz0 + .01), (4.255, y, zt)], .0135, 10)
for z in (1.2, 1.48, 1.74): box("rung", "chrome", (4.225, 4.245), (-gw + .02, gw - .02), (z - .01, z + .01), .004)
# a crown, ours, on top of the hood
lathe("crown_foot", "chrome", [(.05, 0), (.05, .012), (.035, .02), (.035, .045)], (4.12, 0, 1.985), "Z", 24)
for k in range(5):
    t = 2 * math.pi * k / 5; lathe("crown", "paint2", [(.013, 0), (.009, .03), (.001, .062)], (4.12 + .03 * math.cos(t), .03 * math.sin(t), 2.03), "Z", 8)
# bumper: deep, chrome, swept back at the ends
def swept(x, y, z): return (x - .20 * max(0, (abs(y) - .55) / .68) ** 2, y, z)
def bumper():
    bm = bmesh.new(); prof = [(4.42, .33), (4.50, .36), (4.535, .45), (4.545, .62), (4.535, .78), (4.50, .87), (4.42, .90), (4.38, .88), (4.38, .35)]; rows = []
    for i in range(33):
        y = -1.24 + 2.48 * i / 32; rows.append([bm.verts.new(swept(x, y, z)) for x, z in prof])
    for a, b in zip(rows, rows[1:]):
        for k in range(len(prof)): bm.faces.new((a[k], a[(k + 1) % len(prof)], b[(k + 1) % len(prof)], b[k]))
    bm.faces.new(rows[0]); bm.faces.new(rows[-1]); return put(bm, "bumper", "chrome", 60)
bumper()
box("plate_holder", "dark", (4.545, 4.555), (-.17, .17), (.52, .66), .01)
for s in (1, -1):
    for y in (.45, .60, .75, .90, 1.05): p = swept(4.548, s * y, .62); lamp("amber", p, (.018, .032, .022), 1)
    lathe("fog_rim", "chrome", [(.085, 4.53), (.09, 4.56), (.078, 4.575)], (0, s * .30, .47), "X", 32, cap=False); lathe("fog", "head", [(.079, 4.565), (.05, 4.575), (0, 4.578)], (0, s * .30, .47), "X", 32, cap=False)
# headlights: two round ones side by side in a chrome pod
for s in (1, -1):
    box("pod", "chrome", (3.90, 4.20), (s * .68, s * 1.13), (1.19, 1.47), .07, 5, shape=lambda x, y, z: (x, y, z if x > 4 else (z - 1.33) * .72 + 1.33))
    tube("pod_arm", "chrome", [(4.0, s * .55, 1.12), (4.02, s * .88, 1.10), (4.02, s * .9, 1.22)], .028)
    for y in (.795, 1.015):
        lathe("rim", "chrome", [(.100, 4.19), (.112, 4.215), (.108, 4.235), (.094, 4.238), (.086, 4.215)], (0, s * y, 1.33), "X", 40, cap=False)
        lathe("bowl", "chrome", [(.088, 4.216), (.06, 4.19), (.03, 4.18), (0, 4.178)], (0, s * y, 1.33), "X", 32, cap=False)
        lathe("beam", "head", [(.088, 4.217), (.07, 4.229), (.04, 4.237), (0, 4.24)], (0, s * y, 1.33), "X", 32, cap=False)
    lamp("amber", (4.05, s * 1.145, 1.33), (.05, .022, .03), 1)
    tube("hook", "chrome", [(4.40, s * .52, .40), (4.62, s * .52, .40), (4.62, s * .44, .40), (4.42, s * .44, .40)], .018, 10)

# ---------------------------------------------------------------- front fenders
def fender(s):
    R = .70; path = []  # (x, z, how far the lip hangs)
    for i in range(37):
        a = math.radians(200 - 222 * i / 36); path.append((FRONT + R * 1.04 * math.cos(a), WR + .06 + R * math.sin(a)))
    path = [(2.28, .50), (2.42, .54)] + [(x, z) for x, z in path if not (x < FRONT - .5 and z < .66)] ; bm = bmesh.new(); rows = []
    for i, (x, z) in enumerate(path):
        a, b = path[max(0, i - 1)], path[min(len(path) - 1, i + 1)]; t = Vector((b[0] - a[0], b[1] - a[1])).normalized(); n = Vector((-t.y, t.x))
        if n.y < 0 and abs(t.x) > .3: n = -n
        row = []; f = min(1, i / 5)
        for y, h in ((.52, .015), (.70, .035), (.88, .042), (1.02, .035), (1.12, .015), (1.18, -.02), (1.205, -.065), (1.205, -.10), (1.185, -.10), (1.17, -.05), (1.10, -.012), (.98, .008), (.80, .014), (.52, -.01)):
            row.append(bm.verts.new((x + n.x * h, s * y, z + n.y * h)))
        rows.append(row)
    for a, b in zip(rows, rows[1:]):
        for k in range(len(a)): bm.faces.new((a[k], a[(k + 1) % len(a)], b[(k + 1) % len(a)], b[k]))
    bm.faces.new(rows[0]); bm.faces.new(rows[-1]); return put(bm, "fender", "paint", 45)
both(fender)
for s in (1, -1): lamp("amber", (FRONT + .02, s * 1.10, 1.315), (.06, .028, .03), 1)

# ---------------------------------------------------------------- cab
def cab_shape(x, y, z):
    if z > 2.5 and x > 1.5: x -= .30  # the windshield leans back
    if z > 2.5: y *= .955
    return x, y, z
bevel(box("cab", "paint", (.38, 2.06), (-.98, .98), (1.02, 2.93), 0, shape=cab_shape), .085, 6)
# windshield: two panes with a post between them
def pane(name, mat, corners, thick=.012, r=.05):
    a, b, c, d = map(Vector, corners); n = (b - a).cross(d - a).normalized(); bm = bmesh.new()
    pts = []
    for p, q, o in ((a, b, d), (b, c, a), (c, d, b), (d, a, c)):
        u, v = (q - p).normalized(), (o - p).normalized()
        for i in range(6): t = math.radians(90 * i / 5); pts.append(p + r * (1 - math.sin(t)) * v + r * (1 - math.cos(t)) * u)
    v = [bm.verts.new(p + n * thick) for p in pts]; f = bm.faces.new(v); e = bmesh.ops.extrude_face_region(bm, geom=[f])
    bmesh.ops.translate(bm, vec=-n * thick, verts=[g for g in e["geom"] if isinstance(g, bmesh.types.BMVert)]); return put(bm, name, mat, 30)
def shield(z): return 2.06 - .30 * (z - 1.02) / (2.93 - 1.02) * 1.0
# the lean is only between the two rows of corners, so it runs over the whole height
for s in (1, -1):
    q = [(shield(2.27), s * .04, 2.27), (shield(2.27), s * .90, 2.27), (shield(2.77), s * .855, 2.77), (shield(2.77), s * .04, 2.77)]
    if s < 0: q = [q[1], q[0], q[3], q[2]]
    pane("seal", "dark", [Vector(p) + Vector((.001, (.022 if (p[1] * s) > .2 else -.022) * s, .022 if p[2] > 2.5 else -.022)) for p in q], .010, .06)
    pane("windshield", "glass", q, .016)
    tube("wiper", "dark", [(shield(2.25) + .03, s * .12, 2.25), (shield(2.33) + .035, s * .42, 2.33), (shield(2.40) + .03, s * .78, 2.40)], .008, 8)
    # doors
    y = s * .984
    pane("door_glass", "glass", ([(.88, y, 2.22), (1.60, y, 2.22), (1.52, y * .967, 2.74), (.88, y * .967, 2.74)] if s > 0 else [(1.60, y, 2.22), (.88, y, 2.22), (.88, y * .967, 2.74), (1.52, y * .967, 2.74)]), .008, .06)
    for p, q in (((.80, 1.12), (.80, 2.80)), ((1.72, 1.12), (1.72, 2.15)), ((1.72, 2.15), (1.60, 2.80)), ((.80, 1.12), (1.72, 1.12)), ((.80, 2.80), (1.60, 2.80))):
        f = lambda z: s * (.982 if z < 2.2 else .982 - .044 * (z - 1.02) / 1.91 * .9)
        tube("gap", "dark", [(p[0], f(p[1]), p[1]), (q[0], f(q[1]), q[1])], .006, 6)
    box("handle", "chrome", (.86, 1.02), (s * .985, s * 1.012), (2.02, 2.055), .01, 3)
    tube("grab", "chrome", [(.72, s * .97, 1.35), (.72, s * 1.04, 1.38), (.72, s * 1.04, 2.45), (.72, s * .97, 2.48)], .016)
    box("stripe", "paint2", (.36, 2.0), (s * .984, s * .989), (1.70, 1.745), 0)
    box("stripe2", "paint2", (.36, 2.0), (s * .984, s * .989), (1.655, 1.67), 0)
# sun visor, horns, lamps on the roof
def visor(x, y, z): return x - .06 * (abs(y) / .97) ** 2, y, z
bm = bmesh.new(); rows = []
for i in range(25):
    y = -.97 + 1.94 * i / 24; rows.append([bm.verts.new(visor(*p)) for p in ((1.80, y, 2.80), (2.06, y, 2.665), (2.075, y, 2.655), (2.082, y, 2.665), (1.82, y, 2.845), (1.80, y, 2.84))])
for a, b in zip(rows, rows[1:]):
    for k in range(6): bm.faces.new((a[k], a[(k + 1) % 6], b[(k + 1) % 6], b[k]))
bm.faces.new(rows[0]); bm.faces.new(rows[-1]); put(bm, "visor", "chrome", 40)
for y in (-.72, -.36, 0, .36, .72):
    lathe("foot", "chrome", [(.05, 2.925), (.045, 2.94), (.03, 2.945)], (1.56, y, 0), "Z", 16); lamp("amber", (1.57, y, 2.957), (.075, .034, .034), 2)
for s in (1, -1):
    lathe("horn", "chrome", [(.10, 1.52), (.095, 1.50), (.05, 1.42), (.028, 1.25), (.022, .85), (.03, .82), (0, .82)], (0, s * .52, 3.02), "X", 28, cap=False); box("horn_foot", "chrome", (.95, 1.0), (s * .52 - .015, s * .52 + .015), (2.92, 3.0), .004)

# ---------------------------------------------------------------- sleeper
def sleeper_top(x, y, z): return x, y * (.965 if z > 2.5 else 1), z + (.10 if z > 2.5 and x > -.8 else 0)
bevel(box("sleeper", "paint", (-1.92, .36), (-1.10, 1.10), (1.02, 3.10), 0, shape=lambda x, y, z: (x, y * (.965 if z > 2.5 else 1), z)), .10, 6)
for s in (1, -1):
    box("stripe", "paint2", (-1.80, .26), (s * 1.103, s * 1.109), (1.70, 1.745), 0); box("stripe2", "paint2", (-1.80, .26), (s * 1.103, s * 1.109), (1.655, 1.67), 0)
    pane("sleeper_glass", "glass", ([(-1.15, s * 1.092, 2.25), (-.55, s * 1.092, 2.25), (-.55, s * 1.075, 2.70), (-1.15, s * 1.075, 2.70)] if s > 0 else [(-.55, s * 1.092, 2.25), (-1.15, s * 1.092, 2.25), (-1.15, s * 1.075, 2.70), (-.55, s * 1.075, 2.70)]), .010, .08)
    box("locker", "dark", (-1.55, -.35), (s * 1.099, s * 1.1035), (1.16, 1.60), .03); box("locker_in", "paint", (-1.54, -.36), (s * 1.10, s * 1.108), (1.17, 1.59), .03)
    box("latch", "chrome", (-1.0, -.9), (s * 1.108, s * 1.122), (1.50, 1.54), .006)
    # chrome strip with lamps below cab and sleeper
    box("skirt", "chrome", (-1.90, 1.92), (s * 1.06, s * 1.12), (.96, 1.075), .015, 3)
    for k in range(13): lamp("amber", (1.78 - k * .295, s * 1.124, 1.018), (.032, .014, .016), 3)
    # tanks, straps, steps
    x0, x1 = -1.15, .95
    lathe("tank", "chrome", [(0, x0 - .035), (.2, x0 - .03), (.30, x0), (.335, x0 + .03), (.335, x1 - .03), (.30, x1), (.2, x1 + .03), (0, x1 + .035)], (0, s * .84, .665), "X", 56, cap=False)
    for x in (-.85, -.1, .65): lathe("strap", "steel", [(.336, x - .03), (.341, x - .028), (.341, x + .028), (.336, x + .03)], (0, s * .84, .665), "X", 56, cap=False)
    for x in (.22, .5): box("step", "steel", (x, x + .20), (s * 1.02, s * 1.20), (.86 if x > .3 else .56, .885 if x > .3 else .585), .006)
    lathe("cap", "chrome", [(.05, .99), (.05, 1.03), (.04, 1.04), (0, 1.04)], (-.5, s * .84, 0), "Z", 20, cap=False)
    box("battery_box", "chrome", (1.08, 1.80), (s * .52, s * 1.14), (.50, .93), .03, 4)
    for z in (.62, .72, .82): box("tread", "steel", (1.12, 1.76), (s * 1.138, s * 1.15), (z - .012, z + .012), .004)
    # air cleaner
    lathe("air", "chrome", [(0, 1.27), (.10, 1.275), (.165, 1.30), (.17, 1.33), (.17, 1.93), (.175, 1.935), (.175, 1.965), (.165, 1.97), (.15, 2.04), (.09, 2.075), (0, 2.08)], (2.02, s * .955, 0), "Z", 48, cap=False)
    for z in (1.45, 1.78): lathe("band", "steel", [(.1705, z - .02), (.176, z - .018), (.176, z + .018), (.1705, z + .02)], (2.02, s * .955, 0), "Z", 48, cap=False)
    for k in range(4): lamp("amber", (2.188, s * (.86 + .063 * k), 1.61), (.014, .022, .03), 1)
    # stacks: pipe, shield with slots, turned out at the top
    y = s * 1.02; x = .22 - .0
    tube("stack", "chrome", [(.30, s * 1.06, 1.05), (.30, s * 1.06, 3.62), (.22, s * 1.12, 4.02)], .078, 28)
    lathe("shield", "chrome", [(.088, 1.45), (.105, 1.47), (.105, 2.62), (.088, 2.64)], (.30, s * 1.06, 0), "Z", 36, cap=False)
    for k in range(9): box("shield_slot", "dark", (.28, .32), (s * 1.155, s * 1.1655), (1.56 + k * .115, 1.62 + k * .115), .006)
    lathe("elbow", "chrome", [(.082, 1.06), (.095, 1.08), (.095, 1.16), (.082, 1.18)], (.30, s * 1.06, 0), "Z", 32, cap=False)
    # mirrors
    tube("mirror_arm", "chrome", [(1.66, s * .96, 2.70), (1.74, s * 1.36, 2.72), (1.74, s * 1.36, 2.06), (1.70, s * .97, 2.10)], .013, 10)
    box("mirror", "chrome", (1.70, 1.76), (s * 1.27, s * 1.45), (2.16, 2.64), .025, 4); box("mirror_glass", "glass", (1.692, 1.70), (s * 1.285, s * 1.435), (2.18, 2.62), .003)
    lamp("amber", (1.775, s * 1.36, 2.40), (.016, .022, .05), 1)
# sleeper roof lamps
for y in (-.8, -.4, 0, .4, .8): lamp("amber", (.28, y, 3.115), (.05, .03, .028), 2)

# ---------------------------------------------------------------- back of the truck
for s in (1, -1):
    for x in REAR:  # chrome fenders over the back wheels
        bm = bmesh.new(); rows = []
        for i in range(25):
            a = math.radians(168 - 156 * i / 24); r = .635; rows.append([bm.verts.new((x + (r + h) * math.cos(a), s * yy, WR + (r + h) * math.sin(a))) for yy, h in ((.70, 0), (1.22, 0), (1.245, -.02), (1.245, -.05), (1.23, -.05), (1.225, -.015), (.70, -.012))])
        for a, b in zip(rows, rows[1:]):
            for k in range(7): bm.faces.new((a[k], a[(k + 1) % 7], b[(k + 1) % 7], b[k]))
        bm.faces.new(rows[0]); bm.faces.new(rows[-1]); put(bm, "rear_fender", "chrome", 40)
    box("flap", "rubber", (-5.10, -5.085), (s * .70, s * 1.24), (.16, .80), .004); box("flap_weight", "chrome", (-5.112, -5.10), (s * .72, s * 1.22), (.17, .24), .006)
    lathe("tail_rim", "chrome", [(.06, -5.13), (.065, -5.15), (.055, -5.155)], (0, s * .62, .92), "X", 24, cap=False)
box("tail_bar", "chrome", (-5.14, -5.08), (-1.2, 1.2), (.82, 1.0), .02, 3)
for y in (-1.05, -.85, -.65, .65, .85, 1.05): lamp("red", (-5.145, y, .91), (.016, .045, .045), 5)

# ---------------------------------------------------------------- trailer
X0, X1, Y, Z0, Z1 = -15.9, -2.42, 1.28, 1.24, 4.06
bevel(box("van", "trailer", (X0, X1), (-Y, Y), (Z0, Z1), 0), .05, 4)
for s in (1, -1):
    for k in range(44):
        x = X0 + .18 + k * (X1 - X0 - .36) / 43; box("rib", "trailer", (x - .02, x + .02), (s * Y, s * (Y + .014)), (Z0 + .14, Z1 - .14), .005, 1)
    box("rail_low", "chrome", (X0 + .03, X1 - .03), (s * (Y - .02), s * (Y + .022)), (Z0 - .06, Z0 + .09), .01); box("rail_top", "chrome", (X0 + .03, X1 - .03), (s * (Y - .02), s * (Y + .018)), (Z1 - .10, Z1 - .005), .01)
    for k in range(34):  # two long rows of lamps for the music
        x = X1 - .20 - k * (X1 - X0 - .40) / 33
        lamp("amber", (x, s * (Y + .026), Z0 + .015), (.034, .014, .018), 4); lamp("amber", (x, s * (Y + .022), Z1 - .052), (.034, .014, .018), 4)
    box("leg", "dark", (-5.95, -5.83), (s * .82, s * .94), (.30, Z0), .01); box("shoe", "dark", (-6.05, -5.73), (s * .72, s * 1.04), (.24, .30), .01)
    box("t_flap", "rubber", (-15.62, -15.605), (s * .72, s * 1.26), (.16, 1.18), .004)
for x in (-13.4, -14.75, -14.07): box("bogie", "dark", (x - .08, x + .08), (-.95, .95), (.80, 1.0), .01)
for s in (1, -1): box("slider", "dark", (-15.5, -12.6), (s * .45, s * .57), (.95, Z0), .01)
box("rear_frame", "chrome", (X0 - .02, X0 + .06), (-Y - .01, Y + .01), (Z0 - .16, Z0 + .02), .012)
for s in (1, -1):
    box("door", "trailer", (X0 - .015, X0), (s * .02, s * (Y - .06)), (Z0 + .06, Z1 - .08), .006); tube("lock", "chrome", [(X0 - .04, s * .30, Z0 + .05), (X0 - .04, s * .30, Z1 - .08)], .014, 10); tube("lock", "chrome", [(X0 - .04, s * .80, Z0 + .05), (X0 - .04, s * .80, Z1 - .08)], .014, 10)
box("guard", "steel", (X0 - .02, X0 + .06), (-1.15, 1.15), (.50, .62), .01)
for s in (1, -1): box("guard_leg", "steel", (X0, X0 + .06), (s * .55, s * .63), (.6, Z0 - .1), .008)
for y in (-1.1, -.9, -.7, -.12, 0, .12, .7, .9, 1.1): lamp("red", (X0 - .028, y, Z0 - .07), (.014, .042, .042), 5)
for k in range(9): lamp("red", (X0 - .012, -1.12 + .28 * k, Z1 - .04), (.014, .035, .018), 5)
box("cooler", "trailer", (X1, X1 + .42), (-.85, .85), (2.35, 3.85), .08, 5)
for k in range(9): box("louver", "chrome", (X1 + .41, X1 + .425), (-.6, .6), (2.55 + k * .08, 2.575 + k * .08), .004)

if "check" in sys.argv:  # every closed part must have its outside outside
    for o in list(bpy.context.scene.objects):
        b = bmesh.new(); b.from_mesh(o.data); shut = all(len(e.link_faces) == 2 for e in b.edges)
        if shut and b.calc_volume(signed=True) <= 0: print("INSIDE OUT", o.name, [round(q, 2) for q in o.bound_box[0]])
        b.free()
    sys.exit()
# ---------------------------------------------------------------- soft shadows from close parts, kept in the corners
objs = [o for o in bpy.context.scene.objects if o.type == "MESH"]
dg = bpy.context.evaluated_depsgraph_get(); from mathutils.bvhtree import BVHTree
P, N, U, F, M, L = [], [], [], [], [], []; base = 0
for o in objs:
    me = o.evaluated_get(dg).to_mesh(); me.calc_loop_triangles(); w = o.matrix_world; R = w.to_3x3()
    n = len(me.loops); co = np.empty(len(me.vertices) * 3, np.float32); me.vertices.foreach_get("co", co); co = co.reshape(-1, 3) @ np.array(R).T + np.array(w.translation)
    vi = np.empty(n, np.int32); me.loops.foreach_get("vertex_index", vi); no = np.empty(n * 3, np.float32); me.corner_normals.foreach_get("vector", no); no = no.reshape(-1, 3)
    tr = np.empty(len(me.loop_triangles) * 3, np.int32); me.loop_triangles.foreach_get("loops", tr)
    mat = PARTS.index(o.data.materials[0].name); which = 0
    if o.get("wheel"): which = min(range(len(WHEELS)), key=lambda i: (WHEELS[i][0] - o.location.x) ** 2 + (WHEELS[i][1] - o.location.y) ** 2) + 1
    P.append(co[vi]); N.append(no); F.append(tr.reshape(-1, 3) + base); M.append(np.full(len(tr) // 3, mat)); L.append(np.full(n, o.get("lamp", 0), np.float32)); U.append(np.full(n, which)); base += n
P, N, F, M, L, U = map(np.concatenate, (P, N, F, M, L, U)); print("triangles", len(F), "lamps", len(lamps))
# one point for each place, direction, part and lamp
key = np.concatenate([np.round(P * 5000), np.round(N * 200), L[:, None], U[:, None]], 1).astype(np.int64); mv = np.zeros(len(P), int); mv[F.ravel()] = np.repeat(M, 3); key = np.concatenate([key, mv[:, None]], 1)
_, first, back = np.unique(key, axis=0, return_index=True, return_inverse=True); back = back.ravel(); P, N, L, U, mv, F = P[first], N[first], L[first], U[first], mv[first], back[F]
ok = (F[:, 0] != F[:, 1]) & (F[:, 1] != F[:, 2]) & (F[:, 0] != F[:, 2]); F, M = F[ok], M[ok]; print("points", len(P))
ground = np.array([[-60, -60, 0], [60, -60, 0], [60, 60, 0], [-60, 60, 0]], np.float32); tree = BVHTree.FromPolygons([Vector(p) for p in np.concatenate([P, ground])], [tuple(f) for f in F.tolist()] + [(len(P), len(P) + 1, len(P) + 2), (len(P), len(P) + 2, len(P) + 3)])
rays = []; ga = math.pi * (3 - math.sqrt(5)); RN = 28
for i in range(RN): z = math.sqrt(1 - (i + .5) / RN); r = math.sqrt(1 - z * z); rays.append((r * math.cos(i * ga), r * math.sin(i * ga), z))
ao = np.ones(len(P), np.float32)
for i in range(len(P)):
    n = Vector(N[i]); n = n.normalized() if n.length > .1 else Vector((0, 0, 1)); t = n.orthogonal().normalized(); b = n.cross(t); o = Vector(P[i]) + n * .004; hit = 0
    for x, y, z in rays:
        d = tree.ray_cast(o, x * t + y * b + z * n, 1.6)[3]
        if d is not None: hit += 1 - (d / 1.6) ** .5 * .8
    ao[i] = 1 - hit / RN
print("shade", ao.min(), ao.mean())
# ---------------------------------------------------------------- write: Y up, front along +X
def turn(a): return np.stack([a[:, 0], a[:, 2], -a[:, 1]], 1).astype(np.float32)
P2, N2 = turn(P), turn(N); ln = np.linalg.norm(N2, axis=1, keepdims=True); N2 = np.where(ln > .1, N2 / np.maximum(ln, 1e-6), np.array([[0, 1, 0]], np.float32)); centers = [(0, 0, 0)] + [(x, WR, -y) for x, y in WHEELS]
P2 -= np.array(centers, np.float32)[U.astype(int)]  # wheels lie round their own middle
def q_of(n):  # the turn that takes +Z to the normal, as the engine wants it
    up = np.where(np.abs(n[:, 1:2]) < .95, [[0, 1, 0]], [[1, 0, 0]]); t = np.cross(up, n); t /= np.linalg.norm(t, axis=1, keepdims=True); b = np.cross(n, t); m = np.stack([t, b, n], 2); q = np.empty((len(n), 4))
    tr = m[:, 0, 0] + m[:, 1, 1] + m[:, 2, 2]
    cand = np.stack([1 + m[:, 0, 0] - m[:, 1, 1] - m[:, 2, 2], 1 - m[:, 0, 0] + m[:, 1, 1] - m[:, 2, 2], 1 - m[:, 0, 0] - m[:, 1, 1] + m[:, 2, 2], 1 + tr], 1); k = cand.argmax(1); s = 2 * np.sqrt(np.take_along_axis(cand, k[:, None], 1)[:, 0])
    A = np.stack([np.stack([s / 4, (m[:, 0, 1] + m[:, 1, 0]) / s, (m[:, 0, 2] + m[:, 2, 0]) / s, (m[:, 2, 1] - m[:, 1, 2]) / s], 1), np.stack([(m[:, 0, 1] + m[:, 1, 0]) / s, s / 4, (m[:, 1, 2] + m[:, 2, 1]) / s, (m[:, 0, 2] - m[:, 2, 0]) / s], 1),
                  np.stack([(m[:, 0, 2] + m[:, 2, 0]) / s, (m[:, 1, 2] + m[:, 2, 1]) / s, s / 4, (m[:, 1, 0] - m[:, 0, 1]) / s], 1), np.stack([(m[:, 2, 1] - m[:, 1, 2]) / s, (m[:, 0, 2] - m[:, 2, 0]) / s, (m[:, 1, 0] - m[:, 0, 1]) / s, s / 4], 1)], 1)
    q = A[np.arange(len(n)), k]; q *= np.where(q[:, 3:4] < 0, -1, 1); w = np.maximum(q[:, 3], 1 / 32767 * 1.5); q[:, 3] = w; return q / np.linalg.norm(q, axis=1, keepdims=True)
Q = np.round(q_of(N2.astype(float)) * 32767).astype(np.int16); lampn = L.astype(int)
groups = np.array([g for _, _, g in lamps]); order = np.zeros(len(lamps))
for g in range(6):  # place in its own row, front to back or left to right, 0 to 1
    i = np.where(groups == g)[0]
    if len(i): v = np.array([lamps[k][0][0] if g in (3, 4) else lamps[k][0][1] for k in i]); order[i] = (v.max() - v) / max(1e-6, np.ptp(v))
islamp = np.isin(mv, [PARTS.index("amber"), PARTS.index("red")]); col = np.zeros((len(P), 4), np.uint8); col[:, 3] = np.round(np.clip(ao, 0, 1) * 255)
col[islamp, 0] = np.round(order[lampn[islamp]] * 255); col[islamp, 1] = groups[lampn[islamp]] * 40; col[islamp, 3] = 255
runs = []; idx = []
for u in range(len(centers)):
    for m in range(len(PARTS)):
        f = F[(M == m) & (U[F[:, 0]] == u)]
        if len(f): runs.append((u, m, sum(map(len, idx)) * 3, len(f) * 3)); idx.append(f)
idx = np.concatenate(idx).astype(np.uint32); vb = np.zeros(len(P), dtype=[("p", "<f4", 3), ("q", "<i2", 4), ("c", "u1", 4)]); vb["p"], vb["q"], vb["c"] = P2, Q, col
# points that lie together are used together, which the chip likes
uniq, firsts = np.unique(idx.ravel(), return_index=True); seq = uniq[np.argsort(firsts)]; new = np.empty(len(P), np.uint32); new[seq] = np.arange(len(seq)); vb = vb[seq]; idx = new[idx]
with open(sys.argv[1], "wb") as f:
    f.write(struct.pack("<4s6I", b"HEM3", 1, len(vb), idx.size, len(centers), len(runs), len(lamps)))
    for c in centers: f.write(struct.pack("<3f", *c))
    for u, m, a, n in runs:
        v = vb["p"][idx.ravel()[a:a + n]]; f.write(struct.pack("<4I6f", u, m, a, n, *v.min(0), *v.max(0)))
    for k, (p, m, g) in enumerate(lamps): f.write(struct.pack("<3f2If", p[0], p[2], -p[1], int(m == "red"), g, order[k]))
    f.write(vb.tobytes()); f.write(idx.tobytes())
print("written", len(vb), "points", len(idx), "triangles", len(runs), "runs")
if len(sys.argv) > 2:
    sc = bpy.context.scene; sc.render.engine = "CYCLES"; sc.cycles.samples = 24; sc.cycles.use_denoising = False; sc.render.resolution_x, sc.render.resolution_y = 1100, 620
    w = bpy.data.worlds.new("w"); sc.world = w; w.use_nodes = True; b = next(x for x in w.node_tree.nodes if x.type == "BACKGROUND"); b.inputs[0].default_value = (.5, .55, .65, 1); b.inputs[1].default_value = .6
    bpy.ops.mesh.primitive_plane_add(size=200); l = bpy.data.objects.new("s", bpy.data.lights.new("s", "AREA")); l.data.energy = 3000; l.data.size = 6; l.location = (9, 6, 9); l.rotation_euler = (Vector((0, 0, 1)) - l.location).to_track_quat("-Z", "Y").to_euler(); sc.collection.objects.link(l)
    c = bpy.data.objects.new("c", bpy.data.cameras.new("c")); sc.collection.objects.link(c); sc.camera = c; c.data.lens = 32
    for k, (p, t) in enumerate((((10.5, 5.6, 2.3), (1.0, 0, 1.55)), ((3.6, 8.2, 2.0), (.6, 0, 1.7)), ((8.8, .9, 1.7), (3, 0, 1.6)))):
        c.location = p; c.rotation_euler = (Vector(t) - Vector(p)).to_track_quat("-Z", "Y").to_euler(); sc.render.filepath = sys.argv[2].replace(".png", f"{k}.png"); bpy.ops.render.render(write_still=True)
