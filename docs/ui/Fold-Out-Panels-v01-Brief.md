# Lumiere UI: fold-out panels brief v01

**For:** Codex
**Make:** the **Compression Visualizer** and the **Sidechain EQ**, two panels that appear
below the LED meters, and a **PANELS** menu in the top bar that shows or hides them. All
are built into the existing studio scene.
**Don't touch:** the plugin repository, plugin code or installed plugins. Claude does the
integration.

**Start from** `Lumiere-default.blend` and `Lumiere-working.blend` in
`Lumiere-UI-Studio-Recessed-Tubes-v01.zip`, the version now in the plugin. Work on copies.

**References** in `/Users/mixesbyrk/Pjuce-nora/docs/ui/mockups/`:
`04-full-visualizer-and-eq.webp` (both open) and `05-sidechain-eq-open.webp`. Use them for
the layout and contents. For materials, light and finish, match the studio scene, not the
mockups. Where the mockups and this brief differ, this brief wins.

## 1. Same look as the rest of the unit

This matters most. The panels should look like they were always part of this unit, built
by the same maker and photographed in the same shot.

- **Reuse the scene's own materials, unmodified:**

  | Part | Material |
  |---|---|
  | Panel plates | `01 • Fired umber / powder enamel` |
  | Side rails, graph frame | `02 • Graphite / anodized` |
  | Graph window | `03 • Black nickel`, like the LED meter bed |
  | Seams and gaps | `04 • Recess` |
  | Buttons | `05 • Obsidian keys`, with `08 • Pressed steel` rims, `07 • Burnished brass` when lit |

- **Copy the existing parts:** the same rack screws, side rails, seams between plates,
  bevels and button construction. The three knobs are the scene's secondary knob (Attack,
  Release), scaled down if needed. No new knob or button style.
- **Same lettering:** Barlow Condensed Medium, all caps for names. Panel titles and
  control names 13 px, buttons 11.5 px, scales 11 to 12 px. Ivory `#E8DCC0`, meter-style
  scales `#9E8F76`, lit text amber `#E5A652`, inactive text `#7A6D59`.
- **Same light and camera.** Don't add, move or change any studio light, the camera's
  position or lens, or the color settings. The existing light already covers the new area
  evenly; this was tested with blank plates.
- **Warm, restrained color.** The graphs should look like a lit instrument in the same
  family as the VU meters and LEDs, not a computer screen. The mockup's eight band colors
  stay recognizable, but softened to sit with the brown and brass. No neon, no blue-black
  backgrounds, no pure white.

## 2. Size and position

All sizes are in panel pixels: 1 px = 1 scene unit, and review pictures are rendered at 2×.

| | Size |
|---|---|
| Existing unit | 1320 × 672, unchanged except for the new menu button |
| Compression Visualizer | 1320 × 164 |
| Sidechain EQ | 1320 × 220 |

- The Visualizer sits directly under the LED meters, and the EQ under the Visualizer. With
  the Visualizer hidden, the EQ moves up into its place.
- **A hidden panel is gone completely:** the window gets shorter, and with both hidden the
  unit looks as it does today. The PANELS menu is the only way to show or hide them, so
  **leave out the mockup's open/close arrows.**
- If a panel feels cramped, propose another height, but keep them compact. The whole
  window is already 1,056 px tall with both open.
- **Each panel is a complete slice of the unit,** with its own piece of both side rails,
  its screws and the seam above it, so any combination of shown and hidden stacks cleanly.

## 3. What goes on them

**PANELS menu, in the top bar**
- A dropdown button reading **PANELS**, directly left of the oversampling (AUTO) menu, in
  exactly the same style and size: 90 × 26, centered at x 295, y 24.
- Its list drops down like the oversampling list, with the same plate and rows, but wide
  enough for the names. Two rows for now: **COMPRESSION VISUALIZER** and **SIDECHAIN EQ.**
  Each has a small lamp or tick that shows whether that panel is visible. Both can be on at
  once, and more rows may come later.

**Compression Visualizer**
- Title at the left. At the right: a small **BOTH · L/M · R/S** selector.
- One wide graph. Left scale 0 to −48 dB (level), right scale 0 to 20 dB (gain
  reduction), 30 seconds across.
- **INPUT** as a filled cream shape, **OUTPUT** as a sage line over it, and
  **GAIN REDUCTION** as an orange line hanging down from the top. A small key names them.

**Sidechain EQ**
- Title at the left, then a **dropdown** in the style of the top bar's AUTO menu. It lists
  OFF, HP 80, HP 120, TILT WIDE, TILT FOCUSED, BAND 730, CUSTOM and USER.
- **Right beside that dropdown, three buttons in a row: L/M, the link symbol, R/S.** The
  link is the same chain symbol and button as between IN and OUT in the top bar, and sits
  in the middle of the other two.
- One wide graph: 20 Hz to 20 kHz, ±12 dB, with a brighter 0 dB line.
- Below it, eight band buttons, **HP, 1, 2, 3, 4, 5, 6, LP**, each with its own small
  colored lamp.
- Three small shape buttons for the selected band: **low shelf, peak, high shelf.** The
  mockup has no place for these. Only bands 1 to 6 use them.
- **FREQ, GAIN** and **Q** knobs, each with a small dark readout window beside it.

**States to design**
- **The channel buttons, linked:** link, L/M and R/S all lit, because one EQ serves both.
  **Unlinked:** link dark, and only the channel being edited lit.
- Buttons: off, lit and hovered, as in the top bar. Band buttons also need *selected*
  (brass rim, as in the mockup) and *switched off* (lamp dark).
- GAIN and the shape buttons **inactive**, for HP and LP. All the band controls inactive,
  for when a fixed curve is chosen instead of USER. Dim them as Stereo Link is dimmed now.

## 4. How it will work in the plugin

The plugin shows **pictures** of the hardware and **draws** only what is live on top.

| Part of the picture (you model it) | Drawn live by the plugin (you style it) |
|---|---|
| Plates, rails, screws, seams | Input, output and gain reduction traces |
| Graph windows, grid lines, scale numbers | EQ curve, band color fills, band dots |
| Titles, button names | Numbers in the readout windows |
| Knobs in every position, buttons in every state | |

What that means for the art:

- **Claude renders the pictures from your scene,** one small crop per knob position and
  button state, so please don't export sprites or knob frames. A clean scene is the
  deliverable.
- **Leave the graph windows empty in the default scene:** background, grid and scales
  only. No glass, glare or reflections across them, because the plugin draws the traces on
  top and the glare would end up underneath. A soft shadow at the window's edge is good.
- **Traces and curves must be simple to draw,** because they redraw many times a second
  and must stay smooth: solid or gradient fills, plain lines, and at most one wider,
  fainter line behind a line for a glow. No blur, bloom, particles or texture.
- **The Visualizer scrolls,** with the newest sound at the right edge. It shows levels
  over time, not the raw waveform.
- **The EQ only shapes what the compressor listens to,** never the sound itself. Users
  drag a dot for frequency and gain, use the scroll wheel for Q, or select a band and turn
  the knobs. The curve is calculated from the real filters. The band dots sit on it, and
  need a normal, a hovered and a selected look.
- **Linked, one EQ serves both channels. Unlinked, each channel has its own:** L/M shows
  and edits the Left or Mid one, and R/S the Right or Side one. This link belongs to the EQ
  and is separate from Ctrl Link on the left rail.
- **USER is a new, eighth position on both Filter knobs.** In the review pictures, show
  where its mark would go. Turning a knob to USER does not open the EQ panel; that is done
  only from the PANELS menu.
- **The PANELS menu changes the window's height,** nothing else. Showing or hiding a panel
  never changes the sound.

## 5. Scene setup

- **One root empty per panel:** `PANEL visualizer` and `PANEL sidechainEq`, with everything
  on that panel parented to it. The EQ sits higher when the Visualizer is hidden, so moving
  the root must move the whole panel.
- **Printing on the new panels needs its own setup.** The existing lettering is one image
  placed by world position and cut off at the unit's edge, so it can't reach the new area
  and would slide on a panel that moves. Use a copy of the material's print with one
  lettering image per panel, placed relative to that panel's root empty.
- **Put all lettering and grid lines in those images,** never in the geometry. Claude
  replaces the images to change wording.
- **Names,** following the scene's pattern:
  - Knobs `eqFreq`, `eqGain`, `eqQ`, each a root empty with a
    `<name>   /   KNOB CONTROL | rotate local Z` empty, turning from +135° to −135° as
    the others do.
  - Buttons `Key • <name>` and `Recess • <name>`: `panels` (the top-bar menu),
    `visualizerChannel0` to `2`, `eqMode`, `eqChannel1`, `eqLink`, `eqChannel2`, `eqBandHp`,
    `eqBand1` to `6`, `eqBandLp`, `eqShapeLow`, `eqShapePeak`, `eqShapeHigh`.
  - Band lamps `Lens • eqBandHp` and so on.
- **To frame the taller unit** without disturbing the existing part, for a total height
  `T`: set the camera's sensor fit to Horizontal, resolution Y to `2 × T`, and shift Y to
  `−(T − 672) / 2640`. Every existing part then stays exactly where it was. This was tested.
- **With both panel roots hidden,** the scene must render as it does now, apart from the
  PANELS button. Don't move, rename or relight anything that exists.
- Pack all images into the `.blend` files.

## 6. Deliver

`Lumiere-UI-Fold-Out-Panels-v01.zip`, containing:

1. **`Lumiere-default.blend`:** both panels shown, graphs empty, EQ channels linked.
   **`Lumiere-working.blend`:** both shown, band 2 selected, EQ channels unlinked with L/M lit.
2. **Pictures of the whole unit** at 2×: both panels empty, both working, only the EQ, only
   the Visualizer, and neither, with the PANELS menu dropped down in that last one. Add one
   1× picture of both, to check the small text. Paint the traces, curve and dots onto the
   working picture so the finished look can be judged.
3. **`panels.json`,** in panel pixels measured from each panel's own top-left corner:
   - the exact graph areas: x of 20 Hz and 20 kHz, y of +12 and −12 dB, y of 0 and
     −48 dB, y of 0 and 20 dB gain reduction, x of the oldest and newest moment;
   - the center and size of every button, knob, lamp and readout window;
   - every piece of text: wording, size, color, position and alignment;
   - the drawing style: colors, line widths and opacities for each trace, the curve, the
     eight band colors, and the dots in each state.
4. **`README.md`:** what is finished, what is only partly done, and anything you changed
   or would change. Add `SHA256SUMS.txt`.

If you run short of room, deliver the default scene, the pictures and `panels.json` first.

## 7. Worth checking before you send it

- Beside the existing front panel, do the new panels look like the same metal, paint and
  light? Compare a crop across the seam between the LED meters and the Visualizer.
- Is all the small text readable at 1×?
- Do all four combinations of shown and hidden panels stack without a gap or a double seam?
- Does the PANELS button look like a twin of the AUTO button beside it?
- The scene still says TUBE MIX and XFRM MIX. The plugin prints **TUBE DRIVE** and
  **XFRM DRIVE**, so use those names in the pictures if it's easy. It isn't a must.
