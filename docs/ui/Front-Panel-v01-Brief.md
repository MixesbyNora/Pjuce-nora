# Lumiere UI — front panel brief v01

**From:** owner decisions on the panel mockups, 2026-11-04 to 2026-11-10
**For:** a design pass for the first-release analog front panel
**Scope:** art and layout only. Do not modify plugin code, DSP, host parameters,
CMake files or installed plugins, and do not write into the plugin repository.
Claude will integrate the files once the owner approves them.

This is a **design-review pass**, like the v02 and v03 control rounds. The
deliverable is review renders and a layout for the owner. The plugin-ready
export comes in a later brief, in the format of Production Export v01.

## The reference

The owner's mockups are in `/Users/mixesbyrk/Pjuce-nora/docs/ui/mockups/`. They
are the reference for the look, but they were made before the controls were
final, so **this brief wins wherever they differ.**

| File | What it shows | Use |
|---|---|---|
| `08-dual-with-led-meters.webp` | Two channels, shared strip, LED meters | **The first-release panel** |
| `03-dual-with-shared-strip.webp` | The same, without the meters | Reference |
| `01-single-channel.webp`, `02-dual-channel.webp` | One and two channel plates | Reference |
| `04-…`, `05-…`, `06-rear-panel`, `07-component-view` | Visualizer, Sidechain EQ, rear panel, component view | **Not in this pass.** They come in later updates |

Keep the mockup's character: the black top bar, the brown channel plates with
rack screws, the backlit cream VU meters, the tube windows, and the ivory
condensed lettering.

## Fixed art: do not change

The three approved controls stay exactly as approved: the **main knob v03,** the
**secondary knob v03** and the **recessed switch v03.** Use them as they are,
at their approved sizes. Section 4 asks for two smaller framings of the same
art. Those are new renders of the approved scenes with a different camera
framing only.

## 1. Canvas and size

- **Logical size:** **1320 × 672 px** for the whole plugin window, top bar
  included. Render review images at **2×** (2640 × 1344).
- **Approved control sizes in logical px:** main knob cell 96 (body about 80),
  secondary knob cell 96 (body about 58), recessed switch cell 64 (opening 44).
  The panel is laid out around these. Scale nothing else to make them fit.
- If the layout below cannot fit at 1320 × 672 without crowding, propose a size
  and say why. The window will later become resizable, so this size is the 100%
  view.

## 2. Layout

Top to bottom, as in mockup 08:

**Top bar**, black, left to right:
1. The **BA** badge and the **LUMIERE — BEYOND ANALOG** wordmark.
2. **Oversampling menu**: a dropdown that reads **AUTO** by default. The menu
   lists AUTO, x1, x2, x4, x8 and x16. This replaces the mockup's OFF button.
3. A divider, then **LFM** and **HR**, two pill buttons.
4. The **LR · M · S · D** segmented monitor selector.
5. A divider, then **IN**, a **link symbol**, **OUT** and **MIX.** The link
   symbol replaces the mockup's IND button: it links IN and OUT and glows when
   on.
6. The **power button** at the far right. It bypasses the whole plugin and
   glows orange when the plugin is active.

IN, OUT, LFM, HR and MIX are continuous controls. Clicking one opens a small
**popover** below it holding one secondary knob and its value. Design that
popover.

**Two channel plates,** identical, channel 1 above channel 2. Left to right:

| Control | Art | Legend |
|---|---|---|
| Input Level | main knob | −12 to +12 dB: −12, −8, −4, 0, +4, +8, +12 |
| Calibration | **trim pot,** new (section 4) | none, or a small CAL |
| Threshold | main knob | **0 to 10,** numbered 0–10 |
| Tube window and LED | new (section 3) | none |
| Attack | **small knob,** new framing | 0.2 to 30 ms: .2, .5, 1, 2, 5, 10, 30 |
| Release | small knob | 50 to 2000 ms: 50, 100, 200, 500, 1k, 2k |
| Filter | main knob, 7 detents | OFF, 80 HZ, 120 HZ, then 4 curve icons |
| FB/FF | main knob | FB, 50/50, FF |
| Makeup | main knob | 0 to +24 dB: 0, 6, 12, 18, 24 |
| VU meter | new (section 3) | standard VU face |
| Meter switches | **mini toggle,** new framing, 4 in a column | GR, IN, OUT, OFF |

- Each plate has a small **channel name** at its left edge. The plugin writes
  "L" and "R", or "M" and "S" in the Mid/Side modes, so leave room and do not
  bake a letter.
- The **Filter** icons stand for, in order: Tilt Wide, Tilt Focused, Band 730 Hz
  and Custom. The mockup's four icons are a good start. Deliver them as SVG.
- **The meter switches:** GR, IN and OUT choose what the VU shows, so only one
  is up at a time. OFF bypasses that channel's compression, so in the Mid/Side
  modes a user can compress only Mid or only Side. This replaces the mockup's
  COMP IN switch.

**Shared strip,** below the channel plates. Left to right:

| Control | Art | Legend |
|---|---|---|
| CH MODE | secondary knob, 6 detents | L/R LINK, L/R UNLINK, L/R VAR, M/S LINK, M/S UNLINK, M/S VAR |
| Stereo Link | secondary knob | 0 to 100% |
| DC Threshold | secondary knob | 0 to 10 |
| Release Mod | secondary knob | 0 to 100% |
| AIR | secondary knob | OFF to 100% |
| Comp Mix | secondary knob | 0 to 100% |
| Tube Mix | secondary knob | 0 to 100% |
| Xfrm Mix | secondary knob | 0 to 100% |
| Xfrm Out, Tube Out | recessed switch, 2 | XFRM OUT, TUBE OUT |

- **Stereo Link** is only active in the three VAR modes. Show how it looks when
  inactive: dimmed legend, or a small unlit lamp. Propose one.
- **New since the mockups:** Stereo Link, Tube Mix and Xfrm Mix. The mockup's
  SAT MIX is now two knobs, Tube Mix and Xfrm Mix, and COMP IN is gone.
- **Ctrl Link has no place in the mockups.** It links the two channels' controls,
  keeping any offset between them. Propose a place, for example a link toggle
  between the two plates near the left edge.

**LED meter bay,** at the bottom: four segment rows labelled **IN L, IN R,
OUT L, OUT R**, and a dB scale of −60, −48, −36, −24, −18, −12, −6 and 0.
Green, then yellow, then red, as in the mockup.

## 3. New display elements

Every element below is drawn by the plugin as layers, so it can move.

- **VU meter.** The bezel, cream face and markings can be static. The **needle**
  is a separate layer that the plugin rotates around a pivot you specify, so
  deliver it at rest (pointing at −20) with the pivot point. Put any **glass and
  glare** on a third layer, drawn over the needle. The face stays backlit and
  warm, as in the mockup.
- **Tube window.** The tube glows **brighter with gain reduction.** Deliver a
  base layer with the tube unlit and the window glass, and a **glow** layer at
  full brightness. The plugin fades the glow in from 0 to 100%. At 0% the tube
  must still look like a real tube with warm heaters, not a dead one.
- **Saturation LED,** next to each tube window. It shows how hard the
  saturation stages are hit, moving through **green, orange and red.** Deliver
  the lens unlit, plus lit green, lit orange and lit red. The plugin crossfades
  between neighbouring colours, so all four must line up exactly.
- **LED meter segments:** one segment unlit, and lit in green, yellow and red.
  The plugin draws the rows from these, so give the segment size and spacing.
- **Buttons:** for each top-bar button style (pill, segmented group, link
  symbol, power, dropdown), show the **off** and **on** states, and a
  **hover** state if you think it helps. On means lit, as in the mockup's MIX
  and power buttons.

## 4. New framings of the approved art

Same scenes, materials and light as the approved v03 art, only the camera
framing changes. Keep the same frame conventions as Production Export v01.

- **Small knob:** the secondary knob at about **0.75×** its approved size,
  body about 44 logical px. For Attack and Release.
- **Mini toggle:** the recessed switch at about **0.6×**, opening about 26
  logical px. Four must stack beside a VU with their labels. If the lever stops
  reading clearly as up or down at that size, flag it.
- **Trim pot:** a new small control for Calibration, like the silver button in
  the mockup. A round silver trimmer with a screwdriver slot or a short
  pointer, about **20 logical px** across. It turns, so it needs the same
  129-frame travel as the knobs. Match the light and materials of the approved
  controls.

## 5. Lettering

**The plugin draws every legend, scale and label itself,** so no text is baked
into the panel art except the BA badge and the LUMIERE wordmark. This keeps the
scales accurate when a range changes.

- Choose a **condensed typeface** close to the mockup, with a licence that
  allows embedding in a commercial plugin, such as the SIL Open Font License.
  Name it and include the font file and its licence.
- Give the ivory colour, and a size in logical px for each kind of text:
  control names, scale numbers, top-bar buttons and the channel names.
- For every knob, give the **scale geometry:** the radius of the dots and of
  the numbers, and the dot size. The plugin places them at the right angles.
  The knob travel is −135° to +135°, as in the approved art.
- In the review renders, draw the legends from the tables above in that font,
  to show how the panel will look. Place uneven scales such as Attack and
  Release by eye: the plugin will place them exactly.

## 6. Deliverables

`Lumiere-UI-Front-Panel-v01-Handoff.zip`, containing:

1. **`panel-default.png`:** the whole panel at 2×, built from the separate
   layers, with every control at its default and the meters at rest.
2. **`panel-working.png`:** the same panel while compressing hard: needles
   moved, tubes glowing, LEDs orange and red, some buttons on, the M/S VAR mode
   with Stereo Link active, and a popover open.
3. **`panel-1x.png`:** the default panel at 1×, to check small text and the
   mini toggles at real size.
4. **`elements.png`:** a sheet of every new element and state from sections 3
   and 4, at 2× and enlarged.
5. **`layout.json`:** for every control and display element, its id, art,
   centre and bounds in logical px, and for knobs the scale geometry. Use these
   ids: `input`, `calibration`, `threshold`, `attack`, `release`, `scFilter`,
   `fbff`, `makeup`, each with a `2` suffix for channel 2, then `channelMode`,
   `stereoLink`, `dcThreshold`, `releaseMod`, `air`, `compMix`, `tubeMix`,
   `xfrmMix`, `xfrmOut`, `outputTubeOut`, `controlLink`, `oversampling`, `lfm`,
   `headroom`, `monitor`, `inGain`, `ioLink`, `outGain`, `mix`, `bypass`. Give
   the meters, meter switches, tube windows and LEDs ids of your choice.
6. The typeface file and its licence, the Filter icons as SVG, the source scenes
   and a `README.md` and `HANDOFF-FOR-CLAUDE.md` that list what is open or only
   partly landed.
7. A fresh `SHA256SUMS.txt`.

## 7. Open points to flag, not decide

- Anything in this brief that fights the mockup's look.
- Whether the 1320 × 672 size works, or what you propose instead.
- Where Ctrl Link goes, and how an inactive Stereo Link looks.
- Whether the mini toggle still reads at 0.6×.
