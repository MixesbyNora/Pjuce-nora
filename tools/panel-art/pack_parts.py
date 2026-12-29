"""Packs render_parts.py's crops for the plugin: one .frames file per part, and panel-parts.json.

  blender -b --factory-startup --python-exit-code 1 -P pack_parts.py -- <render folder> <assets/ui/panel/parts>

A .frames file is "LPF1", a count, then (frame number, offset, size) per frame, all
little-endian 32-bit, then the frames as ordinary JPEG or PNG files. Parts that aren't in the
render folder stay as they are, so it may hold only what changed.
"""
import json
import struct
import sys
from pathlib import Path

import bpy
import numpy as np

RAW, OUT = (Path(p) for p in sys.argv[sys.argv.index("--") + 1:][:2])
OUT.mkdir(parents=True, exist_ok=True)
TEMP = RAW / "encoded"


def load(path):
    image = bpy.data.images.load(str(path), check_existing=False)
    image.colorspace_settings.name = "Non-Color"
    w, h = image.size
    data = np.empty(w * h * 4, np.float32)
    image.pixels.foreach_get(data)
    bpy.data.images.remove(image)
    return data.reshape(h, w, 4)[::-1]


def encode(pixels, jpeg):
    h, w = pixels.shape[:2]
    image = bpy.data.images.new("part", w, h, alpha=not jpeg)
    image.colorspace_settings.name = "Non-Color"
    image.pixels.foreach_set(np.ascontiguousarray(pixels[::-1], np.float32).ravel())
    image.file_format = "JPEG" if jpeg else "PNG"
    image.save(filepath=str(TEMP), quality=93 if jpeg else 100)
    bpy.data.images.remove(image)
    return TEMP.read_bytes()


def below_window(name):
    """The tube crops end at their window's frame, short of the attack knob's pointer below."""
    return 6 if name.startswith("tube1") or name.startswith("tube2") else 0


def crop(folder, frame):
    info = json.loads((folder / "crop.json").read_text())
    x, y, w, h = info["trim"]
    h -= 2 * below_window(folder.name)
    return load(folder / f"{frame:03d}.png")[y:y + h, x:x + w]


def reach(folder, frames):
    """How far from its centre, in logical pixels, a dial's turning changes the picture."""
    picks = [crop(folder, f)[..., :3] for f in frames[::max(1, len(frames) // 9)]]
    change = np.max([np.abs(p - picks[0]).max(2) for p in picks[1:]], axis=0)
    h, w = change.shape
    yy, xx = np.mgrid[:h, :w]
    r = np.hypot(xx - (w - 1) / 2, yy - (h - 1) / 2) / 2
    return next((float(q) for q in np.arange(w / 4 - 1, 5, -.5) if np.mean(change[(r >= q) & (r < q + .5)] > 5 / 255) > .01), 0)


LEDS, KEYS = ("led1", "led2"), "key_"
MANIFEST = OUT.parent / "panel-parts.json"
parts = json.loads(MANIFEST.read_text())["parts"] if MANIFEST.exists() else {}
for folder in sorted(p for p in RAW.iterdir() if (p / "crop.json").exists() and not p.name.startswith("needle")):
    name, info = folder.name, json.loads((folder / "crop.json").read_text())
    frames = sorted(int(p.stem) for p in folder.glob("[0-9][0-9][0-9].png"))
    half = info["rect"][2] / 2
    x, y, w, h = info["rect"]
    part = {"file": name + ".frames", "rect": [x, y, w, h - below_window(name)]}
    is_dial = len(frames) > 24 or name.startswith(("scFilter", "channelMode", "eqFreq", "eqGain", "eqQ"))
    if is_dial:
        # The pop-up's plate has no knob in it, so there the shadow fades out before the words.
        part["circle"], part["feather"] = half, 10 if name == "plate_knob" else 4 if half in (46, 62) else 3 if half == 28 else 2
        if len(frames) > 1:
            print(f"{name}: {len(frames)} frames, turning reaches {reach(folder, frames)} of {half - part['feather']}")
    elif name in LEDS:
        part["circle"], part["feather"] = 12, 5
    elif name.startswith("plate_"):
        part["corner"] = 6
    elif not name.startswith((KEYS, "base", "bars", "fold_", "tall")):
        part["feather"] = 5 if name.startswith(("tube", "vu")) else 1 if name.startswith(("lit_channel", "lit_tall")) else 3
    jpeg = is_dial or name.startswith(("tube", "vu"))
    blobs = [encode(crop(folder, f), jpeg) for f in frames]
    offset, table = 8 + 12 * len(frames), b""
    for f, blob in zip(frames, blobs):
        table += struct.pack("<iii", f, offset, len(blob))
        offset += len(blob)
    (OUT / part["file"]).write_bytes(b"LPF1" + struct.pack("<i", len(frames)) + table + b"".join(blobs))
    parts[name] = part

# The needle: its outline from the picture of it alone, its colour as seen through the cover.
if (RAW / "needleSeen").exists():
    seen, shape = crop(RAW / "needleSeen", 0), crop(RAW / "needleShape", 0)
    info = json.loads((RAW / "needleSeen" / "crop.json").read_text())
    needle = np.zeros_like(shape)
    needle[..., 3] = shape[..., 3]
    colour = None
    for y in range(len(shape)):
        solid = shape[y, :, 3] > .95
        if solid.sum() >= 2:
            colour = np.median(seen[y][solid][:, :3], axis=0)
        needle[y, :, :3] = colour if colour is not None else 0
    first = next(y for y in range(len(shape)) if needle[y, :, :3].any())
    needle[:first, :, :3] = needle[first, 0, :3]
    blob = encode(needle, False)
    (OUT / "needle.frames").write_bytes(b"LPF1" + struct.pack("<iiii", 1, 0, 20, len(blob)) + blob)
    parts["needle"] = {"file": "needle.frames", "rect": info["rect"], "pixels_per_unit": 4,
                       "pivots": json.loads((RAW / "needleSeen" / "pivot.json").read_text())}
TEMP.unlink(missing_ok=True)
MANIFEST.write_text(json.dumps({"canvas": [1320, 672], "pixels_per_unit": 2, "parts": parts}, indent=1) + "\n")
print("PACKED", len(parts), "parts,", round(sum(p.stat().st_size for p in OUT.iterdir()) / 1e6, 1), "MB")
