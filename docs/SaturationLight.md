# The saturation lights

Each channel's light shows how much its tubes and transformers are distorting,
as you hear it: unlit, then green, orange and red. Until 2026-12-28 it was a
stand-in from input level and Headroom, so it could glow red over a clean sound
and ignored both drive knobs.

## What it shows

| Distortion | Light |
|---|---|
| under 0.1 % | unlit |
| 0.3 % | green |
| 1 % | orange |
| 3 % and up | red |

The art's colours are a full green, an amber and a deep red, so they are easy to tell
apart (`saturation green`, `saturation orange` and `saturation red` in `tools/panel-art/render_parts.py`).

It crossfades between them and falls at 3 colours a second, as before. In the M/S
modes the lights are Mid's and Side's.

- **Counts:** both irons, the gain tubes, the 5751, AIR's 6BA6 and the 12BH7, so
  everything that drives them: Headroom, both drives, Input Level, Makeup, gain
  reduction, the gain tubes' workbench. A stage switched out counts nothing.
- **Mix** scales the whole reading by the wet path's share of the blended level,
  and **Comp Mix** the gain tubes' part by the compressed path's, so a quiet
  compressed path under a loud clean one counts little. Bypass turns the light off.
  The Monitor choice (LR, M, S, D) does not change it.
- **Leaves out:** the irons' hysteresis on quiet bass. It grows as the bass gets
  quieter (at the default drives and 50 Hz, 0.5 % at −12 dBFS and about 1–1.5 %
  below −30 dBFS), so counting it would light the lights on quiet, clean passages.
  With it go the transformer workbench's Even harmonics, Low-level grain and
  Hysteresis memory. Gain riding by a fast release on deep bass is left out too:
  that is the compressor and not a stage.

## How

Each stage reports from its own working point (`source/dsp/Saturation.h`), as fits
to steady tones through that stage alone:

| Stage | From | Law |
|---|---|---|
| Irons | magnetizing current past the core's straight part, over the voltage | drop across the winding, and the 12BH7's 43 Ω behind the output iron |
| Gain tubes | grid swing and bias | gm″ / (24 gm) × swing², and, for an unbalanced pair, gm′ / (4 gm) × swing × its imbalance, from the tube's own curve; grid current past 0 V |
| 5751 | peak grid voltage | 5.9 % per volt |
| 6BA6 (AIR) | its curvature's output through the air network | measured directly |
| 12BH7 | cathode swing, current against idle | swing past 70 %; current drawn by the iron |

The irons' percentages add (same harmonics); the rest combine as root sum of
squares. The audio thread publishes each block's highest, held until the panel
reads it (`LevelMeterPeaks::saturation`). The stages are looked at about 48,000
times a second at any oversampling. The audio is bit-identical with and without,
and it costs about 0.5 % of a core (0.7 % with AIR on).

## Accuracy

Whole plugin, Headroom 18 dB, threshold 0, real distortion → the light's reading:

| Tube / Xfrm Drive | 50 Hz, −12 dBFS | 100 Hz, −6 dBFS | 1 kHz, −12 dBFS | 1 kHz, 0 dBFS |
|---|---|---|---|---|
| 0 / 0 % | 0.49 → 0.04 % (hysteresis) | 0.25 → 0.07 % | 0.09 → 0.04 % | 0.21 → 0.15 % |
| 50 / 50 % | 0.44 → 0.30 % | 0.64 → 0.57 % | 0.30 → 0.28 % | 1.19 → 1.11 % |
| 100 / 0 % | 7.9 → 5.3 % | 7.3 → 5.1 % | 2.3 → 2.3 % | 9.0 → 9.2 % |
| 0 / 100 % | 1.48 → 1.47 % | 0.74 → 0.71 % | 0.05 → 0.04 % | 0.21 → 0.15 % |

Far past red the reading runs low (50 Hz at 0 dBFS with both drives at 100 %:
55 → 12 %), which the light cannot show anyway. `tests/SaturationTests.cpp` holds
it within half a colour of the real distortion.
