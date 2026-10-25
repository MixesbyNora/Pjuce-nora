# L/R channel mismatch: two channels as separate hardware

**Status:** live (2026-10-24), on by default.

## Owner decisions (2026-10-24)

- The two channels are separate hardware, like two matched mono units linked in
  stereo ([product vision](ProjectLumiereVision.md)).
- **On by default as a matched pair:** a well-serviced unit, tubes matched
  within a few percent and iron within about 1%.
- **Controls:** **Amount** (0–100%; 0 = identical channels) and **Unit number**
  (a reproducible set of parts, with a **New unit** button). Saved with the
  session.
- **Every part varies:** gain tubes, output tube and iron, input iron and 5751,
  and the detector.
- **A new Unit workbench stage.** Later it becomes the Expert chassis view's
  L/R channels.
- **Every new instance starts as unit 1.** New unit picks another. Instances
  with the same settings sound the same.

## The model

[UnitTolerance.h](../source/dsp/UnitTolerance.h):
- Each part of each channel is a reproducible standard-normal draw from the
  unit number, the part and the channel (splitmix64, Box–Muller, within
  3 sigma).
- The draw is scaled by the part's spread and by Amount. At Amount 0 every part
  is exactly nominal, and the audio is bit-identical between channels (tested).

**One sigma at Amount 100%** (stock parts, unmatched; inferred from typical tube
bogey spreads and transformer tolerances):

| Part | Varies | 1 sigma | Where |
|---|---|---:|---|
| Gain tubes (each channel's pair) | bias offset (cut-off spread) | 0.15 V | [GainTube.cpp](../source/dsp/GainTube.cpp) `Cell` |
| | plate current | 8% | |
| | section imbalance | 3% | |
| 5751 | gain (where it saturates) | 6% | [StereoCompressor.h](../source/dsp/StereoCompressor.h) |
| 12BH7 | quiescent current | 8% | [VtbTransformerCore.cpp](../source/dsp/VtbTransformerCore.cpp) `designFor` |
| VTB1148, VTB9046 | flux capacity (saturation and knee) | 3% | `configureBank` |
| | winding loss | 5% | |
| Detector | the channel's sidechain drive | 5% | [StereoCompressor.cpp](../source/dsp/StereoCompressor.cpp) |

**The unit is calibrated, as after a service.** The manual's channel-balance
adjustment trims each channel to the same gain at rest. The model does the same:
- The gain tubes are re-trimmed to unity at their own idle point.
- The 5751's level is compensated.

The channels then differ where real units do: in gain-reduction tracking, in
saturation, in bass (each iron's own inductance and loss) and in distortion.

**Changing the unit** crossfades like any voicing: the compressor's element
crossfade, and the transformer cores' warmed bank crossfade. No step (tested).

## MEASUREMENT

The plugin at defaults, mono 1 kHz (or 50 Hz) in, 60 units per row:

| Case | Amount | L−R level, median / max | Side vs mid, median / max |
|---|---:|---:|---:|
| 1 kHz, no GR | 25% | 0.0002 / 0.0007 dB | −82 / −75 dB |
| 1 kHz, no GR | 100% | 0.0009 / 0.003 dB | −70 / −63 dB |
| 50 Hz −6 dBFS, no GR | 25% | 0.003 / 0.008 dB | −64 / −56 dB |
| 50 Hz −6 dBFS, no GR | 100% | 0.011 / 0.037 dB | −52 / −43 dB |
| 1 kHz, about 10 dB GR | 25% | **0.13 / 0.32 dB** | −43 / −35 dB |
| 1 kHz, about 10 dB GR | 100% | **0.50 / 1.29 dB** | −31 / −23 dB |

- **The main audible effect is gain-reduction tracking.** The image leans by a
  fraction of a dB as it compresses, which is what matching tubes is for.
- Unit 1 at 25% (the default) is 0.07 dB apart under 10 dB of GR.
- No measurable CPU cost.

## Parameters and workbench

- **Unit workbench,** the sixth stage, saved as `UNIT_VOICING`:
  - **Amount:** 0–100%, default 25%.
  - **Unit number:** 1–1000, default 1.
  - **New unit** draws another number for the selected slot.
- **Sessions saved before the Unit stage** restore Amount 0, so they keep
  identical channels.
- The workbench stage buttons are now two rows of three.
- **The workbench panel** can now host one extra button for a stage's own
  action (`VoicingPanel::setExtraButton`).

## Tests

[ChannelMismatchTests.cpp](../tests/ChannelMismatchTests.cpp):
- reproducible parts, scaled by Amount, within 3 sigma, and nominal at 0;
- identical channels at 0, and a matched pair trimmed at rest and a fraction of
  a dB apart under GR;
- the same unit every time, and another unit differing;
- changing the unit without a step;
- defaults, the state round trip, older sessions, and the editor stage with New
  unit.

The side-signal meter test pins Amount 0: a matched pair leaks a little side
signal.

## Open

- Owner listening: matched pair against identical, and Amount 100%.
- **Not varied yet:** the timing network's capacitors, the coupling capacitors,
  and the power supply (the last part, which will interact with these).
- **Random per new instance** is possible if wanted. It is deterministic now so
  that instances compare.
