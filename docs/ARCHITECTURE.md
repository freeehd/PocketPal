# Architecture and implementation contract

## Constraints
ESP32-C3 single-core, 400 KB nominal SRAM (actual free heap must be measured), SH1106 128×64 1-bit framebuffer = 1024 bytes, 2.4 GHz Wi-Fi and BLE share radio. Typical Super Mini flash capacity is not assumed. Browser handles rich UI and sprite editing; MCU handles deterministic state and rendering. Pin and board selection provisional. Avoid blocking network tasks in rendering. No cloud required; local HTTP only in preview. HTTPS-dependent PWA features and push notifications not guaranteed on local HTTP.

## Current repository
- `include/Pet.h`: portable core data model and mood/action/time functions.
- `include/Portal.h`: self-contained responsive mobile web page (compiled into flash).
- `src/main.cpp`: device wiring, graphics, Wi-Fi provisioning, HTTP routes, NVS save, cooperative scheduler.
- `tests/pet_test.cpp`: native tests.
- `docs/GAME_DESIGN.md`: feature and experience contract.

## Target module layout
`core/` domain types, deterministic clock and event queue; `pet/` needs, traits, behaviour, growth; `world/` habitat, expedition, inventory, quest and economy; `productivity/` habits/tasks/focus; `display/` bitmap renderer, scene compositor, sprite animation, overlays; `net/` HTTP, WebSocket, AP/STA, BLE, weather, provider integration; `storage/` versioned settings, transactional snapshots and migration; `web/` mobile browser bundle, sprite tools and controller; `assets/` original 1-bit art and item definitions; `tests/` host and integration test fixtures. Extract preview code incrementally as these systems arrive. No mock data presented as a working integration.

## Runtime
Cooperative scheduler: nominal 60 Hz motion/render deadlines with dirty-tile updates (physical bus performance not guaranteed; see ANIMATION_REFERENCE.md); state ticks using monotonic time; web actions validated and queued; network/TLS operations use bounded timeouts or worker task; display render receives read-only snapshot. One authoritative mutation path for web, Shortcuts and sensors. No concurrent write to state. Use fixed-capacity queues, small bounded request bodies and asset sizes. Idle display dim/blank; use watchdog and rollover-safe monotonic subtraction. Reconnect backoff independent of simulation. Cache weather; retry external services separately. BLE scan duty cycle bounded; disable when Wi-Fi needs airtime. NTP sets UTC wall time, local dates derive from configurable timezone; when time not trusted, pause daily/expedition transitions. Reconcile elapsed time after reboot with max catch-up cap, preserve monotonic counters and no negative elapsed. Preview currently simulates powered-on time only.

## Phase 3 implementation

`include/Productivity.h` contains bounded habit/task/focus/quest models and V4 combined reward/pet codec. `/api/productivity` GET/POST uses revision guarding and the existing authenticated local API. See [Phase 3](PHASE_3.md). Remaining features below are targets, not implemented claims.

## Data models (target)
- Pet: schema, id, name, birth UTC, age, needs, XP, traits, bond, selected appearance, active activity.
- Habit: id, title, schedule, kind, target, reminder, archived; occurrence keyed by habit and local date; progress and rewarded flag.
- Economy: bounded integer wallet, carrots, inventory stacks, transaction/reward IDs, unlocked item flags.
- Quest: id, occurrence, goal type, target, progress, reward, claim status.
- Expedition: id, destination, UTC times, seed, supplies, resolved payload and claim transaction.
- Habitat: slot -> item ID, garden plants, aquarium collection, decor preferences.
- Focus: id, duration, started, elapsed, paused state, completed/rewarded.
- Presence: source, timestamp, state present/away/unknown, expiry; distinguish room occupancy from owner arrival.
- Integrations: provider settings separate from saves; last sync, provenance, freshness, error.

## Persistence
Preview now uses fixed little-endian versioned NVS records with CRC32, alternating slots, generation selection, write/read-back verification and legacy import. Changed care actions save immediately; autonomous changes checkpoint every minute. Failed writes remain dirty and retry every five seconds; UI and serial report errors. Abrupt power loss during a write can recover the prior valid generation. Long-term target adds a bounded journal and backup/export excluding credentials by default. Reward and claim state persist atomically. Measure flash wear; batch ordinary state, persist important transactions immediately. Restore validates size/schema and requires explicit confirmation. Never erase all storage as automatic recovery. Ensure OTA does not overwrite save partition.

## API
Preview: authenticated GET `/`, GET `/api/state`, POST `/api/action` (`action=feed|pet|play|rest`), POST `/api/wifi` (`ssid`, `password`). Mutations require `X-PocketPal: 1`, URL encoded bodies, and Basic auth. State polling every 400 ms while visible; not WebSocket yet. Device is local only. No CORS. For full release add bounded JSON API `/api/v1/state`, `/api/v1/actions`, `/api/v1/habits`, `/api/v1/tasks`, `/api/v1/focus`, `/api/v1/expeditions`, `/api/v1/inventory`, `/api/v1/habitat`, `/api/v1/assets`, `/api/v1/settings`, `/api/v1/backup`, `/api/v1/integrations/health|presence|music|agenda`. Mutations carry request ID for idempotence, state revision for conflict resolution; reply includes revision and outcome. WebSocket `/ws` emits snapshot/deltas, bounded connections and heartbeat. Shortcut tokens scoped, rotatable, authenticated; deduplicate dated aggregate sync. Never assume URL secret is private. Remote access optional via authenticated encrypted relay/VPN; never expose HTTP to internet. Full security acceptance includes body size, brute-force limits, CSRF, origin/host checks, credential rotation, secret handling, OTA authenticity and backup validation.

## Milestones and acceptance
1. Living rabbit: boot, original sprite animation, secure-ish local provisioning, Safari controls, no PC/cloud, persistence. Test actual GPIO/I2C address, USB upload, reconnection, 24h run, power cycle, heap and latency. Preview implements a subset; hardware tests pending.
2. Autonomous life: scheduler, growth, traits, moods, bond, NTP, presence events, sleep/away and OLED dimming. Test clock jumps, power loss, seven days away, no regression of bond or death.
3. Productivity loop: CRUD habits, streaks, XP/coins, tasks, focus, quests, history; verify duplicate requests, timezone rollover, corrections, capped rewards and timer restart.
4. World: burrow plus three regions, item catalog, economy/crafting, garden, aquarium and four games; validate deterministic expeditions, exactly-once claims, occupied slots, inventory bounds, controller disconnect.
5. Connectivity: weather, Shortcuts health/agenda/presence/music, BLE; validate on actual iPhone locked/unlocked; music provider permission and stale data; Wi-Fi/BLE coexistence. No unsupported iOS capability promised.
6. Creative and release: browser pixel editor, custom animations, backup/restore, signed/verified OTA and rollback if partition allows; content polish; hardware memory/flash budgets, 72h soak, network loss, repeated brownouts, UI accessibility and Safari screen sizes. Release gate: all agreed V1 features validated or explicitly deferred with user approval.

## Proposed budgets (not measurements)
Aim for firmware plus assets fitting dual OTA slots if available, reserve at least 20% of measured runtime free heap for peak allocations after networking, cap concurrent browser sessions (start with one), cap JSON body (e.g. 2 KB standard) and sprite uploads by actual partition size. Record minimum free heap and largest free block with Wi-Fi, TLS and BLE active; tune from evidence rather than nominal SRAM.
