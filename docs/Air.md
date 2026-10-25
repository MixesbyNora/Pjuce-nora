# AIR: the 6BA6 split-load bloom stage

**Status:** live (2026-10-25). AIR defaults to 0%, which leaves the audio
untouched.

## Owner brief and decisions (2026-10-25)

**The owner's original AIR** (an earlier plugin) was a four-band multiband, mixed
in parallel:
- The lows were expanded very slightly.
- The mids were compressed at about 1.04:1 and the high mids at about 1.07:1,
  under half a dB.
- The 8–20 kHz air band was expanded heavily.
- The AIR knob (0–100%) was only a mix.

**For Lumiere:** no multiband and no conventional means. A tube adds air and a
touch of low expansion while slightly dampening the mids and high mids.

**Decisions:**
- **One expanding vari-mu tube, its own 12AL5 detector,** placed after the 5751
  and before the output tube.
- **A new tube, the GE 6BA6** remote-cutoff pentode (the Manley T-Bar tube).
  Datasheet download approved; saved as
  [GE-6BA6-1956.pdf](references/GE-6BA6-1956.pdf).
- **The circuit: a split-load bloom stage.** The first idea, mid-band negative
  feedback, was dropped and the owner approved the change. A broad feedback
  network cannot separate the bands sharply enough: at +5 dB of air it dragged
  the lows up 2.5 dB and the mids 1.2 dB.
- **An Air tube workbench stage** with voicing controls.

## The 6BA6

[TriodeModel.h](../source/modules/TriodeModel.h) `RemoteCutoffPentode`,
`ge6ba6`:
- **Model:** plate current against grid 1 at a 100 V screen, with the plate above
  its knee. The plate resistance, about 1 MΩ, is far above any load here.
- **Form:** three sections in parallel, as for the 6386:
  Ia = Σ C_k·softplus(a_k + b·Vg1)^ex.
- **Fitted to:**
  - the p5 transconductance curve, 14 digitized points from −31 to −3.5 V;
  - the p2 class A1 point: 4400 µS and 11 mA at −0.75 V (250 V plate, 100 V
    screen, 68 Ω).
- **Error:** **1.75% RMS** in gm. It gives 40 µS at −20 V, as p2 states, and
  15 mA at 0 V, as on p4.
- **The remote-cutoff tail** comes out as a near-exponential section.

## The circuit (inferred; [AirStage.h](../source/dsp/AirStage.h))

```
signal --+---------------------------------------------------(+)--> output stage
         |                                                     ^
         +-- 6BA6, bias warmed by its detector                 |
         |     cathode (in phase): air high-pass (2nd order) --+  x AIR
         |                         + low-pass (1st order)  ----+
         |     plate (inverted):   mid band-pass ------------- -
         +-- matched reference section at rest bias, subtracted (a bridge)
```

- **At rest:** the tube sits at −8 V, about 300 µS, in the curve's gentle upper
  part. A matched reference section at the same bias is subtracted, so the stage
  adds **exactly nothing**: about 10⁻⁸ dB, tested. Both sections' quiescent
  currents are balanced out, so the bias moving never thumps.
- **Warming:** a 12AL5 detector reads the stage's input through a first-order
  1 kHz high-pass (presence weighting). Attack is 2 ms and release 150 ms.
  - The bias rises from −8 V to full bloom at −1 V (about 4 mS), about 12 dB
    over the Bloom threshold.
  - The curve's top softly limits it beyond that, at −0.5 V at most, with no
    grid current.
  - The detector reuses the compressor's 12AL5 networks, unlinked: each channel
    has its own, so M/S gets Mid and Side air.
- **The loads,** all driven by the difference current:
  - **Cathode, air:** a second-order high-pass at Air frequency. Below its
    corner its leakage is out of phase, so as the tube warms it also dips the
    high mids, most near the corner and less lower down. This is the owner's
    "high mids slightly more than mids".
  - **Cathode, low:** a first-order 90 Hz low-pass, the hair of low expansion.
  - **Plate, mids (inverted):** a 1.5 kHz band-pass (Q 0.7), the mid dip.
- **AIR** blends the stage in, as the original's mix knob did. At 0%, processing
  stops: the audio is bit-identical and the stage returns to rest.
- **Grid level:** 0.5 V peak per full-scale unit. The warmed section's curvature
  adds a little even-harmonic sheen.

## MEASUREMENT

The stage alone at 192 kHz, defaults, AIR 100%. A 4 kHz tone warms it, and
−40 dBFS probes give each region's change:

| 4 kHz level | Bloom | 80 Hz | 1 kHz | 2.5 kHz | 6 kHz | 15 kHz |
|---|---:|---:|---:|---:|---:|---:|
| −60 / −30 dBFS | 0 | 0 | 0 | 0 | 0 | 0 |
| −24 dBFS (at threshold) | 0.008 | 0 | 0 | −0.01 | −0.01 | **+0.04** |
| −18 dBFS | 0.052 | +0.02 | −0.02 | −0.04 | −0.09 | **+0.26** |
| −12 dBFS | 0.466 | +0.18 | −0.15 | −0.38 | −0.73 | **+2.38** |
| −6 dBFS (near full) | 1.341 | **+0.53** | **−0.43** | **−1.12** | **−1.30** | **+6.17** |

- **It expands smoothly:** the air rises with level and the mids and high mids
  dip with it, all from one tube warming.
- **No thump:** after a loud burst, silence differs from AIR off by under
  3 × 10⁻⁶.
- **Sweeping AIR** adds no step.
- **CPU:** the whole plugin goes from 20.4% (AIR 0%) to 22.6% (AIR 100%). The
  detector solves each channel's network separately when unlinked, a fast path
  that also speeds the compressor's Unlinked modes.

## Parameters and workbench

- **AIR** (`air`): 0–100%, default 0%, version hint 13, appended. 35
  parameters.
- **Air tube workbench,** the seventh stage, saved as `AIR_VOICING`. Older
  sessions load its defaults.

| Control | Range | Default |
|---|---|---|
| Air frequency | 5–16 kHz | 9 kHz |
| Air bloom (air lift at full bloom) | 0–12 dB | 6 dB |
| Mid dip | 0–3 dB | 0.3 dB |
| Low lift | 0–3 dB | 0.7 dB |
| Bloom threshold | −40 to 0 dBFS | −24 dBFS |

- **Workbench stage buttons:** rows of three in signal order. Input xfmr, Gain
  tube, Air tube; Output tube, Output xfmr, Detector; Unit.
- **Panel fixes:**
  - Sliders take their decimals from the step. JUCE's own estimate overflowed
    for steps above about 200 (9000 Hz showed seven decimals).
  - The status line always shows; the hint takes what space is left.

## Tests

[AirTests.cpp](../tests/AirTests.cpp):
- the 6BA6 fit against the sheet;
- untouched at rest and bit-exact when off;
- the bloom pattern, its growth with level, and the mix;
- no thump;
- the parameter, workbench round trip, editor stage and smooth automation.

## Open

- Owner listening and voicing.
- **Inferred values:** the rest and full bias, the 12 dB bloom span, the 1 kHz
  presence weighting, the detector times, the 1.5 kHz mid load and the grid
  level.
