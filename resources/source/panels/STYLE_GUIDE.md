# Panel background style

These parameters apply to every future panel size in Custom Loot Filter. Create a distinct composition at the new panel's intended aspect ratio instead of stretching another panel.

- Use the approved PNGs here as the visual/color reference. Match their near-black charcoal interiors, neutral graphite iron frames and restrained silver-gray bevel highlights. The current interior mean RGB channels are approximately 12-14 on a 0-255 scale; preserve the same apparent darkness and contrast.
- Keep fine, subtle, isotropic stone/leather-like texture at a natural detail scale, without horizontal/vertical smearing, strong lighting gradients, visible tiling seams or blurred enlargement.
- Use the Codes panel's thicker straight iron frame at the same native pixel thickness on every panel, including small preview/help panels. The build pipeline copies its fixed 32-pixel edge bands and 64-pixel corner blocks; these include the metal and inner shadow. The visible metal profile remains exactly the Codes reference. Do not scale the border or corners with panel dimensions. Low-end uses the corresponding half-size frame.
- Draw an orthographic empty rectangle filling the canvas, with all four frame edges and corners visible. Keep the interior quiet for dense white/gold game text.
- No title plaques, lettering, controls, icons, skulls, gems, carvings, gold/rust coloring, outside margins or outer shadows. The background is opaque.
- Compose for the exact new width and height. Native-density export may correct small generated-pixel rounding within the generator's 0.3 percent aspect tolerance; it must not repurpose artwork from a different panel shape.
- Retain the source PNG, record its dimensions/hash and native sizes in `manifest.json`, and generate standard/half-size low-end SpA1 sheets using the plugin's resource pipeline. Keep resource and widget dimensions aligned.

The reference compositions and their standard sizes are listed in `manifest.json`. Match the approved color treatment across all sizes rather than giving a larger or smaller panel its own exposure/color grade.

The final frame reference is `editor-panel-search` at 2040 x 1640 native pixels. Keep that reference unchanged when resizing/composing other panels. Individual interiors remain specific to their panel aspect ratios; sharing only fixed-size edge/corner pieces does not stretch an entire background.
