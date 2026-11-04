# Lumiere knob — v02 brief

**From:** owner review of Knob v01 (Blender study 01), 2026-10-25
**For:** the next Blender pass of the main knob
**Scope:** art asset only. Do not modify plugin code, DSP, host parameters,
CMake files or installed plugins.

## Keep (v01 got these right)

- **The approved direction** (`approved-concept.png`): a hybrid of the large
  round UnFairchild controls and the D.W. Fearn VT7 knobs.
  - A broad flared circular skirt, a narrower projecting ribbed grip and a
    softly rounded flat cap.
  - Satin charcoal-black grain with a warm ivory indicator.
  - No pointer or chickenhead profile, and no silver cap.
- **Scene organization:**
  - The `01 | KNOB` controller rotating on local Z, with separate child parts.
  - `02 | PRESENTATION` and `03 | STUDIO`, units in millimetres, procedural
    materials, and the concept packed in.
- **The overall feel of the renders:** a heavy, real object on the brown panel,
  with soft studio light and a believable contact shadow.

## Change (in priority order)

The knob will appear at about **60–90 px** in the plugin. Every change below is
about reading at that size and matching the concept more closely.

### 1. One continuous indicator (highest priority)

- **v01:** two separate short inlays with a gap. The front view reads like a
  "!", and the three-quarter view shows only a tiny tick on the cap rim.
- **v02:** one **continuous** warm-ivory line, as in the concept. It runs from
  the skirt's outer rim up across the skirt, up the barrel and onto the cap's
  edge, with no break.
  - Make it slightly wider than v01, about **1.5–2 mm**, so it reads at 60 px.
  - Keep it flush (inlaid), not raised.
- **Acceptance:** at a 64 px front render, the position is unambiguous at the
  minimum, centre and maximum frames.

### 2. Skirt: a crisp flared cone, not a dome

- **v01:** the skirt is domed and pillowy, almost mushroom-like.
- **v02:** a broad, fairly **flat flared cone**, as in the concept.
  - A shallow straight slope from the barrel out to the rim.
  - A small **vertical lip**, about 1–1.5 mm, at the outer edge, with a fine
    chamfer or bevel that catches a highlight line.
  - Keep the nominal 42 mm diameter.

### 3. Deeper, crisper grip ribs

- **v01:** shallow, fine ribs. From the front they read as a ring of dots.
- **v02:** **fewer, deeper ribs**, as in the concept: about 36–48 flutes, around
  0.6–0.8 mm deep, with crisp edges that catch the light as the knob turns.
- **The concept's toothed ring** where the barrel meets the cap should read
  clearly in the front view.

### 4. Proportions closer to the concept

- **The grip projects more:** raise the barrel so the overall height is about
  **17–19 mm** (v01: about 14 mm).
- **The cap is a little smaller relative to the skirt:** about **55–60% of the
  skirt diameter**, roughly 23–25 mm (v01: about 29 mm, about 69%).
- Keep the cap's soft edge radius and flat top.

### 5. Material: warm charcoal, defined edges

- **v01:** near-pure black and low contrast. At small sizes it reads as a hole
  in the panel.
- **v02:**
  - A slightly lighter, **warm charcoal** base, around sRGB #2A2724 to #33302C.
  - Satin roughness, about 0.45–0.55, keeping the fine grain.
  - A **subtle edge highlight** on the skirt lip, rib edges and cap rim (small
    bevels plus the key light), so the form reads against the brown panel.
- The ivory indicator is a warm off-white, around #EDE3CF, not pure white.

## Lighting rule for the plugin

The knob turns but the room does not. Keep all lights **fixed relative to the
panel**: do not parent lights or the camera to the knob controller. Ribs moving
under a fixed light is what makes a rendered knob look real. A highlight that
rotates with the knob looks fake.

## Deliverables

1. **The updated `.blend`** (v02), keeping the v01 scene structure.
2. **Front and three-quarter preview renders,** as in v01, rendered after the
   final save.
3. **A small-size readability sheet:** the front view at **64, 80 and 96 px** at
   the minimum, centre and maximum positions, on the brown panel.
4. **A test animation strip** (for plugin integration; render only, no code):
   - **Travel:** 270°, from −135° (frame 0, minimum) to +135° (last frame,
     maximum); the centre frame is straight up.
   - **Frames:** 128.
   - **Size:** a square knob-only frame at **2×**, e.g. 192 × 192 px per frame
     for a 96 px knob, front orthographic camera.
   - **Content:** knob only on a **transparent background**: hide
     `02 | PRESENTATION`. Render the contact or drop shadow as a **separate pass
     or strip**. The **tick scale and labels are not in the strip:** the plugin
     draws them.
   - **Format:** sRGB PNG, either one vertical strip or numbered frames, plus a
     short note of the exact frame size, count and angle per frame.
5. **`verify_knob.py`, updated** for the v02 scene (one indicator part, new
   dimensions, fixed lights), plus a fresh `SHA256SUMS.txt`.

## Notes

- The dimensions here are design targets, not measurements of the reference
  hardware. Adjust by eye against the concept.
- If any target fights the concept, the **concept wins**. Flag the conflict in
  the handoff.
