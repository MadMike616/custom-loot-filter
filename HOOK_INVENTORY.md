# Hook Inventory — Custom Loot Filter

## Plugin metadata

| Field | Value |
|---|---|
| Plugin name | Custom Loot Filter |
| Plugin ID | custom-loot-filter |
| Release version | 1.0.3 |
| Inventory updated | 2026-12-08 |
| Source revision | Release runtime/config SHA-256 a99d9d25900594f450c5f1bbe776f5104db08588bc733ba9e1517325f3162df5 |
| D2R build(s) audited | D2R 3.4.95032 / loader-Core 1.4.1 read-only code capture; live feature retest pending |
| D2RLoader SDK / Plugin ABI | SDK 0.5.0, ABI 5 |
| Audit status | Complete |

## Scope and method

Audited the release's `src/` native/OS interception code, registration paths, lifecycle cleanup and byte-contract headers. Compared all ten hook targets and expected entry bytes with the tested pre-release source: unchanged. The native item-code lookup, local chat append, scene/component lookup and particle rendering-enable functions are guarded helper calls, not hook sites. Reviewed dedicated callback-free WinMM playback; it installs no native/OS hook. SDK lifecycle, game/UI thread, panel and named input registrations are ordinary callbacks. Standalone Shift/Ctrl use bounded physical-key polling plus optional SDK key-listener events, with validated focus/session checks and no additional OS hook. The companion converter runs independently and installs no plugin hook.

## Hook sites

| Site ID | Type | Target | Address / identifier | Operation | Guard / validation | Source reference | Notes |
|---|---|---|---|---|---|---|---|
| H-01 | Inline | Client new-ground-item receive handler | RVA 0x1C6B60 | Forwards the item creation packet to the original handler, then observes the new client unit. | Checks the 14-byte callee prologue, packet decode and item layout, fresh-drop flag and falling mode, offline game mode, and SDK local-chat service fields. | `src/plugin.cpp` — ObserveNewGroundItem, D2RLoaderLoadPlugin | Receives world-item action 0. Inventory drops normally use action 2. The plugin remembers matching item IDs for the current game. |
| H-02 | Inline | Shared ground-label renderer | RVA 0x1FA8E0 | Forwards native drawing with selected background and temporary animated text colors, then adds a border to matching labels. | Checks expected entry bytes, both input paths' calls and item ID layout, the rectangle coordinate transform and draw helper, background/text argument witnesses and pairing, and gameplay session. | `src/plugin.cpp` — PaintGroundLabel, InstallBorderHook | Installed after byte validation so profiles can enable borders without restarting. The game thread supplies the rule match for the label's item ID. |
| H-03 | Inline | Ground-label formatter | RVA 0x1FA9F0 | Rejects hidden candidates and scopes custom name writing before text measurement. | Checks expected entry bytes and three native caller sequences, including both keyboard paths and the controller path. At runtime checks return address, label arguments, client item header, and session. | `src/plugin.cpp` — FormatGroundLabel, InstallLabelFilterHook | Installed after validation to support live profile switching. Rule evaluation uses the local game thread. |
| H-04 | Inline | Item ground-name writer | RVA 0xCBEB0 | Applies a label template before the formatter measures its dimensions. Animation no longer inserts color markers. | Checks entry bytes, the formatter call and 128-byte capacity, and the native bounded UTF-8 copy. At runtime restricts writes to the active formatter's unit and destination and the verified caller. | `src/plugin.cpp` — WriteGroundName, InstallLabelTextHook | Installed after validation for live template changes. Overflow keeps the native name. |
| H-05 | Win32 input-message | WH_KEYBOARD_LL | N/A | Routes typed characters and native editing keys to the editor’s focused textbox, including single-line Up/Home and Down/End normalization on TextEntry-capable runtimes. | SDK UI thread also owns the foreground host window; foreground process equals plugin host; active offline gameplay session; validated textbox vtable and active/visible owned panel ancestry; other keys continue the hook chain. | `src/editor_keyboard.hpp` — Start, Callback, HostLayout, Stop | Renewed after each native editor layout is fully opened and populated. No keystrokes are logged. Hidden panels cannot capture keys; explicit Close, gameplay exit and shutdown remove the hook. |
| H-06 | Inline | HD glyph painter | RVA 0x658510 | Forwards glyph drawing with a copied RGBA argument for ground-label or private preview animation. | Exact 23-byte entry, position/RGBA/alpha reads and return RVA 0x908580; active label-paint session and thread-local scope, or private preview span/shadow marker within its verified owned bounds, native scale and HD session. Other callers/colors pass through unchanged. | `src/label_appearance.hpp` — PaintLabelGlyph, PaintLabelGlyphAt; `src/preview_paint.hpp` — PreviewGlyphColor; `src/plugin.cpp` — InstallBorderHook | Preserves source text, palette, glyph position and click bounds. Ground Flash restores its temporary first-byte suppression immediately; preview Flash changes copied text/shadow alpha without rebuilding widgets. |
| H-07 | Inline | Native UI filled rectangle, after initial width guard | RVA 0x657B99 | Forwards all ordinary rectangles; draws only the opted-in, owned preview background with its selected animation and fine screen-space gradient. | Exact unchanged entry guard at 0x657B90, 14-byte whole-instruction hook span without relative instructions, RectangleWidget fill caller 0x85A525, private marker, session, HD mode, verified owned panel/child ancestry and exact published pixel bounds. | `src/preview_paint.hpp` — PaintPreviewRectangle; `src/plugin.cpp` — InstallBorderHook | Existing helper RVA 0x657B90 remains the caller entry. Invalid-width early return remains before the hook. All other callers/colors pass through unchanged. |
| H-08 | Inline | Extended unit-flags query | RVA 0x34FB00 | Replaces the pure getter; overrides NoDraw/Visible results only for audited ground-item renderer/selection callers using the cached Hide result. | 18-byte entry and complete getter-body witnesses; HD queries at 0x76C322/0x76C337, visible/not-NoDraw predicate and mesh visibility update; classic render-list and selection callers; active offline session, item type, ground/falling mode and game-thread match cache. | `src/plugin.cpp` — QueryRenderFlags, RenderFlagsResult, HideGroundModel, InstallGroundModelHide; `src/ground_model_contract.hpp` | No trampoline requested for the conditional prologue. Other masks/callers return the native read-only flagsEx test. No native flags/model pointers are written. |
| H-09 | Inline | Unit NoDraw query | RVA 0x34F9A0 | Replaces the pure getter; makes matching ground items use native classic sprite/overlay early-outs. | 18-byte entry and getter-body witnesses; classic visibility query at 0x1CCB00, unit draw early-out and overlay query at 0x1502CF; same session/offline/item/cache gates as H-08. | `src/plugin.cpp` — QueryNoDraw, NoDrawResult, InstallGroundModelHide; `src/ground_model_contract.hpp` | Native NoDraw is always preserved. Other callers return the native bit result. Both query hooks must install before either changes visibility. |
| H-10 | Inline | Per-unit scene render update | RVA 0x754DB0 | Forwards all four native arguments, then suppresses only overlay 70 particle rendering for cached hidden ground items; restores the saved rendering state when revealed. | 21-byte whole-instruction entry; nine additional scene/binding/overlay/component/setter witnesses; active offline session, item type, bounded lists/hash spans, complete entity-generation match and particle-identity match before restoration. | `src/ground_gleam.hpp` — RenderUnit, Apply, Particle, Restore; `src/ground_gleam_contract.hpp`; `src/plugin.cpp` — InstallGroundGleamHide | Uses native rendering-enable helper 0xF6A830 and component lookup 0x6707B0. No unit flags, item state or game files are written. Restore checks live entity/particle identity and skips stale scene objects. |

## Known collision overlaps

| Other plugin | Shared target | Relationship | Evidence / notes |
|---|---|---|---|
| Pyre Loot Filter | RVA 0x1FA8E0, RVA 0x1FA9F0, RVA 0xCBEB0 | Same entries | `pyre-lootfilter/src/label_pipeline.h` names the same label renderer, formatter, and name writer. |
| UnHoarder | RVA 0x1FA8E0, RVA 0x1FA9F0, RVA 0xCBEB0 | Same entries | UnHoarder documents the renderer in its compatibility contract and installs its formatter and name writer hooks in `src/plugin.cpp`. |
| Ethereal Ground Tag | RVA 0x1FA9F0, RVA 0xCBEB0 | Possible shared entries | The audited source can intercept the same formatter and name writer, depending on build and available sites. |
| Map Seed Selector; Shared Stash Page Notes; I Hate TOMLs | WH_KEYBOARD_LL | Possible shared OS input channel | The local source for each installs a low-level keyboard hook. Custom Loot Filter captures only its own focused input; unrelated keys call the next hook. |


## Audit notes

The release retains ten audited native/OS interception sites and their byte witnesses from the tested pre-release build. No loader or game executable is modified on disk. Native hooks and helper reads validate their expected instructions, object layouts and supported gameplay state; unverified paths fail closed. There is no explicit game-version gate.

HD and classic label/model visibility uses cached game-thread rule results, including Property/Stat groups and Show exceptions. The item-shine helper handles common overlay 70 only and restores saved rendering state using live entity generation and particle identity checks. Other custom effects are outside this check. Hidden items still exist and are simulated; no FPS gain is promised or measured.

The extra Shift/Ctrl reveal key supports the 32-byte InputService prefix in the tested loader. Its plugin binding validator rejects standalone modifiers, so the plugin's Reveal Key page selects Shift, Ctrl or Controls only. Native Controls and textbox focus suppress the extra modifier through guarded read-only widget inspection. Ordinary Controls bindings remain available alongside it. No loader validator is patched.

Preview animation uses immutable paint snapshots, retained owned widgets and verified bounds; other glyph/rectangle callers pass through unchanged. All UI mutations use SDK UI-thread services. Audio owns bounded PCM buffers and callback-free waveOut voices. Configuration changes preserve unrelated settings and IHT exclusions; rules and saves are not changed by held reveal.

The user confirmed successful dense cow-level stress testing, ground-model/label/common-shine hiding and the final Shift/Ctrl reveal fix before authorizing release. Automated matching, parser, lifecycle, persistence, native-contract refusal, modifier/focus, editor, 113 layout scenes, resource and package checks supplement those observations. No comprehensive compatibility testing with other label-hook plugins or other game/loader builds has been performed.

Source and packages contain exactly five approved gameplay filters; private QA and personal filters are excluded. The optional portable converter and its required runtime notices are distributed with source and releases. Game-derived resource notices remain in THIRD_PARTY_NOTICES.md.

2026-12-06 optimization refresh: Avoids repeated empty shine-table clearing and reuses the label style for its border. The interception-site table and native byte-contract sources were compared with the baseline and are unchanged. SDK 0.5.0 / ABI 5 retained by user decision. Live testing is pending.

ABI 5 migration (2026-12-06): source-owned hook sites and expected-byte witnesses are retained from this plugin's own baseline. Rebuilt for D2RLoader 1.4.0-beta. Existing audit limitations remain; in-game verification is pending.

2026-12-07 loader 1.4.1 repair: Adapted the supplied 1.4.0 port findings for 1.4.1: removed obsolete item-dispatcher/chat witnesses, retained packet/callee/item-layout checks, replaced private chat calls with checked SDK postLocalLine, replaced private UI-manager slots with owned native panel lookup, and requalified stat/area helper witnesses. All 100 retained native contracts match the read-only capture. Ten interception sites remain unchanged; optimized editor/input/layout behavior, filters and resources retained. Korean-only IME changes were not imported. In-game feature/lifecycle checks remain pending. Historical audit notes above describe their stated baseline, not new runtime validation.


Release preparation 2026-12-08: verified against the authoritative repaired source. Native profiles, assembly adapters, interception addresses and expected byte contracts are unchanged. Only the normal-probability Release build is distributed.
