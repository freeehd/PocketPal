# PocketPal design language

Enforceable rules for the 128×64 one-bit shell: what it looks like, what it says,
and what may move. Derived from teenage engineering's primary-source design
practice (see `docs/DESIGN_RESEARCH.md`-style notes below) and from this
firmware's real limits — SH1106 over 400 kHz I²C, `POCKETPAL_FRAME_US=16667`.

Status: **applied** to the OLED shell — voice, type scale, motion contract and
the reward wiring. `tools/check-copy.mjs` measures the copy rules and is clean
apart from one intentional exemption.

---

## 0. The four rules that matter

1. **One verb per surface.** A screen exists to do one thing. If a strip of the
   screen carries a status, a hint and a progress meter at once, it is three
   screens fighting over nine pixels.
2. **Animation is instrumentation, never decoration.** Movement encodes state
   (position, progress, attention). Movement that encodes nothing is frame
   budget spent on nothing — and on this bus, frame budget is scarce.
3. **The constraint is the style.** Fixed tone set, fixed type scale, fixed
   copy grammar. Identity comes from refusing to add a fifth anything.
4. **Aliveness is cheaper off-screen.** A servo tick, a buzzer note, or a lamp
   reads as life at zero frame cost. Pixels read as information.

TE's own evidence for (2) and (4): the **TP–7 carries a 64×32 monochrome
display** and feels alive because a motorised reel physically turns for
playback, scrubbing and menu navigation — TE's copy calls it "gentle visual
feedback". The screen is not where the life is.

---

## 0.5 Product model — two loops, one body

This device is a **tamagotchi that also tracks work**, not a productivity monitor
with a mascot. Both loops are primary, and they are not separate screens:

| loop | surface | verb | feedback |
|---|---|---|---|
| care | Home | be with it | petting, feeding, sleep, adventures, growth |
| work | Today | do the next thing | completing moves the rabbit, not just the counter |

The design consequence, and the rule that follows from it: **the rabbit is the
feedback channel for work.** A finished task should change the companion (a hop, a
perk, a new activity) — not spawn a toast over a static pet. A coin counter
floating beside an unmoved rabbit is two products sharing a screen.

Corollaries:

- **Home is the companionship surface.** Do not turn it into a dashboard. The next
  task belongs in the footer as a single line, or inside Today — never as the
  hero of Home.
- **Today is the work surface.** Completion must feel like an event: invert once,
  move the meter by pixels, show the actual coin/XP delta, then let the rabbit
  react. That is the whole reward loop and it is worth more than any new feature.
- **Capture stays in the browser by design.** Creating tasks and editing habits on
  a 128×64 one-button device is worse than doing it on the phone; the portal is
  the editor, the device is the presence. This is not a gap to close.
- **Idle life outranks idle information.** If frame budget is short, the breathing,
  blinking rabbit wins over a stale stat readout.

---

## 1. Tokens

| Layer | Rule | Current state |
|---|---|---|
| Tones | 4: black, white, 25 %, 50 % dither. 75 % only for large fills | U8g2 1-bit only; no dither masks exist yet |
| Accent | one inverted block + one shape (circle/square/triangle), never a colour | inversion used well for selection; shapes used ad hoc |
| Type | **two faces**: `5x7` for labels and values, `10x20` for the one hero number | two in use: `5x7_tr` + `10x20_tr` (`9x15` and `logisoso24` removed) |
| Grid | 8 px, everything aligned; off-grid only for deliberate 1 px offsets | header 0–9, content 11–54, footer 55–63 — good, keep |
| Icons | filled shapes over pictograms; 9 px max | already followed (heart, sparkle, weather) |

Type decision, made: `10x20_tr` is the hero. `logisoso24` is a proportional
rounded face that fights the pixel grid of everything around it, and `9x15`
was a third size with a single call site.

---

## 2. Copy grammar

TE writes lowercase, no label-colon grammar, dry sentences, no exclamation
marks, and never uses capitalisation to rank information.

| Rule | Instead of | Write |
|---|---|---|
| no `Label:` prefix | `Due:`, `Next: feed the cat`, `Trip: returning` | the value with a shape or a position; `back 12m`, `trip home` |
| no exclamation | `All done today!`, `Loot ready!`, `Done!` | `all done`, `loot`, `done` |
| no case hierarchy | `WI-FI AP FAILED`, `Soft`/`Bal`/`Expr` | one case for all UI text; see §3 |
| one hint spelling | `2x Menu`, `2x menu`, `2x opens menu`, `2x POK` | pick one token, one string constant |
| no double spaces | `Loot ready!  2x menu` | position with x, not spaces |
| verbs, not nouns | `Cancel` | `keep` / `discard` — say what happens |

### Measured baseline (`node tools/check-copy.mjs --list`)

| Rule | Findings |
|---|---:|
| leading capital (sentence/Title Case) | 74 |
| label-colon grammar | 11 |
| exclamation mark | 11 |
| sustained caps (warn) | 7 |
| hint spelling drift | 6 spellings of the same gesture |
| double space as a column gap | 2 |

Sanity check on the 74: several are proper nouns (`Clover memory`) and the
setup screen, which is a system surface. The number that matters is the
surface-level drift, listed below.

Worst offenders by surface:

- **footer** (`drawProductivityFooter`, `src/main.cpp:603`) stacks a done/total
  count, a 14 px progress bar, and `Next: <task>` in one 9 px strip, then
  switches to a *different* grammar per state (`Due:`, `Focus 25:00`,
  `Loot ready!`, `Trip returning`). Five grammars, one line.
- **home footer** `Hold: pause` + `2x Menu` (`:446`) — two hints competing for
  the same line, both label-colon or caps.
- **motion coaching** `Hold steady!` / `Lean or tap!` (`:1568`) — the only place
  the device shouts.

---

## 3. The case question — decided and applied

TE's rule is "we don't use capital letters", for a stated reason: capitalisation
ranks words, and ranking words is undemocratic. `5x7_tr` has `ascent_A = 6` and a
descender of −1, so lowercase costs roughly a third of the ink height (~4 px vs
~6 px, about 0.64 mm vs 0.96 mm on a 0.96″ panel).

Applied anyway, in two passes: 77 literals on draw calls, then 84 more behind
helpers (page names, launcher tiles, toasts), driven by the lint's own findings so
nothing that isn't drawn was touched. Strings containing uppercase conversion
specifiers are exempt — only `PocketPal-%04X`, the AP name, survives.

**The one remaining inconsistency, on purpose:** `activityName()`, `moodName()`,
`growthStage()`, `personality()` and `soundVoiceName()` live in headers and are
also serialised into `/api/state` for the portal, so their case is API surface.
They still render as `Reading`, `Happy`, `Young` in tiles and stats. The fix is a
draw-time `lowered()` wrapper at the ~13 draw sites — **not** a header edit, which
would change the browser contract and the tests that assert `"Young"`. If the
mixed case reads badly on hardware, that wrapper is the next step.

---

## 4. Motion contract

One vocabulary, in `include/Motion.h`: four durations (`kAnticipateMs` 90,
`kSettleMs` 140, `kToastMs` 180, `kCheckMs` 220, `kProgressMs` 320) and two
curves (quadratic ease-out, spring-damper). No draw site owns its own magic
number; if a transition needs a new duration it costs a review.

Two rules that decide *which* curve:

- **Chrome settles, bodies anticipate.** Selection, underline, meter and toast
  ease-out with no overshoot. Anything with a body — the rabbit, the room
  parallax, the pendulum plant — springs and overshoots slightly (ζ ≈ 0.75).
- **A value change is a small physical event.** A number that changes drops 1 px
  and settles in `kSettleMs`. A sprite that reacts crouches 1 px for
  `kAnticipateMs/2` first. Both are one pixel; both are the difference between a
  texture swap and a thing moving.

Budget from the firmware's own numbers: a full 1024-byte frame needs ≥23.04 ms
at 400 kHz, so 60 Hz full-screen is impossible; dirty-tile transfer is the real
budget. Every row below must fit inside a dirty-tile update.

**The measured problem is idle, not action.** From `docs/ANIMATION_REFERENCE.md`:

| clip class | frames | duration | effective fps |
|---|---:|---:|---:|
| Breathing | 3 | 3010 ms | **1.0** + breath |
| Loafing | 3 | 3230 ms | **0.9** |
| Sleeping | 3 | 3080 ms | **1.0** |
| Hop | 13 | 860 ms | **15.1** |
| Binky | 13 | 1135 ms | 11.5 |

Action clips are fine. Idle clips run at ~1 fps, which on a real panel reads as
a frozen sprite with a slow judder — exactly the "slideshow" the 60 Hz scheduler
was built to avoid. Fix without new art:

- drive the breathing bob from a continuous sine in the renderer instead of
  stepping between 3 poses (`lift` already interpolates — extend that idea to
  a 1 px body/ear offset at 8–12 Hz sampling);
- keep the 3 keyframe poses as *pose changes* on top of continuous motion, so
  the loop period stops being the frame period;
- hold dither fields still; move shapes.

State table (frames at 30 fps target):

| state | movement | duration | encodes |
|---|---|---|---|
| idle | continuous 0–2 px breath (4.2 s) under the clip keys, irregular blink 4–9 s | ∞ | presence |
| wake / attention | 2-frame anticipation, 1 px over-scale, settle | 320 ms | input acknowledged |
| working / focus | progress meter fills by pixels, not units | continuous | elapsed / remaining |
| done | 1 frame full invert + accent shape | 300 ms | completion |
| blocked / overdue | 1 Hz throb of an inverted block | loop | needs attention |
| transition | 2-frame wipe or 4 px slide | ≤130 ms | context change |

Cut list (decoration that encodes nothing): the idle burrow sparkle (`:443`,
`:1101`) and the header "scan" sweep during centring (`:474`). Each costs a
dirty-tile update per frame to say "something happened", which the sprite already
says. **Keep the tap and shake ripples** (`:671`, `:1517`): for a companion,
sensing a touch *is* state, not ornament.

---

## 5. Compliance audit

| # | Finding | Where |
|---|---|---|
| 1 | Footer carries status + progress + next item, with 5 grammars | `src/main.cpp:603–646` |
| 2 | Two competing footer hints on the focus screen | `src/main.cpp:446–447` |
| 3 | Hairline (1 px) rules at `y=9` and `y=54` plus rounded boxes at r=2/3/6 — three radii and a rule doing the same separating job | `:427`, `:438`, `:608`, nav `RBox(...,3)` |
| 4 | `Soft`/`Bal`/`Expr` abbreviate to fit; the label should have been designed to fit | `:1443` |
| 5 | Four type faces | `:430`, `:1248`, `logo…` |
| 6 | Idle animation at ~1 fps | `Life.h` + catalogue |
| 7 | Hint token has 6 spellings across surfaces | `:447`, `:620`, `:644`, `:1588`, `:1776` |
| 8 | Header collapses the pet name to nothing when weather + Wi-Fi + motion badge are all present | `:490` |

Not findings: the 2×2 launcher, inverted selection, shape icons, 8 px grid,
dirty-tile flush, and the persisted-layout discipline are all consistent with
the language. The interface is already closer to this spec than most.

---

## 7. Voice pass — applied

Lint went from **111 findings → 1**. The survivor is the AP name, which must keep
its %04X conversion.

| was | now | why |
|---|---|---|
| `Due:` / `Next: <task>` / `Habit: <task>` / `Trip: returning` | `Due`, `> <task>`, `Returning` | no label-colon grammar; the `>` is a marker, not a word |
| `Loot ready!  2x menu` | `Loot ready` + right-aligned `2x menu` | one line, two jobs, split by position instead of spaces |
| `All done today!` / `Done!` / `All clear & cozy!` / `Pattern clear!` / `BITE!!` | `All done` / `Done` / `All clear` / `Pattern clear` / `Bite` | state the fact |
| `2x Menu`, `2x OK`, `2x PWR`, `2x OLED` | `2x menu`, `2x ok`, `2x pwr`, `2x oled` | one spelling per control token |
| `Hold: pause` | `Hold pause` | verb, no colon |
| `Wins today: %u/3`, `Habits: %u/%u today`, `Tasks: %u/%u done` | `Wins %u/3`, `Habits %u/%u`, `Tasks %u/%u` | drop the redundant noun |
| `Step %u/3  %s` | `Step %u/3 %s` | spaces were faking a gap |

Not changed, on purpose: leading capitals (needs the §3 hardware look), and the
`v`/`>` markers, which are glyphs rather than words.

## 8. Review checklist

Run before any UI change lands:

1. `node tools/check-copy.mjs` — exits 1 on copy violations.
2. Does the screen have exactly one verb?
3. Is any animation on it not encoding state? Remove it.
4. New string? One case, no colon label, no bang, ≤ one hint token.
5. New font? No. Two faces.
6. New radius? No. One.
7. Does it still read at 1× on the panel, in daylight?

---

## Primary sources behind the language

- Jesper Kouthoofd, SFMOMA interview (2024): RAL over Pantone, shape→colour
  coding (triangle yellow, square blue, circle red), no capitals, German system
  + Italian expression, restrictions as freedom.
- thoughteconomics, Kouthoofd interview: OP–1 as the tone-setter, "now we can
  add a tiny motor in this", new tech as a UI opportunity.
- teenage engineering TP–7 product page: 64×32 monochrome display, motorised
  reel used for navigation and "gentle visual feedback".
- Playdate (TE co-designed): 400×240 1-bit Sharp memory LCD, **30 fps default /
  50 fps max**, two system fonts — fluidity without a high frame rate.