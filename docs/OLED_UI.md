# PocketPal OLED — compact console redesign
Operate/experience surface, 128×64 one-bit SH1106. Replace the 13-card serial carousel with a 2×2 launcher: Rabbit (Care, Stats), Today (Focus, Habits, Tasks, Quests), World (Adventures, Inventory, Shop), Device (Settings, Network, Studio, Help). All original features remain. Root and care show four choices; lists show up to three including a two-line selected row; scrollbar for long lists; exact parent selection restored on hold; quick focus back returns directly home. Focus defaults to 25 minutes, active focus shows big timer/progress and approved reading sprite, controls on separate view. Stats show all four meters, confirmations show both options, default No. Home uses clock, activity and menu hint; no rotating tutorial text. Selection is inverted rather than relying on color, hold indicator and pending tap cue, 160ms short underline animation, no sweeping full screen animations. Footer vocabulary is `2x ok` / `hold back` (double tap selects), one spelling per control token across every surface; the idle home footer reads `2x menu`, the Today overview says `> <item>`, and hold-for-focus from home defaults to the same 25 minutes as every other entry point. Centred footer text and toasts truncate with the fit marker instead of clipping off-panel; launcher tile status lines use the full tile width. UI is native U8g2 primitives and approved sprites, not externally generated images.
Layout: header y0–9, content y11–54, footer y55–63. 5x7 for dense labels, 10x20 for the one hero number (single type scale). Fit measured text with truncation marker; full names in Safari. 45s timeout. Button timing and persisted V6 layout unchanged. Preserve Motion 60, QR provisioning, no cloud. Physical readability and button behavior pending. Tests cover navigation stack and scroll window; CI compiles and checks artwork. This redesign covers the OLED; Safari retains the existing visual design, with updated gesture help.

## Checklist and interaction refinement

Tasks and habits now use a dedicated three-row checklist, actual empty/checked/off-day marks (not generic checked icons), completion counts, a selected habit progress meter and action hints. No phone-management pseudo-item; an empty list is a calm non-selectable state with the approved idle rabbit thumbnail. Selection uses instantaneous inversion and a bounded eased accent; successful local completion draws the check over 220ms, animates progress over 320ms and shows actual saved coin/XP deltas. No rewards shown on failed writes. All input remains available during motion; no waits or new save format. Task/ habit state is derived from the same domain objects used by Safari. Distinct care icons for feeding, play and rest. Physical visual/performance acceptance pending.

The four category submenus now fit all their destinations on one screen (up to four rows), with a brief eased selection arrow rather than an expanded row. Habit progress interpolates the actual filled pixel width, not the integer unit count.

## Living burrow

The default home scene is rendered in parallel by the SH1106 OLED and the Safari canvas. Keep their room composition aligned: a curtained day/night window, framed keepsake, swaying plant, resting nook, stitched rug and small ambient glints. The canvas uses the existing cream, chocolate, blush and leaf palette; the OLED uses native U8g2 primitives. The wall/floor details animate on a slow four-step cycle so they remain within the dirty-tile display budget. Safari freezes ambient movement when `prefers-reduced-motion` is enabled. Purchased decor and crafted placements continue to use the existing `equipped` and `placed` bits. The rabbit sprites, animation manifest, care state and away/adventure scenes are unchanged.

## Motion-aware input hints

The screen must not advertise a control that cannot work. A single helper derives
the motion input state (no sensor, input off, centring, gated by focus, ready) and
every surface reads from it: the menu footer's left slot shows `Tilt >` only when
tilt will actually browse and `1 Next` otherwise, the focus dial says
`Tilt +/-5m / 2x start` or `1 dial / 2x start` to match, and a three-pixel chevron
appears in the home header only while tilt browsing is live. Settings lists
`Motion` with that state as its detail line.

## Motion page

Device > Settings > Motion. The status strip carries the state (or
`Centring 7/24` while the neutral pose is being acquired) and switches to gesture
coaching while a deliberate tilt is in progress: `Hold 60% R` counts the settled
window toward firing (R/L roll, F/B pitch), and `Registered` confirms the step and
implies a return to centre. The live roll and pitch read as `R+12 P-3` above two
stacked centre-notched gauges (roll top, pitch bottom) spanning +-45 degrees. Tall
ticks mark the deliberate-tilt threshold and inner dots the neutral re-arm band
for the current sensitivity; the marker widens inside a gesture zone. A one-pixel
line under the gauges fills with hold progress, or with centring progress while
arming. With no sensor or with input off the angles read `R-- P--` and no marker
is drawn, so a stale reading is never shown as live. Below it are three rows:
motion input on/off, sensitivity (Gentle / Normal / Bold), and re-centre pose,
which re-acquires neutral from however the enclosure is resting now. Rows use the
existing inverted selection and the page is itself browsable by tilt.

Sensitivity changes only the deliberate-tilt threshold, the neutral re-arm band
and the settled window (18/9/400, 14/7/250, 10/5/180). It never relaxes the rule
that motion cannot commit work, and it is stored in a separate CRC-protected
`motion-v1` preference record with read-back verification; the V8 gameplay save is
untouched. Turning motion off applies in RAM even if storage cannot be written.
