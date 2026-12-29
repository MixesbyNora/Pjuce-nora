# Channel mode: stereo linking, M/S, and per-channel controls

**Status:** live (2026-10-24).

## Owner decisions (2026-10-24)

- **Six channel modes:** L/R Linked, L/R Unlinked, L/R Variable, M/S Linked,
  M/S Unlinked, M/S Variable. Default **L/R Linked** (the previous behaviour).
- **Stereo Link** (0–100%, default 100%) works in the Variable modes only.
- **Per-channel compressor controls,** the analog mockup's set: Input,
  Threshold, Attack, Release, SC Filter, FB/FF and Makeup; later also Calibration and
  [DC Threshold](DcThreshold.md). Channel 2 is Right, or Side in M/S.
  - Global: Release Mod, Headroom, the Amounts, IN/OUT, Mix and
    LFM.
- **Control Link** (default on): moving one channel's control moves the other by
  the same amount, so an offset is kept.
- **The M/S matrix sits around the whole analog chain,** like a hardware M/S
  mod. Channel 1 is Mid and channel 2 Side through the input iron, gain tubes,
  5751, output tube and iron, and the L/R mismatch acts on M and S.

## Linking

**12AL5** ([AnalogDetector.h](../source/dsp/AnalogDetector.h)):
- **Each channel has its own diodes and timing network,** with its own Attack
  and Release.
- **The link is a resistor between the two control nodes:**
  - Linked shorts them (10⁻⁶ of the networks' DC resistance).
  - Unlinked opens them.
  - Variable k passes k of one channel's control voltage to the other in steady
    state: R_link = R(1 − k)/k.
- **Solved per sample:** backward Euler on all four capacitors with the diodes
  linearized, a 4×4 system.
- **Attack recalibrated** (Ra·C = 2.5 × Attack, from 5×): one channel's diodes
  now charge its own network. Before, both channels' diodes charged one shared
  network. Mono material behaves as before, and the detector tests hold.

**Digital law** ([StereoCompressor.cpp](../source/dsp/StereoCompressor.cpp)):
- Each channel has its own gain computer and envelope.
- The link moves each channel's target gain reduction toward the louder
  channel's before its envelope: target + k·(loudest − target).
- With identical controls, L/R Linked is **bit-exact** to the previous shared
  detector. The golden reference tests pass unchanged.

**MEASUREMENT** (a 1 kHz tone in the left channel only, 16 dB over threshold,
right silent):

| Mode | Digital: L / R GR | 12AL5: L / R GR |
|---|---|---|
| Linked | 6.5 / 6.5 dB | 9.0 / 9.0 dB |
| Unlinked | 6.5 / 0 dB | 9.7 / 0 dB |
| Variable 50% | 6.5 / 3.3 dB | 9.4 / 3.9 dB |

With the 12AL5 linked, the loud channel compresses a little less than when
unlinked: its charge is shared with the partner's network, as in hardware.

## M/S

[BaSignalPath.cpp](../source/dsp/BaSignalPath.cpp) `processAnalog`:
- **The matrix is a rotation by up to 45°,** scaled so a mono signal keeps its
  level: M = (L + R)/2 and S = (R − L)/2. It is exactly identity in L/R.
- **A mode change ramps the angle over 20 ms,** and the matrix stays invertible
  throughout. The decoder uses each sample's own encoding angle, delayed by the
  region's latency, so it is exact even mid-change.
- **Tested:**
  - A neutral chain in M/S equals L/R within 3 × 10⁻⁸.
  - Mono stays mono through the compressing chain in M/S.
  - Side alone follows channel 2's controls.
  - A mode change adds no click: the largest step is 1.17× steady, from the
    levels re-settling.

## Control Link

[ControlLinkController.cpp](../source/ControlLinkController.cpp):
- **How it moves the partner:** parameter callbacks record deltas lock-free. A
  60 Hz message-thread timer moves the partner control with host gestures, as
  the IN/OUT link does. SC Filter, a choice, is copied.
- **The audio does not wait for the timer.** While linked, the audio thread
  takes channel 2 as channel 1 plus the kept offset, clamped. Linking is
  therefore immediate and deterministic, also offline.
- **The offset** is captured when linking and when a session loads. It
  survives clamping: drive a channel into the end of its range and back, and
  the offset returns. It is saved with the session (`CONTROL_LINK`).

## Compression OFF and Comp Mix

**Status:** live (2026-12-18), in
[StereoCompressor.cpp](../source/dsp/StereoCompressor.cpp).

**OFF** (one switch per channel, beside its VU meter):
- **It removes that channel's gain reduction and nothing else.** Input Level,
  Makeup, the gain tube at idle and the 5751 stay in, like a hardware unit with
  its sidechain disconnected. The channel's meter reads 0.
- **The channel also leaves the stereo link,** so the other one compresses on its
  own signal alone, exactly as in Unlinked. Mid-only or Side-only compression
  therefore works in every M/S mode.
- **Control Link moves both** when one is clicked on the panel (owner, 2026-12-29); switch it off
  to compress only one channel. The parameters themselves are not linked, so sessions and
  automation with one channel OFF stay as they are.
- **It fades over 20 ms.** The detector keeps running while OFF, so switching back
  on returns to the right gain reduction at once.

**Comp Mix** (one knob, default 100%) blends the compressor with its clean input:
- **The clean side is taken before Input Level** and has no Makeup or gain tube
  color. At 0% the compressor is out of the path. The 5751, AIR, the output tube
  and both irons still process the blend.
- **The two sides stay aligned,** because the gain cell has no memory: 50% is
  exactly the average of 0% and 100% (tested). At 100% the path is unchanged.
- The detector and the GR meter ignore Comp Mix.

**Parameters:** `compOff`, `compOff2` and `compMix`, appended with version hint 15
(39 parameters in all). Older sessions load with both channels on and 100%, so they
sound the same. Positions the panel saved while these controls did nothing are
ignored.

## Parameters

- **Appended with version hint 12:** `input2`, `threshold2`, `attack2`,
  `release2`, `makeup2`, `scFilter2` and `fbff2` (named "… 2"), plus
  `channelMode`, `stereoLink` and `controlLink`. 34 parameters in all.
  Existing indices are unchanged.
- **Older sessions** get channel 2 from channel 1, so they sound as before.
- **Two gain-reduction meters,** one per channel. They are titled Left and
  Right, or Mid and Side in the M/S modes, and the editor is 176 px wider for
  the second. `getGainReductionDb()` still reads the larger channel, and
  `getGainReductionDb (channel)` reads one (tested).

## CPU

Defaults, compression on, 48 kHz stereo:
- **12AL5:** 19.2% → 20.5%, from two diode solves and the 4×4 step.
- **Digital law:** 17.7% → 18.1%.
- M/S is slightly lower, since Side is mostly quiet.

## Tests

[ChannelModeTests.cpp](../tests/ChannelModeTests.cpp):
- the parameters;
- Linked, Unlinked and Variable on a one-sided signal, for both detectors;
- the M/S round trip, mono staying mono, and Side on channel 2's controls;
- independent controls;
- the control link's offset, clamping and both directions;
- older sessions and offsets surviving a reload;
- mode switching without a step.

## Open

- Owner listening, and the GUI for the paired controls.
- **Not per channel:** the voicing workbenches (one voicing for both channels)
  and the detector's Sidechain gain.
