# Lumiere UI: inside view brief v01

**For:** Codex
**Make:** the **inside of the unit**, seen from straight above with the lid off, plus a small
**part menu** that pops out when a part is clicked. This includes the **power supply** and other
parts whose sound isn't built yet.
**Don't touch:** the plugin repository, plugin code or installed plugins. Claude does the
integration.

**Start from** `Lumiere-default.blend` in `Lumiere-UI-Fold-Out-Panels-v01.zip`. Work on a copy.
It opens with both fold-outs showing, so first close them (`panels(False, False)` in its
`states.py`), then set resolution 2640 × 1344, sensor fit Horizontal and shift Y 0.

**References** in `/Users/mixesbyrk/Pjuce-nora/docs/ui/mockups/`:

| Picture | Use it for |
|---|---|
| `07-component-view.webp` | **The owner's mockup: the mood, richness and materials to reach.** Its tubes lie over; ours don't |
| `09-inside-open-chassis.jpg` | Arrangement, positions, and how upright the tubes stand |
| `10-inside-part-menu.jpg` | The same, with a gain tube selected and its menu open |

Pictures 09 and 10 are rough tests I rendered in your scene from simple shapes. Use them for
**where things go, not how good they look.** The finished art should be far richer. Where
pictures and this brief differ, this brief wins.

**Photos of real units from above.** Study how they are built. Don't copy their circuit boards,
logos or markings.

- [Stamchild SA-670](https://soundgas.com/products/stamchild-sa-670-stereo-analog-tube-compressor)
  and [another view of it](https://retrogearshop.com/products/stam-audio-stamchild-sa-670):
  the closest match. Rows of tubes seen from the top, a toroid in its own open metal bay, colored
  wire bundles, transformers bolted to the side.
- [Manley Variable Mu](https://www.turnlab.be/manley-stereo-variable-mu-limiter-compressor.html):
  the two channels laid out as a pair on one board.
- [Fairchild 670](https://vintageking.com/products/fairchild-670-stereo-compressor-limiter-323-vintage):
  parts bolted to one shared metal plate, turret board with wax and foil capacitors.

> **Update, 2026-12-29:** the first pass is finished (`Lumiere-UI-Inside-View-v01.zip`). The owner then
> asked for a darker inside, lit mainly by the tubes. That replaces two rules below: the studio lights
> are turned down inside the chassis, and tube light may fall on the parts around it instead of
> stopping at 52 px. The package's `README.md` describes the current look.

## 1. The goal

Two things have to be true at once:

1. **It looks like the inside of a real, expensive, hand-built tube compressor** with the lid
   lifted off: one open chassis, full of parts, real weight, real wiring.
2. **You can see at once what each main part is, and that you can click it.**

What that means:

- **One continuous chassis.** No tiles, cards, boxes or framed compartments around the parts.
  An earlier version had those and it looked like a menu, not a machine.
- **Everything is mounted the way it would be:** screws, brackets, sockets, clamps, wires that
  start and end somewhere.
- **Dense, but tidy.** Every board is well filled with resistors, capacitors and wiring. Picture
  09 is still too sparse.
- **The main parts win.** They are the biggest, brightest and cleanest shapes. The small
  circuitry is lower, darker and calmer. Keep about 6 px of calm around each main part.
- **A brass name tag means "you can click this."** Every clickable part has one, screwed on like
  a real maker's tag. Nothing else gets one.

## 2. Straight down, and tubes seen from the top

**This is the owner's clearest wish. Please get it right first.**

- **The view is top-down.** The camera doesn't change.
- **The tubes stand upright.** You look down on their round, silvery tops. You see **barely any**
  of their sides, as in picture 09: the center of each top sits **at most 8 to 10 px** from the
  center of its socket, perspective included. That means a lean of about 4° and fairly short tubes.
  They must never look like they are lying down or tipped over.
- **The model name is printed on top of each tube,** in dark ink on the silver: `5670`, `5751` and
  so on, about 16 px, always upright and readable. Real tubes have a small glass tip there; leave
  it out or move it so it never crosses the name.
- **The glow comes from below.** The silver top hides the heater, as it does in real life. So let
  the light show as a warm ring through the clear glass between the silver and the socket, and as
  a soft pool on the socket and the board around it. Make the silver a little smaller than the
  glass so that ring is easy to see. In pictures 09 and 10 the glow is too hidden; yours should show
  clearly.

## 3. Same unit, same shot

- **Reuse the scene's materials** where they fit: graphite for the chassis walls, black nickel for
  dark metalwork, burnished brass for tags, pressed steel for screws and rims, fired umber for the
  menu. New materials are welcome for what the unit doesn't have yet: copper windings, steel
  laminations, ceramic, capacitor sleeves, resistor bodies, cloth wire, circuit boards.
- **Use copies without the front panel's lettering.** The scene's umber, graphite, black nickel
  and key materials have the front's print built in by world position. Used unchanged, they would
  print INPUT and THRESHOLD across the inside.
- **Build the tubes from the family already in the scene** (`tube1`): same glass, silver and hot
  tungsten.
- **Color:** dark chassis, brown boards, copper, brass, cream and oxblood wire. A little blue and
  yellow in the power supply wiring is fine. Warm and restrained overall.
- **Lettering:** Barlow Condensed Medium, all caps for names. Tags 12 to 13 px, dark engraving on
  brass. Menu title 14 px, menu controls 11 to 12 px, ivory `#E8DCC0`, amber `#E5A652` for lit,
  `#7A6D59` for inactive.
- **Don't change the camera's position or lens, the color settings or the studio lights.** They reach the chassis floor
  well; I tested it. The brass tags in the lower row do come out too dark to read, though. Fix that
  locally: tilt those tags slightly toward the light, use a more satin brass, or add small fill
  lights that exist only in this view.
- **No maker's names or logos** on any part.

## 4. Layout

Same canvas as the front: 1320 × 672. **All positions are pixels in the finished picture,** from
the unit's top-left corner. They are approximate: move things if it looks better, but keep the
order.

Because the camera has perspective, something at height `z` appears at the wanted pixel when
placed at `X = (x − 660) × k`, `Y = (336 − y) × k`, with `k = 1 − z / 4216.67`. On the chassis
floor this makes up to 9 px of difference.

**What stays from the front panel**
- The **top bar** (y 0 to 48) and the **LED meters** (y 600 to 672) stay exactly as they are. Bypass
  and MIX remain in reach while swapping parts.
- The **side rails** and screws stay, without CTRL LINK, which does nothing here. The L and R letters
  sit beside their rows, at x 29, y 181 and y 456.
- The top bar gains one key, 90 × 26, centered at x 1155, y 24, like the PANELS key but without the
  arrow. It reads **COMPONENTS** on the front panel and **FRONT PANEL** in here.

**The chassis** fills x 36 to 1284, y 48 to 600, with its floor about 60 px below the front plate and
vent slots in its walls. A brushed metal wall at x 948 to 964 separates the power supply. A thin rib
at y 319 to 329 separates the two channels.

**Each channel is one row,** L above, R 272 px below it. In Mid/Side modes the same rows are M and S.
The sound travels from left to right:

| Part | Center (upper row) | Size | Tag |
|---|---|---|---|
| Input transformer | 139, 174 | 168 across | INPUT TRANSFORMER, on the part |
| Gain tube | 308, 160 | glass 72 | GAIN, below it |
| Amp tube | 418, 202 | glass 72 | AMP, below it |
| Air tube | 524, 160 | glass 62 | AIR, below it |
| Output tube | 632, 202 | glass 72 | OUTPUT, below it |
| Output transformer | 826, 177 | 196 × 198 | OUTPUT TRANSFORMER, on the part |

- **Tube size limits,** so neighbors never touch: socket about 88 px across, outline about 94 px, and
  all glow and shadow gone by 52 px to the left and right of the tube's center.
- The four tubes share **one circuit board per channel,** about x 246 to 694 and 230 tall.
- **A laced wire bundle runs from the input transformer, along the board, to the output transformer,**
  so the eye can follow the sound. Each tube has a wire joining it.
- The two rows are the same design, but shouldn't look copied. Vary the small parts, screw angles
  and wire lacing.

**On the right**

| Part | Area | Tag |
|---|---|---|
| Power supply | x 968 – 1278, y 56 – 432 | POWER SUPPLY, at about 1068, 413 |
| Sidechain board | x 972 – 1276, y 442 – 590 | SIDECHAIN, at about 1123, 574 |

**The unit's serial plate,** `UNIT No. 0001`, is a 150 × 22 brass tag on the rib, centered at x 562,
y 324. It is clickable. The plugin draws the four digits, so leave them blank in the scene.

## 5. The parts

- **Input transformer:** a round, potted metal can bolted to a square plate, as in the mockup.
- **Tubes** in ceramic sockets with a metal ring and two screws:

  | Position | Models | Pins |
  |---|---|---|
  | Gain | **5670** (default), **6386** | 9 |
  | Amp | **5751** | 9 |
  | Air | **6BA6**, slimmer | 7 |
  | Output | **12BH7**, the largest silver top | 9 |
  | Sidechain | two **12AL5**, slim | 7 |

- **Output transformer:** open, with a stack of dark steel laminations, **copper winding** showing on
  both sides, brass corner brackets and mounting screws. The most beautiful object in each row.
- **Power supply,** one for the whole unit: a big **toroidal transformer** with visible copper
  windings, **four large capacitors**, a finned **heatsink**, a small board and thick wire bundles.
  Its sound isn't built yet and its models aren't chosen, so please make **two versions:**
  - **Solid state:** as above.
  - **Tube rectifier:** the heatsink is replaced by a glowing 7-pin **6X4** rectifier tube, standing
    like the others with its name on top, and a small laminated **choke**. Everything else stays.
    Both must fit the heatsink's bay, about 128 × 88 px (x 1146 to 1274, y 346 to 434): for example
    glass 46 px, socket 60 px, and a choke about 50 px wide.
  - **Empty:** the toroid, capacitors, and heatsink or rectifier and choke are gone. Their bolt holes,
    clamps and tied leads remain, along with the small board, the wire bundles and the tag.
- **Sidechain** (it decides how much to compress): the two 12AL5 tubes, left for L and right for R, with
  the timing capacitors between them. Second version, **Digital:** both
  tubes replaced by small, neat black plug-in modules with a tiny lamp, in the same sockets. A
  separate, detailed sidechain view comes later with its own brief.
- **Spare bodies for later.** The plan is about three models per part; most aren't chosen yet. Two
  would be useful now, because they look clearly different. Make them last:
  - **Input transformer B:** a rectangular potted can.
  - **Output transformer B:** closed, with smooth metal covers over the windings.

## 6. How it works

- The COMPONENTS key swaps the front panel for this view, in the same window. Looking inside never
  changes the sound.
- **Hover** a part: it gets a faint warm outline, and the plugin shows a small label with its name.
- **Click** it: the outline turns full amber and its **menu pops out beside it.** Picking a model there
  swaps the part on the chassis.
- **L and R always change together.** Hovering or selecting a part lights its twin in the other row too.
- **Removing a part** really removes it. Its character leaves the sound and the empty socket stays.
  Without the gain tube the unit still compresses, only cleanly.
- The front panel's TUBE OUT and XFRM OUT switches are the same as removing the output tube and the
  output transformer.
- **All fitted tubes glow gently. The gain tubes glow brighter the more they compress,** each following
  its own channel.

**States each part needs**

| State | Look |
|---|---|
| Rest | Part fitted. **No outline, no marker:** it looks like ordinary hardware with a brass tag |
| Hover | A thin, faint warm line following the part's base: a ring around a tube socket, a line around a transformer's plate, one line around the whole power supply bay, one around the sidechain board |
| Selected | The same line in full amber, softly lighting its surroundings |
| Empty | Part gone: open socket with pin holes, or bolt holes with neatly tied leads for a transformer. The tag stays; a transformer's tag is then screwed to the mounting plate at the same place. It must look deliberate, not broken |
| Not available | Tag dull and dark. Used if a part ships before its sound exists |

Hover and selected also apply to an empty position, since that is how a part is put back. The
sidechain can't be empty. The serial plate needs rest, hover and selected.

## 7. The part menu

A small plate that floats above the chassis beside the clicked part, 300 px wide. Fired umber with
a steel rim and a graphite title bar, like a relative of the PANELS dropdown. It never covers the
part it belongs to. The plugin places it, on whichever side has room.

1. **Title bar:** the part's name and a close button (✕).
2. **One line** saying what the part does.
3. **Cards,** 66 × 100 with 6 px gaps: a small portrait of each model with its name, then **EMPTY** right
   after the last one. Room for four, up to three today. States: rest, hover, fitted (amber rim). The
   card background must be light enough for black parts to show.
4. **TUNE** with small **A** and **B** keys and a **RESET** key.
5. **Slots,** three to a row, up to two rows. A slot is a **knob** (about 46 px, name above, dark
   readout below) or a **choice key** (name above, current choice on the key).

Four heights: about 175 px without TUNE, 290 with one row of slots, 378 with two, and 185 for Unit No.,
which has one row and no cards.

| Menu | Cards | Slots |
|---|---|---|
| Input / output transformer | 1 model, EMPTY | SATURATION, EVEN HARMONICS, GRAIN, MEMORY |
| Gain tube | 5670, 6386, EMPTY | GRID LEVEL, IMBALANCE |
| Amp tube | 5751, EMPTY | None |
| Air tube | 6BA6, EMPTY | FREQUENCY, BLOOM, MID DIP, LOW LIFT, THRESHOLD |
| Output tube | 12BH7, EMPTY | Knobs: PLATE CURRENT, COUPLING CAP, SUPPLY. Choices: SECTIONS, WIRING, OUTPUT GRID |
| Power supply | SOLID STATE, TUBE RECT., EMPTY | Not decided: leave out TUNE |
| Sidechain | 12AL5, DIGITAL | SIDECHAIN GAIN |
| Unit No. | None | AMOUNT, UNIT NUMBER, and a **NEW UNIT** key in the third slot. TUNE, A, B and RESET as usual |

- Knobs are the scene's secondary knob (Attack, Release), scaled down, turning from +135° to −135°.
- Choice keys look like the top bar's keys. **Leave their faces blank;** the plugin writes the choice.
- Slots need an **inactive** look, dimmed like Stereo Link today. SECTIONS uses it while the wiring is
  push-pull, and SIDECHAIN GAIN while DIGITAL is fitted.
- The transformers' model names are undecided. Use `TYPE 1` for now.

## 8. Picture and live drawing

The plugin shows **pictures** of the hardware and draws only what is live on top.

| Part of the picture (you model it) | Drawn live by the plugin (leave blank) |
|---|---|
| Chassis, parts, circuitry, names on tubes and tags | Hover label |
| Outlines, glow | Digits on the serial plate |
| Menu, cards, portraits, knobs, keys and their names | Numbers in readouts, words on choice keys |
| | The one-line description, the menu's shadow |

- **Claude renders the pictures from your scene,** one crop per part and state. Please don't export
  sprites. A clean scene is the deliverable.
- **Each part must work on its own.** Its picture is cut out as a rectangle and combined with any state
  of its neighbors. So a part's glow, shadow and outline must fade out before they reach the next
  main part or its tag, and swapping one part must not change anything outside its own area. All
  boards, small parts and wires stay the same in every state.
- **Gain-tube glow needs a big range.** On the front panel, your working glow looked too close to idle, so
  I now drive the filament's emission from 42 to about 3000 and the tube's internal lights up by 300
  to 1000 times. Seen from the top it has to be just as obvious. Rest should be a gentle glow, full a
  hot one that lights the socket and the board nearby. One strength value per tube should control all of
  it. The plugin fades between five steps.
- **Height:** keep parts below about z +80. The menu is rendered by itself, with the chassis hidden.
- No smoke, dust, flicker or lens effects.

## 9. Scene setup

- Put everything in new collections whose names start with `Inside |`. Hide the front panel's
  hardware in this view; don't delete, move or rename it. With the inside hidden and the front shown,
  the scene must render as it does now, apart from the COMPONENTS key.
- **Names.** 1 is the upper row, 2 the lower:
  - Positions, each a root empty with everything that belongs to it: `POSITION inputIron1`, `gainTube1`,
    `ampTube1`, `airTube1`, `outputTube1`, `outputIron1`, the same with `2`, then `powerSupply`,
    `sidechain` and `unitPlate`.
  - One empty per version under it: `PART gainTube1 • 5670`, `PART gainTube1 • 6386`,
    `PART gainTube1 • empty`. Showing exactly one gives a correct picture.
  - `Outline • gainTube1`, with separate materials for hover and selected, hidden at rest.
  - `Glow • gainTube1`: one glow material per tube, never shared.
- **Menu:** root `PANEL partMenu`. One empty per part with that part's cards, portraits, slots and
  lettering: `MENU gainTube`, `MENU inputIron` and so on. Showing exactly one gives a correct menu.
  Knobs `gainTube • tune1` and up, each with a `<name>   /   KNOB CONTROL | rotate local Z` empty.
  Keys `Key • gainTube • choice1`, `Key • menuClose`, `menuA`, `menuB`, `menuReset`, `menuNewUnit`,
  each with off, lit and hover looks.
- **Top bar:** `Key • components`.
- **All lettering in images,** never in geometry. The tubes, tags and menu each need prints placed
  relative to their own root. The inside also needs its own version of the front's lettering image:
  the same top bar and LED scale, without CTRL LINK, with L and R moved, plus an M and S version.
- Use linked copies for repeated small parts, so the file stays quick to open.
- Pack all images into the `.blend` file.

## 10. Deliver

**First, one early picture:** the upper row and the power supply, half finished, nothing selected.
The look is much easier to steer then.

Then `Lumiere-UI-Inside-View-v01.zip`, containing:

1. **`Lumiere-inside.blend`:** everything fitted with today's models, solid-state supply, nothing
   selected, menu hidden.
2. **Pictures of the whole unit** at 2×:
   1. everything fitted, nothing selected (also at 1×, to check small text);
   2. gain tube selected with its menu, gain tubes at full glow;
   3. output tube selected, showing all six slots;
   4. power supply selected with the tube rectifier fitted;
   5. everything that can be removed is removed;
   6. the front panel with its COMPONENTS key.
3. **`inside.json`,** in pixels as seen in the finished picture: for every position, a rectangle that
   contains the part, tag, outline, shadow and glow in all its states, not overlapping another
   part's; every tag and key; and, from the menu's own top-left corner, every card, knob, readout, key
   and text. For each text: wording, size, color, position and alignment.
4. **`README.md`:** what is finished, what is only partly done, and what you would change. Add
   `SHA256SUMS.txt`.

If you run short of room, work in this order: the two rows and power supply, empty states, the menu,
the sidechain and rectifier versions, the spare transformers.

## 11. Worth checking before you send it

- Put it beside the Stamchild photo. Does it look like a real unit with the lid off?
- Do you see the tubes from the top, with barely any side? Can you still see them glow?
- Show it to fresh eyes for five seconds. Can they point to the clickable parts?
- At 1×, can you read every tag and every tube name, including the lower row?
- Is the difference between idle and full glow obvious at a glance?
- Does it look like the same unit as the front panel, photographed in the same shot?
