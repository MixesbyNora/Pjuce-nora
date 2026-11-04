# Lumiere knob — v03 note

**From:** owner review of Knob v02, 2026-10-25
**For:** a small revision of the v02 scene (`Lumiere-Knob-v02.blend`)
**Scope:** art asset only. Do not modify plugin code, DSP, host parameters,
CMake files or installed plugins.

## Verdict on v02

v02 is approved in direction and nearly everything in the v02 brief landed:
- the one continuous indicator, readable at 64 px;
- the deeper ribs and toothed ring;
- the taller grip and the flat skirt with its lip;
- lights fixed to the panel (verified: skirt shading per quadrant is constant
  across the strip);
- the separate shadow pass, the transparent cells, the spec file and checksums.

**Keep all of it.** Only the three changes below are requested.

## 1. Reverse the direction of travel (must fix)

**Problem:** frame 0 (minimum) points to the **lower right** and frame 127
(maximum) to the **lower left** (`readability-sheet.png`,
`sprite-composite-check.png`). Raising a control would sweep the knob
counterclockwise. `animation-spec.json` defines −135° as counterclockwise-
positive, which mirrors the intended travel.

**Required:** standard knob travel as seen from the front.
- **Minimum:** the indicator at about **7 o'clock** (lower left), 135° counter-
  clockwise from straight up.
- **Increasing values turn clockwise,** through **12 o'clock** (straight up) at
  the centre.
- **Maximum:** about **5 o'clock** (lower right), 135° clockwise from straight
  up.

Update the spec to state this unambiguously: a **clockwise-positive screen
angle**, minimum −135°, maximum +135°, with the formula and an explicit
"minimum points lower-left" note. Keep the existing pixel check that measures
each marker's angle, now asserting the corrected directions.

## 2. 129 frames, with an exact centre frame

**Problem:** with 128 uniform frames the centre falls between frames 63 and
64, about ±1.06° off vertical. Many controls default to the centre (Input
0 dB, Calibration 0 dB, and others), so the default pose should be exactly
upright.

**Required:**
- **129 frames,** angle = −135 + i × 270 / 128 (clockwise-positive, as above).
  **Frame 64 is exactly 0°.**
- Same cell size (192 × 192 px, 2× of 96 px) and format, both numbered frames
  and vertical strip (now 192 × 24768 px).
- The shadow strip is re-exported to 129 matching cells.
- The readability previews use the real frames 0, 64 and 128, with no subframe.

## 3. Cap tone: match the skirt's warm charcoal

**Problem:** in the front views the cap reads lighter and greyer than the
skirt, like a separate plastic button. The concept's cap is the same warm
charcoal as the rest of the knob, with only a soft highlight along its edge.

**Required:**
- Bring the cap's top surface down to the same **warm charcoal** as the skirt
  (around sRGB #2A2724 to #33302C in mid-tones under the studio light), keeping
  the fine grain and satin roughness.
- Keep the **soft highlight on the cap's edge radius** so the cap stays distinct
  from the barrel and skirt by form and light, not by a different colour.
- Check against `approved-concept.png`: the front view should read as one
  object in one material.

## Deliverables

As v02, updated:
1. `Lumiere-Knob-v03.blend` (save v02 alongside, unchanged).
2. Front and three-quarter previews, rendered after the final save.
3. The readability sheet at 64, 80 and 96 px for frames 0, 64 and 128, showing
   minimum lower-left, centre straight up and maximum lower-right.
4. The 129-frame knob strip and numbered frames, the 129-cell shadow strip, the
   compositing check and `animation-spec.json` with the corrected convention.
5. `verify_knob.py` and the export checks updated for direction and frame
   count, plus a fresh `SHA256SUMS.txt`.
