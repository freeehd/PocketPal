# PocketPal OLED — compact console redesign
Operate/experience surface, 128×64 one-bit SH1106. Replace the 13-card serial carousel with a 2×2 launcher: Rabbit (Care, Stats), Today (Focus, Habits, Tasks, Quests), World (Adventures, Inventory, Shop), Device (Settings, Network, Studio, Help). All original features remain. Root and care show four choices; lists show up to three including a two-line selected row; scrollbar for long lists; exact parent selection restored on hold; quick focus back returns directly home. Focus defaults to 25 minutes, active focus shows big timer/progress and approved reading sprite, controls on separate view. Stats show all four meters, confirmations show both options, default No. Home uses clock, activity and menu hint; no rotating tutorial text. Selection is inverted rather than relying on color, hold indicator and pending tap cue, 160ms short underline animation, no sweeping full screen animations. Footer vocabulary is `2x OK` / `Hold Back` (double tap selects); the idle home footer reads `2x opens the menu`, the Today overview says `2x open: <item>`, and hold-for-focus from home defaults to the same 25 minutes as every other entry point. Centred footer text and toasts truncate with the fit marker instead of clipping off-panel; launcher tile status lines use the full tile width. UI is native U8g2 primitives and approved sprites, not externally generated images.
Layout: header y0–9, content y11–54, footer y55–63. 5x7 for dense labels, 9x15/10x20 for timers. Fit measured text with truncation marker; full names in Safari. 45s timeout. Button timing and persisted V6 layout unchanged. Preserve Motion 60, QR provisioning, no cloud. Physical readability and button behavior pending. Tests cover navigation stack and scroll window; CI compiles and checks artwork. This redesign covers the OLED; Safari retains the existing visual design, with updated gesture help.

## Checklist and interaction refinement

Tasks and habits now use a dedicated three-row checklist, actual empty/checked/off-day marks (not generic checked icons), completion counts, a selected habit progress meter and action hints. No phone-management pseudo-item; an empty list is a calm non-selectable state with the approved idle rabbit thumbnail. Selection uses instantaneous inversion and a bounded eased accent; successful local completion draws the check over 220ms, animates progress over 320ms and shows actual saved coin/XP deltas. No rewards shown on failed writes. All input remains available during motion; no waits or new save format. Task/ habit state is derived from the same domain objects used by Safari. Distinct care icons for feeding, play and rest. Physical visual/performance acceptance pending.

The four category submenus now fit all their destinations on one screen (up to four rows), with a brief eased selection arrow rather than an expanded row. Habit progress interpolates the actual filled pixel width, not the integer unit count.

## Living burrow

The default home scene is rendered in parallel by the SH1106 OLED and the Safari canvas. Keep their room composition aligned: a curtained day/night window, framed keepsake, swaying plant, resting nook, stitched rug and small ambient glints. The canvas uses the existing cream, chocolate, blush and leaf palette; the OLED uses native U8g2 primitives. The wall/floor details animate on a slow four-step cycle so they remain within the dirty-tile display budget. Safari freezes ambient movement when `prefers-reduced-motion` is enabled. Purchased decor and crafted placements continue to use the existing `equipped` and `placed` bits. The rabbit sprites, animation manifest, care state and away/adventure scenes are unchanged.

## Motion control language

Motion is presented as an affordance, not a diagnostic. Whenever browsing by tilt
is available, the navigation footer shows a compact centre-based lane with a live
marker; the home header uses a smaller version. The lane reads left/right as
previous/next, with the centre mark representing the re-arm zone. When motion is
not available, centring, disabled or gated by focus, the footer falls back to the
physical-input hint instead of promising a gesture. The focus duration dial says
`Tilt +/-5m / 2x start` only when tilt can change its value.


## Motion page

Device > Settings > Motion is a live coach. A single horizontal lane shows the
current roll position, the neutral centre, the re-arm band and the threshold ticks.
The status line describes the next useful action: find centre, lean to browse,
hold steady, return to centre, or pause during focus. A short progress rail shows
baseline acquisition, the deliberate hold, or the centre-return dwell. Three compact
controls expose input, response and re-centre without three full-width settings
rows. The help line maps the directions directly: left/right browse, forward opens
or previews, and back returns. Missing or disabled sensors never leave stale
markers on screen.

Motion has one-axis priority: a diagonal lean produces one action on its dominant
axis, never two events. After a step, both roll and pitch must return inside the
neutral band and remain there for 100 ms before another step is unlocked. Balanced
is the default response (12° enter / 5° re-arm / 120 ms settle); Gentle is slower
and needs a larger lean, while Quick is the most responsive. Sensitivity still
cannot commit tasks, habits, reminders or focus; physical confirmation remains
required. Preferences stay in their separate CRC-protected `motion-v1` record and
do not alter the V8 gameplay save. Existing version-1 Bold preferences migrate to Balanced when loaded; new writes use the version-2 response map.