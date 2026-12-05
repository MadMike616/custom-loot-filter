# Premade filters

Select a filter in the editor and use Save & Apply to activate it. To customize a preset, change Filter name and save a personal copy. Rule comments explain each section. Unmatched items retain their normal ground labels.

| Filter | Focus | Chat | Hiding |
|---|---|---|---|
| 01 Balanced Highlights | General play; useful categories, gems and bases. | Unique/set items and Vex–Zod. | None. |
| 02 Leveling Companion | Broad upgrades, every gem grade, potions, class gear and 2–4 socket bases. | Unique/set items and every rune. | None. |
| 03 Runeword Workshop | Runes, socketed bases, ethereal/superior elite bases and crafting materials. | Pul–Zod. | None. |
| 04 Grail Collector | Every unique/set item, jewelry, charms, jewels, perfect gems and bases. | Unique/set items and Vex–Zod. | None. |
| 05 Quiet Endgame | Quiet farming with limited equipment cleanup. | Vex–Zod only. | Inferior equipment and selected ordinary unsocketed non-elite equipment. |

These five complete gameplay presets are the only filters included in public source and release archives. Grail Collector does not check collection progress and also announces duplicates. Base choices cover 1–6 sockets unless their comment says otherwise. Colors and thresholds are editable choices, not an item-value guarantee.

Quiet Endgame protects quest items, 1–6 socket normal/superior bases, normal/superior ethereal bases, all normal/superior elite bases, and normal/superior class or staff/rod bases with Hide False before its hiding rules. It never hides magic, rare, crafted, set or unique equipment. Inferior equipment can be hidden even if ethereal or socketed. Its last rule can hide ordinary white normal/exceptional unsocketed bases that someone might otherwise cube or socket. Disable/delete its last two rules if you prefer to keep those visible. Potions, gold, low runes, gems and mod materials are not hidden by it.

The gameplay presets need the active mod's loose Weapons, Armor, Misc and ItemTypes tables. Item Type inheritance covers custom items belonging to standard parent categories. See the plugin README for file locations. A clean package installation initially selects Balanced Highlights. Existing completed selections are retained. DLL-only use without supplied filters creates a copy of the embedded Balanced preset; metadata-dependent rules are skipped with a warning until the required files are supplied.

Made by MadMike. MIT License; see the plugin's LICENSE file.
