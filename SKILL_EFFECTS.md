# Skill-effect presence matching

Property function 11 maps to an event-specific proc stat; function 19 maps to charged skills. The active mod's ItemStatCost must identify the recognized stat, Encode 2/3, a 16-bit saved parameter and no ValShift. Unsupported metadata stays unavailable.

The selector contains a skill ID in the upper ten bits and skill level in the lower six. The matcher probes levels 1 through 63 for the selected 0..1023 skill ID through the already validated ReadWideUnitStat target. Positive proc values establish presence. Charged values contain maximum charges in the upper byte and remaining charges in the lower byte; maximum must be 1..255 and remaining must not exceed maximum. Zero remaining charges is valid. UI presence conditions use an internal >= 1 marker; numeric comparisons/ranges are rejected for these properties. Ordinary raw-stat semantics are unchanged.

References consulted for data-format facts, without copying implementation:

- Active mod Properties.txt and ItemStatCost.txt.
- D2MOO ItemMods.cpp: https://github.com/ThePhrozenKeep/D2MOO/blob/master/source/D2Common/src/Items/ItemMods.cpp
- D2R save-format specification, encoded skill fields: https://github.com/tormod23/d2rr-toolkit/blob/main/docs/spec/d2s_format_spec.md

The existing native byte witnesses and lifecycle/game-state checks are unchanged. Synthetic tests cover every proc trigger, level/skill boundaries, absent/wrong skills, depleted charges, malformed encodings and AND/OR behavior. In-game verification is still required; no save or item is modified by this implementation.
