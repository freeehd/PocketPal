# Phase 2 — Living Companion preview

The selected mascot reference has cream fur, pink ears and cheeks, chocolate outlines, two tiny vertical dot eyes, a tiny nose, short paws and a round body. The original runtime pixel art is a simplified adaptation at 40×40; the monochrome screen maps cream to illuminated pixels and blush/outlines to dark detail. The same palette data is served to the browser, where the cream/pink colors are visible. No image library or network artwork downloads.

## Implemented
- Twenty frame slots across ten poses (idle, blink, happy, hop, sleep, eat, grooming, reading, gardening and curious). Some pose frames intentionally reuse pixels; richer animation and side-view locomotion are future polish.
- A cooperative, non-blocking activity scheduler with manual care overrides, need priorities, weighted personality choices and night bias. Existing stat self-care remains independent of animation.
- Four early personality tendencies trained by meaningful interactions (affection, exploration, curiosity, coziness); remaining V1 traits depend on future systems.
- Growth gates: baby by default; young at 3 powered-on days + 30 XP; adult at 10 days + 150 XP; mature at 30 days + 500 XP. These are progression labels; separate stage-specific artwork is still pending. XP has no coin economy yet.
- Profile name (1–16 ASCII letters, numbers, spaces or hyphens) and timezone offset are stored in the CRC-verified v3 save. V2 and V1 saves are imported without deleting old keys. Timezone is the fixed offset at the time the user saves it; DST changes require resaving. NTP provides UTC; without trusted time the habitat does not claim real night/day.
- Explicit manual home/away signals; expire after 12 hours or restart. Home greets the owner. No reliable passive iPhone or room detection is claimed. Future Shortcuts integration can use the existing authenticated endpoint.
- Mobile portrait web interface with a shared canvas renderer, live state polling, care actions, profile, presence and Wi-Fi settings; no browser assets from external servers.
- Existing 8.5 dBm Wi-Fi configuration, QR setup, FSR care actions, USB CDC, login and verified save behavior retained.

## Remaining before Phase 2 acceptance
Compile ESP32 firmware, run native regression tests, verify actual display readability and animation on hardware, confirm migration from the user's working v2 state, validate NTP on local Wi-Fi, validate Safari artwork and physical input, measure heap and flash, run soak and repeated power-cycle tests. Add stage-specific sprites, richer locomotion and behavior, better night dimming and reliable real-world presence integrations later. Garden and reading are currently ambient animations, not interactive inventory systems. Time spent unpowered is not counted toward age. No automatic phone presence detection or cloud dependencies.

## API additions
GET /api/art?id=0..19 (1600 palette digits), GET /api/state adds name, XP, stage, personality, activity, pose, frame, x, night, hour, zoneSet, presence. POST /api/profile accepts URL-encoded name and offset (minutes east of UTC), POST /api/presence accepts state=home|away|unknown. Existing HTTP Basic authentication and mutation header apply. Browser keeps art in memory and polls every 2 seconds.
