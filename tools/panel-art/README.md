# Building the panel art

The front panel's pictures are rendered from Codex's Blender scene, `Lumiere-default.blend`
in `Lumiere-UI-Fold-Out-Panels-v01.zip` (kept with the other Codex handoffs, not in this
repository; SHA-256 `8b785d8a2c4079bd52787593b4d24c429f22ed8d5d03fffc300a8f8fa294da12`).
You need Blender 5.2. Nothing else has to be installed.

1. **Print the words.** The plugin writes the legends from `panel-layout.json` as stencils,
   which Blender prints on the metal, so a changed label only needs that file changed. The exporter reads the
   copy built into Tests, so build Tests first.

   ```bash
   LUMIERE_PANEL_INK=<ink folder> Builds/Debug/Tests "[.panel-ink]"
   ```

2. **Render the parts.** About 3,700 crops, most of an hour on an M2 Pro. Run one at a time:
   several at once run the graphics memory out. It skips crops
   that exist, so delete a part's folder to render it again. Part names at the end limit it
   to those (`input tube key`).

   ```bash
   blender -b --factory-startup --disable-autoexec Lumiere-default.blend -P tools/panel-art/render_parts.py -- assets/ui/panel/panel-layout.json <ink folder> <render folder>
   ```

3. **Pack them for the plugin,** then configure CMake again and build.

   ```bash
   blender -b --factory-startup --python-exit-code 1 -P tools/panel-art/pack_parts.py -- <render folder> assets/ui/panel/parts
   ```

`pack_parts.py` leaves parts alone that aren't in the render folder, so for a small change use a
new render folder and render only what changed.

`render_parts.py` also moves what we place differently from the scene (`moved_controls`: DC
Threshold's trims and the shared strip), from the layout's centres, and makes the meter strip's
**+** key and the taller strip it opens (`tall_meters`).

If a legend changes, every part whose crop contains it must be rendered again, and `base`.

When Codex changes only some of the scene, render `base` first and compare it with the old one:
only the parts whose crop differs there need rendering again.

## The inside view

Its scene is `Lumiere-inside.blend` in `Lumiere-UI-Inside-View-v01.zip` (with the other
handoffs; SHA-256 `c43b8173b0f3fd24fdd475817dce8dc63ee4efda6124629e986c991200e4d6a4`). The PANELS menu is
rendered here too, since its last row opens the view.

```bash
blender -b --factory-startup --disable-autoexec Lumiere-inside.blend -P tools/panel-art/render_inside.py -- assets/ui/panel/panel-layout.json <render folder>
```

```bash
blender -b --factory-startup --python-exit-code 1 -P tools/panel-art/pack_inside.py -- <render folder> assets/ui/panel/parts
```

Use a render folder of its own. It renders on the processor, about a quarter of an hour.
