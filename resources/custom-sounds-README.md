# Custom Loot Filter sounds

Put your own `.wav` files directly in this folder, then open a rule's **Drop Sound** action and click **Refresh Sounds** (opening the sound editor also refreshes it). The compact panel uses single-choice checkboxes. Built-ins and custom files have separate headings; search and scrolling keep the panel size fixed. Select a sound and click **Play Preview**. Save Field changes the draft; Save & Apply activates it.

Supported format: **WAV, uncompressed 16-bit PCM, mono or stereo, 44,100 or 48,000 Hz**. Each file must be at most **10 seconds and 2 MiB**. Renaming an MP3 to `.wav` does not convert it. Export PCM WAV from your audio editor. Subfolders, linked files and other encodings are ignored or refused. The list supports up to 256 custom files.

The ten standard cues are embedded in the DLL. They are never extracted here. Custom files stay external; include the corresponding WAV separately when sharing a filter. A missing/invalid sound stays editable and does not disable that rule's other actions. The loader log reports playback errors. Refresh Sounds reloads changed files.

Audio uses the Windows default playback device and the host application's Windows volume, independently of the game's sound-effects slider. Keep your recordings at a comfortable volume. Preview playback stops when you leave its editor; game exit, filter application and plugin unload stop owned audio.

Each fresh drop selects the first matching sound action independently of its chat and label actions. At most three distinct drop cues play concurrently. Repeated cues already playing are coalesced; earlier rules take priority. There is no accumulating sound queue. Inventory drops and old ground loot stay quiet.

TOML examples: `sound = "chime"` or `sound = "file:My Alert.wav"`. Built-in IDs: `soft-click`, `chime`, `bell`, `double-chime`, `crystal`, `fanfare`, `alert-burst`, `arcade-jackpot`, `heavy-gong`, `rising-siren`. Choosing None removes this rule's sound action, allowing later rules to supply it.

## Plugin sound volume

Click **Sound Volume** in the header of the main editor page or the Drop Sound picker. Enter **0–100%** or use the 10% step buttons. **0% mutes all plugin sounds**, including ordinary previews. Preview on the volume page auditions the shown candidate level; Save Volume applies it globally and Cancel preserves the previous level. Changing the saved level stops currently playing cues.

The setting is shared by every filter and applies to embedded and custom WAVs. It is stored as `sound_volume = 100` in the main settings file, `d2rloader/config/custom-loot-filter.toml`, and synchronized to the plugin's existing I Hate TOMLs mirror. Filter files, selection, unrelated settings and IHT exclusions are preserved. Missing settings default to 100%; malformed values mute with an actionable loader-log warning until corrected. Windows master/application volume still applies; in-game volume sliders do not control these sounds. Gain is applied only to this plugin's PCM buffers; it never adjusts the system/device or other plugins' volume.
