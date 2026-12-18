# Lumiere UI — front panel v02 note

**From:** owner review of Front Panel v01, 2026-11-10
**For:** a revision of the v01 design pass (`Lumiere-UI-Front-Panel-v01`)
**Scope:** art and layout only, as in the v01 brief. Do not modify plugin code,
DSP, host parameters, CMake files or installed plugins, and do not write into the
plugin repository.

This is still a **design-review pass.** The plugin-ready export comes later.

## Verdict on v01

The layout and control set are right. All 428 checksums pass, and the approved
main knob, secondary knob and recessed switch are unchanged.

**Keep:**
- the order and grouping of every control, the top bar, and the shared strip;
- the scales and their values, and Threshold's 0–10 face;
- Barlow Condensed and its ivory colour;
- the **inactive Stereo Link** treatment (dim print and an unlit indicator)
  and the lit indicator in the VAR modes. Approved;
- the IN/OUT/LFM/HR/MIX **popover**;
- the reused **black-face VU meter** and its warm light. The owner likes it; it
  only needs finishing (section 2).

Several pieces still read as placeholders rather than hardware. The changes
below are in order of importance.

## 1. Tube windows (must fix)

**Problem:** the tube reads as a glass fuse or capsule. It has no plate,
getter, mica or base, and the glow barely changes between the default and
working renders, so it won't read as gain reduction.

**Change:**
- Make it a **real small-signal tube** seen through the window, such as a
  6386 or 5670 style miniature. Show the plate structure, the getter flash at
  the top, the mica spacers and the pins entering the base. The mockup's tube is
  the reference for the look.
- **At 0% glow** the heaters glow dimly, as now.
- **At 100% glow** the change must be obvious from across the room: a strong
  warm orange bloom inside the glass and a soft light spill onto the window
  surround. The plugin fades the glow layer from 0 to 100% with gain reduction,
  so the two ends must be clearly different.
- Keep the base and glow layers registered exactly, as in v01.

## 2. VU meter: finish it (must fix)

The owner likes the black-face meter. Finish it:
- **The lower apron is dead space,** about 40% of the meter. Make the dial
  window take most of the meter's height, and keep the apron as a slim strip
  with the zero-adjust screw. If the pivot must stay hidden, hide it under that
  strip.
- **The needle** is a flat thin line. Give it real thickness, a slightly darker
  counterweight end, and a soft shadow on the dial face, so it sits between the
  face and the glass.
- **The glass:** the cover should read as a real clear cover, with a subtle
  reflection over the needle. This was only partly landed in v01.
- Keep the warm light, the −20 to +3 print and the separate layers: housing,
  print, needle, glass and window mask.

## 3. Rack screws (must fix)

The screws are flat ⊗ icons. Render real screws: a slotted or Phillips head
with chamfer and specular light, from the same studio as the controls. Vary
the slot angle a little from screw to screw.

## 4. Panel finish

The brown plates are flat and evenly lit. Give them the mockup's depth:
- a subtle material texture and light falloff across each plate;
- rails that read as real rack ears, with the plates seated between them;
- seams between the plates with a little depth.

Keep the overall colour close to v01.

## 5. Crowding

- **Attack and Release:** their scales collide. Attack's 10 runs into Release's
  100, and Release's 50 sits against Attack's 30. Give the pair more room, or
  move a few numbers. Every number must clear its neighbours by at least 4
  logical px.
- **The CAL trim** is squeezed between Input Level's +8 and Threshold's 1 and 2.
  Give it clear space on both sides, and keep it visually tied to its own
  channel.

## 6. Meter switches

At 1× it is hard to tell which of GR, IN and OUT is up. The state must read at
a glance at real size:
- increase the lever's contrast and the difference between up and down, or
  enlarge the mini toggle a little if needed;
- show in the review which one is selected: exactly one of GR, IN and OUT is
  up at a time. OFF is independent.

## 7. Spacing and finish

- **Top bar:** close the big gap before MIX, and keep **BEYOND ANALOG** with the
  LUMIERE wordmark as one lockup.
- **LED meter bay:** give it a proper bottom frame, so it doesn't run into the
  window edge. Make the IN L, IN R, OUT L and OUT R labels larger and move them
  next to their rows.
- **Small text at 1×:** check that every label reads at 1× on a standard
  display. Scale numbers must be at least 8 logical px tall.

## 8. Ctrl Link

The tab reads as a sticker over the seam. Keep it near the left end between the
two channels, but make it part of the hardware, for example a small switch or
lit button on the rail. It links the two channels' controls, keeping any offset
between them.

## 9. Corrections and decisions

- **Correction to v01:** there are **two** VAR modes, L/R VAR and M/S VAR, not
  three. Stereo Link is active only in those two.
- **Threshold:** turning clockwise toward **10 compresses more.** 0 is the
  highest threshold (0 dB, no compression) and 10 the lowest (−40 dB), mapped
  linearly. The default of −18 dB sits at **4.5.**
- **Defaults to show:** Comp Mix, Tube Mix and Xfrm Mix at **100%,** which is
  today's sound. DC Threshold's processing isn't designed yet, so show it at
  **0** for now.
- **Window size:** keep 1320 × 672 unless section 7's 1× check shows it is too
  small. If so, propose a size.

## 10. Deliverables

The same set as v01: `panel-default.png`, `panel-working.png`, `panel-1x.png`,
`elements.png`, an updated `layout.json`, the review detail sheets, the sources,
`README.md`, `HANDOFF-FOR-CLAUDE.md` and a fresh `SHA256SUMS.txt`, in
`Lumiere-UI-Front-Panel-v02-Handoff.zip`.

Add a **before/after sheet** for the tube, VU meter, screws and meter switches,
v01 beside v02. Report anything that only partly landed.
