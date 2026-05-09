# 🏠 ESP32 HomeKit 4-Relay Bridge

> Control your home appliances from both a physical wall switch and Apple HomeKit — always in sync.

Built with [HomeSpan](https://github.com/HomeSpan/HomeSpan) on an ESP32, this project turns a ~₹500 microcontroller into a fully native Apple HomeKit smart home controller. No cloud required, no third-party apps, no subscriptions — just your local WiFi network and the built-in iPhone Home app.

---

## ✨ Features

- **Four independently controlled relays** — Light, Fan, Switch, and Night Bulb, each appearing as its own tile in the Home app.
- **Bidirectional sync** — flip the physical wall switch and the Home app updates instantly; tap the app and the relay responds immediately.
- **Native HomeKit** — uses Apple's HomeKit Accessory Protocol (HAP) directly via HomeSpan, so there is no intermediary bridge, hub, or cloud dependency.
- **Bridge architecture** — the ESP32 presents itself as a HAP Bridge, which means all four accessories appear individually and can be assigned to different rooms, scenes, and automations.
- **Hardware debouncing in firmware** — a 50ms debounce filter prevents false triggers from electrically noisy wall switches without any extra hardware.
- **Built-in LED indicator** — GPIO 2 (the onboard LED) mirrors the state of the Night Bulb relay.
- **Data-driven configuration** — all pin assignments and device names live in a single table at the top of the file. Adding or renaming a relay never requires touching the logic.
- **C++ template design** — one generic `SyncedRelay<T>` struct handles all four devices, covering `Service::LightBulb`, `Service::Switch`, and any other HomeKit service type.

---

## 🛒 Hardware Required

| Component | Quantity | Notes |
|-----------|----------|-------|
| ESP32 DevKit (38-pin) | 1 | Any standard ESP32-WROOM module works |
| 4-Channel Relay Module | 1 | Active LOW (most common type) |
| Momentary or toggle wall switches | 4 | SPST, wired to close to GND |
| 5V power supply | 1 | Relay modules typically need 5V; ESP32 runs on 3.3V via onboard regulator |
| Jumper wires | — | |
| Optional: 3D-printed enclosure | 1 | |

> **Relay type check:** Most relay modules sold on Amazon/Robu/Etme are **active LOW** — the coil energises when the control pin is pulled to GND. If your relay works backwards (turns ON when it should be OFF), swap `#define RELAY_ON LOW` to `HIGH` and vice versa.

---

## 📌 Pin Assignments

```
ESP32 GPIO  →  Connected To
──────────────────────────────────────
GPIO 13     →  Relay 1 (Light)       IN pin
GPIO 12     →  Relay 2 (Fan)         IN pin
GPIO 14     →  Relay 3 (Switch)      IN pin
GPIO 27     →  Relay 4 (Night Bulb)  IN pin

GPIO 4      →  Wall Switch 1 (Light)
GPIO 5      →  Wall Switch 2 (Fan)
GPIO 18     →  Wall Switch 3 (Switch)
GPIO 19     →  Wall Switch 4 (Night Bulb)

GPIO 2      →  Built-in LED (mirrors Night Bulb relay)

3.3V / GND  →  Relay module VCC/GND (check your module — some need 5V)
```

All switch pins use `INPUT_PULLUP`. This means the switch should connect the GPIO pin directly to **GND** when pressed — no external pull-up resistor needed.

### Pins to Avoid on ESP32

- **GPIO 0, 2, 15** — affect boot mode if held LOW at power-on (GPIO 2 is safe for output after boot).
- **GPIO 1, 3** — UART TX/RX, used by the Serial Monitor.
- **GPIO 6–11** — connected to the internal flash chip. Never use these.
- **GPIO 34, 35, 36, 39** — input-only pins, cannot drive a relay.

---

## 🔌 Wiring Diagram

```
                    ┌─────────────────────────────┐
                    │          ESP32               │
                    │                              │
  Wall Switch 1 ───►│ GPIO 4          GPIO 13 ────►│── Relay 1 IN (Light)
  Wall Switch 2 ───►│ GPIO 5          GPIO 12 ────►│── Relay 2 IN (Fan)
  Wall Switch 3 ───►│ GPIO 18         GPIO 14 ────►│── Relay 3 IN (Switch)
  Wall Switch 4 ───►│ GPIO 19         GPIO 27 ────►│── Relay 4 IN (Night Bulb)
                    │                              │
               GND ─┤ GND             GPIO 2  ────►│── Built-in LED
                    └─────────────────────────────┘

  Each wall switch: one terminal → GPIO pin, other terminal → GND
  Relay module:     VCC → 5V (or 3.3V per module spec), GND → GND
```

---

## 🛠️ Software Setup

### Prerequisites

- [VS Code](https://code.visualstudio.com/) with the [PlatformIO extension](https://platformio.org/install/ide?install=vscode)
- An Apple device with iOS 16+ for pairing

### 1. Clone the Repository

```bash
git clone https://github.com/YOUR_USERNAME/esp32-homekit-relay-bridge.git
cd esp32-homekit-relay-bridge
```

### 2. Configure WiFi Credentials

Open `src/main.cpp` and update these three lines near the top:

```cpp
#define WIFI_SSID    "YourNetworkName"
#define WIFI_PASS    "YourPassword"
#define PAIRING_CODE "12345678"   // Must be 8 digits; avoid 12345678 and 00000000
```

> **Security tip:** Move these defines into a `src/secrets.h` file and add `secrets.h` to your `.gitignore` so credentials are never committed to GitHub.

### 3. Configure `platformio.ini`

```ini
[env:esp32dev]
platform = espressif32
board = esp32dev
framework = arduino
monitor_speed = 115200
monitor_filters = send_on_enter
lib_deps =
    HomeSpan/HomeSpan
```

### 4. Flash the ESP32

Connect your ESP32 via USB, then in PlatformIO click **Upload** (→ arrow in the bottom toolbar). If you are flashing for the first time or switching from a previous HomeSpan project, do a full flash erase first:

- In the PlatformIO sidebar, expand your environment → **Platform** → **Erase Flash**.
- Then upload normally.

### 5. Monitor the Serial Output

Click the **plug icon (🔌)** in the bottom toolbar to open the Serial Monitor. You should see HomeSpan boot, connect to WiFi, and print:

```
ESP32 Relay is READY!
Received IPv4 Address: 192.168.x.x
WiFi Connected!
```

---

## 📱 Pairing with the Home App

1. Open the **Home** app on your iPhone and tap **+** → **Add Accessory**.
2. Tap **More options** if the device doesn't appear automatically.
3. Select **"Home Relay Bridge"** from the list.
4. Enter your 8-digit pairing code formatted as `XXXX-XXXX` (e.g. `9527-1546`).
5. HomeKit will discover all four accessories. Assign each one to a room.

> **If you don't see all four tiles:** HomeKit cached the old device structure. Remove the accessory from the Home app (long-press → Remove Accessory), send the `H` command via Serial Monitor to erase pairing data on the ESP32, then re-pair from scratch.

---

## 🔧 Customising Pin Assignments

All four device configurations live in one table. You never need to touch the logic below it:

```cpp
const DeviceConfig DEVICES[] = {
  { "Light",       13,  4,  -1 },   // { name, relayPin, switchPin, ledPin }
  { "Fan",         12,  5,  -1 },   // ledPin = -1 means no indicator LED
  { "Switch",      14,  18, -1 },
  { "Night Bulb",  27,  19,  2 },   // GPIO 2 = built-in LED mirrors this relay
};
```

To rename a device, change the string. To reassign a pin, change the number. To add an indicator LED to any relay, replace `-1` with a valid output GPIO.

---

## 🐛 Troubleshooting

**Device not appearing in Home app after pairing:**
The ESP32 already has stale pairing credentials in flash. Open the Serial Monitor, wait for `"ESP32 Relay is READY!"`, type `H` and press Enter. This erases all HomeSpan pairing data and reboots the device. Then remove the accessory from the Home app and re-pair.

**SRP Proof Verification Failed during pairing:**
Old cryptographic keys in the NVS flash partition are conflicting with the new pairing attempt. Use PlatformIO's **Erase Flash** task, re-upload the firmware, and try pairing again.

**Relay works backwards (ON when it should be OFF):**
Your relay module is active HIGH instead of active LOW. Swap the two defines:
```cpp
#define RELAY_ON  HIGH
#define RELAY_OFF LOW
```

**Physical switch not responding:**
Check that the switch is wired between the GPIO pin and GND. The firmware uses `INPUT_PULLUP`, so the switch must pull the pin **to GND** when pressed — not to 3.3V.

**Home app not updating when physical switch is flipped:**
This is a HomeKit network reachability issue, not a code issue. Confirm via Serial Monitor that you see `[Switch] DeviceName → ON/OFF` when flipping the switch — if you do, the ESP32 sent the notification correctly. For reliable updates when your phone is on mobile data, you need a HomeKit Hub (HomePod, HomePod mini, or Apple TV 4K) on the same local network.

**Garbled text at the start of Serial Monitor:**
The first few bytes of boot output come from the ESP32 ROM at 74880 baud, which looks like garbage at 115200. This is normal. HomeSpan output starts clearly once the application code takes over.

---

## 🗺️ Project Structure

```
esp32-homekit-relay-bridge/
├── src/
│   └── main.cpp          # All firmware logic
├── platformio.ini        # Build and monitor configuration
├── .gitignore
└── README.md
```

---

## 🚀 Possible Future Upgrades

- **Fan speed control** — swap `Service::Switch` for `Service::Fan` and add PWM on a MOSFET for rotary speed control.
- **Light dimming** — replace the relay on the light circuit with a TRIAC dimmer and add `Characteristic::Brightness`.
- **Night Bulb colour temperature** — add `Characteristic::ColorTemperature` and drive a dual-channel LED strip (warm + cool white).
- **OTA firmware updates** — add `homeSpan.enableOTA()` so you can push firmware updates over WiFi without physical USB access.
- **Secrets file** — move WiFi credentials to `secrets.h` and add it to `.gitignore` for safer version control.
- **Status LED** — configure `homeSpan.setStatusPin(LED_BUILTIN)` so the built-in LED blinks to indicate WiFi connecting, pairing mode, and normal operation.

---

## 📚 References

- [HomeSpan GitHub Repository](https://github.com/HomeSpan/HomeSpan) — the library powering all HomeKit communication.
- [HomeSpan API Documentation](https://github.com/HomeSpan/HomeSpan/blob/master/docs/API.md) — full reference for services, characteristics, and configuration.
- [Apple HomeKit Accessory Protocol Specification](https://developer.apple.com/homekit/) — the underlying standard HomeSpan implements.
- [ESP32 GPIO Reference](https://randomnerdtutorials.com/esp32-pinout-reference-gpios/) — safe and unsafe pin guide for the ESP32 DevKit.

---

## 📄 License

MIT License — free to use, modify, and distribute. Attribution appreciated but not required.

---

*Built as part of the [enginyears](https://www.youtube.com/@enginyears) electronics project series.*
