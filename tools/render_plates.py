"""Art bake (Blender 5.x), after python tools/panel_paint.py:

    blender -b -P tools/render_plates.py -- --page "FOG GRN|...|MORE|keys" [--draft]
    python tools/render_all.py                            every page, one at a time

Writes tools/chassis/plate_<page>.png (checked in; the normal MPC build never runs Blender) and chassis/pointer.json:
where a knob's cap sits relative to its place on the panel. All geometry is original. Same route as Voxbotz, Velvetz and
Phazes (handbook references/synth-panel.md). Positions come from panel_geom.py in screen pixels; the camera is
orthographic, tilted G.TILT degrees, so the skin needs no anchors.
"""
import json
import math
import sys
from pathlib import Path

import bmesh
import bpy
from mathutils import Vector

TOOLS = Path(__file__).resolve().parent
sys.path.insert(0, str(TOOLS))
import panel_geom as G  # noqa: E402

ARGS = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
DRAFT = "--draft" in ARGS
PAGE = ARGS[ARGS.index("--page") + 1]
OUT = TOOLS / "chassis"
T = math.radians(G.TILT)
ST, CT = math.sin(T), math.cos(T)
Z = G.PANEL_Z

bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
scene.render.engine = "CYCLES"
scene.cycles.samples = 40 if DRAFT else 280
scene.cycles.use_denoising = True
prefs = bpy.context.preferences.addons["cycles"].preferences
for backend in ("OPTIX", "CUDA", "HIP", "METAL"):
    try:
        prefs.compute_device_type = backend
        prefs.refresh_devices()
        if any(dev.type == backend for dev in prefs.devices):
            for dev in prefs.devices:
                dev.use = dev.type == backend
            scene.cycles.device = "GPU"
            break
    except (TypeError, RuntimeError):
        continue
scene.render.resolution_x, scene.render.resolution_y = G.W, G.H
scene.render.resolution_percentage = 100
scene.render.image_settings.color_mode = "RGB"
scene.world = bpy.data.worlds.new("Dim studio")
scene.world.use_nodes = True
scene.world.node_tree.nodes["Background"].inputs[0].default_value = (0.55, 0.62, 0.66, 1)
scene.world.node_tree.nodes["Background"].inputs[1].default_value = 0.62
scene.view_settings.view_transform = "Standard"
scene.view_settings.look = "None"
scene.view_settings.exposure = 0.14


def wx(px):
    return (px - G.W / 2.0) / G.PPU


def wy(py, z):
    return ((G.H / 2.0 - py) / G.PPU - z * ST) / CT


def srgb(c):
    return tuple(((v / 255.0) / 12.92) if v / 255.0 <= 0.04045 else (((v / 255.0) + 0.055) / 1.055) ** 2.4 for v in c)


def material(name, color, metal=0.0, rough=0.4, coat=0.0, spec=None):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    p = m.node_tree.nodes["Principled BSDF"]
    p.inputs["Base Color"].default_value = (*color, 1)
    p.inputs["Metallic"].default_value = metal
    p.inputs["Roughness"].default_value = rough
    if coat:
        p.inputs["Coat Weight"].default_value = coat
        p.inputs["Coat Roughness"].default_value = 0.10
    if spec is not None:
        p.inputs["Specular IOR Level"].default_value = spec
    return m


def grain(m, scale, strength):
    nt = m.node_tree
    noise = nt.nodes.new("ShaderNodeTexNoise")
    noise.inputs["Scale"].default_value = scale
    bump = nt.nodes.new("ShaderNodeBump")
    bump.inputs["Strength"].default_value = strength
    bump.inputs["Distance"].default_value = 0.01
    nt.links.new(noise.outputs["Fac"], bump.inputs["Height"])
    nt.links.new(bump.outputs["Normal"], nt.nodes["Principled BSDF"].inputs["Normal"])
    return m


PANEL = srgb((34, 24, 36) if PAGE == "BENT" else (214, 174, 166))
LIT = PAGE == "keys"
PNAME = "FOG GRN" if LIT else PAGE
PANEL = srgb((199, 205, 204))
body_green = material("Pine enamel", srgb((34, 76, 60)), 0.0, 0.30, 0.5)
captop = material("Birch cap", srgb((226, 228, 220)), 0.0, 0.52, 0.0, 0.3)
collar = material("Collar", (0.80, 0.84, 0.84), 1.0, 0.22)
rim = material("Pine frame", srgb((24, 52, 43)), 0.0, 0.26, 0.6)
slot = material("Slot", srgb((128, 140, 138)), 0.0, 0.8)
inset = material("Frosted inset", srgb((226, 230, 227)), 0.0, 0.40, 0.0, 0.2)
floor = material("Window floor", srgb((70, 92, 96)), 0.0, 0.6)
steel = material("Screw", (0.62, 0.64, 0.64), 1.0, 0.34)
base = material("Chassis", srgb((120, 130, 130)), 0.3, 0.5)
keycap = material("Key", srgb((226, 229, 224)), 0.0, 0.34, 0.3)
keylit = material("Key lit", srgb((250, 196, 62)), 0.0, 0.34, 0.3)
keylit.node_tree.nodes["Principled BSDF"].inputs["Emission Color"].default_value = (*srgb((250, 184, 48)), 1)
keylit.node_tree.nodes["Principled BSDF"].inputs["Emission Strength"].default_value = 0.32


def projected(m, picture, x0, y0, w, h, z, top_only=None, emit=0.0):
    """Project a screen-pixel picture straight down onto a top face at height z. picture covers screen x0, y0, w, h."""
    nt = m.node_tree
    bsdf = nt.nodes["Principled BSDF"]
    geo = nt.nodes.new("ShaderNodeNewGeometry")
    mp = nt.nodes.new("ShaderNodeMapping")
    mp.inputs["Scale"].default_value = (G.PPU / w, G.PPU * CT / h, 1)
    mp.inputs["Location"].default_value = ((G.W / 2.0 - x0) / w, 1.0 - (G.H / 2.0 - y0) / h + z * ST * G.PPU / h, 0)
    tex = nt.nodes.new("ShaderNodeTexImage")
    tex.image = bpy.data.images.load(str(OUT / picture))
    tex.extension = "EXTEND"
    tex.interpolation = "Cubic"
    nt.links.new(geo.outputs["Position"], mp.inputs["Vector"])
    nt.links.new(mp.outputs["Vector"], tex.inputs["Vector"])
    out = tex.outputs["Color"]
    if top_only is not None:                       # the walls stay the plain colour
        sep = nt.nodes.new("ShaderNodeSeparateXYZ")
        top = nt.nodes.new("ShaderNodeMapRange")
        top.inputs["From Min"].default_value, top.inputs["From Max"].default_value = 0.55, 0.90
        mix = nt.nodes.new("ShaderNodeMix")
        mix.data_type = "RGBA"
        mix.inputs["A"].default_value = (*top_only, 1)
        nt.links.new(geo.outputs["Normal"], sep.inputs["Vector"])
        nt.links.new(sep.outputs["Z"], top.inputs["Value"])
        nt.links.new(top.outputs["Result"], mix.inputs["Factor"])
        nt.links.new(out, mix.inputs["B"])
        out = mix.outputs["Result"]
    nt.links.new(out, bsdf.inputs["Base Color"])
    if emit:
        nt.links.new(out, bsdf.inputs["Emission Color"])
        bsdf.inputs["Emission Strength"].default_value = emit
    return m


def finish(o, name, mat, bevel=0.0, segments=4):
    o.name = name
    o.data.materials.append(mat)
    if bevel:
        mod = o.modifiers.new("Rolled edge", "BEVEL")
        mod.width, mod.segments = bevel, segments
        normal = o.modifiers.new("Machined normals", "WEIGHTED_NORMAL")
        normal.keep_sharp = True
    return o


def box(name, loc, dims, mat, bevel=0.03, segments=4):
    bpy.ops.mesh.primitive_cube_add(size=1, location=loc)
    o = bpy.context.object
    o.dimensions = dims
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    return finish(o, name, mat, bevel, segments)


def slab(name, x0, y0, x1, y1, z1, h, mat, bevel=0.03, segments=4):
    """A box whose TOP face covers the screen rectangle x0 y0 x1 y1 when its top is at height z1."""
    ya, yb = wy(y0, z1), wy(y1, z1)
    return box(name, (wx((x0 + x1) / 2.0), (ya + yb) / 2.0, z1 - h / 2.0), ((x1 - x0) / G.PPU, ya - yb, h), mat, bevel, segments)


def lathe(name, x, y, z0, profile, mat, flutes=0, depth=0.0, seg=240):
    """A turned part from (z, r, flute weight) rings; flutes > 0 cuts that many grooves where the weight is 1."""
    bm = bmesh.new()
    loops = []
    for zf, rf, kw in profile:
        loop = []
        for i in range(seg):
            a = i * math.tau / seg
            g = (0.5 - 0.5 * math.cos(flutes * a)) ** 1.6 if flutes else 0.0
            r = rf * (1.0 - depth * kw * g)
            loop.append(bm.verts.new((r * math.cos(a), r * math.sin(a), zf)))
        loops.append(loop)
    for la, lb in zip(loops, loops[1:]):
        for i in range(seg):
            j = (i + 1) % seg
            bm.faces.new((la[i], la[j], lb[j], lb[i]))
    bm.faces.new(loops[-1])
    bm.faces.new(list(reversed(loops[0])))
    me = bpy.data.meshes.new(name)
    bm.to_mesh(me)
    bm.free()
    for f in me.polygons:
        f.use_smooth = len(f.vertices) == 4
    o = bpy.data.objects.new(name, me)
    o.location = (x, y, z0)
    scene.collection.objects.link(o)
    me.materials.append(mat)
    return o


R, KH = G.KNOB


def value_inset(q):
    """A read-out: pale frosted glass set a hair into the panel."""
    x0, y0, x1, y1 = q
    slab("Well", x0 - 2, y0 - 2, x1 + 2, y1 + 2, Z + 0.006, 0.02, slot, 0.008, 2)
    slab("Inset", x0, y0, x1, y1, Z + 0.012, 0.02, inset, 0.008, 2)


def window(q):
    """The forest window: a deep pine frame with rounded edges; the picture itself is laid in by make_skin.py."""
    x0, y0, x1, y1 = q
    slab("Window floor", x0 - 2, y0 - 2, x1 + 2, y1 + 2, Z + 0.006, 0.02, floor, 0)
    w = 10
    for a in ((x0 - w, y0 - w, x1 + w, y0), (x0 - w, y1, x1 + w, y1 + w), (x0 - w, y0 - w, x0, y1 + w), (x1, y0 - w, x1 + w, y1 + w)):
        slab("Frame", *a, Z + 0.10, 0.12, rim, 0.04, 6)


def knob(px, py):
    x, y = wx(px), wy(py, Z)
    h = KH
    lathe("Knob skirt", x, y, Z, [(0, 0.98 * R, 0), (0.05 * h, R, 0), (0.14 * h, R, 0), (0.22 * h, 0.90 * R, 0), (0.28 * h, 0.84 * R, 0)], body_green)
    lathe("Knob grip", x, y, Z, [(0.24 * h, 0.85 * R, 0), (0.30 * h, 0.85 * R, 1), (0.84 * h, 0.80 * R, 1), (0.90 * h, 0.79 * R, 0)],
          body_green, flutes=30, depth=0.05, seg=360)
    lathe("Knob collar", x, y, Z, [(0.89 * h, 0.79 * R, 0), (0.96 * h, 0.78 * R, 0), (1.0 * h, 0.73 * R, 0)], collar)
    lathe("Knob cap", x, y, Z, [(0.99 * h, 0.735 * R, 0), (1.02 * h, 0.70 * R, 0), (1.03 * h, 0.45 * R, 0), (1.035 * h, 0.02 * R, 0)], captop)


def screw(px, py, r=0.075):
    x, y = wx(px), wy(py, Z)
    lathe("Screw", x, y, Z, [(0, r, 0), (0.02, r, 0), (0.035, 0.8 * r, 0), (0.04, 0.5 * r, 0), (0.04, 0.01, 0)], steel, seg=48)
    box("Screw slot", (x, y, Z + 0.04), (1.5 * r, 0.22 * r, 0.02), slot, 0)


def area(name, loc, power, color, size, height, aim=(0, 0, 0.3)):
    bpy.ops.object.light_add(type="AREA", location=loc)
    o = bpy.context.object
    o.name = name
    o.rotation_euler = (Vector(aim) - o.location).to_track_quat("-Z", "Y").to_euler()
    o.data.energy, o.data.color = power, color
    o.data.shape = "RECTANGLE"
    o.data.size, o.data.size_y = size, height


# ---- the instrument -------------------------------------------------------------------------------------------------
slab("Chassis", -120, -120, G.W + 120, G.H + 160, 0.05, 0.4, base, 0)
panel_m = grain(projected(material("Panel", PANEL, 0.0, 0.46, 0.0, 0.3), "print_%s.png" % PNAME.lower().replace(" ", ""), 0, 0, G.W, G.H, Z, top_only=PANEL),
                420.0, 0.05)
slab("Panel", 6, 5, G.W - 6, G.H - 1, Z, 0.16, panel_m, 0.05, 5)
for i, cell in G.cells(PNAME):
    p = G.parts(PNAME, cell)
    if not G.is_toggle(i):
        knob(*p["knob"])
    value_inset(p["window"])
if PNAME in G.FOG_PAGES:
    window(G.GLASS)
    for q in G.KEYS.values():
        x0, y0, x1, y1 = q
        slab("Key well", x0 - 2, y0 - 2, x1 + 2, y1 + 2, Z + 0.006, 0.02, slot, 0.02, 3)
        slab("Key", x0 + 2, y0 + 2, x1 - 2, y1 - 2, Z + (0.07 if LIT else 0.11), 0.14, keylit if LIT else keycap, 0.06, 7)
if PNAME in G.MODE_PAGES:
    window(G.SIDE_GLASS)
screw(20, 17, 0.055)
screw(G.W - 20, 17, 0.055)

area("Morning window", (-9, 7, 11), 820, (0.92, 0.96, 1.0), 9, 6)
area("Front fill", (2, -12, 9), 330, (1.0, 0.98, 0.95), 14, 4)
area("Low sun", (11, -1, 5), 210, (1.0, 0.86, 0.62), 3, 6)

bpy.ops.object.camera_add(location=(0, -ST * 40, CT * 40), rotation=(T, 0, 0))
cam = bpy.context.object
cam.data.type = "ORTHO"
cam.data.ortho_scale = G.W / G.PPU
cam.data.clip_end = 500
scene.camera = cam

(OUT / "pointer.json").write_text(json.dumps(dict(dy=round(-KH * 1.03 * ST * G.PPU, 2), rx=round(R * G.CAP * G.PPU, 2),
                                                  ry=round(R * G.CAP * CT * G.PPU, 2)), indent=1) + "\n")
scene.render.filepath = str(OUT / (("draft_%s.png" if DRAFT else "plate_%s.png") % PAGE.lower().replace(" ", "")))
bpy.ops.render.render(write_still=True)
