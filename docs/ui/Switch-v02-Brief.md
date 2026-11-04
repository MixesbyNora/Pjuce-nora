# Lumiere recessed switch — v02 brief

**From:** owner review of Switch v01, 2026-11-03
**For:** the next Blender pass of `Lumiere-Recessed-Switch-v01.blend`
**Scope:** art asset only. Do not modify plugin code, DSP, host parameters,
CMake files or installed plugins.

**References:**
- `approved-switch-concept-v04.png`, the approved concept.
- The owner's photo of the Neve 33609 front panel: recessed switches with
  squared-off levers. In that photo the lever's flat end is the brightest part
  of the switch and nearly fills a narrow slot.

## Verdict on v01

The construction is approved. The look is not yet: **up and down are too hard to
tell apart at plugin size.** At 48–64 px, both states read as a bright dot in a
black slot. Telling the state at a glance is the switch's main job, so it is the
acceptance test for this pass.

## Keep (v01 got these right)

- The real capsule opening through a solid faceplate, with the nearly flush
  rounded metal lip. No painted-hole decal.
- The closed recessed cup, and the washer, bushing, ridges, retaining ring and
  ball pivot below the panel surface.
- The solid-metal lever with a flat end, real edge bevels and a gentle taper. No
  plastic cap and no roller.
- The controller setup: frame 0 = UP, frame 1 = DOWN, lever and ball pivot
  tilting together, with hardware, panel, lights and cameras fixed.
- The brown panel material and the studio from the frozen Secondary Knob v03
  scene.

## Change (in priority order)

Dimensions are design targets, not measurements of the reference hardware.
Adjust by eye.

### 1. A bright lever (highest priority)

- **v01:** the lever reflects the black cup and renders nearly black, with one
  thin highlight line.
- **v02:** the lever's **flat end face is the brightest part of the switch,** and
  its long faces read clearly as metal against the cup.
- Start with the material: **brushed warm nickel,** with higher roughness than
  v01, so it picks up the key light rather than mirroring the cup. See item 4.
- **Do not change the shared studio lights.** If the material and the new lever
  size cannot make the end face the brightest part, flag it in the handoff with
  the reason. Do not paint the highlight on.

### 2. A quieter washer

- **v01:** the bright washer and bushing are the loudest thing in the switch, and
  they stay the same in both states.
- **v02:** darken them, or sink them deeper into the cup's shadow, so they read
  as a dim shape behind the lever, as in the concept and the photo. They should
  never compete with the lever's end face.

### 3. A bigger lever in a narrower slot

- **v01:** the 2.55 mm lever end sits in a 6.8 mm opening, about 37% of the
  width, and stops well inside the opening.
- **v02:**
  - **Opening:** about **5.6 × 11.8 mm**.
  - **Lever end:** about **4 mm wide,** roughly 70% of the opening.
  - **Lever length:** long enough that the end reaches the lip in **both**
    positions. Overlapping the lip slightly is fine.
- Re-run the clearance check for the new sizes. The lever may reach over the lip
  but must not pass through it.
- Keep the squared-off end and gentle taper. The lever stays narrower at the
  root than at the end.

### 4. Warm metal to match the concept

- **v01:** the metal reads as cool chrome.
- **v02:** the warm brushed nickel of the concept, for the lever, lip, ball and
  hardware, so the switch sits well with the brown panel and the knobs' ivory.
- The lip can stay darker than the lever.

### 5. A slightly less void-like cup

- **v01:** the cup renders as pure black.
- **v02:** a small lift, so the upper walls read as dark metal in the light, as
  in the concept. Keep it dark: it is the background the lever reads against.

## Acceptance

- **At native 48 and 64 px:** up or down reads at a glance, from the position of
  the bright lever end alone.
- **At large size:** the switch reads as the approved concept, with the 33609's
  broad squared lever.
- **The brightest area** of the switch is the lever's end face in both states.

Numerical checks do not establish visual acceptance. If any target fights the
concept or the photo, flag the conflict in the handoff.

## Deliverables

1. `Lumiere-Recessed-Switch-v02.blend`. Save v01 alongside it, unchanged.
2. Front and three-quarter previews of both states, rendered after the final
   save.
3. The readability sheet at 48, 64, 80 and 192 px for both states.
4. `verification.json` and `verify_switch.py` updated for the new sizes,
   including lever clearance, plus a fresh `SHA256SUMS.txt`.

## Not in this pass

Production export comes after the look is approved. Note for planning: it will
need transparent pixels outside the lip, a separate shadow pass, and a stated
scale matching the knobs. Do not build it yet, and don't let the design rule it
out.
