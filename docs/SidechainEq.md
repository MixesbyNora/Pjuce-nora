# USER sidechain EQ

**Status:** live (2026-12-27). The eighth position of the Filter knobs. The panel is in
[ui/Fold-Out-Panels.md](ui/Fold-Out-Panels.md).

Owner's brief: nothing special, no emulation, just filters that are very light on CPU. It
shapes only the detector's copy of the signal; the sound itself never passes through it.

## Bands

| Band | Shape | Range | Default |
|---|---|---|---|
| HP | high-pass, 12 dB/octave | 20 Hz-20 kHz, Q 0.1-10 | off, 40 Hz, Q 0.71 |
| 1-6 | low shelf, peak or high shelf | same, ±12 dB | on, peak, 0 dB, Q 1.00 at 100, 250, 600, 1800, 4500 and 10000 Hz |
| LP | low-pass, 12 dB/octave | as HP | off, 16 kHz, Q 0.71 |

- **Filters:** the fixed modes' RBJ filters in state-variable form, in double precision
  ([SidechainEqFilter.h](../source/dsp/SidechainEqFilter.h)).
- **CPU:** a band that is off or at 0 dB is skipped, and a flat EQ passes the signal through
  exactly. All eight bands on both channels add about 0.8% of one core at
  48 kHz (the whole plugin takes about 28.6%).
- **Changes glide** over 10 ms, and switching a band fades it in or out. Every step on the way is
  an ordinary filter. In a simulation of 3,000 random changes, 99% stayed within 0.1 dB of the
  settings involved and the worst passed them by 3.5 dB (a high-pass moved a long way at once).
  Blending biquad coefficients, tried first, rang up to 33 dB too loud for a moment, which the
  detector would have compressed. Choosing USER starts it afresh, as the fixed
  modes do.

## Channels

- Each channel has its own set. **SC EQ Link** on (the default): channel 1's serves both.
- The panel's link key copies first. Unlinking gives channel 2 channel 1's, so nothing jumps.
  Linking from R/S gives channel 1 channel 2's, so both get the one on screen, its Filter
  position included. A host changing SC EQ Link itself copies nothing.
- Linked, the panel shows USER as soon as either channel is on it.
- It is separate from Ctrl Link, which copies the Filter position, USER included, as before.

## Parameters

Appended last, version hint 17: `scUser`, `scUser2`, `scEqLink`, then each channel's bands
(`scEqBand1Freq`, `scEq2BandHPOn`...), 75 in all.

**Why USER is a switch of its own:** hosts record a choice's automation as 0 to 1. An eighth
`scFilter` choice would have moved the seven recorded ones (Tilt Wide would play back as Tilt
Focused). So `scFilter` keeps its seven, and USER lies over it. The knob and the dropdown
show them as one control of eight positions.
