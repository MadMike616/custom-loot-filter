# Custom Loot Filter source instructions

## Panel artwork

When a new panel size is needed, create a separate background composition for that size using the same parameters as the approved backgrounds in `resources/source/panels/`. Do not stretch an existing background into a different panel shape.

Every panel must use the Codes panel's fixed native border thickness and corner size, regardless of panel dimensions. The shared frame is composed by `tools/build_editor_art.py`; preserve its `FRAME_REFERENCE`, `FRAME_BAND` and `FRAME_CORNER` behavior for future panel sizes.

Follow `resources/source/panels/STYLE_GUIDE.md` and use the retained approved PNGs as visual/color references. Keep the new source PNG and manifest entry in the plugin, then export its exact native standard size and half-size low-end sprite through `tools/build_editor_art.py`. Embed/register both through the existing resource pipeline. Verify frame placement, content bounds and matching control hitboxes.

After any custom sprite update, refresh every registered sprite and browser-readable PNG preview using `tools/export_sprite_previews.py`. The distributable preview folder is `d2rloader/custom-sprites/custom-loot-filter/` inside the active mod, included in release packages by the install-time export. This is the plugin's own subfolder in the generic shared `d2rloader/custom-sprites/<plugin-id>/` layout; preserve other plugins' subfolders. Keep its manifest current, including low-end files and all button-state sheets. HTML previews must resolve within the distributed mod, with no dependency on a development folder. Do not edit the database HTML unless asked.
