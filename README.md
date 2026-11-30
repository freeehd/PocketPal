# PocketPal

A standalone cozy rabbit companion for ESP32-C3 Super Mini and SH1106 128×64 OLED, controlled through an iPhone's browser. No native app, PC daemon or mandatory cloud.

## Approved plush rabbit artwork

All 50 animation clips now use the selected reference sheet as their source. Editable 40x40 pose pixels are in assets/rabbit-poses.json. See [art replacement notes](docs/PLUSH_ART.md). No procedural anatomy remains in the generator.

## Motion Studio

50 timed animation clips with 105 distinct frames derived from the approved plush rabbit sheet, a preview selector in Safari, and optimized OLED partial updates. See the [definitive animation reference](docs/ANIMATION_REFERENCE.md), [Motion 60](docs/MOTION_60.md) and historical [animation research](docs/ANIMATION.md).

## Phase 2 preview — A living companion

Approved design: cream and pink floppy-tipped rabbit with dark dot eyes, tiny nose, rounded body and paws. 105 distinct 40×40 frames across 50 clips share palette data between OLED and Safari. Autonomous activities, growth (powered-on age plus XP), four early personality tendencies, rename, local day/night via NTP and browser timezone, explicit home/away signals. No passive iPhone detection. Garden and reading are visual activities, not full inventory or garden systems. Full V1 features remain planned. Saves migrate from v2 to v3 with the old keys retained; normal upload only, never erase flash.

## Phase 3 preview — Little wins

Local habits (binary/count/minutes and selected weekdays), tasks, focus timer, daily all-habits quest and coin/XP wallet. V5 combined saves preserve paused timers, 14-day habit history, reminder settings, weekly quest state and purchased decor. Active focus loops reading and page-turn animations. Older saves migrate while retaining old keys. See [Phase 3](docs/PHASE_3.md) for limits and acceptance.

## Current status

Phase 3 development preview. Initial hardware foundation and persistence were user-validated; latest motion hardware acceptance is pending. The firmware contains a rabbit simulation, basic OLED habitat and reactions, protected Wi-Fi setup, a local HTTP portal and periodic persistence. The full game and integrations are planned in `docs/` and are not yet implemented.

## Hardware

Assumed I2C display wiring (verify against your board; the pins are configurable in `platformio.ini`):

| OLED | ESP32-C3 |
|---|---|
| VCC | 3.3V |
| GND | GND |
| SDA | GPIO 8 |
| SCL | GPIO 9 |

GPIO 8/9 are strapping pins on the ESP32-C3; if the display interferes with boot or upload, move I2C to suitable free pins and change the flags. Confirm OLED I2C address (U8g2 default 0x3C); check 3.3V compatibility and actual flash capacity. The generic `esp32-c3-devkitm-1` PlatformIO target is provisional for the Super Mini. USB serial configuration may depend on your board.

### Optional physical pet input (GPIO 0 and 1)

For a **bare passive two-terminal FSR only**, connect its two leads between GPIO 0 (weak pull-up input) and GPIO 1 (open-drain LOW return). No connection to external power. Do not use this wiring for a powered sensor module or a circuit that drives either pin. The sensor is treated as a digital threshold button, not a calibrated force measurement. Release it during boot. A debounced tap pets the rabbit; holding does not repeat. While in setup, tapping switches QR/text views. If the sensor does not reliably release or trigger, use a proper ADC voltage divider (FSR to 3.3 V, 10 kΩ from sense GPIO to GND), and change the firmware to analog mode; that alternative is not implemented in this preview.

## Build and upload

Install PlatformIO Core or VS Code PlatformIO extension, connect the device, then run:

```sh
pio run
pio run -t upload
pio device monitor -b 115200
```

If the board does not enter the bootloader, use its BOOT/RESET buttons as documented by its vendor. No separate filesystem image is required; the web page is compiled into firmware.

## First setup

1. On first boot, the OLED shows a unique `PocketPal-XXXX` Wi-Fi network and a generated 16-character password.
2. Scan the Wi-Fi QR with the iPhone Camera and join the network, or use the text credentials. The setup screen alternates QR (20 s) and text (8 s); an FSR tap toggles and holds the selected page. QR uses a 29-module symbol at one pixel per module with a four-module quiet zone; camera scan success depends on the physical OLED and focus. Then open `http://192.168.4.1` in Safari. Sign in with username `sahoor` and password `1209`. The generated Wi-Fi password is separate and remains unchanged.
3. Enter your home 2.4 GHz Wi-Fi credentials in the portal. The device restarts.
4. Rejoin home Wi-Fi. Open `http://pocketpal.local` or the IP on the OLED. Sign in again if prompted. Use Safari's Share > Add to Home Screen if desired.
5. Feed, pet, play or rest; watch the OLED and stats change. If provisioning fails, the device starts its protected setup AP on boot. A power cycle triggers a new connection attempt.

The prototype uses deliberately weak public development web credentials (`sahoor` / `1209`), HTTP Basic auth and a required custom mutation header. Anyone on the local network who knows these defaults can control the device. This is **not encrypted** on the LAN; use only a trusted private network. Never port-forward it. Credentials are stored in NVS without configured flash encryption. The full release needs secure provisioning, configurable password rotation, rate limits and backup security. No external service is contacted in this preview.

## Persistence and power-cycle test

Pet actions save immediately to alternating NVS slots with checksum and read-back verification. Unchanged actions do not write again; autonomous changes are checkpointed every minute. A failed write stays dirty and is retried after five seconds. The older valid slot is retained for recovery; the legacy pet-v1 key is imported when possible and never deleted. The web UI reports save errors.

1. Flash normally (do not erase flash). Open USB serial monitor and the web portal.
2. Pet the rabbit once or twice (at least one second apart). Note friendship and the `[save] OK reason=interaction ... bond=...` log.
3. Disconnect power after the OK log, reconnect, then look for `[save] RESTORED ... bond=...` on boot. Refresh Safari and compare friendship. No 70-second wait is required after a verified save.
4. Repeat with the physical FSR. If restoration fails, capture all `[save]` logs, and report whether home Wi-Fi credentials also disappeared.

Do not run erase-flash during this test. Firmware and physical power-cycle validation remain pending for the new storage implementation.

## Tests

```sh
g++ -std=c++11 -Wall -Wextra -Werror -Iinclude tests/pet_test.cpp -o pet_test
./pet_test
g++ -std=c++11 -Wall -Wextra -Werror -Iinclude tests/press_test.cpp -o press_test
./press_test
g++ -std=c++11 -Wall -Wextra -Werror -Iinclude tests/save_test.cpp -o save_test
./save_test
g++ -std=c++11 -Wall -Wextra -Werror -Iinclude tests/life_test.cpp -o life_test
./life_test
```

The portable simulation test covers stat boundaries, mood priority, interaction, survival during seven simulated powered-on days and age overflow. The web page uses no third-party CDN. GitHub Actions compiles ESP32 firmware and executes portable tests; latest Motion 60 baseline CI passed. Physical board regression remains pending.

## Physical navigation and adventures

See [one-button navigation and Phase 4](docs/NAVIGATION.md). Tap to pet, double tap to open the menu or hold for Focus; tap next, double select, hold back. Three timed destinations, collection bag, and V6 migration.

The OLED now uses a four-area launcher, contextual lists and dedicated focus/stats screens. See [OLED design](docs/OLED_UI.md).

## Homestead and little games

Garden, crafting, fishing, aquarium, Clover memory and V7 save migration. See [Phase 4](docs/PHASE_4.md).

## Experimental haptic feedback

GPIO4 servo, shared interaction effects, physical settings and Safari Haptic Studio. See [haptic design and validation](docs/HAPTICS.md).

## Weather and smart reminders

Opt-in Open-Meteo home weather, one-time task reminders, scheduled habit cards and snooze. See [home weather and reminders](docs/HOME_CONTEXT.md).
