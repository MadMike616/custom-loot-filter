# Panel background sources

The six PNGs are the individual background compositions approved on 2026-12-01, with the reviewed charcoal/iron color matching. Original artwork was generated for Custom Loot Filter with the built-in imagegen tool and retained here for reproducible native sprite conversion.

Each image is specific to its panel aspect ratio. `manifest.json` records its source dimensions, SHA-256 and exact standard/low-end sprite dimensions. `tools/build_editor_art.py` converts them to one-frame native SpA1 sheets using the same resource paths and IDs as the earlier backgrounds. No PNG or loose sprite is needed at runtime; the compiled DLL embeds both sprite sizes.

The generator permits only a 0.3 percent aspect difference for generated pixel rounding; substantially different shapes fail before export. The source PNGs retain the approved colors without a further color transform.

Final borders use the native Codes background as a shared fixed-pixel reference: 32-pixel edge bands and 64-pixel corner blocks, including the inner shadow. Only edge length changes; its thickness and corner size never scale with panel dimensions. The original source PNGs and their hashes remain unchanged.
