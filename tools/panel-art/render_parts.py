"""Renders the front panel's moving parts, each in its own place under the studio's light.

Run by Blender on Codex's studio scene (see README.md):
  blender -b --factory-startup --disable-autoexec Lumiere-default.blend -P render_parts.py -- \
      <panel-layout.json> <ink folder> <output folder> [name prefixes...]

Every part is an opaque crop of the whole scene, written as <output>/<part>/<frame>.png, so
the plugin can lay it over the panel picture without a seam. Finished crops are skipped.
"""
import json
import math
import sys
from pathlib import Path

import bpy
from bpy_extras.object_utils import world_to_camera_view
from mathutils import Vector

LAYOUT, INK, OUT = (Path(p) for p in sys.argv[sys.argv.index("--") + 1:][:3])
WANTED = sys.argv[sys.argv.index("--") + 4:]
layout = json.loads(LAYOUT.read_text())
ops = layout["scenes"]["default"]
scene = bpy.context.scene
objects = scene.objects
W, H, MARGIN, SAMPLES = 2640, 1344, 8, 128  # Crops get a margin the denoiser can use.
TOP_SPEC = {"pill": (46, 26, 13), "pill_wide": (58, 26, 13), "segment": (47, 26, 2), "link": (34, 26, 5),
            "power": (34, 34, 17), "dropdown": (90, 26, 5), "ctrl_link": (29, 21, 2)}
RENAMED = {"tubeDrive": "tubeMix", "xfrmDrive": "xfrmMix"}  # The scene's names for them.


# ---- The renderer --------------------------------------------------------------------
def use_gpu():
    prefs = bpy.context.preferences.addons["cycles"].preferences
    try:
        prefs.compute_device_type = "METAL"
    except TypeError:
        return
    prefs.refresh_devices()
    for d in prefs.devices:
        d.use = d.type == "METAL"
    if any(d.use for d in prefs.devices):
        scene.cycles.device = "GPU"


def render(name, frame, rect, scale=1):
    """rect: x, y, width, height in the panel's logical pixels."""
    path = OUT / name / f"{frame:03d}.png"
    if path.exists() or not wanted(name):
        return
    x, y, w, h = (v * 2 for v in rect)
    x0, y0, x1, y1 = max(0, x - MARGIN), max(0, y - MARGIN), min(W, x + w + MARGIN), min(H, y + h + MARGIN)
    r = scene.render
    r.resolution_percentage = 100 * scale
    r.use_border = r.use_crop_to_border = True
    r.border_min_x, r.border_max_x = (x0 + .1 / scale) / W, (x1 + .1 / scale) / W
    r.border_min_y, r.border_max_y = (H - y1 + .1 / scale) / H, (H - y0 + .1 / scale) / H
    part = path.with_suffix(".part.png")
    r.filepath = str(part)
    bpy.ops.render.render(write_still=True)
    part.rename(path)
    (path.parent / "crop.json").write_text(json.dumps(
        {"rect": list(rect), "scale": scale, "trim": [(x - x0) * scale, (y - y0) * scale, w * scale, h * scale]}))
    print("DONE", name, frame, flush=True)


# ---- Finding and changing things in the scene ------------------------------------------
def at(o, x, y):
    return abs(o.location.x - (x - 660)) < .6 and abs(o.location.y - (336 - y)) < .6


def turning(control):
    name = RENAMED.get(control, control) + "   /   "
    return next(o for o in objects if o.name.startswith(name) and "CONTROL" in o.name)


def set_dial(control, frame):
    turning(control).rotation_euler[2] = math.radians(135 - frame * 270 / 128)


def set_switch(control, frame):
    turning(control).rotation_euler[0] = math.radians(-(40 - 10 * frame))


def glowing(name, colour, strength, roughness):
    m = bpy.data.materials.new(name)
    p = m.node_tree.nodes["Principled BSDF"].inputs
    p["Base Color"].default_value = p["Emission Color"].default_value = (*colour, 1)
    p["Metallic"].default_value = .12
    p["Roughness"].default_value = roughness
    p["Emission Strength"].default_value = strength
    return m


COLOURS = {"unlit": (.026, .034, .03), "off": (.042, .026, .012), "green": (.016, .74, .055), "yellow": (1, .52, .04),
           "red": (1, .045, .008), "orange": (1, .235, .016), "on": (1, .355, .02)}
lamp_materials = {k: glowing("Lamp " + k, c, 0 if k in ("off", "unlit") else 2.5, .21) for k, c in COLOURS.items()}
segment_materials = {k: glowing("Bar " + k, COLOURS[k], 0 if k == "unlit" else .74, .33) for k in ("unlit", "green", "yellow", "red")}
steel = bpy.data.materials["08 • Pressed steel"]
brass = bpy.data.materials["07 • Burnished brass"]
hover = steel.copy()
hover.node_tree.nodes["Principled BSDF"].inputs["Base Color"].default_value = (.34, .29, .22, 1)

ink_nodes = [n for m in bpy.data.materials if m.node_tree for n in m.node_tree.nodes
             if n.type == "TEX_IMAGE" and n.image and n.image.name.startswith("ink-")]
assert ink_nodes


def set_ink(name):
    image = bpy.data.images.get("print " + name)
    if image is None:
        image = bpy.data.images.load(str(INK / f"ink-{name}.png"))
        image.name = "print " + name
    for n in ink_nodes:
        n.image = image


def set_lamp(control, tone, radius):
    lens = objects["Lens • " + control]
    lens.data.materials[0] = lamp_materials[tone]
    name = "Spill " + control
    for o in objects:
        if o.name.startswith("Glow • " + control):
            o.hide_render = True
    glow = objects.get(name)
    if glow is None:
        light = bpy.data.lights.new(name, "POINT")
        light.energy, light.shadow_soft_size = radius * radius * 12, radius * .9
        glow = bpy.data.objects.new(name, light)
        glow.location = (*lens.location[:2], 1 + radius * .9)
        scene.collection.objects.link(glow)
    glow.hide_render = tone in ("off", "unlit")
    glow.data.color = COLOURS[tone]


def set_key(x, y, material):
    rim = next(o for o in objects if o.name.startswith("Recess • ") and at(o, x, y))
    rim.data.materials[0] = material


def set_tubes(amount):
    """0 is the scene's idle glow. 1 is brighter than its working one, whose difference
    from idle is too small to see, so that the tubes visibly follow the compression."""
    def between(a, b):
        return a * (b / a) ** amount
    bpy.data.materials["Hot tungsten"].node_tree.nodes["Principled BSDF"].inputs["Emission Strength"].default_value = between(42, 3000)
    for o in objects:
        if o.type == "LIGHT" and "Tube | internal" in o.name:
            o.data.energy = between(280, 90000)
        elif o.name.startswith("Warm vacuum"):
            o.data.energy = between(64, 70000)


def set_segments(lit):
    zero = next(o["anchor"][0] for o in ops if o.get("control") == "led_bay" and o.get("text") == "0")
    spec = layout["led_segments"]
    for o in objects:
        if o.name.startswith("Phosphor"):
            db = -60 + (o.location.x + 660 - spec["x_start"]) / ((zero - spec["x_start"]) / 60)
            colour = "green" if db < spec["colours"]["green_below_db"] else "yellow" if db < spec["colours"]["yellow_below_db"] else "red"
            o.data.materials[0] = segment_materials[colour if lit else "unlit"]


def set_needle(index, visible, degrees=0.0):
    for o in objects:
        if o.name.startswith(f"VU {index} | Needle"):
            o.hide_render = not visible
        elif o.name.startswith(f"VU {index} | NEEDLE CONTROL"):
            o.rotation_euler[2] = math.radians(-degrees)


def set_meter_light(index, lit):
    for o in objects:
        if o.type == "LIGHT" and o.name.startswith(f"VU {index} | GLOW"):
            o.hide_render = not lit


def images(control):
    return [o for o in ops if o.get("control") == control and o["op"] in ("image", "lamp", "vu") and "shadow" not in o.get("resource", "")]


# ---- The parts ---------------------------------------------------------------------------
def around(x, y, half_w, half_h=None):
    half_h = half_h or half_w
    return (int(x - half_w), int(y - half_h), int(2 * half_w), int(2 * half_h))


def wanted(name):
    return not WANTED or any(name.startswith(p) for p in WANTED)


def wanted_group(group):
    """Whether any part whose name starts with the group's word is wanted."""
    return wanted(group) or any(p.startswith(group) for p in WANTED)


def dial(name, control, half, frames=range(129)):
    if not wanted(name):
        return
    x, y = images(control)[0]["centre"]
    start = turning(control).rotation_euler[2]
    for f in frames:
        set_dial(control, f)
        render(name, f, around(x, y, half))
    turning(control).rotation_euler[2] = start


use_gpu()
scene.render.use_persistent_data = True
scene.render.image_settings.file_format = "PNG"
scene.render.image_settings.color_mode = "RGB"
scene.cycles.samples = SAMPLES

LAMPS = [(f"meter{s}{c}", o["radius"]) for c in "12" for s in ("Gr", "In", "Out") for o in images(f"meter{s}{c}") if o["op"] == "lamp"]
LAMPS += [("stereoLink", o["radius"]) for o in images("stereoLink") if o["op"] == "lamp"]
KEYS = [(o["control"], o["resource"][7:].rsplit("_", 1)[0], *o["centre"]) for o in ops if o.get("resource", "").startswith("button_")]

# The panel picture: everything off, switches down, dials at the plugin's defaults, no needles.
set_ink("AUTO-off")
for control, radius in LAMPS:
    set_lamp(control, "off", radius)
for _, _, x, y in KEYS:
    set_key(x, y, steel)
for c in ("meterGr1", "meterGr2"):
    set_switch(c, 8)
for c in RENAMED:
    set_dial(c, 64)
for i in (1, 2):
    set_needle(i, False)
if wanted("base"):
    render("base", 0, (0, 0, 1320, 672))

# Half the width of each crop: as far as the turning pointer's shadow reaches.
SMALL, POINTER = 46, 62
for channel in ("", "2"):
    for c in ("input", "threshold", "fbff", "makeup"):
        dial(c + channel, c + channel, 45)
    dial("scFilter" + channel, "scFilter" + channel, 45, [0, 21, 43, 64, 85, 107, 128])
    for c in ("attack", "release"):
        dial(c + channel, c + channel, SMALL)
    dial("calibration" + channel, "calibration" + channel, 14)
dial("channelMode", "channelMode", POINTER, [0, 26, 51, 77, 102, 128])
for c in ("stereoLink", "dcThreshold", "releaseMod", "air", "compMix", "tubeDrive", "xfrmDrive"):
    dial(c, c, POINTER)

for c in [f"meter{s}{n}" for n in "12" for s in ("Gr", "In", "Out", "Off")] + ["xfrmOut", "outputTubeOut"]:
    if wanted(c):
        x, y = images(c)[0]["centre"]
        for f in range(9):
            set_switch(c, f)
            render(c, f, around(x, y, 13, 22) if c.startswith("meter") else around(x, y, 17, 29))
        set_switch(c, 8)

if wanted_group("tube"):
    for step, amount in enumerate((0, .55, .75, .89, 1)):  # Even steps to the eye.
        set_tubes(amount)
        for n in "12":
            render("tube" + n, step, around(*images("tube" + n)[0]["centre"], 34, 62))
    set_tubes(0)

if wanted_group("led"):
    for frame, tone in enumerate(("green", "orange", "red")):
        for n in "12":
            set_lamp("saturationLed" + n, tone, 4.25)
            render("led" + n, frame, around(*images("saturationLed" + n)[0]["centre"], 12))
            set_lamp("saturationLed" + n, "unlit", 4.25)

if wanted("bars"):
    set_segments(True)
    render("bars", 0, (152, 618, 1096, 44))
    set_segments(False)

if wanted_group("vu"):
    for i, n in ((1, "vu1"), (2, "vu2")):
        x, y = images(n)[0]["centre"]
        set_meter_light(i, False)
        render(n + "Dark", 0, around(x, y, 114, 102))
        set_meter_light(i, True)

# Everything that has a lit state, then the hover state of the keys.
set_ink("AUTO-on")
for control, radius in LAMPS:
    set_lamp(control, "on", radius)
for _, _, x, y in KEYS:
    set_key(x, y, brass)
if wanted_group("lit"):
    for c in ("meterGr1", "meterIn1", "meterOut1", "meterGr2", "meterIn2", "meterOut2"):
        y = images(c)[0]["centre"][1]
        render("lit_" + c, 0, (1213, y - 14, 36, 28))
    render("lit_channelName1", 0, (20, 139, 18, 20))
    render("lit_channelName2", 0, (20, 343, 18, 20))
    render("lit_stereoLink", 0, (190, 462, 104, 126))
dial("stereoLinkLit", "stereoLink", POINTER)


def key_name(index, control):
    return "key_" + (f"monitor{index}" if control == "monitor" else control)


def keys(frame, **skip):
    segment = 0
    for control, style, x, y in KEYS:
        w, h, _ = TOP_SPEC[style]
        name = key_name(segment, control)
        segment += control == "monitor"
        if control == "oversampling" or not wanted(name):
            continue
        render(name, frame, (math.floor(x - w / 2), math.floor(y - h / 2), math.ceil(w) + (w % 2), math.ceil(h) + (h % 2)))


keys(1)
dropdown = next(k for k in KEYS if k[0] == "oversampling")
box = around(dropdown[2], dropdown[3], 45, 13)
RATES = ("AUTO", "x1", "x2", "x4", "x8", "x16")
if wanted("key_oversampling"):
    for i, rate in enumerate(RATES):
        set_ink(rate + "-on")
        render("key_oversampling", 12 + i, box)
for _, _, x, y in KEYS:
    set_key(x, y, hover)
set_ink("AUTO-off")
keys(2)
if wanted("key_oversampling"):
    for i, rate in enumerate(RATES):
        set_ink(rate + "-off")
        render("key_oversampling", 18 + i, box)
for _, _, x, y in KEYS:
    set_key(x, y, steel)
set_ink("AUTO-off")
keys(0)
if wanted("key_oversampling"):
    for i, rate in enumerate(RATES):
        set_ink(rate + "-off")
        render("key_oversampling", 6 + i, box)
for control, radius in LAMPS:
    set_lamp(control, "off", radius)

# The needle, twice as fine: seen through the cover, and alone for its outline.
if wanted_group("needle"):
    x, y = images("vu1")[0]["centre"]
    area = (int(x) - 8, int(y) - 92, 16, 116)
    set_needle(1, True)
    render("needleSeen", 0, area, 2)
    blade = next(o for o in objects if o.name.startswith("VU 1 | Needle | tapered"))
    blade_z = (blade.matrix_world @ Vector(blade.bound_box[0])).z
    pivots = []
    for i in (1, 2):
        pivot = next(o for o in objects if o.name.startswith(f"VU {i} | NEEDLE CONTROL")).matrix_world.translation
        seen = world_to_camera_view(scene, scene.camera, Vector((pivot.x, pivot.y, blade_z)))
        pivots.append([seen.x * 1320, (1 - seen.y) * 672])
    (OUT / "needleSeen" / "pivot.json").write_text(json.dumps(pivots))
    hidden = []
    for o in objects:
        if o.type == "MESH" and not o.name.startswith("VU 1 | Needle"):
            hidden.append(o)
            if "Cover |" in o.name or "Dial |" in o.name:
                o.visible_camera = False
            else:
                o.is_holdout = True
    scene.render.film_transparent = True
    scene.render.image_settings.color_mode = "RGBA"
    render("needleShape", 0, area, 2)
    scene.render.film_transparent = False
    scene.render.image_settings.color_mode = "RGB"
    for o in hidden:
        o.visible_camera, o.is_holdout = True, False
    set_needle(1, False)

# The pop-up plates: blank black nickel on the panel, in the places they open.
if wanted_group("plate"):
    blank = bpy.data.materials["03 • Black nickel"].copy()
    mix = next(n for n in blank.node_tree.nodes if n.type == "MIX_SHADER")
    for l in list(mix.inputs[0].links):
        blank.node_tree.links.remove(l)
    mix.inputs[0].default_value = 0
    keep = {"01   /   Studio", "02   /   Rack & silk screen"}
    for c in scene.collection.children:
        c.hide_render = c.name not in keep
    plates = bpy.data.collections.new("Pop-ups")
    scene.collection.children.link(plates)

    def block(x, y, z, w, h, d, radius, bevel, material):
        points = []
        for k in range(4):
            for j in range(12):
                a = (k + j / 11) * math.pi / 2
                points.append(((1 if k in (0, 3) else -1) * (w / 2 - radius) + radius * math.cos(a),
                               (1 if k < 2 else -1) * (h / 2 - radius) + radius * math.sin(a)))
        n = len(points)
        mesh = bpy.data.meshes.new("Plate")
        mesh.from_pydata([(i, j, t) for t in (-d / 2, d / 2) for i, j in points], [],
                         [tuple(reversed(range(n))), tuple(range(n, 2 * n))] + [(i, (i + 1) % n, (i + 1) % n + n, i + n) for i in range(n)])
        mesh.materials.append(material)
        o = bpy.data.objects.new("Plate", mesh)
        o.location = (x, y, z)
        plates.objects.link(o)
        m = o.modifiers.new("Edge", "BEVEL")
        m.width, m.segments, m.harden_normals = bevel, 4, True
        return o

    def plate(rect):
        x, y, w, h = rect
        cx, cy = x + w / 2 - 660, 336 - (y + h / 2)
        return [block(cx, cy, 2, w - .2, h - .2, 3, 6, .62, steel), block(cx, cy, 3.7, w - 2.5, h - 2.5, 3.8, 5, 1.1, blank)]

    menu = layout["menu"]["bounds_logical"]
    menu = (round(menu[0]), round(menu[1]), round(menu[2]), round(menu[3]))
    made = plate(menu)
    render("plate_menu", 0, menu)
    for o in made:
        o.hide_render = True
    popover = tuple(layout["popover"]["bounds_logical"])
    plate(popover)
    render("plate_popover", 0, popover)
    root = objects["compMix"]
    for o in [root] + list(root.children_recursive):
        if o.name not in plates.objects:
            plates.objects.link(o)
    kx, ky = layout["popover"]["knob_centre"]
    root.location = (kx - 660, 336 - ky, 6)
    for f in range(129):
        set_dial("compMix", f)
        render("plate_knob", f, around(kx, ky, 52))
print("ALL DONE", flush=True)
