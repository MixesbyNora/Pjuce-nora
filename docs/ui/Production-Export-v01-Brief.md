# Lumiere UI — production export brief v01

**From:** owner request, 2026-11-03
**For:** plugin-ready exports of the three approved controls
**Scope:** export only. Do not change the look of any control. Do not modify
plugin code, DSP, host parameters, CMake files or installed plugins, and do not
write into the plugin repository. Claude will integrate the delivered files.

## The approved art (frozen)

| Control | Source scene | Folder |
|---|---|---|
| Main knob | `Lumiere-Knob-v03.blend` | `lumiere-knob-v3` |
| Secondary knob | `Lumiere-Secondary-Knob-v03.blend` | `lumiere-secondary-knob-v3` |
| Recessed switch | `Lumiere-Recessed-Switch-v03.blend` | `lumiere-recessed-switch-v3` |

Work from copies, and leave the source scenes byte-identical. Geometry, materials,
lights and world stay as approved. The only scene changes allowed are the ones
the switch export needs: camera framing and how the panel renders (section 3).

If an export cannot be made without changing the look, stop and flag it in the
handoff. More controls will follow, so write the export as one reusable,
per-control configuration, not three one-off scripts.

## Why this is not just the existing strips

- **The plugin UI will be GPU-drawn.** The current strips are 24768 px tall, past
  the 16384 px texture limit common on GPUs. Frames must go in a **grid atlas**.
- **The switch has no transparent export yet.** Its review renders are opaque
  panel patches.
- **Non-Retina displays need a 1× set.** Scaling 2× art down live looks softer
  than a prepared 1× frame.

## 1. Rules for every asset

- **Format:** 8-bit RGBA PNG, sRGB, straight (unassociated) alpha.
- **Colour:** the same view transform and colour pipeline as the approved knob
  renders. The three controls must match side by side.
- **Densities:** a **2×** set and a **1×** set. The 1× set is a direct render or
  a high-quality area-filtered reduction, with no sharpening halos at the edges.
- **Atlas layout:** cells packed left to right, then top to bottom, with no
  gutters. Frame `i` sits at column `i % columns`, row `floor(i / columns)`.
  Unused cells are fully transparent.
- **Registration:** the pivot is the exact centre of every cell, at (96.0, 96.0)
  in a 192 px cell, measured from the pixel edge. Nothing fixed may wobble from
  frame to frame.
- **Clean edges:** every cell has a fully transparent outer border, on both the
  control and shadow layers. Nothing clips.
- **Layering:** a shadow layer is pure black with its strength in alpha. The
  plugin draws the shadow first, then the control, then its own scales and
  labels. Do not bake a panel, scale, label or background into any runtime file.
- **File names:** every runtime file name is unique and flat, because the plugin
  build turns each name into an identifier. Use lowercase with underscores. No
  files in `runtime/` other than the listed ones.
- **Size:** run lossless PNG optimization. Report each file's size and the total.
  Aim for about **12 MB** in total across `runtime/`, and flag it if that isn't
  reachable losslessly. Do not use lossy compression or palette reduction.

## 2. Knobs

Same art, frame count and travel as approved. Only the packaging changes.

| | Main knob | Secondary knob |
|---|---|---|
| Frames | 129 | 129 |
| Angle | −135 + i × 270 / 128, clockwise-positive | same |
| Upright frame | 64 | 64 |
| Cell, 2× / 1× | 192 / 96 px | 192 / 96 px |
| Atlas grid | 13 columns × 10 rows | 13 columns × 10 rows |
| Atlas size, 2× / 1× | 2496 × 1920 / 1248 × 960 px | same |
| Shadow | one cell, used for every frame | a matching atlas |

Keep each knob's existing cell framing, so the main knob stays about 161 px and
the secondary about 116 px across at 2×. That ratio is approved. Do not change it
to match real-world millimetres.

Files:
- `knob_main_2x.png`, `knob_main_1x.png`
- `knob_main_shadow_2x.png`, `knob_main_shadow_1x.png` (a single cell each)
- `knob_secondary_2x.png`, `knob_secondary_1x.png`
- `knob_secondary_shadow_2x.png`, `knob_secondary_shadow_1x.png`

## 3. Switch

**Pose set:** 9 frames, so the plugin can animate a short throw.
- **Frame 0 is UP** (+40°), **frame 8 is DOWN** (−40°), in equal 10° steps.
- This is a new export convention. It replaces the scene's "frame 1 = DOWN" for
  these files only. State it in the manifest.

**Scale:** logical size is fixed in pixels, not millimetres.
- **Cell:** 128 px at 2×, 64 px at 1×.
- **Opening height:** **88 px at 2×,** 44 px at 1×, centred in the cell. That is
  an orthographic scale of about 17.2 design-mm across the cell.
- **Atlas grid:** 3 × 3, so 384 × 384 px at 2× and 192 × 192 px at 1×.
- If the lever's full reach or its shadow clips at this scale, flag it. Do not
  silently change the scale.

**Control layer:** a front orthographic render, in the approved look.
- **Fully transparent wherever the panel surface would show.** Everything inside
  the lip stays opaque: the cup, the washer, the hardware and the panel's shadow
  falling into the cup.
- **The lever stays fully visible where it overhangs the lip,** at its real
  silhouette, over transparent pixels.
- **The lip keeps a clean antialiased outer edge,** with no brown fringe and no
  panel colour blended into it.
- Use the render method that best achieves this, such as a holdout or shadow
  catcher on the panel. Do not cut the shape out by colour keying.

**Shadow layer:** a matching atlas holding only what falls on the panel outside
the lip, from the lever and any lip contact shadow.
- It comes from the fixed studio, so it changes with the pose. Do not rotate or
  slide one shadow image.
- Say in the handoff how it was made.

Files:
- `switch_recessed_2x.png`, `switch_recessed_1x.png`
- `switch_recessed_shadow_2x.png`, `switch_recessed_shadow_1x.png`

## 4. Manifest

`runtime-manifest.json`, one entry per control, per density:
- file names, cell size, columns, rows and frame count;
- frame order and the angle or pose of each frame;
- the pivot, in cell pixels;
- shadow mode: `single` or `per_frame`;
- the control's visible bounds in cell pixels, across all frames, and a suggested
  hit area: a circle for knobs, a rectangle for the switch;
- the exact Blender version, source scene file names and their SHA-256 hashes.

## 5. Acceptance

**Assembled sheet (the main proof).** Make `assembled-panel-check.png`, built
**only from the files in `runtime/`,** composited in the plugin's order: shadow,
then control. Show both densities at native size on a flat panel, without any
retouching:
- the main knob at frames 0, 64 and 128;
- the secondary knob at frames 0, 64 and 128;
- the switch at frames 0, 4 and 8;
- all three controls side by side in one row.

Also make the same row on a **magenta background,** at 2× and enlarged 4×, with
nearest-neighbour scaling. Any fringe, halo, leftover panel colour or clipped
shadow shows up there.

**Shadow direction.** The main knob's shadow is a centred footprint, the secondary
knob's falls toward the lower right, and the switch's comes from the studio. Look
at them side by side. If they read as different light sources, flag it and propose
a fix, but do not change the approved shadows without approval.

**Automated checks,** with results in `export-verification.json`:
- image dimensions match the manifest, and every cell has a transparent border;
- the atlases match the approved v03 frames at 2×: the knob pixels are identical
  to the approved strip cells, apart from lossless re-encoding;
- at least 16 sampled knob frames measure the ivory index at the expected angle;
- the knob base and the switch's fixed hardware stay still across frames, within
  half a pixel at 2×;
- the switch control layer is transparent over the panel area, and its colour
  outside the lever matches no leftover panel;
- all shadow pixels are pure black with alpha.

Numerical checks do not establish visual acceptance. Report anything that only
partly landed.

## 6. Deliverables

`Lumiere-UI-Production-Export-v01-Handoff.zip`, containing:
1. `runtime/`: the 12 PNGs above and `runtime-manifest.json`, nothing else.
2. `assembled-panel-check.png` and the magenta checks.
3. The export script and per-control configuration, re-runnable for later
   controls and for a future higher density without changing the art.
4. `export-verification.json`, `README.md`, `HANDOFF-FOR-CLAUDE.md` and a fresh
   `SHA256SUMS.txt`.

The source `.blend` files don't need to be in this package. Record their hashes in
the manifest.
