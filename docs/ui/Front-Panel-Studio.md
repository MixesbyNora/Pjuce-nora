# The studio front panel

**Status:** live (2026-12-26; recessed tubes, switch interiors and [fold-out panels](Fold-Out-Panels.md) 2026-12-27). It replaces the November panel (`Front-Panel-*`,
`Production-Export-*` in this folder), whose pieces were drawn separately and stacked.

**Size:** the whole window scales, 50 to 150 % ([Window-Size.md](Window-Size.md)).

**Look:** Codex's studio scene, `Lumiere-UI-Fold-Out-Panels-v01`: one Blender model of
the whole unit, lit and photographed as a real one.

**How it moves:** the panel is one picture (`base`): everything off, dials at their
defaults (Threshold still at −18 dB and the two drives at 50 %, always covered by their
own pictures), no needles. Everything that moves or lights is a crop of the same scene from
the same camera, rendered in every position in its own place, so light, shadow and
perspective are right for each control, and it lies over the picture without a seam.

| Part | Pictures |
|---|---|
| Knobs and trims | 129 positions each (Filter 8, CH Mode 6), a set per control |
| Switches | 9 positions each |
| Keys | off, lit, hovered; a dropdown for each choice, an EQ band also with its lamp on and out of use |
| Lamps, lit captions, M/S, Stereo Link's lamp | one lit picture each |
| Tubes | 5 glow steps, crossfaded |
| Saturation LEDs | green, orange, red, crossfaded; the stages' real distortion ([SaturationLight.md](../SaturationLight.md)) |
| Meter bars | one picture with all lit, uncovered up to the level; the [taller strip](Meters.md) likewise |
| VU meters | an unlit picture for bypass; the needle turns as its own piece |

- **Words are printed in the render,** from `panel-layout.json`, so they catch the light.
  The plugin draws only the
  pop-ups' text, the Sidechain EQ's readouts and the taller meter strip's numbers.
- **Our changes to Codex's scene:** DC Threshold as a trim per channel above CAL instead of a
  knob in the shared strip, whose other knobs spread out (owner, 2026-12-29); TUBE DRIVE and XFRM DRIVE (it had the older MIX
  names), and a brighter top end for the tubes: idle and working looked the same, so the
  compression could not be seen in them. Idle is Codex's.
- **STEREO LINK's print** is always ivory; only its lamp tells whether the knob applies (owner,
  2026-12-29).
- **Not modelled:** light a tube, lamp or needle casts on its neighbours, beyond its own
  crop; the needle's own soft shadow.
- **Memory:** pictures are decoded when first needed and the recent ones kept, up to
  96 MB shared by every open editor. The panels' own pictures come on top (about 11 MB, or
  43 MB on a high-density screen or at another size than 100 %) and stay, so they never push
  the moving ones out. A window at another size than 100 % adds its own scaled set of them,
  for as long as it has that size.
- **The taller meter strip** ([Meters.md](Meters.md)) is one more of those pictures, about 2 MB,
  or 6 MB as above.
- **The parts picker** takes the controls' place ([Inside-View.md](Inside-View.md)). Its chassis is
  another picture of the panel's own kind, loaded when it is first opened: about 6 MB more, or
  23 MB as above.

Rebuilding: `tools/panel-art/README.md`.
