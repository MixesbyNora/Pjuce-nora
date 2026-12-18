# Lumiere UI — front panel production export brief v01

**From:** owner approval of Front Panel v02, 2026-11-10
**For:** plugin-ready files for the whole first-release front panel
**Scope:** export, plus the two small fixes in section 1. Do not change the look
of anything else. Do not modify plugin code, DSP, host parameters, CMake files or
installed plugins, and do not write into the plugin repository. Claude will
integrate the delivered files.

## The approved design (frozen)

**Front Panel v02** (`Lumiere-UI-Front-Panel-v02`) is approved, with the original
v01 VU meter the owner chose. Its layout, art, lettering, colours and proofs are
the reference. Work from copies, and leave the v02 sources unchanged.

Still frozen from before, and **already in the plugin:** the main knob v03, the
secondary knob v03 and the recessed switch v03, with their shadows. Do not
re-export them. Reference them in the manifest by their existing file names:
`knob_main_*`, `knob_secondary_*` and `switch_recessed_*`.

The rules of **Production Export v01** apply to every new file here: 8-bit RGBA
PNG, sRGB, straight alpha; a 2× and a 1× set; grid atlases with no gutters;
centred pivots; a transparent border on every cell; pure-black shadow layers;
unique flat lowercase file names; lossless optimization only. Re-read section 1
of that brief.

## 1. The two fixes

**CH MODE labels.** The position dots sit on the letters. "M/S UNLINK" reads as
"M/S ONLINK", and the dots also cut into L/R UNLINK, L/R VAR and M/S LINK. Move
each label clear of its dot, with at least 4 logical px between a dot and any
letter. Keep the six positions and their angles.

**Ctrl Link label.** "CTRL LINK" is printed inside channel 1 under INPUT LEVEL,
so it reads as part of Input Level. Put the label on the left rail with its
button, or right beside it on the rail. Nothing for Ctrl Link stays inside the
channel plate.

Show both fixes in the assembled proof (section 5).

## 2. How the plugin draws the panel

The plugin builds the panel from layers, bottom to top:

1. **The panel base:** rails, screws, plates, seams, the top bar, the tube
   window surrounds, the VU housing wells and the LED meter bay. The only text
   in it is the BA badge and the LUMIERE / BEYOND ANALOG lockup.
2. **Every control and display,** each from its own file, at the positions in
   `layout.json`.
3. **Every legend, scale, label and button caption,** drawn by the plugin in
   Barlow Condensed from `layout.json`.

So anything static belongs in the panel base, and anything that moves, lights
or changes state is a separate file.

## 3. Runtime files

Each in a **2×** and a **1×** version, named `<name>_2x.png` and `<name>_1x.png`.
Sizes are logical px.

**Panel**
- `panel_base`: the whole window, 1320 × 672.

**New controls,** atlases in the same layout as the approved knobs and switch:

| Name | Frames | Grid | Notes |
|---|---|---|---|
| `knob_small` | 129 | 13 × 10 | Attack and Release |
| `knob_small_shadow` | 129 | 13 × 10 | A real shadow pass from the studio, not derived from alpha |
| `trim_pot` | 129 | 13 × 10 | Calibration |
| `trim_pot_shadow` | 1 or 129 | | Whichever the render needs. Say which |
| `toggle_mini` | 9 | 3 × 3 | Meter switches. Frame 0 UP, 8 DOWN |
| `toggle_mini_shadow` | 9 | 3 × 3 | A real shadow pass |

Knob frames: frame `i` is at −135 + i × 270 / 128 degrees, clockwise from up.

**Displays**
- `tube_base`, `tube_glow`: registered exactly; the plugin fades the glow in.
- `vu_housing_on`, `vu_housing_off`: the original v01 meter, lit and unlit.
- `vu_print`: the −20 to +3 VU print as an image layer, aligned to the housing.
- `vu_needle`: at rest, pointing at −20. Give its pivot in the manifest.
- `vu_glass`, and `vu_window_mask` (where the needle may show).
- `saturation_led_unlit`, `saturation_led_green`, `saturation_led_orange`,
  `saturation_led_red`: all in one identical cell.
- `meter_segment_unlit`, `meter_segment_green`, `meter_segment_yellow`,
  `meter_segment_red`.
- `lamp_off`, `lamp_on`: the small amber lamp beside the meter switches and on
  Stereo Link.

**Buttons:** for each of `pill`, `pill_wide`, `segment`, `link`, `power`,
`dropdown` and the new `ctrl_link` rail button, three files:
`button_<style>_off`, `button_<style>_on` and `button_<style>_hover`.

**Popovers and menu**
- `popover_bg`: the IN/OUT/LFM/HR/MIX popover, at its v02 size.
- `menu_bg` and `menu_item_hover`: the oversampling dropdown list and its
  highlighted row, sized for the six choices AUTO, x1, x2, x4, x8 and x16.

**Vector and font files,** in `runtime/` too:
- the four Filter icons as SVG: `filter_tilt_wide.svg`,
  `filter_tilt_focused.svg`, `filter_band_730.svg` and `filter_custom.svg`;
- `BarlowCondensed-Regular.ttf`, `BarlowCondensed-Medium.ttf` and `OFL.txt`.

**Size:** report each file and the total. Aim for **25 MB or less** for all new
files together, and flag it if that isn't reachable losslessly.

## 4. Manifest and layout

**`runtime-manifest.json`:** for every runtime file, as in Production Export v01:
density, size, cell, grid, frame count and order, pivot, shadow mode, visible
bounds and a suggested hit area. Add the VU needle pivot and rest angle, and say
which layers are registered to each other.

**`layout.json`:** the final positions, in logical px, of:
- **every control and display,** by the ids from the v01 brief, with the file it
  draws and its centre;
- **every piece of text** the plugin draws: control names, scale numbers,
  CH MODE and Filter position labels, channel names, LED meter labels and scale,
  meter switch labels, button captions, and the Ctrl Link label. For each: the
  text, font file, size, colour, anchor point and alignment;
- **every scale:** dot radius and size, number radius, and each number's angle
  and value;
- **detented controls:** CH MODE's 6 and Filter's 7 positions as frame numbers.

The plugin must be able to rebuild the v02 proof from `layout.json` and the
runtime files alone, with nothing measured by eye.

## 5. Acceptance

**Assembled proofs (the main proof).** Build these **only from `runtime/` and
`layout.json`,** with the text drawn from `layout.json` in Barlow Condensed:
- `assembled-default-2x.png` and `assembled-default-1x.png`;
- `assembled-working-2x.png`, matching the v02 working proof's states;
- `assembled-vs-v02.png`: the 2× default beside the approved v02 default, plus
  a difference image. Apart from the two fixes, they should match. Report the
  largest differences and where they are.

Also make the magenta check from Production Export v01 for every new control
and display, at 2× and enlarged 4× with nearest-neighbour scaling.

**Automated checks,** with results in `export-verification.json`:
- image sizes match the manifest, and every cell has a transparent border;
- the 1× files are area-filtered from 2×, with no sharpening halos;
- the knob, trim and toggle atlases hold still where they should: fixed parts
  move by less than half a pixel at 2× across frames;
- the tube, LED and VU layers are registered to each other exactly;
- every text item in `layout.json` sits inside the window and overlaps no other
  text or control art;
- shadow pixels are pure black with alpha.

Numerical checks don't establish visual acceptance. Report anything that only
partly landed.

## 6. Deliverables

`Lumiere-UI-Front-Panel-Production-Export-v01-Handoff.zip`, containing:
1. `runtime/`: the files in section 3, `runtime-manifest.json` and
   `layout.json`, and nothing else.
2. The assembled proofs and magenta checks.
3. The export script and its configuration, re-runnable for later panels such
   as the rear panel and component view.
4. `export-verification.json`, `README.md`, `HANDOFF-FOR-CLAUDE.md` and a fresh
   `SHA256SUMS.txt`.

Record the source scene names and SHA-256 hashes in the manifest. The `.blend`
files don't need to be in the package.
