# PocketPal — Next Level Product Plan

**Status:** proposal · **Target:** PocketPal 1.0 “Cozy Burrow”  
**Inputs:** `AGENTS.md` handoff manual, `docs/DESIGN_MASTER.md` (v2.0), existing repo docs, and the design research summarized below.

---

## 1. Where we are today

PocketPal is already a feature-rich prototype with a verified firmware build:

- **Build:** `pio run -e esp32c3` succeeds. RAM 95,772 / 327,680 bytes (29.2%), flash 1,331,126 / 3,145,728 (42.3%).
- **Hardware:** ESP32-C3, 1.8" ST7735 160x128 color TFT, MPU6050 on shared I2C, GPIO 10 button, GPIO 20 servo haptics, GPIO 5 piezo chiptune.
- **Companion:** 50 clips / 105 frames, autonomous scheduler, growth, personality tendencies, care actions, NVS V8 saves with V1–V7 migrations.
- **Productivity:** habits, tasks, focus timer, daily/weekly quests, reminders, coin/XP economy, shop.
- **World:** journeys, inventory, garden, fishing, aquarium, crafting, memory game.
- **Connectivity/Feel:** weather with pinned CA certs, local Safari portal, motion gestures, servo haptics, 8-bit sound API.

### What is not yet “next level”

1. **The visual foundation is still mid-migration.** The active tree runs the temporary `RetroDisplay.h` + `RetroSprites.h` experiment. `DisplayTft.h` and `UiSprites.h` remain as the older implementation, and `RetroSprites.h` was empty until it was temporarily filled with the existing icons.
2. **The supplied design docs and the code disagree.**
   - `DESIGN_MASTER.md` / `AGENTS.md` describe a **128x64 logical canvas upscaled to 160x128**, 8 KB buffers (`colorBuf[64][128]`), 5x7 + 10x20 fonts, and a footer at `y = 55..63`.
   - The actual code is **native 160x128 1:1**, 20 KB + 20 KB buffers (`colorBuf[128][160]`), 6x10 / 7x13 / logisoso-24 fonts, and a footer at `y = 111..127`.
   - The repo’s own `README.md`, `docs/ARCHITECTURE.md`, `docs/OLED_UI.md`, `docs/DESIGN_LANGUAGE.md` still describe the old SH1106 128x64 monochrome hardware.
   - There are currently **three palette definitions** in play (`DisplayTft.h`, `RetroDisplay.h`, `DESIGN_MASTER.md`), differing by a few warm hex values.
3. **Legacy 128x64 drawing still leaks into the 160x128 UI.** `render()` in `src/main.cpp` still draws the feedback toast at old 128x64 coordinates/width over the new habitat.
4. **The web portal is a long single-page settings sheet.** It is functional, but lacks the device’s visual language, a sound studio, onboarding, and mobile app-grade navigation.
5. **No signature first-run / daily ritual.** Boot, first boot, morning, and evening are functional, not memorable.
6. **No retention/keepsake layer.** No journal, achievements, postcards, accessories, themes, backup/export, or OTA path.
7. **Hardware acceptance, long-run soak, and power-cut testing are still pending.**

---

## 2. North Star: “A warm pocket instrument that feels alive at a glance”

PocketPal should feel like a **Tamagotchi designed by Teenage Engineering**:

- **Companion first, productivity quiet.** The rabbit and burrow are the hero. Work lives in a calm status strip, a single Today hub, and edge-peek portals.
- **Tri-sensory coherence.** Every meaningful moment pairs visual micro-motion, a servo knock, and an 8-bit chime within the same beat.
- **One glance, one gesture, one verb per surface.** A glance answers “how is Mochi / what’s next?”; one physical control gets you there; each screen does one job.
- **Physical craft.** Clicky button, satisfying servo knock, tactile packet/paper palette, crisp pixel art, spring motion that settles to exact rest.
- **Quiet resilience.** No cloud account, no nagging, no lost pet, no jank, no idle SPI traffic.

**What “amazing” means in practice**

- A first-time visitor understands the device in **5 seconds** and pets Mochi within **60 seconds** of first boot.
- Home, Today, Focus, and the Morning Postcard are memorable enough to show someone.
- Every screen is readable at a glance, fits without clipping, and navigates with one button and optional tilt.
- The phone portal feels like the same product, not a debug console.
- It survives a 72-hour soak, repeated power cuts, and Wi-Fi/NTP reality without losing state.

---

## 3. Design research synthesis

### 3.1 What the best tiny devices do

| Source | Evidence | What we take |
| --- | --- | --- |
| **Playdate** (Panic + Teenage Engineering) | Tiny handheld, “buttons feel perfectly clicky”, screen becomes a “very nice low-power clock” when idle, and a season of daily games creates ritual. | Always-on **Burrow Clock** idle mode, tactile button feel, daily surprise/ritual cadence, one strong primary interaction. |
| **Apple watchOS HIG** | “Quick, glanceable, single-screen interactions”, “minimize the depth of hierarchy”, consistent physical control (Digital Crown). | Home must answer the essential question in one glance; keep navigation depth shallow; reuse the same physical control model everywhere; surface context before configuration. |
| **Teenage Engineering / Dieter Rams** | Hardware as instrument: fewer controls, clear affordances, physical feedback doing the emotional work, constraint as identity. | Strong grid, restrained chrome, “the constraint is the style”, physical feedback over extra on-screen widgets. |
| **NN/g progressive disclosure** | Defer advanced or rare features to secondary screens to reduce learning cost and errors. | The device is presence + quick actions; the browser is the editor/config console. Settings stay deep. Home stays clean. |
| **NN/g recognition over recall** | Users recognize options faster than they recall commands. | Icon + label everywhere, visible gesture hints, previews for Focus durations, first-use coach marks, an always-available Help page. |
| **NN/g Fitts’s law** | Larger, closer targets are faster; the physical button is our huge target. | On device, reduce required presses and use hold shortcuts; on web, touch targets >= 44px and actions anchored near the thumb. |
| **NN/g aesthetic-minimalist design** | Interfaces should not compete with relevant content. | Today is not a dashboard; Home is not a stat page; one hero number per screen. |
| **WebAIM / WCAG contrast** | Text needs 4.5:1 (3:1 for large text); non-text UI needs 3:1. | Audit the warm palette now. Several current pairs fail for small text (see §3.2). |
| **PICO-8 / Lospec constrained palettes** | A small fixed palette and chunky pixels build instant identity; silhouettes must read before details. | Fixed 32-color token set, 1:1 pixel art, silhouette-first icons, no anti-aliased blur, no RGB averaging for thumbnails. |

### 3.2 Palette findings that should shape the plan

Measured from the current `DisplayTft.h` tokens:

- `Ink #3D241C` on `Paper #F8EDDD` = **12.37:1** (excellent).
- `Muted #7D6054` on `Paper` = **4.94:1** (passes normal text, barely).
- `Fur #FFF6E8` on `Carrot #EB8A44` = **2.38:1** (fails). Selected pills cannot use Carrot with cream text.
- `Carrot #EB8A44` on `Paper` = **2.20:1** (fails for small text). Reserve Carrot for shapes/icons/large numerals or darken the text token.
- `Rose #D67A84` on `Paper` = **2.60:1** (fails for small text).
- `Fur on Ink` = **13.36:1**, `Fur on LeafDark` = **5.56:1**, `Fur on Berry` = **4.98:1** (good selected-pill pairs).
- `Line #D8C2AA` on `Card #FFFAF2` = **1.65:1** (structural only, never text).

**Rule:** dark selection pills use only `Ink`, `LeafDark`, `Berry`, or a new darkened accent; `Carrot` / `Rose` / `RedAlert` pills use `Ink` text or are darkened until they pass. Accent-colored small text is replaced by `Ink` text with an accent shape/icon.

---

## 4. Phase 0 — One truth, one display system (Week 1)

**Goal:** stop design drift and make every later change land on a stable base.

### Decisions to lock
1. **Adopt native 160x128 as the canonical canvas (recommended).**
   - The panel is 160x128; native 1:1 gives the largest legible fonts, square pixels, and no 4:5 upscale shimmer.
   - Port the spirit of `DESIGN_MASTER.md` to 160x128: 4px grid; header `y=0..19`; content `y=20..105`; footer `y=106..127`; motion lane left, commit hint center, back hint right.
   - Keep the 128x64 chunky variant as an optional future theme only if hardware photos prove it is better; do not maintain two baselines.
   - Update `AGENTS.md` §4, `DESIGN_MASTER.md` §3, and README/ARCHITECTURE/OLED_UI to the chosen truth. Rename/mark old OLED docs historical.
2. **Pick one renderer.** Recommend `RetroDisplay.h` as the survivor (it already includes `retroWindow`, dither, keycap, gauge, portrait stage, plus the same virtual U8g2 layer). Rename it to a canonical name such as `include/UiDisplay.h`, move shared `fitText/rightText/centerLine` into it, and archive `DisplayTft.h`.
3. **Pick one sprite/icon file.** Merge `UiSprites.h` into `RetroSprites.h`; delete the duplicate. Add `smallIcon()` adaptive contrast and `thumbnail()` 20x20 priority downsampling from the design master.
4. **Pick one palette table** with semantic roles and a tiny contrast checker script (`tools/contrast-check.mjs`) so no future token violates 4.5:1 for text.
5. **Import the two source documents into the repo** (`AGENTS.md`, `docs/DESIGN_MASTER.md`) with a clear “canonical vs historical” doc index.

### Engineering cleanup in this phase
- Move `Pal`, layout metrics, type roles, and icon accents into a single header (e.g. `include/UiTheme.h`, host-portable color tables where possible).
- Fix the legacy `render()` toast overlay (old 128x64 geometry) — move it into the 160x128 UI layer or delete it in favor of the new footer/toast system.
- Normalize `UiScreens.h` and `UiKit.h` to one geometry contract. No raw magic numbers like `160/128` scattered outside the theme header.
- Establish a `docs/screen-audit.md` table: every `Page`, its header, content, footer, primary action, empty state, error state, and longest-string test.
- Freeze the "no text clipping" rule: every dynamic string uses `fitText`/`centerLine`; add a debug overflow flag serial log.

**Exit criteria:** one renderer, one icon set, one palette, docs consistent, firmware builds, no duplicate includes, toast no longer uses old coordinates.

---

## 5. Phase 1 — The first 30 seconds and the living Home (Weeks 2–3)

**Goal:** the moment someone picks up PocketPal, it feels like a finished product.

### 5.1 Boot & wake ritual
- 1.5-second boot vignette: warm Paper fade → burrow window sunrise → Mochi wakes with a stretch → small three-note chime + servo heartbeat.
- Skippable and silent on brownout (existing brownout safety).
- Returning boot shows restored state briefly: “mochi is home” + age/streak summary.

### 5.2 Signature Home
- Elevate the burrow diorama: parallax window sky with dither gradients, drifting cloud/moon/stars, swaying plant, curtains, lamp glow, rug shadow, weather state, gentle dust motes/fireflies at night.
- **Always-on Burrow Clock** after 45 s on Home: dim palette, slow breath/parallax, minimal time + tiny status pips; wake on tap/tilt/pickup. This is our “Playdate clock” moment.
- Context-aware companion: reads during focus, stretches in the morning, sleeps at night, reacts to weather, returns from trips with a travel-worn pose, purrs on pickup.
- Edge-peek portals (`< Tasks`, `focus>`, `v Today`) + dwell bars remain; make them discoverable on first use.

### 5.3 First-run onboarding
- On first boot (fresh save): a 3-card device tutorial with Mochi:
  1. “tap to pet”
  2. “double tap for menu”
  3. “hold for focus”
- Card 4 points to the QR/web portal for name, habits, Wi-Fi.
- Stored as a separate NVS flag (`onboard-v1`), never in V8 gameplay save.
- Skips automatically on migrated saves.

### 5.4 Tri-sensory identity
- Implement the full effect→visual→servo→chiptune table from `DESIGN_MASTER.md` §7.
- Every interaction routes through `feedback(Effect::...)`; no raw GPIO calls from UI.
- Add an on-device and web **Haptic/Chime calibration** flow (preview patterns, intensity, quiet hours) so the physical signature feels intentional.

**Exit criteria:** hardware video of boot → first pet → menu → focus; 0 clipped strings; idle frames skip SPI; all feedback events verified in serial and by feel.

---

## 6. Phase 2 — Today, Focus, and the daily ritual (Weeks 3–5)

**Goal:** make the productivity loop worth using every day without turning PocketPal into a dashboard.

### 6.1 Today Hub
- Implement the full 4-tab accordion dock (Focus / Habits / Tasks / Quests) with spring width redistribution and completion pips.
- Hero row: reactive Mochi card + halftone day meter + percentage.
- Next-up line in plain language (`next: 10 min walk`, `habit 2/3`).
- Completing an item: screen inversion → check draw-on → pixel meter growth → real `+10 coins +15 xp` delta → Mochi reaction → chime/haptic. No reward display on failed saves.

### 6.2 Focus together
- Reading-nook scene with Mochi reading, page turns, lamp glow; big 10x20/24 countdown.
- Non-wrapping 10-stop focus dial; hold/tilt scrub; start in 2 actions from Home.
- Pause looks up from the book; resume settles back; cancel remains behind a default-No confirmation.
- Optional quiet arpeggio ambience during focus (new sound option; default off) so long sessions feel alive.
- Completion: 7-step melody, bouncy celebration, streak/milestone card, optional “postcard” summary.

### 6.3 Gentle reminders
- Due card with one-line title, snooze 10m, dismiss, open checklist; 60 s spacing; deferred in focus; quiet hours suppress sound but not the card.
- Habit reminders keep the same behavior; never auto-complete; never scold.

### 6.4 Morning Postcard / Evening Wind-down
- **Morning Postcard:** first button press after 05:00 local shows a small generated card: “good morning, mochi · 2 habits · 1 task · 18°C clear” with a weather-aware sky and one tiny drawing. Dismiss with tap/hold; do not block the day.
- **Evening Wind-down** (optional): after 21:00, a soft dim scene and a one-line “today: 3/4 done · rest well” card.
- Everything generated locally; no cloud, no new telemetry.

**Exit criteria:** task completion from Home takes the minimum button path; focus start ≤2 actions; reminder flow tested across clock rollover; Today never shows more than one primary action at a time.

---

## 7. Phase 3 — World, collection, and personality (Weeks 5–8)

**Goal:** give the companion a life outside the daily checklist and reasons to return that are not guilt.

- **Travel postcards:** each destination has a hero scene; departure transition, return “postcard” with the found item, region-specific palette/weather.
- **Garden / fishing / crafting polish:** clearer growth stages, bobber/bite animation, item reveal cards, collection goals per region; add a small set of new crops/recipes/fish if save extension is approved (V9 migration, never touch V8 layout).
- **Clover memory game:** cleaner reveal rhythm, button-only selection, celebratory win state, gentle retry, no punishing timer.
- **Mochi accessories / room themes:** 4–6 unlockable pixel accessories (scarf, leaf hat, tiny satchel, etc.) and 2–3 room palettes; unlock at growth/streak milestones; render as overlays on the 40x40 sprite; toggle in Settings/portal.
- **Memories / journal (optional but high delight):** bounded ring buffer in a **new NVS key `journal-v1`** (never inside V8), capturing firsts, growth stages, big streaks, trip returns, focus milestones. Shown in the web portal as a scrapbook; device shows a small “memories” page. No mood-killing missed-day logs.
- **Shareable postcard:** the web portal renders the live canvas room + Mochi + date into a downloadable PNG. Local-only, zero server.

**Exit criteria:** all new content fits in the 32-color palette and 40x40 constraints; no V8 byte changes; bounded memory; every reward is idempotent and persisted atomically.

---

## 8. Phase 4 — The phone portal as a real companion app (Weeks 6–9, parallel)

**Goal:** make Safari feel like the same crafted product.

- **Information architecture:** bottom tabs — **Home / Today / World / Device** — matching the device’s four areas. Move settings into Device; keep Today for the daily loop; add World collection.
- **Home:** live room canvas with the palette/illustration upgrades, quick care actions, current focus, next reminder, connection/clock status.
- **Today:** habits/tasks/focus/quests with fast add/edit forms; large 44px+ touch targets; optimistic updates with clear rollback/error; offline banner.
- **World:** trips, garden, lake, workshop, accessory/theme picker, memory game.
- **Device:** Wi-Fi, profile/timezone, sound studio (currently absent from Portal!), haptic studio, motion studio, weather, brightness, backup/export, about/version.
- **Onboarding wizard:** name → timezone → Wi-Fi → optional first habit → install-to-home-screen hint.
- **PWA polish:** manifest, icons, safe-area handling, no external CDN, works offline for cached UI, clear “local network” security note.
- **Consistency:** mirror device tokens (Paper/Ink/Carrot/Leaf), springs, lowercase copy, truncation behavior.

**Exit criteria:** every device feature reachable on web; no horizontal scroll at 320px; one-handed primary actions; all mutation flows tested against 409 stale revisions and save errors.

---

## 9. Phase 5 — Hardening, accessibility, and release (Weeks 9–11)

### Engineering quality
- Host tests: every portable header compiled under `-std=c++11 -Wall -Wextra -Werror`; add layout/geometry tests for text fitting, meter pixels, accordion math, `windowStart`, save migrations.
- Add a **visual regression pipeline** for the 160x128 screens (host-rendered framebuffer snapshots or a scripted preview) so design changes are reviewable without hardware.
- Performance budget: partial blit <2 ms, full <10 ms; idle frames skip SPI; measure heap watermark with Wi-Fi/TLS/weather active; keep ≥140 KB free.
- Power/robustness: 72-hour soak, 100 power cuts during saves, Wi-Fi dropout/recovery, NTP unavailable, timezone rollover, weather fail-closed, brownout boot mute.

### Accessibility
- Contrast pass with `tools/contrast-check.mjs`; fix Carrot/Rose text pairs.
- Icon + label (never color-only meaning); status also conveyed by shape/position.
- Reduced-motion in portal; device dim/night mode; optional high-contrast theme.
- Screen reader labels and focus states on web.

### Release deliverables
- Updated `README.md`, quick-start card, `AGENTS.md`, `DESIGN_MASTER.md`, screen audit.
- Backup/restore JSON export/import excluding credentials by default.
- OTA path only if partition/verification can be done safely; otherwise document USB update plainly.
- Demo script + hardware acceptance checklist + known limitations.

**Exit criteria:** 72h soak clean; migration matrix passes; release build reproducible; all P0 checklist items green.

---

## 10. “Moonshot” backlog (post-1.0)

- **PocketPal Seasons:** a small monthly content drop (new clip, recipe, fish, decor, room palette) delivered as data, not new firmware — Playdate’s Season cadence for a companion.
- **PocketPal Studio:** browser pixel editor for accessories/decor/themes, validates upload size/palette, safe fallback to built-in art.
- **Room themes & seasonal ambience:** autumn/winter/spring palette variants with matching weather scenes.
- **Tiny social:** local network “send a postcard” to another PocketPal; no cloud account.
- **Advanced integrations:** Shortcuts/calendar agenda via authenticated local endpoints, weather radar scenes.

---

## 11. Priority order (what I would ship first)

| Priority | Item | Why |
| --- | --- | --- |
| **P0** | Phase 0 design contract + duplicate cleanup + palette contrast | Every later pixel depends on it; removes current instability. |
| **P0** | Boot ritual + Home diorama + Burrow Clock + first-run coach marks | Defines the product’s first impression and identity. |
| **P0** | Today/Checklist/Focus polish + tri-sensory effect table | This is the daily loop; highest emotional and utility payoff. |
| **P0** | Web portal Sound Studio + tabbed IA + onboarding | Closes a real parity gap and makes the phone experience feel finished. |
| **P1** | Morning Postcard, accessories, Memories journal, postcard export | Signature rituals and keepsake value. |
| **P1** | World scene polish + collection goals | Makes the rabbit’s life feel broader without new systems. |
| **P2** | Seasons, Studio, themes, OTA/backup | Long-term platform features after the core feels excellent. |

---

## 12. Immediate 7-day sprint

1. **Day 1:** Import `AGENTS.md` + `DESIGN_MASTER.md`; make native 160x128 the documented truth; archive stale OLED docs.
2. **Day 2:** Consolidate `RetroDisplay.h` + `RetroSprites.h` as canonical; delete/archive `DisplayTft.h` + `UiSprites.h` duplicates; fix any include ripple; build.
3. **Day 3:** Centralize `UiTheme` metrics + 32-color palette; run contrast report; fix failing pairs; add `tools/contrast-check.mjs`.
4. **Day 4:** Fix legacy toast; audit every `Page` against the 3-band geometry; add screen-audit checklist.
5. **Day 5:** Build boot ritual + Burrow Clock prototype; verify `displaySkipped` on idle frames.
6. **Day 6:** Build Today accordion + Focus completion choreography using `retroWindow/retroGauge/retroSlotCard`.
7. **Day 7:** Add web Sound Studio + tabbed portal shell; capture hardware photos/video; review against the North Star.

---

## 13. Decision gates

- **Gate A (end of Phase 0):** one renderer/palette/docs; build green; contrast report clean; no old 128x64 coordinates in active UI.
- **Gate B (end of Phase 1):** “5-second test” passes on someone who has never seen the device; idle frames skip SPI; boot-to-pet under 60 seconds.
- **Gate C (end of Phase 2):** daily loop complete with haptics/sound; Today/Focus/Reminders feel finished; web usability on an iPhone.
- **Gate D (end of Phase 3):** world content and at least two keepsake rituals shipped; no save regression.
- **Gate E (end of Phase 5):** 72h soak, power-cut matrix, and full hardware acceptance checklist pass.

---

## Research links

- Playdate — https://play.date/ (tiny handheld, clicky buttons, always-on clock, seasonal content)
- Apple HIG, Designing for watchOS — https://developer.apple.com/design/human-interface-guidelines/designing-for-watchos (glanceable single-screen interactions, shallow hierarchy, consistent physical control)
- NN/g Progressive Disclosure — https://www.nngroup.com/articles/progressive-disclosure/
- NN/g Recognition vs. Recall — https://www.nngroup.com/articles/recognition-and-recall/
- NN/g Fitts’s Law — https://www.nngroup.com/articles/fitts-law/
- NN/g Aesthetic and Minimalist Design — https://www.nngroup.com/articles/aesthetic-minimalist-design/
- WebAIM Contrast and Color Accessibility — https://webaim.org/articles/contrast/
- Teenage Engineering — https://teenage.engineering/
- PICO-8 palette (Lospec) — https://lospec.com/palette-list/pico-8
