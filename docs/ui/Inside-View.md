# The inside view (parts picker)

**Status:** built 2026-12-29, first pass. It shows the parts; it does not change them yet.
The art brief is [Inside-View-v01-Brief.md](Inside-View-v01-Brief.md).

**Opening it:** PANELS, then PARTS PICKER in the menu's INSIDE section (owner, 2026-12-29). It
takes the place of the front panel's controls; the top bar, the level meters and the fold-out
panels stay. The FRONT PANEL key in the top bar, there only while the view is open, leads back. Which
one is open is saved with the session.

**What it does now**

- The unit from above with its lid off, dark and lit by its own tubes.
- The gain tubes glow with their channel's compression, like the front panel's.
- A part under the mouse gets a faint line, a clicked one a bright line, its twin in the other
  channel with it.
- A click opens a card: the part's name, the model fitted, and what it does.
- TUBE OUT and XFRM OUT on the front panel take that tube or transformer off the chassis.
- UNIT No. shows the unit's number. L and R read M and S in the M/S modes.

**Left out on purpose (owner, 2026-12-29):** choosing another model, EMPTY, and tuning. The owner
tunes each part in the workbench first. Until then the chassis always shows 5670 and 12AL5, also
when the workbench has 6386 or the Digital law. The power supply is art only: it has no sound.

**How it is drawn** ([InsidePanel.h](../../source/InsidePanel.h))

- One picture of the chassis at rest, `inside`, between the top bar and the meters.
- A tube lights what is around it, so its light is a see-through layer holding only what changes
  (`inside_glow1`, `inside_glow2`: half and full, the second on top of the first). The lines around
  the parts are the same kind of layer.
- `inside_out` has the chassis from the gain tubes to the power supply without the output tube,
  the transformer, or both.
- Only a gain tube's own area is redrawn as it glows.

Rebuilding: `tools/panel-art/README.md`.
