# The studio front panel

**Status:** live (2026-12-26; recessed tubes and switch interiors 2026-12-27). It replaces the November panel (`Front-Panel-*`,
`Production-Export-*` in this folder), whose pieces were drawn separately and stacked.

**Look:** Codex's studio scene, `Lumiere-UI-Studio-Recessed-Tubes-v01`: one Blender model of
the whole unit, lit and photographed as a real one.

**How it moves:** the panel is one picture (`base`): everything off, dials at their
defaults, no needles. Everything that moves or lights is a crop of the same scene from
the same camera, rendered in every position in its own place, so light, shadow and
perspective are right for each control, and it lies over the picture without a seam.

| Part | Pictures |
|---|---|
| Knobs and trims | 129 positions each (Filter 7, CH Mode 6), a set per control |
| Switches | 9 positions each |
| Keys | off, lit, hovered; the oversampling key for each choice |
| Lamps, lit captions, M/S, Stereo Link's legend | one lit picture each |
| Tubes | 5 glow steps, crossfaded |
| Saturation LEDs | green, orange, red, crossfaded |
| Meter bars | one picture with all lit, uncovered up to the level |
| VU meters | an unlit picture for bypass; the needle turns as its own piece |

- **Words are printed in the render,** from `panel-layout.json`, so they catch the light.
  Only the pop-ups' text is drawn by the plugin.
- **Our changes to Codex's scene:** TUBE DRIVE and XFRM DRIVE (it had the older MIX
  names), and a brighter top end for the tubes: idle and working looked the same, so the
  compression could not be seen in them. Idle is Codex's.
- **Not modelled:** light a tube, lamp or needle casts on its neighbours, beyond its own
  crop; the needle's own soft shadow.
- **Memory:** pictures are decoded when first needed and the recent ones kept, up to
  48 MB shared by every open editor.

Rebuilding: `tools/panel-art/README.md`.
