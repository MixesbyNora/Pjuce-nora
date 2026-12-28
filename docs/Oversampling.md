# The oversampling menu

**Status:** live (2026-12-27). Top bar, first key.

## Owner decisions (2026-11-10)

- **AUTO** is the default: the engine's own amount, 4x at 44.1/48 kHz, 2x at 88.2/96 kHz
  and 1x at 176.4/192 kHz. It is bit for bit what the plugin did before the menu.
- **x1** is truly no oversampling: no filters and no latency.
- **x2, x4, x8, x16** multiply the host's sample rate by exactly that much.
- A choice covers the whole analog chain, detectors included, never one stage.

## What it changes

From x2 up the compression, level and harmonics stay the same (within 0.05 dB); only
aliasing, CPU and latency move. **x1 at 44.1/48 kHz also shifts the treble a little:** with
no room above the audio, AIR's 9 kHz filter ends up steeper and the detector can miss peaks
between samples. Measured at 12 kHz with AIR at 100 % and 48 kHz: 0.13 dB. By calculation
AIR's lift alone can differ by about 0.5 dB there, and 1.3 dB at 18 kHz with the workbench's
Air frequency at 16 kHz.

**MEASUREMENT** (Release, stereo, 5 kHz at -6 dBFS, 11 dB of gain reduction, every stage in,
AIR 50 %, Tube Drive 100 %; aliasing is everything under 20 kHz that is not a harmonic; CPU
is one core of the owner's Mac; `Tests "[.oversampling-report]"`). CPU is the default
settings of the time (both drives at 50 %, Headroom 14), then with AIR and heavy compression:

| Host rate | Choice | Latency (samples) | Aliasing | CPU |
|---|---|---:|---:|---:|
| 44.1 kHz | x1 | 0 | -74 dB | 6 / 6 % |
| | x2 | 69 | -93 dB | 12 / 13 % |
| | **x4, AUTO** | 78 | -111 dB | 20 / 22 % |
| | x8 | 81 | -120 dB | 37 / 43 % |
| | x16 | 82 | -127 dB | 72 / 83 % |
| 48 kHz | x1 | 0 | -79 dB | 6 / 7 % |
| | x2 | 39 | -102 dB | 12 / 13 % |
| | **x4, AUTO** | 48 | -114 dB | 21 / 23 % |
| | x8 | 51 | -121 dB | 39 / 46 % |
| | x16 | 52 | -128 dB | 77 / 90 % |
| 88.2 / 96 kHz | x1 | 0 | -93 / -102 dB | 11 to 13 % |
| | **x2, AUTO** | 11 | -111 / -115 dB | 19 to 23 % |
| | x4 | 20 | -120 / -121 dB | 36 to 46 % |
| | x8 | 23 | -127 / -128 dB | 71 to 90 % |
| | x16 | 24 | -133 / -134 dB | 141 to 179 % |
| 176.4 / 192 kHz | **x1, AUTO** | 0 | -111 / -114 dB | 19 to 23 % |
| | x2 | 11 | -121 dB | 36 to 46 % |
| | x4 | 20 | -127 / -128 dB | 72 to 91 % |
| | x8 | 23 | -133 / -134 dB | 143 to 181 % |
| | x16 | 24 | -139 / -138 dB | 283 to 359 % |

- **Over 100 % cannot play live:** x16 at 88.2 kHz and up, x8 at 176.4 kHz and up. Those
  are for offline export only. The menu does not stop anyone choosing them.
- **x16 at 44.1/48 kHz** takes most of a core by itself.

## Filters

The first 2x stage is the live relaxed design (docs/OversamplingOptions.md). The later
stages pass everything the first lets through, so each is shorter, and each stage's delay
is a whole sample on its own: dry, Mix and Delta stay sample-exact at every choice. Other
sample rates use the original steep design.

## Changing it while audio plays

`SwitchableSignalPath` builds a second, complete path off the audio thread and hands it
over. The audio thread fades the old one out (5 ms), swaps, lets the new one settle
silently (20 ms plus its latency) with the old one's gain reduction, AIR bloom and
workbench level match carried over, and
fades it in (10 ms). There is no click, lock or allocation, and never two paths' CPU.
The latency changes, so the host realigns the track; many restart the plugin for that,
and then it is simply prepared at the new choice. A change made while the audio is stopped
(`reset`) takes effect at once, without the fade.

**Not a host parameter:** it changes the latency, which hosts cannot automate. It is saved
with the session (`PANEL_SETTINGS`, `oversampling`, 0 to 5); sessions without it are AUTO.
