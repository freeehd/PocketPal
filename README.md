# PocketPal

A standalone cozy rabbit companion for ESP32-C3 Super Mini and SH1106 128×64 OLED, controlled through an iPhone's browser. No native app, PC daemon or mandatory cloud.

## Current status

Milestone 1 development preview, not hardware validated. The firmware contains a rabbit simulation, basic OLED habitat and reactions, protected Wi-Fi setup, a local HTTP portal and periodic persistence. The full game and integrations are planned in `docs/` and are not yet implemented.

## Hardware

Assumed I2C display wiring (verify against your board; the pins are configurable in `platformio.ini`):

| OLED | ESP32-C3 |
|---|---|
| VCC | 3.3V |
| GND | GND |
| SDA | GPIO 8 |
| SCL | GPIO 9 |

GPIO 8/9 are strapping pins on the ESP32-C3; if the display interferes with boot or upload, move I2C to suitable free pins and change the flags. Confirm OLED I2C address (U8g2 default 0x3C); check 3.3V compatibility and actual flash capacity. The generic `esp32-c3-devkitm-1` PlatformIO target is provisional for the Super Mini. USB serial configuration may depend on your board.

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
2. Join it from your iPhone, then open `http://192.168.4.1` in Safari. Sign in as `admin` using the displayed password. Save that password in your password manager.
3. Enter your home 2.4 GHz Wi-Fi credentials in the portal. The device restarts.
4. Rejoin home Wi-Fi. Open `http://pocketpal.local` or the IP on the OLED. Sign in again if prompted. Use Safari's Share > Add to Home Screen if desired.
5. Feed, pet, play or rest; watch the OLED and stats change. If provisioning fails, the device starts its protected setup AP on boot. A power cycle triggers a new connection attempt.

The prototype uses HTTP Basic auth and a required custom mutation header. This is **not encrypted** on the LAN; use only a trusted private network. Never port-forward it. Credentials are stored in NVS without configured flash encryption. The full release needs secure provisioning, configurable password rotation, rate limits and backup security. No external service is contacted in this preview.

## Tests

```sh
g++ -std=c++11 -Wall -Wextra -Werror -Iinclude tests/pet_test.cpp -o pet_test
./pet_test
```

The portable simulation test covers stat boundaries, mood priority, interaction, survival during seven simulated powered-on days and age overflow. The web page uses no third-party CDN. No physical board or firmware compiler was available at packaging time.
