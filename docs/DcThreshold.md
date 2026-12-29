# DC Threshold

**Status:** live (2026-12-29); the owner has heard the ranges and approved them.

## Owner decisions (2026-12-29)

- **Works like the UnFairchild's:** one control moves the knee, the ratio and how sensitive
  Threshold is. Clockwise is a harder knee, a higher ratio and a less sensitive Threshold.
  Fully left is the softest, lowest and most sensitive (UnFairchild 670M manual, front panel
  item 14).
- **5 is the sound without it,** exactly. New sessions and older ones open there.
- **One per channel,** moved together by Ctrl Link like the other compressor controls.
- **On the panel:** a screwdriver trim above CAL, so the channel rows give up no room. Its value
  pops up above it while it is moved. The big knob it had in the shared strip is gone, and
  Release Mod to Xfrm Drive spread out over the space. Calibration has the same pop-up, a little
  narrower to clear the numbers beside it (owner, 2026-12-29); both are placed by the layout's
  `value_tag`.

## How it works

`sidechainBias` in [CompressorParameters.h](../source/CompressorParameters.h) turns the dial
into two changes to the [12AL5 detector](Detector.md):

| Dial | Delay bias | Sidechain gain | Threshold moves by |
|---|---:|---:|---:|
| 0 | −12 dB | −3 dB | −9 dB |
| 5 | 0 | 0 | 0 |
| 10 | +12 dB | +3 dB | +9 dB |

- **The bias makes the knee and ratio.** In feedback, the output over the threshold is
  1 + V / bias, with V the control voltage the gain tubes need for that much reduction. A small
  bias lets the output rise a lot for a little reduction; a large one hardly at all. Nothing
  is a ratio: it still rises with gain reduction, and still falls as Threshold is turned up.
- **The gain keeps it a control of its own.** The bias alone would be the same as Threshold.
- **The gain tubes' own bias is not touched,** so the tube colour stays as it is for a given
  reduction.
- **Digital law:** ratio 2:1 to 8:1 around its 4:1, knee 15 to 2.4 dB around its 6 dB, and the
  same Threshold shift.
- **The Compression Visualizer's threshold line** moves with it.

## Measurements

12AL5, FB, 5670, Threshold −20 dB, 1 kHz, gain reduction in dB by input level:

| Dial | −20 dBFS | −14 dBFS | −8 dBFS | Ratio 5 dB over the start | 13 dB over |
|---|---:|---:|---:|---:|---:|
| 0 | 3.3 | 6.3 | 10.0 | 1.5 | 2.1 |
| 2.5 | 2.2 | 5.4 | 9.4 | 1.9 | 2.9 |
| 5 | 0.3 | 3.7 | 8.0 | 2.7 | 4.4 |
| 7.5 | 0 | 1.1 | 5.6 | 4.3 | 7.0 |
| 10 | 0 | 0 | 2.4 | 7.1 | 11.6 |

- **Why 9 dB of Threshold:** at 6 dB, the softer ratio undid the lower start, and turning down
  from 2.5 to 0 compressed no more.
- **At Threshold 0,** a dial below 5 brings the start under 0 dBFS (−9 dBFS at 0), so loud
  peaks compress a little. At 5 and above nothing does.
- **With no signal,** the diodes' contact potential holds the gain down slightly once the bias is
  nearly gone: 0.44 dB at dial 0 with Threshold at −30 dB, nothing at −20 dB.
- **Moving it is smooth:** it changes what the diodes charge toward, so the gain moves no faster
  than the detector's own attack.

Tests: [DcThresholdTests.cpp](../tests/DcThresholdTests.cpp).
