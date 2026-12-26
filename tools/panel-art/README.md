# Building the panel art

The front panel's pictures are rendered from Codex's Blender scene, `Lumiere-default.blend`
in `Lumiere-UI-Studio-Placement-v01.zip` (kept with the other Codex handoffs, not in this
repository; SHA-256 `e3e8ae7c37d60948998ebb1c9a84de76898669f25903a1b28e318813b19f651b`).
You need Blender 5.2. Nothing else has to be installed.

1. **Print the words.** The plugin writes the legends from `panel-layout.json` as stencils,
   which Blender prints on the metal, so a changed label only needs that file changed. The exporter reads the
   copy built into Tests, so build Tests first.

   ```bash
   LUMIERE_PANEL_INK=<ink folder> Builds/Debug/Tests "[.panel-ink]"
   ```

2. **Render the parts.** About 2,600 crops, 30 to 40 minutes on an M2 Pro. It skips crops
   that exist, so delete a part's folder to render it again. Part names at the end limit it
   to those (`input tube key`).

   ```bash
   blender -b --factory-startup --disable-autoexec Lumiere-default.blend -P tools/panel-art/render_parts.py -- assets/ui/panel/panel-layout.json <ink folder> <render folder>
   ```

3. **Pack them for the plugin,** then configure CMake again and build.

   ```bash
   blender -b --factory-startup --python-exit-code 1 -P tools/panel-art/pack_parts.py -- <render folder> assets/ui/panel/parts
   ```

If a legend changes, every part whose crop contains it must be rendered again, and `base`.
