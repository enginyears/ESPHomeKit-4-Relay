#include "Arduino.h"
#include "HomeSpan.h"

// ── WiFi & Pairing ────────────────────────────────────────────────────────────
// TIP: Move these to a secrets.h file and #include it here so you never
// accidentally push your password to GitHub.
#define WIFI_SSID     "XXXXXXXXX"
#define WIFI_PASS     "XXXXXXXXX"
#define PAIRING_CODE  "95271546"

// ── Relay Active Level ────────────────────────────────────────────────────────
// Most relay modules are active LOW (the coil energizes on LOW).
// If your relay works backwards, swap these two lines.
#define RELAY_ON  LOW
#define RELAY_OFF HIGH

// ── Debounce ──────────────────────────────────────────────────────────────────
// Physical switches are electrically noisy — they "bounce" for a few
// milliseconds when pressed. 50ms is long enough to ignore bounce but
// short enough that a fast press still feels instant.
#define DEBOUNCE_MS 50

// ── Device Configuration Table ────────────────────────────────────────────────
// This is the ONLY place you need to change pins or names.
// Everything else reads from this table automatically.
struct DeviceConfig {
  const char* name;       // Label shown in the Home app
  int         relayPin;   // GPIO driving the relay coil
  int         switchPin;  // GPIO reading the physical wall switch
};

// Assign your actual GPIO pins here.
// Avoid: 0, 1, 3 (boot/serial), 6-11 (internal flash), 34-39 (input-only).
// Safe OUTPUT pins on most ESP32 DevKit boards: 4,5,12,13,14,16,17,18,19,21,22,23,25,26,27
const DeviceConfig DEVICES[] = {
  { "Light",       13,  4  },
  { "Fan",         12,  5  },
  { "Switch",      14,  18 },
  { "Night Bulb",  27,  19 },
};
const int NUM_DEVICES = sizeof(DEVICES) / sizeof(DEVICES[0]);

// ── Generic Synced Relay ───────────────────────────────────────────────────────
// The <ServiceType> template parameter lets us instantiate this once but
// register it as LightBulb, Fan, Switch, etc. — the HomeKit tile type
// changes while the relay/switch logic remains identical.
// This is far better than copy-pasting the struct 4 times.
template <class ServiceType>
struct SyncedRelay : ServiceType {

  SpanCharacteristic* power;      // The On/Off value HomeKit reads and writes
  const char*         label;      // Device name (for Serial logging)
  int                 relayPin;
  int                 switchPin;

  // Debounce state — tracks both the raw reading and the confirmed stable state
  int                 lastReading;        // Last raw digitalRead value
  int                 confirmedState;     // Last debounce-confirmed state
  unsigned long       lastChangeTime;     // When did the raw reading last change?

  SyncedRelay(const DeviceConfig& cfg) : ServiceType() {
    power     = new Characteristic::On(false);
    label     = cfg.name;
    relayPin  = cfg.relayPin;
    switchPin = cfg.switchPin;

    pinMode(relayPin,  OUTPUT);
    pinMode(switchPin, INPUT_PULLUP); // Switch shorts pin to GND when pressed

    // Seed debounce state from the actual pin so we don't fire on boot
    lastReading    = digitalRead(switchPin);
    confirmedState = lastReading;
    lastChangeTime = 0;

    setRelay(false); // Ensure relay starts in the OFF state
  }

  // ── HomeKit → Hardware ────────────────────────────────────────────────────
  // HomeSpan calls this when the app sends a new On/Off command.
  boolean update() override {
    bool state = power->getNewVal<bool>();
    setRelay(state);
    Serial.printf("[HomeKit] %-12s → %s\n", label, state ? "ON" : "OFF");
    return true; // Tells HomeSpan the hardware command was accepted
  }

  // ── Hardware → HomeKit ────────────────────────────────────────────────────
  // HomeSpan calls this on every poll() cycle, so we can watch the switch
  // and push state changes back up to HomeKit without any extra code in loop().
  void loop() override {
    int reading = digitalRead(switchPin);

    // Step 1: detect any change in the raw reading and start the debounce timer
    if (reading != lastReading) {
      lastReading    = reading;
      lastChangeTime = millis();
    }

    // Step 2: only act if the reading has been stable for DEBOUNCE_MS
    // AND it differs from the last confirmed state (prevents repeated triggers)
    if ((millis() - lastChangeTime) >= DEBOUNCE_MS && reading != confirmedState) {
      confirmedState = reading;

      // Toggle whatever the current state is — whether HomeKit or the switch
      // set it last doesn't matter. We just flip it.
      bool newState = !power->getVal<bool>();
      power->setVal(newState);  // Updates HomeKit characteristic + notifies app
      setRelay(newState);

      Serial.printf("[Switch]  %-12s → %s\n", label, newState ? "ON" : "OFF");
    }
  }

  // ── Output Driver ─────────────────────────────────────────────────────────
  void setRelay(bool state) {
    digitalWrite(relayPin, state ? RELAY_ON : RELAY_OFF);
  }
};

// ── Setup ──────────────────────────────────────────────────────────────────────
void setup() {
  Serial.begin(115200);

  homeSpan.setWifiCredentials(WIFI_SSID, WIFI_PASS);
  homeSpan.setPairingCode(PAIRING_CODE);

  // Category::Bridges tells HomeKit this device hosts multiple accessories.
  // Each one shows up as its own independent tile in the Home app.
  homeSpan.begin(Category::Bridges, "Home Relay Bridge");

  // ── Bridge Accessory (required by HAP spec when using multiple accessories)
  new SpanAccessory();
    new Service::AccessoryInformation();
      new Characteristic::Name("Home Relay Bridge");
      new Characteristic::Manufacturer("DIY");
      new Characteristic::SerialNumber("BRIDGE-001");
      new Characteristic::Model("ESP32");
      new Characteristic::FirmwareRevision("2.0");
      new Characteristic::Identify();

  // ── Light ─────────────────────────────────────────────────────────────────
  // LightBulb shows a lamp icon in the Home app.
  new SpanAccessory();
    new Service::AccessoryInformation();
      new Characteristic::Name(DEVICES[0].name);
      new Characteristic::Identify();
    new SyncedRelay<Service::LightBulb>(DEVICES[0]);

  // ── Fan ───────────────────────────────────────────────────────────────────
  // Using Switch here since the HAP Fan service expects speed control too.
  // You can change to Service::Fan later if you add PWM speed support.
  new SpanAccessory();
    new Service::AccessoryInformation();
      new Characteristic::Name(DEVICES[1].name);
      new Characteristic::Identify();
    new SyncedRelay<Service::Switch>(DEVICES[1]);

  // ── Switch ────────────────────────────────────────────────────────────────
  new SpanAccessory();
    new Service::AccessoryInformation();
      new Characteristic::Name(DEVICES[2].name);
      new Characteristic::Identify();
    new SyncedRelay<Service::Switch>(DEVICES[2]);

  // ── Night Bulb ────────────────────────────────────────────────────────────
  // Also a LightBulb tile — you could later add Characteristic::Brightness
  // and Characteristic::ColorTemperature here for full smart bulb control.
  new SpanAccessory();
    new Service::AccessoryInformation();
      new Characteristic::Name(DEVICES[3].name);
      new Characteristic::Identify();
    new SyncedRelay<Service::LightBulb>(DEVICES[3]);
}

// ── Loop ──────────────────────────────────────────────────────────────────────
void loop() {
  homeSpan.poll(); // Drives HomeKit comms + calls update()/loop() on all services
}
