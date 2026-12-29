# The meters

**Status:** live (2026-12-29).

## The meter strip

The strip along the bottom has two sizes. The **+** key at its left
opens the taller one and turns into **−**, which closes it. The session remembers which is open.

**Plain:** four rows, IN L, IN R, OUT L and OUT R, from -60 to 0 dBFS.

**Taller** (`TallMeters`, 80 px more; whatever folds out below moves down):

- The same four rows with bigger segments, each with its **PEAK**: the highest sample peak in
  dBFS since the numbers were last clicked. A click on any of them clears all four. Above 0 dBFS
  the number is red. They count while the strip is closed too, but not while the window is.
- **GR L and GR R** (GR M and GR S in the M/S modes): each channel's gain reduction, the same
  reading as the tubes and the VU meters'. The bar grows from 0 dB at the right, three
  segments per dB, to 24 dB; the number (**NOW**) goes on beyond. The number keeps the deepest
  reading for 0.4 s, so that it can be read.
- IN and OUT are always left and right, in every mode.
- Bypassed, the bars are dark; the peaks stay, and nothing bypassed is counted.

**Art:** ours, from Codex's scene: its tray, bed and segments made bigger by `tall_meters()` in
`tools/panel-art/render_parts.py`, from `tall_meters` in `panel-layout.json`. Its words are printed
like the rest; the plugin writes only the numbers.

## The VU meters

The needle and the print agree within 0.15 degrees at every number (measured 2026-12-29). GR reads
down from 0; IN and OUT read +4 dBu as 0 VU.

- **The switches** (GR, IN, OUT and OFF): with Control Link on, a click moves both channels' (owner,
  2026-12-29). Off, each meter has its own. Linking moves nothing by itself; the next click does.
- **Nothing is missed:** the panel looks 30 times a second and gets the deepest gain reduction
  since its last look (`readGainReductionDb()`), not only the latest block's. This feeds the
  needle, the tubes' glow and the strip's GR alike.
- **GR:** the needle goes to the deepest point quickly, holds it for 0.1 s and returns like a VU
  meter's (`VuNeedle`). With a VU meter's 300 ms both ways, as before, drum hits of 14 dB showed
  as 6 to 10.
- **IN and OUT** keep a VU meter's 300 ms, so short peaks read low on purpose; PEAK shows those.
  Silence leaves the needle on its stop, so it moves off at once.
- **Large buffers:** when no new block has come since the last look, the readings stay instead of
  dropping. Without any for 0.3 s, the levels fall to silence.
