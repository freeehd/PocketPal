# Motion reliability — why tilt works only sometimes

Read this with the serial log open. Every claim below is tied to a line of code or
to a number the firmware already prints; none of it is a guess about wiring.

Run `node tools/check-copy.mjs` separately — this file is about behaviour.

## What was broken

### 1. Auto-level stole the axis you were steering (the main cause)

`MotionCore` re-zeroes the neutral pose when the enclosure has been "desk still"
for 3 s outside the exit band (`AutoLevelMs`). That rule exists so a stand or a
new surface becomes level. But a desktop buddy is tilted *by pressing an edge and
holding it* — which is desk-still by construction. A 14–24° hold is below
`HeldDeg` (24°), so no Pickup fires to protect it, and after 3 s the held pose
became the new neutral:

- the tilt you were holding now reads 0°,
- the next tilt in the same direction needs another full 14°,
- past 24° it emits **Pickup** instead of a navigation step,
- the header capsule visibly snaps back to centre.

That is the "works, then doesn't, then works" pattern. It is not noise and it is
not the sensor.

Fix: auto-level is suppressed for `AutoLevelQuietMs` (6 s) after any navigation
event, and only for poses inside the steering band (< `HeldDeg`). A device that
was merely placed on a stand emits no navigation events, so placement still
levels after 3 s — test 16b still passes, test 16d (new) proves the held case.

### 2. Filter strength depended on loop load

`feed()` smoothed gravity with a fixed `alpha=0.75` regardless of sample spacing.
The sample grid was re-based on arrival time (`lastSample=now`), so every HTTP
request or Wi-Fi retry silently lowered the sample rate and stretched the filter
with it. Thresholds then crossed at different times under different load —
"sometimes it registers, sometimes it doesn't".

Fix: `alpha = exp(-dt/69.6)` (identical to 0.75 at the nominal 20 ms, stable at
any spacing), and `lastSample += 20ms` keeps a fixed grid with a resync after a
stall.

### 3. Bias calibration fails silently at boot

`MotionSense::calibrate(32)` needs 32 consecutive samples with |a| within 0.25 g
and gyro under 25°/s, 3 ms apart. If the device is on a soft or moving surface at
boot it returns false and prints:

```
[motion] bias capture skipped (device was not still at boot); tilt tiers will widen instead
```

With an uncorrected gyro bias, `stillFor()` never accumulates while tilted, so
hold-to-glide never fires and taps drift into shakes. **Check this line first** —
it explains a device that works until the next power cycle.

### 4. Fault bursts pause motion and re-arm from scratch

Five consecutive I2C failures (`MaxReadErrors`) pause motion for 3 s
(`RecoverMs`) and then `recover()` calls `core.begin()`, discarding the neutral
pose. The MPU6050 shares the bus with the SH1106: a heavy render can starve the
sensor. After recovery the device needs another 24–36 still samples before it
accepts input, which looks like a dead minute.

Watch `err=` and `samples/s~` in the `[motion]` line every 5 s. `samples/s~` far
below 50 means the bus is losing the sensor, not that the gesture was missed.

### 5. Servo haptics shake the accelerometer

`feedback(Effect::Knock)` fires on every tilt step, and the servo is on the same
enclosure as the sensor. `TapDeltaG=0.85` and `RecenterJitterTol=0.008` are both
within reach of a servo pulse. If counters rise during browsing but events do
not, suspect this.

## What to check on the device (10 minutes)

1. Boot on a hard, still surface. Look for `[motion] bias gyro=...` — **not**
   `bias capture skipped`.
2. Read the 5-second line: `samples/s~` should be ~50, `err=0`, `still` should
   climb to thousands while the device sits.
3. Tilt to ~18° and hold 5 s. `roll=` must stay near 18, and `ev=` must not jump
   to a Pickup, and the header capsule must not snap to centre. (This is the case
   that used to fail.)
4. Put it on a 30° stand and leave it: after ~3 s it should level once and stay
   level (that behaviour is unchanged).
5. During a page load on Safari, watch `samples/s~` — a dip to ~20 means the
   display flush is starving the sensor and the 180 ms settle windows will fire
   late.

## Unchanged by design

Navigation is gated (and counted, not silently dropped) on Confirm, Reminder and
during focus. `gates nav=1` with `gated=` climbing means the gesture was seen and
intentionally ignored — that is the `Gated` state the footer now reports as
`focus hold`.


## Desk calibration (the current model)

The enclosure lives on a desk and is tilted by pressing an edge, which gives about
8-14 deg of usable travel. Every threshold is sized for that, not for a device held
in the hand.

| | before | after |
|---|---|---|
| enter / exit | 14 / 7 deg | **9 / 5 deg** |
| Gentle preset | 16 / 7 / 180 ms | 12 / 6 / 160 ms |
| Balanced preset | 12 / 5 / 120 ms | 9 / 5 / 120 ms |
| Quick preset | 9 / 4 / 100 ms | 7 / 4 / 90 ms |
| axis arbitration | whichever axis was larger | larger by 20 % + 0.5 deg, else wait |
| in-band re-zero | any 3 s of stillness | **removed** — only drift inside exit is trimmed |

Why each one changed:

- **9/5** can be reached by leaning on an edge; 14/7 needed a deliberate shove and
  then a full return to centre before the next step. To step again you now only
  have to come back inside 5 deg.
- **Axis margin**: tilting right by pressing the right edge also pitches slightly.
  With plain `absRoll >= absPitch`, whichever axis won by a hair took the step, so
  the same push sometimes moved the list and sometimes moved a page. An ambiguous
  pose now waits for the tilt to become clearer.
- **No in-band re-zero**: a resting enclosure that happens to be tilted is the
  user positioning it, not a placement. Re-zeroing it after 3 s was what made the
  axis appear to drift mid-browse. Placement snap (PutDown) and Settings >
  Re-centre remain.

## Tilt voice

Four sounds exist for the tilt layer specifically, because a tilt that gives no
feedback is indistinguishable from a tilt that failed:

| effect | when | character |
|---|---|---|
| `TiltArm` | either axis crosses the threshold, before the step | 20 ms dry contact tick |
| `TiltStep` | a tilt commits a step | brighter and shorter than the button tick |
| `TiltBlocked` | a tilt was recognised but gated (focus, setup) | dull low thud, max 1/1.2 s |
| `Nav` | section change | small two-note rise, rate-limited 140 ms |

Button presses keep `Tick`, so the two input paths never sound the same. All cues
still pass through `soundAllowed()`, so quiet hours, focus and the per-source
settings apply unchanged.

## Not yet addressed

- Servo-induced sensor transients are unmasked. A short classification freeze
  (≈120 ms) after each servo pulse is the next step if (5) shows up on hardware.
- `MotionSense::recover()` still re-acquires from scratch instead of keeping the
  previous baseline when the device has not moved.
- The sensitivity vocabulary drifted in three places (`Quick/Balanced` in the
  header, `Normal/Bold` in the portal, `Bold` in tests). Aligned to
  Gentle/Normal/Bold; the portal copy still needs the same pass.