# Custom Loot Filter setup

**Currently compatible only with D2RLoader 1.3.1. Other versions may have unexpected effects.**

Use the in-game editor for ordinary changes. Save Field updates the draft; Save & Apply validates, saves and activates it. Keep a personal copy of a preset before changing it. The five supplied filters are described in FILTERS.md. Installation and loose-data requirements are in [README.md](README.md).

## Files and switching

Settings are in `d2rloader/config/custom-loot-filter.toml`. Filters are `.toml` files in `d2rloader/config/Loot Filters/`. Names appear without their extension. Previous/Next Filter bindings follow this alphabetic filename list and wrap at either end. Switching applies the target immediately and reports its name in local chat; it is refused while editing to protect the draft. Invalid targets leave the current filter active.

Clean package installs initially select Balanced Highlights. DLL-only installs generate `Default.toml` from the same embedded approved preset. Without loose tables, its code/quality rules work and metadata-dependent rules are skipped with a log warning. Existing selected filters and user settings are preserved. Runtime completion metadata is not a plugin enable switch and should not be copied into distribution examples.

## Delete a saved filter

On the main editor page, select the filter to edit and click **Delete Filter**. Check the exact filename in the confirmation. It targets the loaded saved file, including when you have typed a different Name. Unsaved edits are discarded only after you confirm; Cancel retains them. The button is absent for a new unsaved filter.

The active filter switches to the next usable saved filter with wraparound if deleted; deleting an inactive filter keeps the active one. At least one usable filter must remain. The local file and its existing I Hate TOMLs mirror are backed up and removed in one transaction. A failure restores the previous files and selection. Timestamped `deleted-*` backups under `d2rloader/plugins/basefiles-and-backups/backups/custom-loot-filter/` include RESTORE.tsv and exact file copies. Restore files while the game is closed and then select the restored filter normally.

## Rules, comments and priority

Add Rule creates an empty custom rule. Add a Comment to name it; the comment stays at the top and supports color tags. Click a heading for its summary, Duplicate or Delete. The small heading arrows move rules; Property/Stat row arrows move conditions and can change which OR group they belong to. Inspect the brackets after moving. Collapsing, comments and header color are visual only.

Every ordinary item restriction in a rule must pass. Within a list, any listed value passes. Each ungrouped Property/Stat condition is required; every OR group needs at least one complete passing condition. One condition's inclusive range remains atomic.

Actions resolve independently from top to bottom. The first matching notification, drop sound, label, border, background, non-None text animation, non-None background animation and visibility action wins. Different rules may supply different actions. An earlier Hide False protects against later Hide True. Otherwise a matching Hide True hides the ground label and ground model/sprite even if other appearance actions already matched. None removes an animation action from this rule, so a later rule can still supply one.

Put specific exceptions above general rules. An early broad Jewelry label can shadow a later Ring label, while a later border may still apply. Identical label rules with the same restrictions do not stack. Exclusions affect their own rule, not all other rules. See the README for troubleshooting overlapping rules.

## Conditions

| TOML key | Meaning |
|---|---|
| `enabled = false` | Retains a disabled rule without matching it. Omit for enabled. |
| `codes = ["rin", "amu"]` | Exact base codes; either entry may match. |
| `exclude_codes = ["rin"]` | These bases cannot match this rule. |
| `itype = ["weap", "armo"]` | Types and their descendants from the active mod's ItemTypes/base tables. |
| `qualities = ["normal", "superior"]` | Item quality, independent of base tier. |
| `rarity = ["elite"]` | Normal/Exceptional/Elite base tier. Also accepts 0/1/2. |
| `index = ["unique:248", "set:0"]` | Records from UniqueItems, SetItems or LowQualityItems, with namespaces. Legacy numeric IDs remain supported. |
| `sockets = [0, 3, 4]` | Any listed socket count, including zero. |
| `ethereal = true` | Ethereal only; false means non-ethereal; omission accepts either. |
| `runeword = false` | Excludes completed runewords; omission accepts either. |
| `exclude_towns = true` | Excluded Areas: skips this rule in all five act towns. |
| `exclude_areas = [2, 3]` | Other excluded area IDs from the active mod's Levels table. |
| `player_level = ">= 20"` | Character level comparison. |
| `gold_amount = ">= 100"` | Ground gold amount comparison. |
| `property.str = ">= 10"` | Compares the resulting stat(s) mapped by Properties. |
| `stat.39 = ">= 40"` | Direct stat ID/name comparison; numeric IDs do not require a stat-name table. |

Qualities are `inferior`, `normal`, `superior`, `magic`, `set`, `rare`, `unique`, `crafted`. A qualified Index avoids confusing equal IDs in different quality tables. Record numbers and property parameters belong to the target mod's tables, not another mod's filter.

**Item Type plus Excluded Codes** can target a whole category with specific exceptions:

```toml
[[custom-loot-filter.rules]]
itype = ["ring", "amul"]
exclude_codes = ["rin"]
border = "gold"
```

This considers jewelry but excludes the `rin` base from this rule. That item may still match other rules. Codes and Excluded Codes both have searchable pickers and Manual Entry. Equipment families align Normal, Exceptional and Elite variants; hover previews show the full name/code and available artwork. Search, paging and Selected Only preserve choices.

**Excluded Areas** offers a Towns checkbox and a searchable area list, ordered by numeric area ID. Names prefer the active mod's local JSON translations. The rule tests the item's area, with supported player-area fallback, and fails closed if a required location cannot be established. Unknown or missing metadata is reported rather than silently broadening exclusions.

## Property and Stat comparisons

Choose Property or Stat, Browse by readable name/code/ID, select it, then enter a comparison and Value. At least includes the entered amount; Exactly accepts that amount only. Between includes both endpoints. Missing stats count as zero, so an upper bound or Exactly 0 can match items without the bonus.

| Syntax | Meaning |
|---|---|
| `">= 3"` | At least 3 |
| `"> 3"` | More than 3 |
| `"<= 3"` | At most 3 |
| `"< 3"` | Less than 3 |
| `"== 3"` | Exactly 3 |
| `"!= 3"` | Anything except 3 |
| `"10..20"` | Property/Stat range from 10 through 20, inclusive |

Choose one bonus per new condition. Class choices appear below Value with the whole-class checkbox first. Skill, Oskill and Skilltab keep their searchable Choose Skill list; a specific skill or tree is required. Multiple tree conditions, including several trees of the same class, can coexist with independent comparisons and AND/OR grouping. Readable names are shown instead of raw parameter IDs where the mod supplies them.

```toml
[[custom-loot-filter.rules]]
property.skilltab.0 = ">= 1"
property.skilltab.2 = ">= 1"
bonus_groups = [[1, 2]]
label = "{item} [Amazon tree]"
```

The illustrative standard-table IDs above mean Bow/Crossbow OR Javelin/Spear Skills. Check the target mod's named picker before using numeric IDs. Without `bonus_groups`, both conditions are required.

For **(Strength OR Dexterity) AND (Energy OR Vitality)**, add four conditions then join the first pair and second pair separately:

```toml
[[custom-loot-filter.rules]]
property.str = "10..20"
property.dex = "15..25"
property.enr = ">= 5"
property.vit = ">= 5"
bonus_groups = [[1, 2], [3, 4]]
border = "white"
```

Group numbers refer only to Property/Stat conditions, starting at 1 in source order. Codes, Quality, Sockets, gold amount and other restrictions remain required outside the groups. An internally compound property stays one condition: `res-all >= 40` requires each of fire, lightning, cold and poison resistance to pass. Other bonuses are not added together to satisfy one condition.

Property values use mapped modifier units; direct Stats use raw game units and may have special encodings. Properties need loose Properties and ItemStatCost tables. A parameter suffix selects a layer, for example `property.skilltab.0` or `stat.188.0`. Skill IDs come from Skills. Named aliases such as `amazon_bow_skills`, `fire_resist` and `all_resist` remain supported. Equivalent speed-property aliases share one readable option only when their mappings agree in the mod.

### Chance to cast and charged skills

Search for Chance to Cast or Charged Skills in Properties. Choose the specific skill; these conditions test presence and need no numeric Value. The charged-skill picker excludes passive and aura skills. Item-trigger variants retain their event, such as On Striking or When Struck. The saved compatibility form includes a positive comparison, which represents presence rather than cast chance, charge count or spell level.

```toml
[[custom-loot-filter.rules]]
property.hit-skill = { params = [54], value = ">= 1" }
label = "{item} [Proc]"
```

Skill 54 is an illustrative standard-table ID; choose by name in your mod. Presence is tested even for an unidentified item's server-side modifiers. That does not reveal rolls in the ordinary item tooltip.

### Legacy multiple-parameter syntax

Older files can retain `params = [...]`, `value` and optional `min_matches`. The editor creates separate single-bonus conditions instead. Explicitly choosing a replacement bonus simplifies the old condition. Existing supported syntax is preserved when editing unrelated fields.

```toml
property.skill = { params = [254, 255, 270], value = "== 3", min_matches = 2 }
```

This requires at least two distinct listed parameters to meet Exactly 3. It does not sum smaller bonuses. Prefer separate conditions and visible groups for new rules.

## Labels, backgrounds and notifications

Ground Label edits label text, border, background and independent animations. Leave text empty to keep a border-only action. Chat Notification sends a private local chat line on a matching fresh drop. No notification is sent unless `notify` is defined. Notifications and borders remain static.

| Key | Example |
|---|---|
| `label` | `"{green}{item}{default} [Keep]"` |
| `notify` | `"Found: {item} [Keep]"` |
| `item_color` | `"gold"` overrides the current item's notification color. |
| `border` | `"purple"` adds a colored label outline. |
| `background` | `"blue"` changes the label background. |
| `label_animation` | `"rainbow_sweep"` animates the text. |
| `background_animation` | `"rainbow_pulse"` animates the background. |
| `hide` | `true` hides the ground label, ground model/sprite and common HD item shine; `false` protects the item from later filter hiding. Hold Show Hidden Items (Hold) to reveal it temporarily. |

Color tags change following text: `{white}`, `{red}`, `{green}`, `{blue}`, `{gray}`, `{gold}`, `{orange}`, `{yellow}`, `{purple}`, `{pink}`, `{default}`. The editor's Examples panel shows rendered results. Use the supported picker for border/background choices.

- `{item}` inserts the current item's name. Ground labels use the native current name; chat resolves the localized base name and drop color.
- `{item:rin}` inserts the localized base name of a specific code, here Ring, independent of the current rule. Fixed references can appear several times and combine with `{item}`. Missing metadata falls back to the code.
- A **prefix** is text before `{item}`; a **suffix** is text after it. `Found: {item} [Keep]` uses both.
- Without `{item}`, the supplied text replaces the name. `[{red}Prefix]` displays only `[Prefix]` in red, including the brackets.
- `{default}` returns to the appropriate default text color. A border choice does not recolor the text.

```toml
[[custom-loot-filter.rules]]
codes = ["mp5"]
label = "{green}{item}{default} [like {item:rin}]"
background = "blue"
border = "gold"
label_animation = "pulse"
background_animation = "rainbow_sweep"
notify = "Potion: {item}"
```

The native label buffer is bounded. An oversized replacement retains the original name rather than overflowing. Prefer concise text in crowded areas. Custom text does not change item identity, stats or inventory/tooltips. A hidden label does not delete the item.

## Animations and previews

Text Animation and Background Animation are independent. Each selector has a small PREVIEW sample before committing. Save Field updates the draft; Save & Apply activates it.

| Mode | Behavior |
|---|---|
| None | No animation action from this rule. |
| Rainbow | Smooth hue cycle over 4.2 seconds. |
| Pulse | Preserves color and fades opacity between 25% and 100% over 1.8 seconds. |
| Flash | Shows/hides its target every 500 ms. |
| Rainbow Pulse (Slow) | Six-second opacity pulse with a twelve-second hue cycle. |
| Rainbow Sweep | Fine rainbow moves continuously to the right, wrapping every six seconds. |

TOML names are `none`, `rainbow`, `pulse`, `flash`, `rainbow_pulse`, `rainbow_sweep`. Pulse/Flash preserve inline text colors; rainbow modes supply their own hues. Text Flash hides letters/shadow while keeping background, border and click target. Background animation also works with the native background if no custom background is selected.

The action preview uses measured native text and, when available, a matching observed ground label's metrics and scale. Without a ground sample it fits its own sample. Wide samples are clipped to available space. A sole selected quality sets a representative sample color; otherwise the sample is neutral white. Explicit tags take precedence. Notifications preview their own default color.

Animation retains the same text widgets, geometry and click bounds. The HD paint contract applies colors at draw time; unsupported native paths keep a static fallback. Background sweeps cover every pixel once, with up to 1024 fine columns on exceptionally wide labels.

## Testing a rule

Use a common item, a visible label/border and a short identifiable notification. Apply it, check ground labels, then obtain a fresh monster drop for the chat test. Inventory drops normally use a different event. Walking away and returning should not repeat a notice for an already announced item. Review the log for missing metadata or unavailable native services. Test both pass and fail cases before relying on hiding rules.

Catalogs read the target mod's loose tables and JSON strings; they do not extract game archives or rewrite tables. Incomplete data can prevent applying a draft, or cause startup rules to be skipped with a warning. Fix the file requirements in README rather than removing restrictions to make a rule load.

## Drop Sound action

Use the compact searchable checkbox list and Play Preview. Only one sound is selected at a time; large custom lists scroll within the same panel. Built-in IDs are `soft-click`, `chime`, `bell`, `double-chime`, `crystal`, `fanfare`, `alert-burst`, `arcade-jackpot`, `heavy-gong`, and `rising-siren`. For example, `sound = "bell"`. Built-ins are embedded in the DLL.

Put a custom file directly in `d2rloader/custom-sounds/custom-loot-filter/`, click Refresh Sounds, then select it. For example, `sound = "file:My Alert.wav"`. Only 16-bit uncompressed PCM WAV, mono/stereo, 44.1/48 kHz, at most 10 seconds and 2 MiB is supported. No absolute paths or subfolders. None removes the action. Missing or invalid audio leaves other actions working.

Sound follows fresh-drop detection and independent first-match action priority. Old ground loot and inventory drops stay quiet. Three concurrent distinct cues maximum; repeated playing cues coalesce and earlier rules have priority. Preview stops on editor exit; game exit/filter application/unload stop owned audio. Use Windows host volume; the game sound-effects slider does not control these cues. Custom WAVs must accompany a shared filter separately.

## Plugin sound volume

Click **Sound Volume** in the header of the main editor page or the Drop Sound picker. Enter **0–100%** or use the 10% step buttons. **0% mutes all plugin sounds**, including ordinary previews. Preview on the volume page auditions the shown candidate level; Save Volume applies it globally and Cancel preserves the previous level. Changing the saved level stops currently playing cues.

The setting is shared by every filter and applies to embedded and custom WAVs. It is stored as `sound_volume = 100` in the main settings file, `d2rloader/config/custom-loot-filter.toml`, and synchronized to the plugin's existing I Hate TOMLs mirror. Filter files, selection, unrelated settings and IHT exclusions are preserved. Missing settings default to 100%; malformed values mute with an actionable loader-log warning until corrected. Windows master/application volume still applies; in-game volume sliders do not control these sounds. Gain is applied only to this plugin's PCM buffers; it never adjusts the system/device or other plugins' volume.

### Temporary reveal

**Shift** reveals hidden ground labels, models and common HD shine while held. Release it to restore filtering. In the editor's home page, choose **Reveal Key**, then Shift, Ctrl, or Controls only, and **Save Key**. Cancel preserves the current setting. This preference is shared by all filters and saved as `reveal_modifier = "shift"`, `"ctrl"`, or `"none"` in the plugin settings. Missing preferences default to Shift; existing I Hate TOMLs exclusions and other settings are preserved.

Ordinary **Show Hidden Items (Hold)** bindings in Controls continue working alongside this preference. D2RLoader 1.3.1 rejects standalone Shift/Ctrl in its plugin Controls rows, so configure those two keys through Reveal Key instead. The extra key continues its normal game behavior. Focus loss, leaving the game, opening the editor or focusing a text-entry/Controls widget cancels its reveal state. Release and press it again after returning to gameplay.

This never edits filter rules or their saved Hide actions. Visible items keep their normal shine. Custom item overlays may require separate support.
