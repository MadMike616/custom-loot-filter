# Custom Loot Filter

Current release: **1.0.3**. Windows x64; **D2RLoader 1.4.1-beta / Plugin ABI 5**. Built with PluginSDK 0.5.0, pinned to `8d6bf3633554800f0f870d9ae84fc1935ce223a3`. Existing native byte/layout validation remains enabled.

A D2RLoader plugin by **MadMike** for offline play. Create and switch loot filters in game, customize ground labels, backgrounds and borders, and send private drop notifications to the normal chat window. MIT License.

[Download 1.0.0](https://github.com/MadMike616/custom-loot-filter/releases/tag/v1.0.0) · [Screenshots](SCREENSHOTS.md) · [Silent demo video](https://github.com/MadMike616/custom-loot-filter/releases/download/v1.0.0/custom-loot-filter-demo-1080p.mp4)

![Custom ground labels and backgrounds](docs/screenshots/ground-labels.webp)

*An intentionally colorful demonstration. Your filter can be quiet and subtle or bright and in your face.*

## Install and start


1. Close the game and D2RLoader. Extract the release ZIP into the active mod's root folder. The DLL belongs at `mods/<mod name>/d2rloader/plugins/d2rl-custom-loot-filter.dll`.
2. Back up and keep existing settings and personal filters when updating. Keep any edited preset when extracting an update, or save it under a new name first. Load only one copy of this plugin DLL.
3. Launch your mod through D2RLoader. In **Controls → Custom Loot Filter**, bind **Open Loot Filter Editor**. Previous/Next Filter bindings are optional. **Show Hidden Items (Hold)** temporarily reveals filtered items while its key is held. **Shift works by default.** Choose **Reveal Key** on the editor's home page to select Shift, Ctrl, or Controls only. Standalone Shift/Ctrl are configured there because D2RLoader 1.3.1 rejects them in its plugin Controls rows. Ordinary keys such as period can still be assigned in Controls and work alongside the selected modifier.
4. Open the editor, choose a filter, and use **Save & Apply**. New package installations start with **01 Balanced Highlights**. Existing completed selections are retained.

The release is **1.0.0**, the first public version. Development test version numbers were internal only.

The release includes exactly five editable gameplay presets. See the preset descriptions below and the `FILTERS.md` guide supplied with the filters. Test and personal filters are excluded from public source and release archives.

| Preset | Purpose |
|---|---|
| 01 Balanced Highlights | General play; useful categories, gems and socketed bases. |
| 02 Leveling Companion | Broad upgrades, potions, gems, class gear and early runeword bases. |
| 03 Runeword Workshop | Runes, socketed bases and crafting materials. |
| 04 Grail Collector | Unique/set drops, jewelry, charms, jewels and perfect gems. Does not track collection ownership. |
| 05 Quiet Endgame | Fewer notices and selected ordinary equipment hidden. Review its final two rules before use. |

Only Quiet Endgame hides items by default. It keeps magic, rare, crafted, set and unique equipment visible, along with protected bases. Ordinary unsocketed non-elite equipment and inferior equipment can be hidden. All presets can be renamed and edited; colors and thresholds are preferences rather than guarantees of item value.

## Features and controls

The screenshots full of vivid colors and ground labels show a deliberately exaggerated demonstration and stress-test setup. You choose the appearance: a filter can be as quiet and subtle, or as bright, loud and in your face, as you want. Labels, colors, animations and notifications are customizable; the screenshots do not prescribe how your filter should look.

- Add a custom rule, optional colored Comment, conditions and actions. Click its header for a bordered summary, Duplicate or Delete. Small arrows move whole rules.
- Build **AND/OR** groups from separate Property/Stat conditions. Arrows move conditions, including across group boundaries. Each range stays attached to its own condition.
- Search localized codes, types, areas, properties, stats, skills and record indexes. Equipment choices show Normal/Exceptional/Elite side by side and offer an item-art preview. Search boxes receive focus automatically.
- Customize ground text with `{item}`, `{item:rin}`, prefixes/suffixes and inline colors. Add a border or background; choose independent text and background animations with live previews.
- Bind Previous/Next Filter to apply the adjacent filter immediately, wrapping at both ends. Chat confirms `Custom Loot Filter: <filter name> is now active.` in white with the name in gold. Switching is refused while editing to protect the draft.
- Hold **Show Hidden Items (Hold)** to reveal hidden labels, models and their item shine. Release it to restore the active filter. Focus loss, leaving the game and opening the editor clear the held override. Text-entry and Controls focus suppress the extra modifier key; release and press it again after returning to gameplay. Filter files are unchanged.
- Use ordinary textbox selection, clipboard, deletion and word-navigation keys; Home/Up move to the beginning and End/Down to the end of a single-line field.

**Delete Filter** on the editor's main page removes the saved filter currently being edited. The confirmation shows its exact filename and warns that unsaved edits will be discarded. Renaming the Name field does not change the deletion target. Cancel keeps the draft intact. New unsaved filters have no Delete button.

Deleting the active filter immediately applies the next usable saved filter in list order, wrapping if necessary. Unusable replacements are skipped; the last usable filter cannot be deleted. Deleting a different filter keeps the active filter unchanged. The local filter and its existing I Hate TOMLs mirror are removed together; failures restore the prior files and selection. Backups are retained under `d2rloader/plugins/basefiles-and-backups/backups/custom-loot-filter/deleted-*/`, with `RESTORE.tsv` mapping each `.bak` to its original path. With the game closed, copy a backed-up filter to its listed path (and mirror if present), then select it in game to restore it.

**Save Field** changes the draft. **Save & Apply** validates, writes and activates the filter. Errors retain the previous active filter. Runtime settings live in `d2rloader/config/custom-loot-filter.toml`; filters live in `d2rloader/config/Loot Filters/`. Completed migrations and existing I Hate TOMLs exclusion settings are preserved. Other plugins and game data are not rewritten.

Notifications observe fresh world drops received by this client. Returning to old ground items stays quiet. Dropping inventory items normally does not produce the same fresh-drop event. Notices are private local chat, with per-game item-ID deduplication and a bounded queue. Ground labels can still apply to items already lying on the ground.

## Rule order and overlapping rules

Rules run from top to bottom. **The first matching definition wins separately for each action**: notification, drop sound, label text, border, background, non-None text animation, non-None background animation and visibility. A label from one rule can therefore combine with a border from another. None removes that rule's animation action; it does not block a later animation rule.

For example, place a specific Ring label rule above a general Jewelry label rule. If the broad rule comes first, its label wins for rings too; moving the specific rule above it makes the exception visible. A border-only rule does not block a later label or notification. A duplicate label rule below an identical label rule adds no new label behavior.

Visibility has its own priority: an earlier matching **Hide False** protects an item from later hiding rules. Otherwise a matching **Hide True** hides both the ground label and the item's ground model/sprite, even if another rule supplied its text or border. Put protective exceptions before cleanup rules. Conditions within a rule restrict that rule; Excluded Codes/Areas do not globally exclude an item from every rule. Comment, collapsed state and header coloring have no effect on matching.

When a rule seems ineffective, check its enabled state, conditions, AND/OR brackets and earlier rules defining the same action. Start with a visible border or short label, then add restrictions. See [FILTER_SETUP.md](FILTER_SETUP.md) for syntax and examples.

Hidden items remain in the game and can reappear when you hold the reveal key, change the active filter or disable the hiding rule. Their common HD item-gleam overlay is suppressed as well; visible items retain their normal shine. Custom item effects with different overlay definitions are outside this gleam check. Model/sprite culling uses the same cached, game-thread rule result as labels, including Property/Stat conditions, AND/OR groups and Show exceptions; it also runs while ground labels are off. It affects ground/falling items only, not inventory or equipment. This avoids drawing hidden items; the performance benefit depends on the scene and hardware, and item simulation and loaded assets remain. If the native rendering contract cannot be verified, the corresponding model or shine suppression remains disabled and an actionable warning is logged.

## Drop sounds

For more prominent alerts, choose **Alert Burst** (four sharp tones), **Arcade Jackpot** (a bright rising flourish), **Heavy Gong** (a resonant metallic strike), or **Rising Siren** (two upward sweeps). These are richer and louder than the six original subtle cues, with controlled peaks and short fades. Preview them before assigning them to frequent drops.

Add the **Drop Sound** action to a rule, choose a cue from its searchable single-choice checkbox list and use **Play Preview** to hear it. Ten original cues are embedded in the DLL; no built-in audio is extracted at runtime. Sound is optional and resolves independently of chat, labels and hiding.

Add custom WAV files directly to your mod's `d2rloader/custom-sounds/custom-loot-filter/` folder and click **Refresh Sounds**. The sound editor stays compact with or without custom files: search and scrolling use a fixed list area, with separate Built-in and Custom headings and exactly one selected sound. Use **uncompressed 16-bit PCM WAV**, mono/stereo, **44.1 or 48 kHz**, at most **10 seconds and 2 MiB** per file. The folder and its guide are included in the release; DLL-only users can create it manually. Up to 256 custom files are listed. Other formats are refused even if renamed to `.wav`. Share custom WAVs separately with filters that refer to them. Missing or invalid audio does not disable the rule's other actions.

Sounds use the default Windows playback device and the host application's Windows volume, independently of the game's sound-effects slider. Preview playback stops when leaving the editor. Game exit, filter application and unload stop this plugin's audio. Fresh-drop detection and per-game item deduplication apply to sounds too. During dense drops, repeated playing cues are coalesced and up to three distinct cues play concurrently, prioritizing earlier rules rather than building a long audio queue.

### Plugin sound volume

Click **Sound Volume** in the header of the main editor page or the Drop Sound picker. Enter **0–100%** or use the 10% step buttons. **0% mutes all plugin sounds**, including ordinary previews. Preview on the volume page auditions the shown candidate level; Save Volume applies it globally and Cancel preserves the previous level. Changing the saved level stops currently playing cues.

The setting is shared by every filter and applies to embedded and custom WAVs. It is stored as `sound_volume = 100` in the main settings file, `d2rloader/config/custom-loot-filter.toml`, and synchronized to the plugin's existing I Hate TOMLs mirror. Filter files, selection, unrelated settings and IHT exclusions are preserved. Missing settings default to 100%; malformed values mute with an actionable loader-log warning until corrected. Windows master/application volume still applies; in-game volume sliders do not control these sounds. Gain is applied only to this plugin's PCM buffers; it never adjusts the system/device or other plugins' volume.

## Lua to TOML converter

The release bundles the optional **LootFilterConverter.exe** under `d2rloader/plugins/custom-loot-filter/tools/loot-filter-converter/`, together with its instructions and license notices. Its source, tests, independent build script and ready-to-run EXE are kept together at `tools/loot-filter-converter/` in this repository and source download. The plugin DLL never extracts or launches the converter. It is a companion application, not a runtime plugin dependency.

1. Copy the converter folder somewhere convenient and put your `.lua` filter beside the executable.
2. Run it, enter the compatible filter's number and press Enter.
3. Read the generated conversion report. Review the TOML against your mod's item codes, stat IDs and rule order; unsupported conditions leave the entire affected rule inactive.
4. With the game closed, copy the reviewed TOML into the active mod's `d2rloader/config/Loot Filters/`, then select it in game and use **Save & Apply**.

The converter scans only its own folder, preserves the Lua and existing output files, and never executes Lua or installs a filter. Python and Lua are not required to run the EXE. Compatible literal D2RHUD/D2RLAN filters can be imported; arbitrary Lua programs cannot. [Converter instructions](tools/loot-filter-converter/README.md) describe supported syntax and limitations.

## Compatibility and language


Requires D2RLoader **Plugin ABI 5**, with the SDK **0.5.0** lifecycle, UI-thread/game-thread, resources, panels, widgets, shared events and bindable-input services. Audited against D2R **3.4.95032** and D2RLoader **1.4.1-beta**. Native paths validate expected instructions and owned widget state before use; incompatible paths fail closed and report actionable errors. This is not a guarantee of compatibility with other game/loader builds or plugins intercepting the same label functions. See [HOOK_INVENTORY.md](HOOK_INVENTORY.md).

The editor supplies 13 game locales. Catalogs prefer the active mod's loose JSON translations, then native strings and readable code/table fallbacks. Filter names and user-written comments/text remain as entered. Restart after changing source tables or localization files. Basic editor controls work with the public runtime's 64-byte WidgetService; optional services improve measurement and previews. Smooth label animation uses the verified HD rendering path. Notifications and borders remain static.

### Installing in a new mod: required data files

Install the DLL in that mod's own `mods/<mod name>/d2rloader/plugins/` folder. The editor layouts, translations, buttons and preview frame are embedded in the DLL; another plugin, the Lua converter and a development/extraction folder are not dependencies. First launch creates this mod's own settings. A clean package install selects the supplied Balanced Highlights filter; DLL-only use without supplied filters creates a copy of the embedded Balanced Highlights preset. Existing settings and filters are preserved on updates. Assign the editor key in Controls even when using the optional pause button.

For the complete graphical catalogs and table-dependent rules, provide the following loose files under `mods/<mod name>/<mod name>.mpq/data/`, preserving these relative paths. Use the target mod's current files. If a file is unchanged from the base game and missing from the mod, extract that file from your installed game with **Ladiks Casc Viewer**. Do not replace modified mod tables with vanilla copies or copy tables from a different mod; names, codes and record IDs must describe the game being played.

| Path relative to `data/` | Used for |
|---|---|
| `global/excel/weapons.txt` | Weapon codes, names, categories, Normal/Exceptional/Elite families, socket choices and inventory dimensions. |
| `global/excel/armor.txt` | Armor codes, names, categories, tier families, socket choices and inventory dimensions. |
| `global/excel/misc.txt` | Other item codes, names, categories and inventory dimensions. |
| `global/excel/itemtypes.txt` | Item Type choices, type inheritance and `itype` matching; also needs all three base-item tables above. |
| `global/excel/itemstatcost.txt` | Stat names, numeric IDs, units and descriptions; also needed for property mappings. |
| `global/excel/properties.txt` | Property choices and `property` matching, together with ItemStatCost. |
| `global/excel/skills.txt` | Named skill choices and their original numeric IDs. |
| `global/excel/skilldesc.txt` | Localized skill-name string keys. |
| `global/excel/levels.txt` | Excluded Areas catalog, localized area names and original area IDs. |
| `global/excel/charstats.txt` | Class order, class bonus names and skill-tree labels for named property choices. |
| `global/excel/uniqueitems.txt` | Unique-item records in Index, their IDs, names, preview bases and `invtransform` colors. |
| `global/excel/setitems.txt` | Set-item records in Index, their IDs, names, preview bases and `invtransform` colors. |
| `global/excel/lowqualityitems.txt` | Low-quality prefix records in Index. A prefix need not identify one image. |
| `global/excel/colors.txt` | Optional custom color codes/order for inventory tints. Standard color codes are embedded. |
| `global/ui/layouts/globaldatahd.json` | Optional mod HD color ranges and transforms. Keep any custom `basedOn` files available under the same layouts folder. Stock HD color parameters are embedded. |
| `hd/items/items.json` | Base-code-to-artwork mappings for Codes and base-image fallback in Index. |
| `hd/items/uniques.json` | Optional mod-specific unique appearance mappings. Standard record artwork metadata is embedded as a fallback. |
| `hd/items/sets.json` | Optional mod-specific set appearance mappings, with the same standard fallback. |

The plugin reads these files directly; it cannot extract them from CASC or a packed archive. `.bin` tables do not replace the listed `.txt` files. Each metadata/table file must be nonempty and at most 2 MiB, with its original columns and IDs preserved. Restart after changing tables. The plugin does not read a developer's extraction folder or automatically copy missing base files. If keeping a separate extraction/staging copy, use `d2rloader/plugins/basefiles-and-backups/basefiles/`; the runtime copies still belong at the paths listed above.

Missing files affect their features: Codes can use Manual Entry, missing Index tables have no named entries, and missing artwork mappings show the unavailable-image message. On startup, rules requiring unavailable property/type/tier data are skipped with a warning; the editor refuses to apply a draft that still requires that data. Basic code, quality, socket and numeric-index matching does not need those catalogs. Check the plugin log rather than assuming a missing table only changes presentation.

Item images are loaded by the game's own resource system. Stock `data/hd/global/ui/items/**` sprites and their `data/hd/global/ui/lowend/items/**` counterparts remain in the game installation and do not need to be extracted or shipped with this plugin. A mod using custom images must supply its corresponding assets and mappings in the mod. Model-only unique/set mappings without an available UI image fall back to standard-record or base-item artwork. This plugin does not redistribute game item sprites. Localization comes from the active game's/mod's existing strings; table names and codes provide fallbacks.

The pause-menu button is a separate, optional layout integration described below. It is not installed automatically by the DLL; the Controls binding works without it. No Loot Filter, Chronicle, Grail or I Hate TOMLs plugin is required.

## Optional pause-menu entry

The Custom Loot Filter button uses the stock Return to Game message, then opens this editor on the next UI update. This resumes gameplay before opening the editor. Bindings, filters and draft state are retained. The caption is the plugin name in all supported languages.

The DLL does not rewrite game layouts. With the game closed, identify the pause layout your mod actually uses under `data/global/ui/layouts/`: normally `pauselayouthd.json`, or `pauselayoutgardenhd.json` for the garden variant. Use the mod's existing layout; if absent, extract the matching base layout with Ladiks Casc Viewer. Only modify applicable layouts. Controller layouts that inherit the keyboard layout through `basedOn` do not need a duplicate row; check separate overrides before changing them.

The release includes `tools/add_pause_button.py` and `examples/pause-menu-row.json` beside this README. Python 3.10 or newer is needed only to run the preparation tool, not to use the plugin:

```text
python "d2rloader/plugins/custom-loot-filter/tools/add_pause_button.py" "<active pause layout.json>" --output "<prepared pause layout.json>"
```

The tool prepares a separate file for review. In a layout with `PauseTableExtra`, Loot Filter and Chronicle, it inserts the new row immediately before Chronicle. In a standard layout without that table, it inserts the row immediately before Return to Game in `PauseTable`; the other plugins and buttons are not needed. Widget order determines button order. Existing rows, comments, trailing commas, encoding marker and unrelated fields are preserved. Running it on an already integrated layout makes no further change. Unrecognized or conflicting layouts are rejected; integrate the example row manually for other menu structures, preserving the complete `onClickMessage` value.

Review the prepared copy, back up the existing target under `mods/<mod name>/backups/`, then place the copy at the original relative path under `<mod name>.mpq/data/global/ui/layouts/`. Do not copy another mod's entire pause layout. Keep any extracted staging originals in `d2rloader/plugins/basefiles-and-backups/basefiles/`. After launching through D2RLoader, verify the button's position and that clicking it resumes gameplay and opens the editor. Menu spacing and independently overridden controller layouts need checking in each mod. Updating this DLL does not overwrite an existing pause layout; retain the row when updating that layout separately. To remove the menu integration, remove only its row or restore a backup that still matches the mod.

## Build and package

Use the Visual Studio x64 Developer Command Prompt, CMake 3.29 or newer and official PluginSDK **0.5.0** headers. The plugin uses C++20. Keep generated headers and compiler output outside this source tree.

```text
cmake -S . -B ../build-custom-loot-filter -G "NMake Makefiles" -DCMAKE_BUILD_TYPE=Release -DD2RL_SDK_ROOT="<PluginSDK/SDK-0.5.0>"
cmake --build ../build-custom-loot-filter --clean-first
```

A DLL build does not need the converter. Before producing the complete release ZIP, build its portable EXE with Python 3.13 x64 and the pinned PyInstaller toolchain:

```text
python -m pip install -r tools/loot-filter-converter/requirements-build.txt
python tools/loot-filter-converter/build.py --output-dir ../build-custom-loot-filter/converter --refresh-bundled-exe
python -m unittest discover -s tools/loot-filter-converter/tests -v
cpack --config ../build-custom-loot-filter/CPackConfig.cmake -C Release -B ../build-custom-loot-filter
python tools/package_source.py --output ../custom-loot-filter-source.zip
```

Use `CLF_CONVERTER_PACKAGE_DIR` when the converter's verified portable folder is elsewhere. Packaging fails if its EXE/notices are absent. `tools/verify_distribution.py` checks the five-filter allowlist in source and release ZIPs. Generated settings, completion tokens, compiler output and private QA profiles are excluded; the verified companion converter EXE is an explicit included artifact. The retained developer Test Item code is disabled by default (`CLF_ENABLE_TEST_ITEM=OFF`) and must stay disabled in public packages.

The ten original sound WAVs and their deterministic generator are retained in `resources/source/sounds/` and `tools/build_drop_sounds.py`. They are MIT-licensed original cues by MadMike. CMake embeds the checked-in WAVs; run the generator when deliberately regenerating them. WinMM is a Windows system dependency, not an extra download.

Original sprites and their build/export tools stay in `resources/` and `tools/`; see `resources/README.md` in the source. Distributed browser-readable previews live in `d2rloader/custom-sprites/custom-loot-filter/` inside the mod. Each panel size has its own composition with the same border thickness. [SCREENSHOTS.md](SCREENSHOTS.md) contains the screenshot gallery and silent demo link.

MIT License; see [LICENSE](LICENSE) and [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md). The converter's bundled runtime notices accompany its EXE.

> If you redistribute this plugin or a modified version, credit to **MadMike** in your README or release description is appreciated. This credit is optional under the MIT License and is not an additional license condition. MIT's copyright and license notice requirements still apply.


## Testing update 1.0.1

Avoids repeated empty shine-table clearing and reuses the label style for its border. Built with the documented SDK 0.5.0 / Plugin ABI 5 interface. Native hook targets and expected-byte witnesses are unchanged. In-game verification is pending.
