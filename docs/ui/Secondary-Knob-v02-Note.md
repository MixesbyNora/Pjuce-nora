# Lumiere secondary knob — v02 note

**From:** owner review of Secondary Knob v01, 2026-11-03
**For:** a small revision of the v01 scene (`Lumiere-Secondary-Knob-v01.blend`)
**Scope:** art asset only. Do not modify plugin code, DSP, host parameters,
CMake files or installed plugins.

## Verdict on v01

v01 is approved in direction and matches `approved-secondary-concept.png`
closely. Verified by pixel:
- **129 frames,** knob and shadow strips both 192 × 24768 px, plus 129 numbered
  frames.
- **Clockwise travel:** the ivory index is within about 1° of
  −135 + i × 270 / 128 on every frame sampled. Frame 0 points lower-left,
  frame 64 straight up and frame 128 lower-right.
- **Tone:** the body averages sRGB #2E2924, inside the warm charcoal range.
- **Scale:** the knob fills about 60% of its cell (116 of 192 px) from the
  34 mm camera scale, which sizes it correctly next to the main knob at the same
  cell size.

**Keep all of it:**
- the tapered nose and the flush ivory index;
- the rear finger tab;
- the recessed circular centre;
- the shallow base;
- lights fixed to the panel;
- the separate shadow strip.

Only the change below is requested.

## Deeper, crisper scallops (the only change)

**Problem:** the scalloped shell is softer and shallower than in the concept.
- In the concept, each lobe is distinct and catches its own highlight.
- In the front preview, the edge reads as a gentle wobble.
- At 48–64 px (`readability-sheet.png`), the shell reads as a round blob with a
  tab, and the scallop character is lost.

**Required:**
- **Deeper lobes,** with clearer valleys between them, so the outline is visibly
  scalloped in the front view. Match the concept's lobe count and depth by eye.
- **A small bevel or edge radius on each lobe's crest,** so the fixed key light
  draws a highlight on every lobe. As the knob turns, the highlights should move
  around the edge, the way the main knob's ribs do.
- **Keep the overall diameter, nose, tab and centre as they are.** The index
  position, travel, frame count, cell size and shadow pass must not change.
- **Acceptance:** at a 64 px front render, the scalloped outline is still
  recognizable at frames 0, 64 and 128.

If deeper lobes fight the concept anywhere, the **concept wins**. Flag the
conflict in the handoff.

## Deliverables

As v01, updated:
1. `Lumiere-Secondary-Knob-v02.blend`. Save v01 alongside it, unchanged.
2. Front and three-quarter previews, rendered after the final save.
3. The readability sheet at 48, 64 and 80 px for frames 0, 64 and 128.
4. Everything for the new pass:
   - the 129-frame knob strip and the numbered frames;
   - the 129-cell shadow strip;
   - the compositing check;
   - `animation-spec.json`, with the convention unchanged.
5. `verify_knob.py` and the export checks re-run, plus a fresh
   `SHA256SUMS.txt`.
