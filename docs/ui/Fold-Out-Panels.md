# The fold-out panels

**Status:** live (2026-12-27). Art: Codex's `Lumiere-UI-Fold-Out-Panels-v01`, made from
[the brief](Fold-Out-Panels-v01-Brief.md); it is rendered and packed with the rest of the panel
([Front-Panel-Studio.md](Front-Panel-Studio.md)).

- **PANELS,** left of the oversampling menu, is the only way to show or hide them. Its rows are
  switches with lamps, and it stays open. A hidden panel is gone and the window is shorter: 672 px
  alone, 164 more for the Visualizer, 220 for the EQ, 80 for the [taller meter strip](Meters.md). The session remembers which are shown.
  Below them, its INSIDE section opens the [parts picker](Inside-View.md) in place of the front
  panel's controls. The menu's own pictures are rendered with that view (`tools/panel-art/README.md`).
- **Pictures:** plates, scales, keys and knobs. **Drawn live:** traces, curve, dots, readouts and
  menu words. One set of EQ pictures serves both heights it can stand at.

## Compression Visualizer

- 30 seconds of input, output and gain reduction, newest at the right; BOTH (the louder channel),
  L/M or R/S. In the M/S modes the channels are Mid and Side.
- Input is after the IN gain; output is where the output meters read.
- The dashed **threshold line** (owner, 2026-12-27) follows the Threshold knobs. It stands where
  compression starts on the input's scale: Threshold as DC Threshold shifts it, less Input Level
  and Calibration, which come before the detector. BOTH shows two named lines when the channels differ. It is faint while the
  channel isn't compressing (OFF or bypass), and waits at the edge when it is beyond the scale.
- **SIDECHAIN** (owner, 2026-12-27) is what the detector hears, after the filter or USER EQ and on
  the input's scale: compression starts where it crosses the threshold line, which the input no
  longer shows once a filter is on. It is there only while a channel on show has a filter; without
  one it would lie on the input. It leaves out feedback's own gain reduction. A peak shorter than
  the Attack time can still pass the line with little compression. The trace and its name are drawn
  by the plugin, not printed.
- [LevelHistory.h](../../source/LevelHistory.h): the audio thread writes 38 moments a second, one
  per pixel, into a fixed ring with no locks. It keeps running with the panel or window closed.
- Only the newest columns are drawn; the rest is a picture that moves along.

## Sidechain EQ

What it does to the sound: [SidechainEq.md](../SidechainEq.md).

| Do | Get |
|---|---|
| Dropdown | the Filter position, for the channel on screen, or both while linked |
| L/M, link, R/S | whose EQ is on screen; linked, there is one |
| Drag a dot | frequency and gain (HP and LP: frequency) |
| Wheel | Q, of the dot under the mouse or the selected band |
| Double-click a dot | the band's defaults |
| Click a band key | select it; its lamp, or the selected band's key, switches it |
| Turn a knob, drag or choose a shape on a band that is off | switches it on |

- With a fixed filter chosen, its curve shows and the band controls are out of use.
- The curve is worked out from the real filters at the rate they run at.
- Turning a Filter knob to USER doesn't open the panel (owner, for now).
