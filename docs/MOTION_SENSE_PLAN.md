# PocketPal motion-first interaction and productivity implementation plan

## Product intent
PocketPal is a desktop buddy and focus helper. Productivity is the primary value; companionship makes the experience feel alive, while discovery and play remain optional. The device must remain useful without being picked up. Physical interaction should make common actions quicker and more delightful, never mandatory.

## Existing foundation to preserve
- ESP32-C3, SH1106 128x64 OLED, existing U8g2 renderer and 60 Hz frame cadence.
- Existing button and FSR input paths.
- Existing rabbit sprite library, Life animation/state system, Burrow scene and ambient behaviour.
- Existing productivity model (tasks, habits, focus sessions, streaks/rewards), SmartReminders and weather service.
- Existing Safari companion and API endpoints for productivity, weather, state and haptics.
- Existing V8 persistence format. Do not alter or invalidate it for motion preferences.
- Existing haptic task and queue ownership. Do not drive the actuator from the render loop.

## Experience architecture
Three layers:
1. **Productivity:** Today, focus, tasks, habits, reminders and progress.
2. **Companionship:** rabbit reactions, ambient Burrow, presence and tactile feedback.
3. **Discovery:** optional play and exploration, never a prerequisite for productivity.

The Burrow remains the glanceable home/dashboard: clock and weather, rabbit/environment, and one useful productivity footer. The footer adapts to the current state: next incomplete task, workload count, focus countdown/paused state, actionable reminder, or all-clear. The existing task model has no due date or priority; until those are introduced, choose the first incomplete task in the current task order rather than inventing urgency.

## Navigation direction
Retain the existing four-destination launcher structure while making the information hierarchy productivity-first:
- **Today:** Focus, Tasks, Habits, Progress (existing quest/progress features).
- **Companion:** rabbit personality, care and stats.
- **Explore:** optional garden, adventures and collections.
- **Device:** settings, network and feedback.

The exact menu migration should be done against the current renderer and route handlers, preserving deep links and existing web management.

## Motion hardware and safety
- GY-521 / MPU6050 shares the existing I2C bus with the OLED on GPIO8 SDA and GPIO9 SCL. Do not initialize a second bus or reinitialize Wire after the display.
- Sensor is optional. A missing or failing MPU6050 must not affect boot, OLED, button, FSR, Wi-Fi or productivity.
- MPU6050 provides accelerometer and gyroscope only: no compass heading and no reliable absolute yaw. Use gravity-vector tilt and short-window gyro rates; never integrate gyro indefinitely.
- Taps/knocks are inferred from acceleration transients, not detected by a dedicated touch sensor.
- GPIO8/9 may be ESP32-C3 strapping pins; verify cold boot with the sensor attached.
- Keep sensor reads bounded and non-blocking from the UI's perspective. Never delay in render paths.
- Gesture recognition emits semantic events. Navigation, productivity and Life must not consume raw sensor values.
- Motion can browse, preview, wake, or change a setup value. It must never finish a task/habit, dismiss a reminder, cancel focus, or commit a destructive action without deliberate button confirmation.
- During active focus, suppress ordinary motion navigation. Only explicitly configured quiet/presence behaviour may remain active.

## Gesture vocabulary and rollout
### v1 (reliability first)
- Pickup / lift: wake the companion and surface a compact Today view.
- Put down / settle: return to ambient Burrow after a stable desk-rest period.
- Left/right tilt: browse the current safe carousel.
- Forward tilt: preview the selected item/context.
- Sustained inverted orientation: quiet display / quiet mode toggle with clear visual feedback.
- Double tap: contextual open/acknowledgement only where the action is non-destructive.
- Gentle shake: optional rabbit reaction or shuffle a suggestion; never mutate work.

### v1.5 (after physical tuning)
- [x] Focus duration selector using left/right tilt across the existing 5, 15, 25, 45 and 60 minute presets; forward tilt previews the selection; the physical button starts the session.
- [x] Full 5-minute focus increments from 5 through 120 minutes (24 selectable durations).
- Short rotational flick to move between contextual views (gyro rate, not compass heading).
- Desk knock wake and gentle rocking.
- Better pickup/put-down confidence based on stable desk baseline and movement transitions.

### v2 (experimental)
- User-configurable gesture mapping and sensitivity.
- Gesture sequences and circular motion only after false-positive data is collected.

## Contextual behaviour
- **Today:** a tilt from the Burrow enters the Today group; left/right browses; forward opens a navigation destination or previews an action/list item; backward returns. The button remains the only path to execute work actions.
- **Habits:** browse and preview progress; button confirms any progress/completion.
- **Focus setup:** tilt adjusts duration before starting; button starts. Active focus ignores ordinary navigation gestures.
- **Reminders:** a due reminder remains visible until handled; forward tilt may open the reminder view, but snooze/dismiss requires explicit button action.
- **Companion:** pickup makes the rabbit notice; slow rocking can look curious; a shake can trigger a brief surprised reaction; put-down settles the rabbit. No guilt, shame or care penalties.

## Sensor pipeline
1. Read raw accelerometer and gyro from MPU6050 at approximately 50–100 Hz.
2. Calibrate offsets and estimate gravity with a low-pass filter.
3. Derive relative tilt from the gravity vector; use gyro only for short-lived angular velocity.
4. Detect transient tap peaks and alternating shake peaks with cooldowns.
5. Classify stable semantic events with hysteresis, minimum duration and a neutral re-arm zone.
6. Send semantic events to a context gate; do not couple raw sampling to rendering.
7. Record diagnostic counters for sensor errors and recognized events, but do not persist raw motion streams.

Initial thresholds are provisional and must be tuned on the actual enclosure. Begin with conservative tilt (about 12–15 degrees), neutral re-arm (about 7 degrees), and sustained-state windows. Do not enable aggressive tap/knock recognition until mounting has been physically tested.

## Companion and feedback
Use the existing Life system and sprite clips. Add semantic reactions for pickup, put-down, task/habit completion, focus start/pause/completion, reminder arrival and weather changes. Keep reactions brief and avoid artificial guilt or persisted emotion states.

Use existing HapticEngine effects for navigation, selection, home, focus, reminder and completion. Do not simply increase PWM values: first verify actuator type, mounting, supply, mechanical coupling and the current servo-style 50 Hz driver. Preserve the existing dedicated haptic task and focus/quiet gating.

## Reminders and dashboard
The first implementation checks SmartReminders regardless of the current navigation page. It does not interrupt an active focus session. A due reminder remains pending until opened, snoozed, dismissed or invalidated; the Burrow keeps the rabbit visible and presents a compact reminder cue in its footer, while other OLED pages show a pending indicator. Its presentation ID is stored in a separate Preferences key and restored after reboot, without changing the V8 save codec. Safari's productivity API exposes the pending reminder until it is handled.

The Burrow footer prioritizes a pending reminder, paused focus, adventure return, the first incomplete task in task order, the first scheduled incomplete habit, and finally an all-clear / ready message. Its progress bar and done/total count combine incomplete tasks with habits scheduled for the current day; task totals are not mislabeled as habit-only quest progress. The Today launcher destination opens a compact overview with combined completion, task/habit counts, focus or reminder state, the next incomplete item, and a highlighted shortcut among Focus, Habits, Tasks and Quests. This intentionally does not imply due dates or task priorities that the current model does not store.

The launcher is productivity-first: Today is the first destination and opens Focus, Habits, Tasks and Quests; Buddy contains care, stats and the optional memory game; Explore groups world activities and optional rewards; Device holds settings, network, animation preview and help. Launcher tiles include concise live context rather than generic labels. Home tilt-right opens Today at Focus; tilt-left opens Today at Tasks. Picking up the device is never required for ordinary productivity work.

## Safari companion responsibilities
The device remains glanceable and tactile. Safari remains the management/control centre for creating and editing tasks, configuring habits and schedules, reviewing history, and changing settings. Do not duplicate the full web management interface on the OLED.

## Persistence and compatibility
- Keep the existing V8 save codec unchanged.
- Store sensor calibration and motion preferences separately in Preferences (new versioned namespace/key set such as motion-v1).
- Defaults must be safe and conservative.
- If sensor initialization fails, fall back to existing button/FSR controls without changing saved productivity state.

## Implementation status (current PR)

- [x] Optional MPU6050 driver on the OLED's existing I2C bus, with bounded 50 Hz sampling, gravity filtering, relative tilt baseline, hysteresis and transient read-error tolerance.
- [x] Sensor-absent startup fallback; existing button and FSR paths remain available.
- [x] Pickup/put-down companion reactions and left/right motion browsing.
- [x] Contextual Today entry from the Burrow; forward tilt opens navigation destinations or previews action/list content without executing it; backward tilt returns safely.
- [x] Active and paused focus suppresses motion navigation.
- [x] Reminder delivery no longer depends on the Home page; a due reminder remains queued until opened, snoozed, dismissed or invalidated, and its presentation state is restored after reboot from a separate Preferences key. Routine reminders are deferred during active focus.
- [x] Burrow dashboard surfaces combined task + scheduled-habit progress and contextual status without covering the rabbit; reminders and paused focus take priority over the next task/habit.
- [x] Today opens a compact OLED overview with combined completion, task/habit counts, reminder/focus state, next incomplete item and a selected shortcut into Focus, Habits, Tasks or Quests.
- [x] Launcher reordered around the user's day: Today first, Buddy second, optional Explore third, Device fourth. Live tile details expose today's completion, buddy activity and adventure state.
- [x] Home tilt-right opens Today at Focus; tilt-left opens Today at Tasks.
- [x] Safari productivity state exposes the pending reminder until it is handled.
- [x] OLED Help includes a motion gesture hint.
- [x] Focus setup is presented as a dedicated duration dial; left/right tilt selects any five-minute increment from 5 to 120 minutes, forward tilt previews it, and only the physical button starts the session.
- [x] Safari task rows can start a focus session targeted at that task. The active/paused session exposes its task context in the productivity API and focus panel; removing the task or ending/cancelling the session clears the association. This context is intentionally runtime-only and does not alter the V8 save codec.
- [x] Focus completion has a distinct companion celebration using the existing Play/Binky activity instead of the generic greeting reaction. Focus start/resume already switches the rabbit into its reading activity through the existing Life focus state.
- [x] Focus pause has its own one-shot look-up reaction; resuming returns the rabbit to reading without replaying the pause animation.
- [x] Completed tasks and fully completed habits trigger short, distinct companion reactions from both OLED and Safari productivity actions. Partial habit progress does not trigger a completion celebration.
- [x] A newly due reminder triggers one calm listening-pose attention cue and the existing reminder feedback; a reminder restored after reboot gets the visual companion cue without replaying a boot-time haptic.
- [x] Reminder delivery is not started in the same clock tick as focus completion, avoiding competing celebration and reminder reactions.

CI verified: native tests, sprite atlas regeneration, embedded browser script syntax, and ESP32-C3 firmware compilation all pass on corrected-commit runs [#46762822071](https://github.com/freeehd/PocketPal/actions/runs/46762822071) and [#46762830000](https://github.com/freeehd/PocketPal/actions/runs/46762830000).

Still requires physical verification: sensor-absent boot, cold boot with the GY-521 attached, OLED/I2C coexistence, gesture false-positive rates, enclosure-specific tap/shake thresholds, OLED legibility, and haptic actuator strength.

## Implementation sequence
1. **Foundation:** optional MPU6050 driver, bounded sampling, filtering, calibration/status, semantic gesture event API, unit/native tests.
2. **Safe integration:** pickup/put-down and tilt browse/preview behind context gates; button remains the confirmation path.
3. **Contextual productivity:** Today dashboard footer, reminder queue delivery independent of current page, focus suppression and reminder deferral.
4. **Companion reactions:** focus reading, pause, completion, task completion, habit completion and calm reminder attention are wired into existing Life activities; continue with pickup/put-down polish.
5. **Burrow and Today dashboards:** compact Burrow footer and Today overview implemented; validate legibility and information priority on the physical 128×64 OLED.
6. **Focus dial and advanced gestures:** the 24-stop 5–120 minute dial is implemented; continue with useful focus-session controls and contextual productivity interactions before adding rotation or gesture sequences.
7. **Navigation and web alignment:** launcher now prioritizes Today and separates Buddy from optional Explore; validate navigation ergonomics and keep Safari as the management centre.
8. **Validation:** native tests, firmware build, browser checks, cold boot with sensor attached, sensor-absent boot, I2C coexistence, OLED frame timing, focus/reminder regression, physical threshold tuning.

## Acceptance criteria
- Boots and runs with or without the GY-521 attached.
- OLED and MPU6050 share one I2C bus with no display regressions.
- Existing button and FSR interactions remain fully functional.
- No raw sensor handling in render code and no blocking delays in the main frame loop.
- Tilt browsing is stable, has neutral hysteresis and cooldowns.
- No motion gesture can silently commit work or destructive actions.
- Active focus is not disrupted by incidental movement.
- V8 saves remain readable and unchanged.
- Physical tuning and hardware-dependent behaviours are clearly marked as unverified until tested on the device.

## Physical verification checklist

Run this checklist on the assembled enclosure before enabling more aggressive gestures or marking the PR ready for merge:

| Test | Procedure | Expected result |
|---|---|---|
| Sensor absent | Cold boot with GY-521 disconnected | Normal OLED, button, FSR, Wi-Fi and productivity operation; no boot loop |
| Shared I2C | Cold boot with OLED and GY-521 on GPIO8/9 | Both devices initialize; display remains stable |
| Neutral acquisition | Power on while the enclosure is stationary and flat | No navigation event during the initial neutral acquisition window |
| Pickup / put-down | Lift the enclosure, hold it, then set it down | One pickup reaction and one settle reaction; no repeated event storm |
| Tilt browse | Hold a deliberate left/right tilt, then return to neutral | One menu step per deliberate tilt; no drift or repeated stepping while held |
| Forward / back | Tilt forward and backward from a menu | Opens or previews only; back returns; no work action is committed |
| Focus protection | Move the enclosure during active and paused focus | No motion-driven navigation or accidental focus mutation |
| Reminder safety | Trigger a reminder, then navigate and reboot before handling it | Reminder remains pending; only button actions snooze, dismiss or open its target |
| I2C fault tolerance | Disconnect or interrupt sensor communication during a controlled bench test | Sensor input disables gracefully; existing controls continue working |
| Display readability | Review Home, Today, Focus dial and reminder screens at normal viewing distance | No clipped text, unreadable footer or persistent overlay covering the rabbit |
| Haptics | Compare each cue while device is assembled and powered normally | Distinct, perceptible cues without brownout, servo chatter or excessive movement |

Record false positives and missed gestures across repeated trials. Tune thresholds only from observed enclosure behaviour; do not weaken focus/action safety gates to make gestures feel more responsive.

## Motion corrections and bench diagnostics

Reported as "gestures not working" with the sensor present. Boot log showed
`MPU6050 ready on shared I2C bus` and no further motion output at all, so the
transport was healthy while the classifier stayed invisible. Six defects, all in
the classifier path rather than the wiring:

- **Arming could never complete.** The neutral pose demanded 24 *consecutive*
  samples under 0.12 g and 8 deg/s. MPU-6050 zero-rate offset alone exceeds
  8 deg/s, and one desk vibration restarted the count, so `baselineSet` stayed
  false and every gesture sat behind it. Acquisition is now tiered (strict, then
  widened at 2.5 s and 6 s) and tolerant of isolated non-stationary samples. Bias
  capture runs at boot when the device is still; it is runtime-only, nothing
  persists and the V8 codec is untouched.
- **Identity gate replaced by evidence.** `WHO_AM_I == 0x68` used to be required,
  which fails on clone boards and on a single boot-time bus glitch. The transport
  now accepts a device that answers with plausible live data (an accelerometer at
  rest must read about 1 g) and logs the reported id instead of switching the
  feature off for the session.
- **Bus faults are pause, not death.** Five consecutive read failures used to
  clear `ready` permanently and silently. They now log once and re-probe on an
  interval, so a transient I2C problem cannot disable motion until reboot.
- **Pickup timing.** Pickup additionally required the last movement to be under
  1200 ms old while also being settled, so lifting the enclosure and holding it -
  the normal action - stopped working after 1.2 s. Pickup is now "deliberate tilt
  that holds while settled".
- **Lost intents.** Navigation and companion events shared one pending slot and
  one spacing clock, and pose latches were set before delivery was known. Tilting
  past the in-hand threshold therefore cancelled the browse event, and any event
  that arrived busy was dropped forever. Events now queue (depth 4) with a spacing
  clock per class and a short deferred retry, so a recognised gesture either
  reaches the app or is counted as gated, never silently discarded.
- **Singular tilt angles.** Roll and pitch came from `atan2(gravY,gravZ)` and
  `atan2(-gravX,.)`, which jump about 180 degrees as the enclosure passes through
  vertical, and the filter began from an assumed `(0,0,1)` vector so the captured
  neutral pose was skewed by whatever the filter had not yet converged to. Tilt is
  now measured against the acquired gravity vector in its own tangent frame:
  continuous through vertical, correct when the device boots on a slope, and
  navigation classification stops past 100 degrees from neutral where the flip
  detector owns the gesture. Filter alpha 0.92 to 0.82 removed the roughly one
  second lag a deliberate tilt used to need; the neutral vector is seeded from the
  first real sample.

Silent discards were the reason none of this was visible. `MotionCore` is now
separate from the I2C transport so the rules are testable on the host, and the
firmware prints one `[motion]` line every 2 s with sample rate, arming state and
tier, live roll and pitch, still/moving durations, latch states, both gate flags
and emitted/gated/coalesced/fault counters. Each delivered gesture prints
`[motion] event=... page=...`. Gating decisions moved from `loop()` into the
classifier so setup mode and focus suppression are counted; behaviour is unchanged
(setup blocks everything, active or paused focus blocks navigation and keeps
pickup and put-down, the button remains the only confirmation path).

Also from the same log: `esp32-hal-i2c` brought the shared master up at 100 kHz
despite `setBusClock(400000)`, so a full frame cost 30.7 ms. `Wire.setClock` now
re-asserts the documented rate after display init, guarded by
`POCKETPAL_I2C_SET_CLOCK` for A/B on the bench. The `[animation]` field formerly
printed as `bus=` reported the build flag, not a measurement; it is `buscfg=` now.

Native coverage is `tests/motion_test.cpp`: flat and biased boot arming, relative
baseline on a sloped start, single-shot tilt with neutral re-arm, lift-and-hold,
put-down, focus and setup gating with counters, the navigation-only safety sweep
that asserts no committed action can ever be produced, tap/double tap, shake
throttling, carried-without-settling producing no navigation, and flip/unflip.

Still to settle on hardware, in order: read the `[motion]` line while holding the
device flat (is `base=1` reached, at which tier, and what is the sample rate),
then tilt, then pickup and put-down, then tap and shake thresholds. Thresholds are
to be tuned from those logs and the enclosure, not by loosening the safety gates.

## UI around the motion controls

Safari gains a Motion & gestures panel: live state, roll and pitch gauges against a
centre notch with tall marks at the deliberate-tilt threshold and a shaded neutral
re-arm band (both move with sensitivity), a marker that turns green inside a
gesture zone, a hold bar that fills across the settled window with a live hint
("Tilt right - hold still… 60%", then "registered - return to centre"), a chip that
flashes the last delivered gesture, the sample/event/gated/coalesced/fault counters,
an input toggle, a sensitivity select and a re-centre action, plus a gesture table
that states plainly that tilt browses and previews while the button confirms. It
polls `/api/motion` four times a second only while the panel is open and the tab is
visible; the hold bar and hint extrapolate quiet time between polls via
requestAnimationFrame so a 180-400 ms window is actually visible. `GET /api/motion`
returns a bounded snapshot including the live tuning (enter/exit/settle), quiet
duration and last event name; `POST /api/motion` validates enabled/sensitivity and
persists them, and `POST /api/motion-recenter` re-acquires the neutral pose. Both
mutations keep the existing Basic auth and `X-PocketPal` header. Disabling motion
takes effect even when NVS cannot be written, matching the haptics behaviour.

On the OLED the motion state drives the footer and dial hints, a home-header
chevron, the Settings detail line and the new Motion page described in OLED_UI.md.
The OLED stays glanceable: no full management interface is duplicated there, and
no raw sensor value reaches the renderer - it reads the same bounded snapshot the
API serves.

## Usability pass: single-intent motion and visual coaching

Motion navigation is a single-intent control. When a diagonal pose crosses the
entry threshold, the dominant axis is selected (roll for left/right browsing or
pitch for open/back). The second axis is ignored until both axes return inside the
neutral band and remain there for 100 ms. This prevents one physical movement from
producing two navigation actions. Balanced is the default response profile:
12° entry, 5° re-arm and 120 ms settle; Gentle and Quick move monotonically in
opposite directions.

The OLED uses one centre-based roll lane rather than separate diagnostic angle
gauges. Its live marker, threshold ticks, neutral dots and short progress rail make
the current state visible; navigation footers reuse a miniature version. The
Motion page uses concise status language and three compact controls (input,
response, re-centre). Safari mirrors the same behaviour in a two-axis direction
pad; counters and raw angles are tucked into expandable sensor diagnostics. Legacy
version-1 Bold preferences are migrated to Balanced on read so the new defaults
apply consistently without discarding the saved enabled state.
