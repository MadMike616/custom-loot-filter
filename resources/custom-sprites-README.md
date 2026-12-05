# Shared custom sprite folder

Plugins can distribute their custom sprite files and browser-readable previews here, inside the mod. Each plugin owns a subfolder named after its D2RLoader plugin ID:

```text
d2rloader/custom-sprites/
  README.md
  custom-loot-filter/
    manifest.json
    README.md
    sprites/
    png/
  <another-plugin-id>/
    manifest.json
    sprites/
    png/
```

Keep native `.sprite` files in `sprites/`, first-frame PNG previews in `png/`, and multi-frame state sheets beside those previews. A plugin's `README.md` can explain any additional asset types and their original notices.

Use a per-plugin `manifest.json` with `schema_version: 1`, `plugin_id`, `plugin`, `author`, `version`, `count` and a `sprites` array. Each sprite entry should identify its name, native file, preview and state-sheet paths, dimensions, frame count, resolution and native file SHA-256. Paths are relative to that plugin's manifest folder and must remain inside it. Custom Loot Filter's manifest is a complete example.

HTML generators can discover each `*/manifest.json`. An HTML page at the mod root can use a preview directly:

```html
<img src="d2rloader/custom-sprites/custom-loot-filter/png/editor-panel.png" alt="Custom Loot Filter panel">
```

Each plugin's exporter or package must update only its own subfolder. Preserve other plugins' assets and any original copyright/license notices. There is no shared mutable index to overwrite. Include these folders with the distributed mod so previews work without a development installation.

This folder supplies distributable assets and previews. Each plugin retains its own runtime resource paths and loading behavior; the folder layout alone does not register game resources.
