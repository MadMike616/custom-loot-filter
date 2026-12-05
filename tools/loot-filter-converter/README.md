# Loot Filter Converter

Portable Windows x64 console application by **MadMike**. Converts compatible D2RHUD/D2RLAN literal Lua loot filters to Custom Loot Filter TOML. Version 1.0.0; MIT License.

## Use

1. Put **LootFilterConverter.exe** in the same folder as your `.lua` filters.
2. Run the executable. It scans **only its own folder**, without searching subfolders or using the current working folder.
3. Choose a compatible filter by typing its number (`1`, `2`, `3`, etc.) and pressing Enter. Enter `0` to exit.
4. The converted `.toml`, a conversion report and an `.audit.json` are written beside the source. Read the report before importing the TOML into Custom Loot Filter.

Python, Lua, D2RLoader and the game do not need to be installed to run the executable. The source Lua is never executed or changed. Existing output files are preserved; repeated conversion uses a numbered `-converted-2`, `-converted-3`, etc. filename. The executable may be copied on its own; the license/notice files should accompany redistributed copies.

## Compatible filters

Accepts UTF-8 Lua files containing a literal `return { rules = { ... } }`, a literal array of rules, or a literal named table assignment. Supports quoted strings, long strings/comments, integer/decimal literals, booleans, tables and the filter engine's `NOT`/`OR` data notation. Arbitrary Lua programs, variable expressions, executable functions and runtime-generated rules are not evaluated. Incompatible `.lua` files are excluded from the numbered choices and identified afterward. Links/reparse points and subfolders are not followed.

Supported rule data includes item codes/exclusions, item types, qualities, sockets, ethereal/runeword conditions, rarity, numeric record indexes, player level, numeric item stats/layers and parameter lists, town exclusion, hide, ground-label templates, notices and named borders. Numeric stats retain their original IDs rather than assuming a particular mod's property aliases. Verify those IDs and item codes against the target mod.

Unsupported conditions keep the **entire rule inactive**; they are not silently removed. Unsupported appearance effects are reported. Original inactive tables, duplicate-key notices and conversion decisions are retained in the report/audit. Lua's last duplicate field wins. Source-level options such as audio, overrides and filter levels are not transferred. Multiple Lua decorations and later overrides cannot always be reproduced by the target's first-match-per-action behavior. The tool does not claim to translate arbitrary executable Lua or make unavailable plugin features work.

Input is bounded to 16 MiB, nesting to 128 levels, and generated TOML to the plugin's 64 KiB limit. A rule that cannot be represented as valid TOML is retained as an inactive reference. The converter does not install filters or change game/I Hate TOMLs configuration.

## Build and validation

The converter is maintained with Custom Loot Filter under `tools/loot-filter-converter/`, with its own version and build. Use Python 3.13 x64 and `python -m pip install -r requirements-build.txt`, then run `python build.py --output-dir <build folder outside plugin source>`. The portable EXE, notices and checksums are generated there. It can be built independently of the plugin DLL. For release preparation, add `--refresh-bundled-exe` to update the verified EXE, SHA256.txt and BUILD_INFO.json beside this source. The plugin DLL never creates or launches this application. Run `python -m unittest discover -s tests -v` for parser, conversion, folder and output-preservation checks. Set `CONVERTER_EXE` to the built executable to include frozen-application tests.

Tests use synthetic literal Lua inputs; user filters are not redistributed. Optional private regression inputs can be supplied through `CONVERTER_REGRESSION_A` and `CONVERTER_REGRESSION_B`. Generated fixtures belong outside the source tree (`CONVERTER_TEST_ROOT` can select a build folder). Live behavior and rule overlap still depend on the target mod and chosen rules.

## Import into the plugin

Review the report and TOML, close the game, and copy the reviewed TOML into your active mod's `d2rloader/config/Loot Filters/` folder. Open the editor, select it, adjust mod-specific codes/stat IDs and use **Save & Apply**. A converted filter is not a guarantee of equivalent behavior: the first matching definition wins separately for each action, so Lua decorations from multiple rules may need combining or reordering.

If you redistribute this tool or a modified version, credit to **MadMike** in your README or release description is appreciated. This credit is optional under the MIT License and is not an additional license condition. MIT's copyright and license notice requirements still apply.
