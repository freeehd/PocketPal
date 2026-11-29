# PocketPal Motion Studio — animation overhaul

## Research
- U8g2 reference: https://github.com/olikraus/u8g2/wiki/u8g2reference — full buffer, setBusClock, updateDisplayArea, bitmap APIs.
- LovyanGFX: https://github.com/lovyan03/LovyanGFX — supports SH110x and sprite buffers, but no migration needed for 1-bit SH1106.
- Animation fundamentals: https://learn.microsoft.com/en-us/windows/win32/lwef/animation-principles and https://www.gameanim.com/2019/05/15/the-12-principles-of-animation-in-video-games/ — timing, anticipation, squash/stretch, arcs, secondary action and follow-through.
- Pixel-specific timing: https://pixeli.pepply.space/knowledge/rules/40-timing-and-spacing — discrete spacing and intentional holds.

## Artwork revision

The original procedural anatomy described below has been superseded by the approved plush sprite sheet: see [PLUSH_ART.md](PLUSH_ART.md). The animation timing, compositor, and performance architecture remain in use.

## Implementation
Retain validated U8g2, Wi-Fi, QR, FSR, save codec and authentication. A 40x40 native pixel rig with independent ears, head, paws and body generates original frames. Art is source-controlled and deterministic: node tools/generate-animation.mjs. 65 unique palette frames, 30 timed clips, 176 frame entries (including deliberate holds). Two palette pixels per ASCII byte, 800 bytes/frame, deduplicated in flash. Browser and OLED decode the same art, timing metadata, movement progress and flip. No third party image loading. The preview control plays any clip on-device without changing pet stats. This is procedural hand-authored key poses, not a hand-painted frame-by-frame production sprite sheet.

Hop has anticipation, toe-off, ballistic-style arc, impact compression, ear lag and recovery. Ground translation happens across airborne keys; multiple bounded hops reach room targets. Wake/settle clips bridge sleep. Ambient clips include breathing, ear twitch, sniff, blink, looking around, stretching, yawning, loafing, surprise, shyness, sneezing, ear shakes, digging, dancing, listening, tail wiggles, peekaboo and cozy flops. Direct care interrupts immediately. Personality and needs continue choosing activities. Clip durations are independent of render rate, rollover-safe. A preview auto-returns to normal scheduling after ~6 seconds plus the current clip.

## Performance
25 FPS render target (40 ms), not a measured guarantee. At 400 kHz, a 1024-byte full framebuffer needs at least 23 ms of I2C data transfer (9 clock pulses per byte including ACK, excluding overhead); at 100 kHz, at least 92 ms. Use dirty 8x8 tile spans with partial U8g2 updates, full update for larger changes, and skip unchanged frames. 1 KB previous buffer. Run-based monochrome composition; no per-frame allocations in display path. The serial log reports frames/5s, transfers, unchanged frames, average and peak transfer time. If wiring cannot support 400 kHz, set POCKETPAL_I2C_HZ=100000UL and POCKETPAL_FRAME_MS=100u. Real performance depends on board, bus and synchronous HTTP/NVS operations.

Browser polls state at 400 ms while visible, downloads packed clips on demand (max ~8 KB response) and interpolates the same key timeline with requestAnimationFrame. Local browser animation is estimated between state polls, not exact frame-locked streaming. Reduced-motion preference disables time extrapolation. No cloud.

## Acceptance
Run native tests, browser syntax check, regenerate atlas and compare, compile firmware in CI. On hardware: preview all 30 clips from Safari, confirm actual movement/expressions are readable, collect 5-second serial animation counters, verify FSR response during hops, verify no Wi-Fi regression and no save changes from preview, confirm power cycle. Verify 400 kHz stable on user's wiring; fallback as above. Review actual video before claiming premium visual quality.
