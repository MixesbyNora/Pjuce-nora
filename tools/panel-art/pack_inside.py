"""Packs render_inside.py's pictures beside the front panel's, and adds them to panel-parts.json.

  blender -b --factory-startup --python-exit-code 1 -P pack_inside.py -- <render folder> <assets/ui/panel/parts>

The tubes' light and the lines around the parts are kept as see-through layers holding only
what they change on the resting chassis, so they lie over one another without an edge.
"""
import json
import struct
import sys
from pathlib import Path

import bpy
import numpy as np

RAW, OUT = (Path(p) for p in sys.argv[sys.argv.index("--") + 1:][:2])
TEMP = RAW / "encoded"
MANIFEST = OUT.parent / "panel-parts.json"
LAYOUT = json.loads((OUT.parent / "panel-layout.json").read_text())
manifest = json.loads(MANIFEST.read_text())


def load(name, frame):
    """The picture, and its margin-free place in it."""
    image = bpy.data.images.load(str(RAW / name / f"{frame:03d}.png"), check_existing=False)
    image.colorspace_settings.name = "Non-Color"
    w, h = image.size
    data = np.empty(w * h * 4, np.float32)
    image.pixels.foreach_get(data)
    bpy.data.images.remove(image)
    x, y, tw, th = json.loads((RAW / name / "crop.json").read_text())["trim"]
    return data.reshape(h, w, 4)[::-1][y:y + th, x:x + tw]


def encode(pixels):
    h, w = pixels.shape[:2]
    image = bpy.data.images.new("part", w, h, alpha=True)
    image.colorspace_settings.name = "Non-Color"
    image.alpha_mode = "CHANNEL_PACKED"
    image.pixels.foreach_set(np.ascontiguousarray(pixels[::-1], np.float32).ravel())
    image.file_format = "PNG"
    image.save(filepath=str(TEMP), quality=100)
    bpy.data.images.remove(image)
    return TEMP.read_bytes()


def write(name, rect, frames, **edge):
    offset, table, blobs = 8 + 12 * len(frames), b"", [encode(p) for p in frames.values()]
    for number, blob in zip(frames, blobs):
        table += struct.pack("<iii", number, offset, len(blob))
        offset += len(blob)
    (OUT / f"{name}.frames").write_bytes(b"LPF1" + struct.pack("<i", len(frames)) + table + b"".join(blobs))
    manifest["parts"][name] = {"file": f"{name}.frames", "rect": [int(v) for v in rect], **edge}
    print(name, manifest["parts"][name]["rect"], round(offset / 1e3), "kB")


def rect_of(name):
    return json.loads((RAW / name / "crop.json").read_text())["rect"]


def frames_of(name):
    return sorted(int(p.stem) for p in (RAW / name).glob("[0-9][0-9][0-9].png"))


def smooth(values, low, high):
    t = np.clip((values - low) / (high - low), 0, 1)
    return t * t * (3 - 2 * t)


def blurred(values, size=15):
    for axis in (0, 1):
        padding = [(size // 2 + 1, size // 2) if a == axis else (0, 0) for a in range(values.ndim)]
        sums = np.pad(values, padding, "edge").cumsum(axis=axis)
        n = sums.shape[axis]
        values = (np.take(sums, range(size, n), axis) - np.take(sums, range(n - size), axis)) / size
    return values


def layer(under, wanted, reach):
    """The faintest see-through picture that turns one into the other. `reach` is how much of
    the change to take where. Two renders differ by their noise everywhere, which averages out
    nearby; the light doesn't."""
    change = (wanted - under).astype(np.float64)
    real = np.abs(blurred(change)).max(axis=2) * 255 > 6
    change *= (reach * smooth(blurred(real.astype(np.float64), 21), 0, .5))[..., None]
    up, down = change / np.maximum(1 - under, 1e-3), -change / np.maximum(under, 1e-3)
    alpha = np.clip(np.maximum(up, down).max(axis=2, keepdims=True), 0, 1)
    alpha = np.where(alpha < 1.5 / 255, 0, np.ceil(alpha * 255 - 1e-3) / 255)
    colour = np.where(alpha > 0, under + change / np.maximum(alpha, 1e-6), 0)
    return np.concatenate([np.clip(colour, 0, 1), alpha], axis=2)


def distance(rect, position):
    """From the middle of a tube, or from outside the edge of anything larger, in logical pixels."""
    y, x = np.mgrid[0:2 * rect[3], 0:2 * rect[2]] / 2 + .25
    x, y = x + rect[0], y + rect[1]
    px, py, w, h = LAYOUT["inside"]["positions"][position]["rect"]
    if "Tube" in position:
        return np.hypot(x - px - w / 2, y - py - 52)
    return np.hypot(np.maximum(np.abs(x - px - w / 2) - w / 2, 0), np.maximum(np.abs(y - py - h / 2) - h / 2, 0))


def over(under, top):
    return under * (1 - top[..., 3:]) + top[..., :3] * top[..., 3:]


chassis, (cx, cy, _, _) = load("inside", 0), rect_of("inside")


without_iron, (ox, oy, ow, oh) = chassis.copy(), rect_of("inside_out")
without_iron[2 * (oy - cy):2 * (oy - cy + oh), 2 * (ox - cx):2 * (ox - cx + ow)] = load("inside_out", 2)


def chassis_at(rect, picture=chassis):
    x, y, w, h = (2 * v for v in rect)
    return picture[y - 2 * cy:y - 2 * cy + h, x - 2 * cx:x - 2 * cx + w, :3]


def trimmed(rect, layers):
    """Cuts away what stays empty, in whole logical pixels."""
    solid = np.max([p[..., 3] for p in layers], axis=0) > 3 / 255
    rows, columns = (np.flatnonzero(solid.any(axis=a)) for a in (1, 0))
    x0, x1, y0, y1 = columns[0] // 2, columns[-1] // 2 + 1, rows[0] // 2, rows[-1] // 2 + 1
    return (rect[0] + x0, rect[1] + y0, x1 - x0, y1 - y0), [p[2 * y0:2 * y1, 2 * x0:2 * x1] for p in layers]


write("inside", rect_of("inside"), {0: chassis})
write("inside_out", rect_of("inside_out"), {f: load("inside_out", f) for f in frames_of("inside_out")}, feather=10)
border = max(np.abs(load("inside_out", f)[..., :3] - chassis_at(rect_of("inside_out")))[:, i].mean() * 255
             for f in frames_of("inside_out") for i in (0, -1))
print("inside_out differs by", round(float(border), 2), "of 255 at its sides")

for channel in "12":  # Each step lies over the one before.
    name = "inside_glow" + channel
    rect, steps = rect_of(name), []
    under, reach = chassis_at(rect), 1 - smooth(distance(rect, "gainTube" + channel), 95, 140)
    for f in frames_of(name):
        steps.append(layer(under, load(name, f)[..., :3], reach))
        under = over(under, steps[-1])
    rect, steps = trimmed(rect, steps)
    write(name, rect, dict(enumerate(steps, 1)))

for name in sorted(p.name for p in RAW.glob("inside_line_*")):
    rect = rect_of(name)
    away = distance(rect, name.removeprefix("inside_line_"))
    if "Tube" in name:  # Nothing on the tube itself: its socket may be empty.
        reach = smooth(away, 41, 44) * (1 - smooth(away, 56, 86))
    else:
        reach = 1 - smooth(away, 6, 24)
    # Frames 2 and 3 go over the chassis without the output transformer.
    rect, states = trimmed(rect, [layer(chassis_at(rect, without_iron if f > 1 else chassis), load(name, f)[..., :3], reach) for f in frames_of(name)])
    write(name, rect, dict(enumerate(states)))

for name in ("inside_ms1", "inside_ms2"):
    write(name, rect_of(name), {0: load(name, 0)}, feather=1)
write("key_frontPanel", rect_of("key_frontPanel"), {f: load("key_frontPanel", f) for f in frames_of("key_frontPanel")})
write("plate_partClose", rect_of("plate_partClose"), {f: load("plate_partClose", f) for f in frames_of("plate_partClose")}, corner=4)
write("plate_partModel", rect_of("plate_partModel"), {f: load("plate_partModel", f) for f in frames_of("plate_partModel")}, corner=3)
write("plate_panelsMenu", rect_of("plate_panelsMenu"), {0: load("plate_panelsMenu", 0)}, corner=6)
for name in ("lit_panelsVisualizer", "lit_panelsSidechainEq", "lit_panelsInside"):
    write(name, rect_of(name), {0: load(name, 0)}, feather=3)

# The card floats over the chassis: its shadow is part of the picture.
plate, (x, y, w, h) = load("plate_partCard", 0), rect_of("plate_partCard")
left, top, right, bottom = LAYOUT["inside"]["card"]["margins"]
yy, xx = np.mgrid[0:2 * (h + top + bottom), 0:2 * (w + left + right)] + .5


def box(dx, dy, radius):
    """How far inside the rounded plate each pixel is, moved by dx, dy; in picture pixels."""
    ax = np.abs(xx - 2 * left - w - dx) - (w - radius)
    ay = np.abs(yy - 2 * top - h - dy) - (h - radius)
    return radius - np.hypot(np.maximum(ax, 0), np.maximum(ay, 0)) - np.minimum(np.maximum(ax, ay), 0)


shadow = np.clip(box(6, 14, 10), 0, 1)
taps = np.exp(-.5 * (np.arange(-40, 41) / 15) ** 2)
for axis in (0, 1):
    shadow = np.apply_along_axis(lambda line: np.convolve(line, taps / taps.sum(), "same"), axis, shadow)
card = np.zeros((*shadow.shape, 4))
card[..., :3], card[..., 3] = np.array((13, 6, 2)) / 255, shadow * 173 / 255
shown = np.clip(box(0, 0, 10) + .5, 0, 1)[..., None]
full = np.zeros_like(card)
full[2 * top:2 * (top + h), 2 * left:2 * (left + w)] = plate
alpha = shown + card[..., 3:] * (1 - shown)
card[..., :3] = (full[..., :3] * shown + card[..., :3] * card[..., 3:] * (1 - shown)) / np.maximum(alpha, 1e-6)
card[..., 3:] = alpha
write("plate_partCard", (x - left, y - top, w + left + right, h + top + bottom), {0: card})

TEMP.unlink(missing_ok=True)
MANIFEST.write_text(json.dumps(manifest, indent=1) + "\n")
print("PACKED", round(sum(p.stat().st_size for p in OUT.iterdir()) / 1e6, 1), "MB in all")
