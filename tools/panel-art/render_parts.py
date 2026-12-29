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
import numpy as np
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
            "power": (34, 34, 17), "dropdown": (90, 26, 5), "ctrl_link": (29, 21, 2), "bay": (22, 22, 2)}
VISUALIZER_TOP, EQ_TOP, STACK = 672, 836, 1056  # The fold-out panels below the unit, both shown.
RENAMED = {"tubeDrive": "tubeMix", "xfrmDrive": "xfrmMix"}  # The scene's names for them.


# ---- The renderer --------------------------------------------------------------------
def use_height(height):
    """Frames the picture this tall: what was there already stays exactly where it was."""
    global H
    H = 2 * height
    scene.render.resolution_y = H
    scene.camera.data.sensor_fit = "HORIZONTAL"
    scene.camera.data.shift_y = -(height - 672) / 2640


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


def moved_controls():
    """The scene has DC Threshold as a knob in the shared strip. We have one trim per channel
    above CAL instead (owner, 2026-12-29), and the strip's other knobs spread over its room."""
    for o in [objects["dcThreshold"], *objects["dcThreshold"].children_recursive]:
        bpy.data.objects.remove(o)
    for channel in ("", "2"):
        source, copies = objects["calibration" + channel], {}
        for o in [source, *source.children_recursive]:
            copies[o] = o.copy()
            copies[o].name = o.name.replace("calibration" + channel, "dcThreshold" + channel, 1)
            for c in o.users_collection:
                c.objects.link(copies[o])
        for o, made in copies.items():
            if o.parent in copies:
                made.parent, made.matrix_parent_inverse = copies[o.parent], o.matrix_parent_inverse.copy()
    for control in ("dcThreshold", "dcThreshold2", "releaseMod", "air", "compMix", "tubeDrive", "xfrmDrive"):
        x, y = images(control)[0]["centre"]
        objects[RENAMED.get(control, control)].location[:2] = x - 660, 336 - y
    # The meter strip's + key is ours too (owner, 2026-12-29): CTRL LINK's, but square.
    for part in ("Recess", "Key"):
        o = objects[part + " • controlLink"].copy()
        o.name, o.data = part + " • meterBay", o.data.copy()
        for v in o.data.vertices:
            v.co.x -= math.copysign(3.5, v.co.x)
        x, y = images("meterBay")[0]["centre"]
        o.location[:2] = x - 660, 336 - y
        objects[part + " • controlLink"].users_collection[0].objects.link(o)
    bpy.context.view_layer.update()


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
           "red": (1, .045, .008), "on": (1, .355, .02),
           "saturation green": (.016, .74, .055), "saturation orange": (1, .23, 0), "saturation red": (1, .012, .002)}
# Bright lamps wash out in the studio's exposure: at 2.5 these three came out mint, peach and pink.
STRENGTHS = {"off": 0, "unlit": 0, "saturation green": .4, "saturation orange": .5, "saturation red": .5}
lamp_materials = {k: glowing("Lamp " + k, c, STRENGTHS.get(k, 2.5), .21) for k, c in COLOURS.items()}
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


def tall_meters():
    """The meter strip as its + key opens it: taller, with bigger segments, two rows of gain
    reduction and room for the numbers, which the plugin writes."""
    spec, before = layout["tall_meters"], {}
    extra, segments = spec["extra"], spec["segments"]

    def own(o):
        before[o] = (o.data, o.location.copy())
        o.data = o.data.copy()
        return o.data

    for name in ("Seam bed", "Rack ear", "Rack ear.001", "Meter tray", "Smoked meter bed"):
        for v in own(objects[name]).vertices:
            v.co.y -= extra if v.co.y < 0 else 0
    # Its words are a stencil of their own, moved up to fit the panel's.
    bed = bpy.data.materials["03 • Black nickel"].copy()
    bed.node_tree.nodes["Vector Math.002"].inputs[1].default_value[1] = .5 + extra / 672
    objects["Smoked meter bed"].data.materials[0] = bed

    def words(name):
        next(n for n in bed.node_tree.nodes if n.type == "TEX_IMAGE").image = bpy.data.images.load(str(INK / f"ink-tall-{name}.png"))

    old = [o for o in objects if o.name.startswith("Phosphor")]
    first, rows = old[0], spec["level_rows"] + spec["reduction_rows"]
    added = [first.copy() for _ in range(segments["count"] * len(rows) - len(old))]
    for o in added:
        first.users_collection[0].objects.link(o)
    w, h = (size / 2 - f for size, f in zip(segments["size"], first.dimensions.xy / 2))
    amber = glowing("Bar reduction", (1, .27, .015), .74, .33)
    lit = {}
    for i, o in enumerate(old + added):
        row, column = divmod(i, segments["count"])
        for v in own(o).vertices:
            v.co.x += math.copysign(w, v.co.x)
            v.co.y += math.copysign(h, v.co.y)
        o.data.materials[0] = segment_materials["unlit"]
        x = segments["x_start"] + segments["pitch"] * (column + .5)
        o.location[:2] = x - 660, 336 - rows[row]
        db = spec["level_from_db"] * (1 - (column + .5) / segments["count"])
        colours = layout["led_segments"]["colours"]
        lit[o] = amber if row >= len(spec["level_rows"]) else segment_materials[
            "green" if db < colours["green_below_db"] else "yellow" if db < colours["yellow_below_db"] else "red"]
    use_height(672 + extra)
    words("lr")
    render("tallMeters", 0, spec["bounds"])
    words("ms")
    render("lit_tallMidSide", 0, spec["mid_side_bounds"])
    words("lr")
    for o, material in lit.items():
        o.data.materials[0] = material
    top, bottom = rows[0] - 7, rows[-1] + 7
    render("tallBars", 0, (segments["x_start"] - 8, top, segments["pitch"] * segments["count"] + 16, bottom - top + (bottom - top) % 2))
    for o in added:
        before.pop(o)
        bpy.data.objects.remove(o)
    for o, (data, place) in before.items():
        o.data, o.location = data, place
    use_height(672)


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


def show(root, visible):
    """A fold-out panel or a pop-up's plate, with everything on it."""
    for o in [objects[root], *objects[root].children_recursive]:
        o.driver_remove("hide_render")
        o.hide_render = not visible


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


moved_controls()
use_gpu()
scene.render.use_persistent_data = True
scene.render.image_settings.file_format = "PNG"
scene.render.image_settings.color_mode = "RGB"
scene.cycles.samples = SAMPLES

LAMPS = [(f"meter{s}{c}", o["radius"]) for c in "12" for s in ("Gr", "In", "Out") for o in images(f"meter{s}{c}") if o["op"] == "lamp"]
LAMPS += [("stereoLink", o["radius"]) for o in images("stereoLink") if o["op"] == "lamp"]
KEYS = [(o["control"], o["resource"][7:].rsplit("_", 1)[0], *o["centre"]) for o in ops if o.get("resource", "").startswith("button_")]

# The panel picture: everything off, switches down, dials at the plugin's defaults, no needles.
# (Threshold still stands at -18 dB and both drives at 50 % in it; the plugin draws each dial over it anyway.)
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
for root in ("Popup • panels", "Popup • eq", "PANEL visualizer", "PANEL sidechainEq"):
    show(root, False)
use_height(672)
if wanted("base"):
    render("base", 0, (0, 0, 1320, 672))

# Half the width of each crop: as far as the turning pointer's shadow reaches.
SMALL, POINTER = 46, 62
for channel in ("", "2"):
    for c in ("input", "threshold", "fbff", "makeup"):
        dial(c + channel, c + channel, 45)
    dial("scFilter" + channel, "scFilter" + channel, 45, [round(128 * i / 7) for i in range(8)])
    for c in ("attack", "release"):
        dial(c + channel, c + channel, SMALL)
    for c in ("calibration", "dcThreshold"):
        dial(c + channel, c + channel, 14)
dial("channelMode", "channelMode", POINTER, [0, 26, 51, 77, 102, 128])
for c in ("stereoLink", "releaseMod", "air", "compMix", "tubeDrive", "xfrmDrive"):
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
    for frame, tone in enumerate(("saturation green", "saturation orange", "saturation red")):
        for n in "12":
            set_lamp("saturationLed" + n, tone, 4.25)
            render("led" + n, frame, around(*images("saturationLed" + n)[0]["centre"], 12))
            set_lamp("saturationLed" + n, "unlit", 4.25)

if wanted("bars"):
    set_segments(True)
    render("bars", 0, (152, 618, 1096, 44))
    set_segments(False)

if wanted_group("tall") or wanted("lit_tallMidSide"):
    tall_meters()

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
    render("lit_stereoLink", 0, (232, 477, 20, 12))  # Only the lamp: the print is the same.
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

# The fold-out panels, both shown, and the PANELS key and menu. Their words are Codex's own
# stencils, one image per panel, recolored here key by key.
FOLDS = {"PANEL visualizer": ("visualizer", "visualizer.png", VISUALIZER_TOP), "PANEL sidechainEq": ("sidechainEqDefault", "eq-default.png", EQ_TOP),
         "Panels • print origin": ("front", "front-key.png", 0)}
IVORY, AMBER, DIM = (232, 220, 192), (229, 166, 82), (122, 109, 89)


class Stencil:
    """A panel's lettering image. Only its colour changes; its outline is in the alpha."""

    def __init__(self, image, root=None):
        self.image, self.root, self.saves, self.changed, (self.w, self.h) = image, root, 0, True, image.size
        self.pixels = np.empty(self.w * self.h * 4, np.float32)
        image.pixels.foreach_get(self.pixels)
        self.view = self.pixels.reshape(self.h, self.w, 4)[::-1]

    def area(self, x, y, w, h):
        self.changed = True
        return self.view[max(0, round(4 * (y - h / 2))):round(4 * (y + h / 2)), max(0, round(4 * (x - w / 2))):round(4 * (x + w / 2))]

    def store(self):
        """Prints it on its panel. Always from a new image: the renderer keeps an old one's pixels."""
        if not self.changed:
            return
        self.changed = False
        self.saves += 1
        path = OUT / f"{self.image.name}-{self.saves}.ink.png"
        copy = bpy.data.images.new("ink", self.w, self.h, alpha=True)
        copy.colorspace_settings.name = self.image.colorspace_settings.name
        copy.alpha_mode = self.image.alpha_mode
        copy.pixels.foreach_set(self.pixels)
        copy.file_format = "PNG"
        copy.save(filepath=str(path))
        bpy.data.images.remove(copy)
        fresh = bpy.data.images.load(str(path))
        fresh.colorspace_settings.name, fresh.alpha_mode = self.image.colorspace_settings.name, self.image.alpha_mode
        fresh.pack()
        path.unlink()
        for m in bpy.data.materials:
            if m.node_tree and m.name.endswith("| " + self.root):
                for n in m.node_tree.nodes:
                    if n.type == "TEX_IMAGE":
                        n.image = fresh


if wanted_group("fold") or wanted_group("eq") or wanted_group("key_") or wanted_group("lit_eq") or wanted_group("dim_") or wanted_group("plate_"):
    specs = json.loads(bpy.data.texts["panels.json"].as_string())
    stencils = {root: Stencil(bpy.data.images[FOLDS[root][1]], root) for root in FOLDS}

    def box_of(root, name):
        x, y = specs[FOLDS[root][0]]["controls"][name]["center"]
        w, h = specs[FOLDS[root][0]]["controls"][name]["size"]
        return x, y, w, h

    def paint(root, name, colour):
        stencils[root].area(*box_of(root, name))[..., :3] = [c / 255 for c in colour]

    def fold_key(root, name, colour, material):
        paint(root, name, colour)
        objects["Recess • " + name].data.materials[0] = material

    def key_rect(root, name):
        x, y, w, h = box_of(root, name)
        top = FOLDS[root][2]
        return (math.floor(x - w / 2), math.floor(y - h / 2) + top, math.ceil(w) + (math.ceil(w) % 2), math.ceil(h) + (math.ceil(h) % 2))

    def lens(band, on):
        o = objects["Lens • " + band]
        o.data.materials[0] = bpy.data.materials[o["onMaterial"] if on else "Indicator • off"]

    VIS, EQ, TOP = FOLDS
    BANDS = ["eqBandHp", *(f"eqBand{i}" for i in range(1, 7)), "eqBandLp"]
    SHAPES, KNOBS = ["eqShapeLow", "eqShapePeak", "eqShapeHigh"], ["eqFreq", "eqGain", "eqQ"]
    PLAIN = [(VIS, f"visualizerChannel{i}") for i in range(3)] + [(EQ, n) for n in ("eqChannel1", "eqLink", "eqChannel2", *SHAPES)] + [(TOP, "panels")]
    label_right = {t["owner"]: t["anchor"] for t in specs["sidechainEqDefault"]["text"] if t.get("owner") in KNOBS}

    def caption(knob, colour):
        x, y = label_right[knob]
        stencils[EQ].area(x - 20, y, 44, 22)[..., :3] = [c / 255 for c in colour]

    def store():
        for s in stencils.values():
            s.store()

    for root in (VIS, EQ):
        show(root, True)
    show("Popup • eq", False)
    objects[EQ].location.y = 336 - EQ_TOP
    use_height(STACK)
    # At rest: nothing lit, every lamp off, the knobs straight up.
    for root, name in PLAIN + [(EQ, n) for n in BANDS] + [(EQ, "eqMode")]:
        fold_key(root, name, IVORY, steel)
    for band in BANDS:
        lens(band, False)
    for k in KNOBS:
        set_dial(k, 64)
    store()
    render("fold_visualizer", 0, (0, VISUALIZER_TOP, 1320, EQ_TOP - VISUALIZER_TOP))
    render("fold_sidechainEq", 0, (0, EQ_TOP, 1320, STACK - EQ_TOP))
    for k in KNOBS:
        x, y = specs["sidechainEqDefault"]["controls"][k]["center"]
        if wanted(k):
            for f in range(129):
                set_dial(k, f)
                render(k, f, around(x, y + EQ_TOP, 28))
            set_dial(k, 64)

    # Keys: off, lit, hovered, and for the EQ's own also inactive. A band's key has a lamp
    # beside its name: off, lit and hovered with it dark, then with it on, then inactive.
    STATES = [(IVORY, steel), (AMBER, brass), (IVORY, hover), (DIM, steel)]
    for state, (colour, material) in enumerate(STATES):
        for root, name in PLAIN + [(EQ, n) for n in BANDS]:
            fold_key(root, name, colour, material)
        store()
        for root, name in PLAIN:
            if state < 3 or name in SHAPES:
                render("key_" + name, state, key_rect(root, name))
        for on in (False, True):
            for band in BANDS:
                lens(band, on)
            if state < 3 or not on:
                for band in BANDS:
                    render("key_" + band, 6 if state == 3 else state + 3 * on, key_rect(EQ, band))
    for root, name in PLAIN + [(EQ, n) for n in BANDS]:
        fold_key(root, name, IVORY, steel)
    for band in BANDS:
        lens(band, False)

    # Inactive knobs: dim captions and pointers, resting straight up.
    inlays = {o: o.material_slots[0] for k in KNOBS for o in objects[k].children_recursive if "inlay" in o.name}
    for slot in inlays.values():
        slot.link, slot.material = "OBJECT", bpy.data.materials["Muted index"]
    for k in KNOBS:
        caption(k, DIM)
    store()
    for k in KNOBS:
        x, y = specs["sidechainEqDefault"]["controls"][k]["center"]
        render(k + "Off", 0, around(x, y + EQ_TOP, 28))
        cx, cy = label_right[k]
        render("dim_" + k, 0, (int(cx) - 34, int(cy) - 11 + EQ_TOP, 36, 22))
        caption(k, IVORY)
    for slot in inlays.values():
        slot.link = "DATA"

    # The filter dropdown's captions, one stencil each from Codex's own state images.
    eq = stencils[EQ]
    x, y, w, h = box_of(EQ, "eqMode")
    at_rest = eq.area(x, y, w, h).copy()
    presets = [Stencil(bpy.data.images[f"preset-{i}.png"]).area(x, y, w, h).copy() for i in range(7)]
    for i, _ in enumerate(specs["eqLogic"]["modes"]):
        eq.area(x, y, w, h)[:] = presets[i] if i < 7 else at_rest
        for state, (colour, material) in enumerate(STATES[:3]):
            fold_key(EQ, "eqMode", colour, material)
            store()
            render("key_eqMode", 8 + 8 * state + i, key_rect(EQ, "eqMode"))
    eq.area(x, y, w, h)[:] = at_rest
    fold_key(EQ, "eqMode", IVORY, steel)
    store()

    # The filter menu's plate, blank: the plugin writes the rows, which light and change.
    # The PANELS menu comes from render_inside.py.
    words = Stencil(bpy.data.images["eqMenu.png"], "Popup • eq")
    words.area(0, 0, 2 * words.w, 2 * words.h)[:] = 0
    words.store()
    show("Popup • eq", True)
    menu = layout["fold_outs"]["sidechainEq"]["menu"]["bounds"]
    render("plate_eqMenu", 0, (int(menu[0]), int(menu[1]) + EQ_TOP, int(menu[2]), int(menu[3])))
    show("Popup • eq", False)
    for root in (VIS, EQ):
        show(root, False)
    use_height(672)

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
    for tag in layout["value_tag"]["on"].values():
        made = plate(tuple(tag["bounds"]))
        render(tag["plate"], 0, tuple(tag["bounds"]))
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
