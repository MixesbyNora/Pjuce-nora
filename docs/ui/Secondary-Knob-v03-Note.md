# Lumiere secondary knob — v03 note

**From:** owner review of Secondary Knob v02, 2026-11-03
**For:** a small revision of the v02 scene (`Lumiere-Secondary-Knob-v02.blend`)
**Scope:** art asset only. Do not modify plugin code, DSP, host parameters,
CMake files or installed plugins.

## Verdict on v02

The outline request landed: the scalloped edge now reads at 80 px and in the
composite check, and it is still recognizable at 64 px. Verified:
- All 293 checksums pass.
- **129 frames,** knob and shadow strips both 192 × 24768 px, with the same
  clockwise travel as v01. Frame 64 is upright.
- **Tone:** the body averages sRGB #2F2A25.
- **Size:** the knob still fills 116 of 192 px across its cell.

**Keep all of it,** plus everything the v02 note protected: the nose, ivory
index, rear tab, recessed centre, base, ten-lobe rhythm, lights, cameras and
the shadow recipe.

The crest highlight requested in the v02 note did not land, and the lobes went a
little past the concept. These are the two changes below.

## 1. A real edge bevel on the shell (the main change)

**Problem:** the top of the shell renders as one flat tone. In a 4× enlargement
of frame 64, nothing catches the light along the lobe crests, so the shell looks
like a flat cut-out on the base. In the concept, every lobe has a soft lit edge,
which gives it the feel of moulded Bakelite.

**Required:**
- **A rounded bevel along the shell's whole top perimeter,** following the lobes
  and valleys, between the top face and the side wall. Start at about **0.4–0.6
  mm** and adjust by eye.
- **It must be wide enough to resolve in a 192 px cell.** A sharper edge that
  only shows in the large preview does not meet this.
- **Use real geometry, not a texture or painted edge,** so the highlight comes
  from the fixed key light and slides along the lobes as the knob turns.
- **Keep the lights and material as they are.** If the bevel alone cannot raise
  a visible highlight, flag it in the handoff rather than changing the studio.

## 2. Slightly softer lobes

**Problem:** the deep valleys and narrow crests make the shell look a little like
a cog or sun. The concept's lobes are rounder and softer.

**Required:**
- **Pull the valleys back about a third of the way toward v01:** a valley radius
  of about **7.5–7.6 mm** (v01: 8.08 mm, v02: 7.26 mm). The peak radius stays
  8.72 mm.
- **Widen the crests,** so each lobe ends in a soft round, not a point. Check
  against `approved-secondary-concept.png`.

If either target fights the concept, the **concept wins**. Flag the conflict in
the handoff.

## Acceptance

- **Frame 64, enlarged from the 192 px cell:** the lobes on the key-light side
  show a visible lit edge, and the shell no longer reads as one flat tone.
- **Frames 64 and 72 compared:** the highlight stays on the lit side of the
  knob while the lobes move under it.
- **At 64 px, frames 0, 64 and 128:** the scalloped outline is still
  recognizable, at least as clearly as in v02.
- **At large size:** the shell reads as soft moulded lobes, not a gear.

## Deliverables

As v02, updated:
1. `Lumiere-Secondary-Knob-v03.blend`. Save v02 alongside it, unchanged.
2. Front and three-quarter previews, rendered after the final save.
3. The readability sheet at 48, 64 and 80 px for frames 0, 64 and 128, and the
   64 px before-and-after, now v02 against v03.
4. An enlarged crop of frames 64 and 72 from the 192 px cells, showing the
   highlight.
5. Everything for the new pass:
   - the 129-frame knob strip and the numbered frames;
   - the 129-cell shadow strip;
   - the compositing check;
   - `animation-spec.json`, with the convention unchanged.
6. `verify_knob.py` and the export checks re-run, plus a fresh
   `SHA256SUMS.txt`.
