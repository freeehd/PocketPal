# Animation reference — locked plush mascot baseline

Baseline commit: b61f158d775197b449a324f3d4f5c355bc5ea1e6. CI: https://github.com/freeehd/PocketPal/actions/runs/46316741524 (native tests, deterministic atlas, browser syntax and ESP32 build passed). Physical OLED motion/refresh acceptance remains open; earlier hardware foundation and persistence were user-validated, not this latest motion build.

## Art direction and lessons
The approved Ultra-Chubby Plush Variation A sheet is the source of truth. Rounded cream body, large outward drooping ears, chocolate outlines, tiny vertical eyes, blush, short paws, no exaggerated facial detail. Preserve silhouette and relative proportions, including resting poses. The geometric placeholder and later procedural anatomy rig were rejected; do not reinstate them. The approved art replacement uses 13 cropped, palette-quantized, native 40x40 source poses registered to row 38. Sleep and loaf are distinct source poses: relaxed closed-eye sleeping vs tucked awake loaf. Motion 60 adds localized pixel edits and pose variants, not independent hand-drawn art. Original source JSON is unchanged. No anatomy generation or image substitution in subsequent product phases without explicit design review.

## Source and reproduction
- assets/rabbit-poses.json: 13 editable ASCII pixel grids, transparent=0, outline=1, cream=2, blush=3, shade=4.
- tools/generate-animation.mjs: source edits, props, timing, packing and deduplication; run node tools/generate-animation.mjs and inspect git diff.
- include/SpriteArt.h: generated atlas, clip enum/steps and shared JSON manifest. 105 distinct frames, 50 clips, 320 timed entries. Two palette pixels per ASCII byte (A–Y), 800 bytes/frame. Clip IDs are append-only for compatibility.
- include/Life.h: needs/trait-weighted activity director; monotonic phase, interpolated horizontal travel and rounded vertical lift; bounded hops; airborne care queues visual response until contact, while care stats update immediately. Latest queued action wins. Sleep, dream, loaf, settle/rise, play, and prop loops use approved art.
- include/SpriteBlitter.h: cached 200-byte coverage and 200-byte lit mask; native 8-pixel pages, clipped and mirrored compositing. Monochrome lights cream/shade and the outline within two Manhattan pixels of transparent background; interior dark detail stays dark.
- src/main.cpp: U8g2 full-buffer SH1106 renderer, dirty 8x8 tile ranges, unchanged-frame skip, 16,667 us nominal deadline with missed-slot accounting; 400 kHz I2C. Full frame raw transfer >=23.04 ms; 60 Hz is a scheduling target, not guaranteed panel refresh. Do not overclock the bus as a default.
- include/Portal.h: Safari canvas, shared clip timings, requestAnimationFrame, local interpolation between 400 ms state polls, cache warming; no frame-perfect synchronization claim. Packed frames decode once into offscreen canvases and the room background is cached; each rAF tick composites with drawImage only when the visual state changed, so idle ticks do no canvas work. Background clip warming is spaced 2 s apart to leave the single-threaded device server headroom for state polls.
- tools/motion-lab.html: offline review, select generated header, color or monochrome, playback speed, hop direction alternation.

## Complete clip catalogue
| ID | Clip | Keys | Duration (ms) | Distinct frames in clip |
|---:|---|---:|---:|---:|
| 0 | Breathing | 5 | 3010 | 3 |
| 1 | Blink | 5 | 550 | 3 |
| 2 | Ear twitch | 8 | 840 | 5 |
| 3 | Sniffing | 5 | 720 | 3 |
| 4 | Curious | 5 | 1280 | 4 |
| 5 | Happy | 7 | 1350 | 4 |
| 6 | Hop | 14 | 860 | 13 |
| 7 | Settling down | 8 | 1280 | 8 |
| 8 | Sleeping | 5 | 3080 | 3 |
| 9 | Waking | 9 | 1310 | 9 |
| 10 | Eating | 6 | 1160 | 4 |
| 11 | Grooming | 7 | 1300 | 4 |
| 12 | Reading | 5 | 2010 | 4 |
| 13 | Gardening | 6 | 1420 | 5 |
| 14 | Stretching | 5 | 1130 | 5 |
| 15 | Yawning | 5 | 1200 | 4 |
| 16 | Waving | 7 | 1150 | 4 |
| 17 | Playful binky | 13 | 1135 | 13 |
| 18 | Loafing | 5 | 3230 | 3 |
| 19 | Looking around | 6 | 1690 | 5 |
| 20 | Surprised | 5 | 1090 | 4 |
| 21 | Shy | 5 | 1210 | 4 |
| 22 | Tiny sneeze | 6 | 1110 | 5 |
| 23 | Ear shake | 6 | 720 | 3 |
| 24 | Digging | 6 | 860 | 4 |
| 25 | Dancing | 7 | 1020 | 5 |
| 26 | Listening | 5 | 1450 | 4 |
| 27 | Tail wiggle | 7 | 1120 | 4 |
| 28 | Peekaboo | 5 | 1100 | 5 |
| 29 | Cozy flop | 5 | 1480 | 5 |
| 30 | Double blink | 8 | 870 | 3 |
| 31 | Left ear perk | 5 | 840 | 3 |
| 32 | Right ear perk | 5 | 840 | 3 |
| 33 | Dreaming | 7 | 2570 | 6 |
| 34 | Drowsy | 6 | 1480 | 4 |
| 35 | Nuzzling | 7 | 1200 | 7 |
| 36 | Tiny hop | 8 | 890 | 7 |
| 37 | Happy sway | 7 | 1190 | 5 |
| 38 | Watching the window | 6 | 2060 | 4 |
| 39 | Looking back | 6 | 1640 | 4 |
| 40 | Snack break | 7 | 1730 | 4 |
| 41 | Paw washing | 7 | 1120 | 4 |
| 42 | Alert loaf | 9 | 1940 | 7 |
| 43 | Turning a page | 5 | 1360 | 4 |
| 44 | Watering pause | 6 | 1320 | 5 |
| 45 | Cuddle rest | 5 | 1750 | 3 |
| 46 | Sleepy loaf | 5 | 1520 | 3 |
| 47 | Sleepy sigh | 5 | 2370 | 4 |
| 48 | Tucking paws | 6 | 1510 | 6 |
| 49 | Slow rise | 7 | 1460 | 7 |

## API and operational contract
Authenticated GET /api/animation returns manifest, /api/art?id returns one packed sprite, /api/clip?id returns concatenated packed frames, POST /api/preview with id and X-PocketPal: 1 temporarily previews a clip without rewards. /api/state provides clip, animationSerial, phaseMs, frame, x/from/to, lift, flip and activity. Keep this contract intact in future phases. Setup QR screen overrides habitat; FSR care retains debouncing and shared action cooldown. Future focus/adventure/reward overlays should use existing director/renderer and never rewrite art.

## Validation and next work
Native life_test, blitter_test, pet_test, press_test and save_test; CI regenerates atlas and checks equality, validates JS and compiles firmware. Blitter compares against a scalar reference across sprite IDs, clipped positions and both directions. On physical board record 5-second [animation] frames/transfers/unchanged/avg_us/peak_us/missed logs; check hopping, breathing, loafing, sleeping, transitions, FSR and Wi-Fi responsiveness. Fallback frame period 33333 us, or 100000 us with 100 kHz bus if wiring unstable. Keep artwork and animations stable while implementing habits, economy, focus, world and integrations; only revisit based on actual visual regression. Historical research: ANIMATION.md; art replacement: PLUSH_ART.md; motion upgrade: MOTION_60.md. This reference supersedes earlier counts and performance targets.
