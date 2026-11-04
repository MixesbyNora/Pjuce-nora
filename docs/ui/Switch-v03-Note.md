# Lumiere recessed switch — v03 note

**From:** owner review of Switch v02, 2026-11-03
**For:** a small revision of the v02 scene (`Lumiere-Recessed-Switch-v02.blend`)
**Scope:** art asset only. Do not modify plugin code, DSP, host parameters,
CMake files or installed plugins.

## Verdict on v02

The main test passed: up or down reads at a glance at 48 and 64 px. All 31
checksums pass.

**Keep all of it:**
- the 5.6 × 11.8 mm opening and the 4 mm squared lever end;
- the bright flat end face and the warm brushed nickel lever material;
- the quiet washer, the darker lip and the lifted cup;
- the fixed studio, world, cameras and brown panel;
- the convention: frame 0 = UP, frame 1 = DOWN.

Two changes are requested. The first corrects the v02 brief: asking the lever to
reach the lip with the pivot and travel fixed could only be met by lengthening
it, as the v02 handoff flagged.

## 1. Bring the lever back toward the panel (must fix)

**Problem:** the 9.6 mm lever stands too far out of the panel. By calculation
the end sits about 5.5 mm above the surface. The front views look right, but the
angled views read as a long lever sticking out of a hole, which loses the
recessed character of the 33609, where the lever stays tucked in.

**Required:** keep the lip reach, but get it from depth and travel, not length.

| | v02 | v03 target |
|---|---:|---:|
| Pivot depth below the panel | 2.5 mm | about **4 mm** |
| Travel | ±34° | about **±40°** |
| Lever length from pivot | 9.6 mm | about **8.4 mm** |
| End height above the panel (calculated) | about 5.5 mm | about **2.4 mm** |
| End reach from the pivot along the slot | about 5.4 mm | about **5.4 mm** |

- **Move the washer, bushing, ridges, ring and ball down with the pivot.** Their
  shapes stay the same.
- **Deepen the cup** as needed to hold them. Keep its closed bottom and real
  open mouth.
- **Keep the 4 mm end width, 1.6 mm end thickness and taper.** The taper may
  scale with the new length.
- **Re-run the sampled clearance check** across the wider travel. The lever must
  not pass through the lip or faceplate.

These are design targets. Adjust by eye, but the priority order is: the lever
stays low, then the end reaches the lip, then the exact numbers.

## 2. Warm up the ball and ring

**Problem:** darkening the hardware took the ball pivot with it, so the lever's
root reads as a black hole. The ring around it has turned a flat, cool grey that
does not match the rest of the warm metal.

**Required:**
- **Ball pivot:** a small warm highlight, so it reads as a metal ball, as in
  `approved-switch-concept-v04.png`. Keep it well below the brightness of the
  lever's end face.
- **Ring:** the same warm metal family as the hardware, and no brighter than it
  is now.
- **The washer stays quiet.** No studio changes and no painted highlights. If
  depth puts the ball too far in shadow, flag it in the handoff.

## Acceptance

- **Angled views of both states:** the lever looks tucked into the recess, with
  its end close to the panel, not standing out of a hole.
- **Front views of both states:** still the broad squared lever, with the end
  reaching the lip.
- **At 48 and 64 px:** up or down still reads at a glance, at least as clearly as
  in v02. The steeper tilt shows less of the end face, so check this directly.
- **The ball** reads as metal at large size, and the lever's end face is still
  the brightest part of the switch.

Numerical checks do not establish visual acceptance. If a target fights the
concept or the photo, flag the conflict in the handoff.

## Deliverables

As v02, updated:
1. `Lumiere-Recessed-Switch-v03.blend`. Save v02 alongside it, unchanged.
2. Front and three-quarter previews of both states, rendered after the final
   save.
3. The readability sheet at 48, 64, 80 and 192 px for both states.
4. `verification.json` and `verify_switch.py` updated for the new pivot, travel
   and length, including the end height above the panel and the sampled lever
   clearance, plus a fresh `SHA256SUMS.txt`.

Production export stays deferred until the look is approved.
