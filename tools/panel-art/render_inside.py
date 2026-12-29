"""Renders the inside view's pictures and the PANELS menu, whose last row opens it.

Run by Blender on the inside scene (see README.md):
  blender -b --factory-startup --disable-autoexec Lumiere-inside.blend -P render_inside.py -- \
      <panel-layout.json> <output folder> [name prefixes...]

Each picture is <output>/<part>/<frame>.png with its place in crop.json. Finished ones are
skipped. It renders on the processor: ten to fifteen minutes on an M2 Pro.
"""
import json
import sys
from pathlib import Path

import bpy
import numpy as np
from bpy_extras.object_utils import world_to_camera_view

LAYOUT, OUT = (Path(p) for p in sys.argv[sys.argv.index("--") + 1:][:2])
WANTED = sys.argv[sys.argv.index("--") + 3:]
layout = json.loads(LAYOUT.read_text())
exec(bpy.data.texts["inside.py"].as_string())  # Codex's commands: view, fit, heat, highlight, part_menu.
scene, objects, materials = bpy.context.scene, bpy.data.objects, bpy.data.materials
W, H, MARGIN = 2640, 1344, 8
AREA = (0, 48, 1320, 554)  # Between the top bar and the level meters, which stay the front panel's.
scene.render.image_settings.file_format, scene.render.image_settings.color_mode = "PNG", "RGB"


def render(name, frame, rect, samples=48):
    """rect: x, y, width, height in the panel's logical pixels."""
    path = OUT / name / f"{frame:03d}.png"
    if path.exists() or (WANTED and not any(name.startswith(p) for p in WANTED)):
        return
    x, y, w, h = (v * 2 for v in rect)
    x0, y0, x1, y1 = max(0, x - MARGIN), max(0, y - MARGIN), min(W, x + w + MARGIN), min(H, y + h + MARGIN)
    r = scene.render
    r.use_border = r.use_crop_to_border = True
    r.border_min_x, r.border_max_x = (x0 + .1) / W, (x1 + .1) / W
    r.border_min_y, r.border_max_y = (H - y1 + .1) / H, (H - y0 + .1) / H
    scene.cycles.samples = samples
    part = path.with_suffix(".part.png")
    r.filepath = str(part)
    bpy.ops.render.render(write_still=True)
    part.rename(path)
    (path.parent / "crop.json").write_text(json.dumps({"rect": list(rect), "trim": [x - x0, y - y0, w, h]}))
    print("DONE", name, frame, flush=True)


# ---- The chassis: every tube at its idle glow, every part fitted --------------------------
view("LR")
render("inside", 0, AREA, 64)

# The front panel's TUBE OUT and XFRM OUT take these two out: neither, tube, transformer, both.
for frame, (tube, iron) in enumerate(((True, False), (False, True), (True, True)), 1):
    fit("outputTube", "empty" if tube else "12BH7")
    fit("outputIron", "empty" if iron else "A")
    render("inside_out", frame, (400, AREA[1], 600, AREA[3]))
fit("outputTube", "12BH7")
fit("outputIron", "A")

# A gain tube at half and at full heat. pack_inside.py keeps only the light it adds.
for channel in "12":
    for frame, amount in ((1, .5), (2, 1)):
        heat("gainTube" + channel, amount)
        render("inside_glow" + channel, frame, (48, AREA[1], 660, AREA[3]))
    heat("gainTube" + channel, 0)

# The line around a part under the mouse, and around the one whose card is open.
for name, entry in spec["positions"].items():
    if name == "unitPlate":
        continue
    x, y, w, h = entry["rect"]
    x0, y0 = max(0, x - 24), max(AREA[1], y - 24)
    x1, y1 = min(1320, x + w + 24), min(AREA[1] + AREA[3], y + h + 24)
    for frame, state in enumerate(("hover", "selected")):
        highlight(name, state)
        render("inside_line_" + name, frame, (x0, y0, x1 - x0, y1 - y0))
        if name.startswith("outputIron"):  # The transformer catches much of the line's light.
            fit("outputIron", "empty")
            render("inside_line_" + name, frame + 2, (x0, y0, x1 - x0, y1 - y0))
            fit("outputIron", "A")
    highlight(name)

view("MS")
for i, (x, y) in enumerate(spec["channelLabels"]["anchors"], 1):
    render(f"inside_ms{i}", 0, (int(x) - 9, int(y) - 10, 18, 20))
view("LR")

# The way back, in the top bar: off, then hovered.
rim = objects["Recess • components"]
hovered = materials["08 • Pressed steel"].copy()
hovered.node_tree.nodes["Principled BSDF"].inputs["Base Color"].default_value = (.34, .29, .22, 1)
for frame, material in ((0, materials["08 • Pressed steel"]), (2, hovered)):
    rim.data.materials[0] = material
    render("key_frontPanel", frame, (1110, 11, 90, 26))

# ---- A part's card: a plate without words, the model fitted, and the close key --------------
view("MENU")
LEFT, TOP = 510, 140
for frame, kind in enumerate(layout["inside"]["parts"]):
    part_menu(kind, 0)
    x, y = spec["menus"][kind]["cards"][0]["center"]
    render("plate_partModel", frame, (LEFT + x - 33, TOP + y - 50, 66, 100))
part_menu("ampTube", 0)
for frame, state in ((0, "off"), (2, "hover")):
    menu_key("menuClose", state)
    x, y = spec["menus"]["ampTube"]["keys"]["menuClose"]["center"]
    render("plate_partClose", frame, (LEFT + x - 11, TOP + y - 10, 22, 20))
for o in objects["MENU ampTube"].children:
    if o.name.startswith(("Seat", "Card", "Portrait")):
        for hidden in (o, *o.children_recursive):
            hidden.hide_render = True
for o in objects["PANEL partMenu"].children:
    if o.name == "Button • menuClose":
        for hidden in (o, *o.children_recursive):
            hidden.hide_render = True


def without_words(image_name):
    """The plugin writes them. A new image: the renderer keeps an old one's pixels."""
    old = bpy.data.images[image_name]
    blank = bpy.data.images.new("blank", 8, 8, alpha=True)
    blank.pixels.foreach_set(np.zeros(256, np.float32))
    for m in materials:
        if m.node_tree:
            for n in m.node_tree.nodes:
                if n.type == "TEX_IMAGE" and n.image == old:
                    n.image = blank


without_words("menu-ampTube.png")
render("plate_partCard", 0, (LEFT, TOP, *spec["menus"]["ampTube"]["size"]))

# ---- The PANELS menu, made taller for its INSIDE section -----------------------------------
view("FRONT")
menu = layout["fold_outs"]["panels_menu"]
x, y, w, h = (int(v) for v in menu["bounds"])
without_words("panelsMenu.png")
for o in objects["Popup • panels"].children:
    if o.name.startswith("panels • list"):
        for v in o.data.vertices:
            if v.co.y < 0:
                v.co.y -= h - 88
source, lamps = objects["Status • 0"], []
for row, name in enumerate(menu["lamps"]):
    if name:
        lamp = source.copy()
        lamp.data = source.data.copy()
        lamp.animation_data_clear()
        source.users_collection[0].objects.link(lamp)
        lamp.location.y = -(menu["row_top"] + menu["row_pitch"] * row + 13)
        lamps.append((lamp, name))
for o in (objects["Popup • panels"], *objects["Popup • panels"].children_recursive):
    o.animation_data_clear()
    o.hide_render = o.name in ("Status • 0", "Status • 1")
    o.hide_viewport = False
for lamp, _ in lamps:
    lamp.hide_render = False
bpy.context.view_layer.update()
render("plate_panelsMenu", 0, (x, y, w, h))
for lamp, name in lamps:
    lamp.data.materials[0] = materials["Indicator • on"]
    seen = world_to_camera_view(scene, scene.camera, lamp.matrix_world.translation)
    render(name, 0, (round(seen.x * 1320) - 8, round((1 - seen.y) * 672) - 8, 16, 16))
print("ALL DONE", flush=True)
