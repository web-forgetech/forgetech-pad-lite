// ForgeTech Pad Lite - ESP32-C3 BLE Xbox controller: A/B/X/Y + left stick + auto-fire (turbo) on A
// + LiFePO4 battery level (GPIO4, 68k/68k divider) reported to the computer
// Emulates an Xbox Series X Wireless Controller (XInput, VID 0x045E / PID 0x0B13), so it works on
// macOS (Game Controller framework), Windows, and Windows in Parallels (shared as "Virtual Xbox Controller").
// Each input = physical button OR serial command (see README.md)
#include <Arduino.h>
#include <BleGamepad.h>
#include "pins.h"

#define DEVICE_NAME "ForgeTech Pad Lite"
#define FW_VERSION  "2.2"   // 2.2 = turbo cycle 8.5, 10, 10.5 ... 14, 15 Hz, off; 2.1 = X (not B) stops auto-fire, B is a normal button again; 2.0 = turbo cycle ends with OFF, B stops auto-fire for good (turbo button ignored while B is held); 1.9 = turbo button cycles fire rate 10/10.5/9.5/9/8/7/6 per s, B stops auto-fire; 1.8 = 0 % moved to 3.25 V (old 40 %); 1.7 = LED colour shows battery level; 1.6.1 = battery calibrated (BATT_CAL 0.988); 1.6 = Right on GPIO9; 1.5 = battery sense on GPIO4; 1.4 = X/Y; 1.3 = ForgeTech branding; 1.2 = self-firing auto-fire
BleGamepad gamepad(DEVICE_NAME, "ForgeTech", 100);

const uint8_t  DEBOUNCE_MS     = 20;
const uint16_t TAP_MS          = 150;
const uint32_t TURBO_PERIOD_US = 100000;   // auto-fire on A, base rate: 10 shots per second (50 ms on / 50 ms off)
// Each turbo press steps through these rates (% change from the base rate), then starts again at the first
const int8_t   TURBO_RATE_PCT[] = {-15, 0, 5, 10, 15, 20, 25, 30, 35, 40, 50};
//                                 8.5, 10, 10.5, 11, 11.5, 12, 12.5, 13, 13.5, 14, 15 shots per second
const uint8_t  NUM_TURBO_RATES  = sizeof(TURBO_RATE_PCT) / sizeof(TURBO_RATE_PCT[0]);

// Active-low button (pin to GND, internal pull-up) with debounce
struct Debounced {
  uint8_t pin; bool raw; bool stable; uint32_t changedAt;
  bool update() {
    bool r = !digitalRead(pin);
    if (r != raw) { raw = r; changedAt = millis(); }
    else if (millis() - changedAt >= DEBOUNCE_MS) stable = raw;
    return stable;
  }
};

// 4 face buttons + 4 direction buttons. held/tapUntil are set from Serial.
struct Input { Debounced btn; const char* name; bool held; uint32_t tapUntil; bool state; };
Input inputs[] = {
  {{PIN_BTN_A}, "a"}, {{PIN_BTN_B}, "b"}, {{PIN_BTN_X}, "x"}, {{PIN_BTN_Y}, "y"},
  {{PIN_UP}, "up"}, {{PIN_DOWN}, "down"}, {{PIN_LEFT}, "left"}, {{PIN_RIGHT}, "right"},
};
const uint8_t NUM_IN = sizeof(inputs) / sizeof(inputs[0]);
const uint8_t NUM_BTN = 4;   // first 4 inputs are buttons: BUTTON_1..4 = Xbox A, B, X, Y
enum { A = 0, B, X, Y, UP, DOWN, LEFT, RIGHT };

Debounced turboBtn = {PIN_TURBO};
bool turbo = false;
uint8_t  turboRate = 0;                    // index into TURBO_RATE_PCT
uint32_t turboPeriodUs = TURBO_PERIOD_US;  // current auto-fire period
uint32_t turboStartUs = 0;                 // fire phase is counted from here, so A fires right after each change

// Physical pin OR serial; unwired pins float HIGH (pull-up) and read as released
bool isPressed(const Input& in) {
  return in.btn.stable || in.held || (int32_t)(in.tapUntil - millis()) > 0;
}

// Input by name (a, up...) or button number (1-4); -1 if unknown
int findInput(const char* s) {
  if (!s) return -1;
  for (uint8_t i = 0; i < NUM_IN; i++) if (!strcasecmp(s, inputs[i].name)) return i;
  int n = atoi(s);
  return (n >= 1 && n <= NUM_BTN) ? n - 1 : -1;
}

void printTurbo() {
  if (!turbo) { Serial.println("auto-fire OFF"); return; }
  Serial.printf("auto-fire ON  %+d %%  (%.2f shots/s)%s\n", TURBO_RATE_PCT[turboRate], 1e6f / turboPeriodUs,
                gamepad.isConnected() ? "" : " (starts firing once a computer is connected)");
}

// why = what changed it, printed so the Serial Monitor shows e.g. "[X pressed] auto-fire OFF"
void setTurbo(bool on, uint8_t rate, const char* why) {
  turbo = on;
  turboRate = rate;
  turboPeriodUs = TURBO_PERIOD_US * 100 / (100 + TURBO_RATE_PCT[rate]);   // +5 % rate -> period / 1.05
  turboStartUs = micros();
  Serial.printf("[%s] ", why);
  printTurbo();
}

// Turbo button: OFF -> base rate -> next rate in TURBO_RATE_PCT ... -> after the last one, OFF again
void turboPressed(const char* why) {
  if (!turbo) setTurbo(true, 0, why);
  else if (turboRate + 1 < NUM_TURBO_RATES) setTurbo(true, turboRate + 1, why);
  else setTurbo(false, 0, why);
}

uint32_t reportsSent = 0;   // shown by 'status' - should climb ~20/s while auto-fire is running

// ---------------------------------------------------------------- battery (LiFePO4)
const float    BATT_DIVIDER   = 2.0f;    // 68k + 68k: cell voltage = 2 x GPIO4 voltage
const float    BATT_CAL       = 0.988f;  // calibrated: meter 3.300 V / firmware 3.339 V. Re-tune: meter / 'battery' reading
const uint16_t BATT_PERIOD_MS = 5000;    // read every 5 s
const uint16_t BATT_NONE_MV   = 1000;    // below this nothing is connected (USB power only)
const uint8_t  BATT_LOW_PCT   = 20;      // LED red + flashing at or below this (20 % = about 3.26 V)

// LiFePO4 voltage -> usable charge for THIS pad. 0 % is set at 3.25 V (the old 40 % point), because below
// that the board was seen restarting (most likely the voltage dips too low during Bluetooth current peaks).
// The curve is flat in the middle, so readings there are estimates; near full and near empty they are reliable.
const uint16_t LFP_MV[]  = {3400, 3350, 3320, 3300, 3270, 3260, 3250};
const uint8_t  LFP_PCT[] = { 100,   83,   67,   50,   33,   17,    0};

uint16_t battMv = 0;        // last cell voltage (mV), 0 = not read yet
uint8_t  battPct = 100;
bool     battPresent = false;

uint8_t lfpPercent(uint16_t mv) {
  if (mv >= LFP_MV[0]) return 100;
  const uint8_t n = sizeof(LFP_MV) / sizeof(LFP_MV[0]);
  for (uint8_t i = 1; i < n; i++)
    if (mv >= LFP_MV[i])   // interpolate between table points i-1 and i
      return LFP_PCT[i] + (uint32_t)(mv - LFP_MV[i]) * (LFP_PCT[i - 1] - LFP_PCT[i]) / (LFP_MV[i - 1] - LFP_MV[i]);
  return 0;
}

void readBattery() {
  uint32_t sum = 0;
  for (uint8_t i = 0; i < 16; i++) sum += analogReadMilliVolts(PIN_BATT);   // average 16 samples
  battMv = (uint16_t)(sum / 16 * BATT_DIVIDER * BATT_CAL);
  battPresent = battMv >= BATT_NONE_MV;
  uint8_t pct = battPresent ? lfpPercent(battMv) : 100;   // no battery: report full, no warning
  if (pct != battPct) {
    battPct = pct;
    gamepad.setBatteryLevel(battPct);   // shown as the controller's battery level on Mac/Windows
  }
}

void printBattery() {
  if (battPresent) Serial.printf("battery: %u mV  ~%u %%%s\n", battMv, battPct, battPct <= BATT_LOW_PCT ? "  LOW" : "");
  else Serial.printf("battery: not detected on GPIO4 (%u mV) - reporting 100 %%\n", battMv);
}

bool battLow() { return battPresent && battPct <= BATT_LOW_PCT; }

// RGB status LED - colour shows the battery level:
//   green = above 50 %, yellow = 21-50 %, red flashing (1 s) = 20 % or less (charge soon)
//   first 2 s after power-on: battery colour (quick battery check)
//   waiting to pair: blue blink;  auto-fire ON: fast blink in the battery colour
void ledBatteryColour(uint8_t& r, uint8_t& g, uint8_t& b) {
  if (!battPresent || battPct > 50)   { r = 0;  g = 20; b = 0; }   // green (also when no battery fitted)
  else if (battPct > BATT_LOW_PCT)    { r = 20; g = 14; b = 0; }   // yellow
  else                                { r = 20; g = 0;  b = 0; }   // red
}

void statusLed(bool connected) {
  static uint32_t t = 0;
  uint32_t now = millis();
  if (now - t < 50) return;
  t = now;
  uint8_t r, g, b;
  ledBatteryColour(r, g, b);
  if (now < 2000) { rgbLedWrite(PIN_RGB, r, g, b); return; }               // start-up battery check
  if (!connected) { rgbLedWrite(PIN_RGB, 0, 0, (now / 500) % 2 ? 20 : 0); return; }
  bool off = (battLow() && (now / 500) % 2)      // low battery: red flashes once a second
          || (turbo && (now / 125) % 2);          // auto-fire: fast blink (4 per second)
  off ? rgbLedWrite(PIN_RGB, 0, 0, 0) : rgbLedWrite(PIN_RGB, r, g, b);
}

// Direction buttons -> Xbox LEFT analog stick (full tilt; opposite directions cancel out).
// Range -32767..32767, centre 0, up = negative Y (HID convention).
// Diagonals use 0.707 x full so the stick stays on a circle like a real thumbstick.
const int16_t STICK_FULL = 32767;
const int16_t STICK_DIAG = 23170;   // 32767 * 0.7071

void stickXY(int16_t& x, int16_t& y) {
  int8_t dx = (inputs[RIGHT].state ? 1 : 0) - (inputs[LEFT].state ? 1 : 0);
  int8_t dy = (inputs[DOWN].state ? 1 : 0) - (inputs[UP].state ? 1 : 0);
  int16_t mag = (dx && dy) ? STICK_DIAG : STICK_FULL;
  x = dx * mag;
  y = dy * mag;
}

void sendState() {
  inputs[A].state ? gamepad.press(BUTTON_1) : gamepad.release(BUTTON_1);   // Xbox A
  inputs[B].state ? gamepad.press(BUTTON_2) : gamepad.release(BUTTON_2);   // Xbox B
  inputs[X].state ? gamepad.press(BUTTON_3) : gamepad.release(BUTTON_3);   // Xbox X
  inputs[Y].state ? gamepad.press(BUTTON_4) : gamepad.release(BUTTON_4);   // Xbox Y
  int16_t x, y;
  stickXY(x, y);
  gamepad.setLeftThumb(x, y);
  gamepad.setHat1(HAT_CENTERED);     // Xbox D-pad not used
  gamepad.sendReport();
  reportsSent++;
}

void printHelp() {
  Serial.println(F(
    "\nSerial commands (separate several with ';'):\n"
    "  <name> [ms]          tap, e.g. 'a' or 'up 500' (default 150 ms)\n"
    "  press <name>         hold\n"
    "  release <name>       let go\n"
    "  turbo [on|off]       auto-fire: A fires by itself; hold A = steady hold\n"
    "                       (no argument = turbo button: 8.5, 10, 10.5 ... 14, 15 /s, off; X stops it)\n"
    "  reset                release everything\n"
    "  status               show what is pressed\n"
    "  battery              show battery voltage and charge\n"
    "  names: a b x y (or 1-4), up down left right\n"
    "  example: turbo on   (then: press a / release a)"));
}

void printStatus() {
  Serial.printf("fw=%s  connected=%s  reports-sent=%lu  ", FW_VERSION,
                gamepad.isConnected() ? "yes" : "no", (unsigned long)reportsSent);
  printTurbo();
  Serial.print("pressed:");
  for (uint8_t i = 0; i < NUM_IN; i++) if (isPressed(inputs[i])) Serial.printf(" %s", inputs[i].name);
  Serial.println();
  printBattery();
}

void handleCommand(char* line) {
  char* save;
  char* cmd = strtok_r(line, " \t", &save);
  if (!cmd) return;
  char* a1 = strtok_r(nullptr, " \t", &save);
  int i;
  bool isPress = !strcasecmp(cmd, "press"), isRelease = !strcasecmp(cmd, "release");

  if (!strcasecmp(cmd, "help") || !strcmp(cmd, "?")) printHelp();
  else if (!strcasecmp(cmd, "status")) printStatus();
  else if (!strcasecmp(cmd, "battery")) { readBattery(); printBattery(); }
  else if (!strcasecmp(cmd, "turbo")) {
    if (!a1) turboPressed("serial");
    else if (!strcasecmp(a1, "on")) setTurbo(true, 0, "serial");
    else if (!strcasecmp(a1, "off")) setTurbo(false, 0, "serial");
    else Serial.println("? use: turbo, turbo on, turbo off");
  }
  else if (!strcasecmp(cmd, "reset")) {
    for (Input& in : inputs) { in.held = false; in.tapUntil = 0; }
    Serial.println("ok");
  }
  else if (isPress || isRelease) {
    if ((i = findInput(a1)) < 0) { Serial.printf("? unknown name: '%s'\n", a1 ? a1 : ""); return; }
    inputs[i].held = isPress;
    if (isRelease) inputs[i].tapUntil = 0;
    Serial.println("ok");
  }
  else if ((i = findInput(cmd)) >= 0) { inputs[i].tapUntil = millis() + (a1 ? atoi(a1) : TAP_MS); Serial.println("ok"); }
  else Serial.printf("? unknown: '%s' (type 'help')\n", cmd);
}

// Collect characters into a line; accepts \n, \r or \r\n endings
void pollSerial() {
  static char buf[96];
  static uint8_t len = 0;
  while (Serial.available()) {
    char c = Serial.read();
    if (c == '\n' || c == '\r') {
      if (!len) continue;
      buf[len] = '\0';
      len = 0;
      char* save;
      for (char* part = strtok_r(buf, ";", &save); part; part = strtok_r(nullptr, ";", &save)) handleCommand(part);
    } else if (len < sizeof(buf) - 1) {
      buf[len++] = c;
    }
  }
}

void setup() {
  Serial.begin(115200);
  for (uint8_t i = 0; i < NUM_IN; i++) pinMode(inputs[i].btn.pin, INPUT_PULLUP);
  pinMode(PIN_TURBO, INPUT_PULLUP);
  analogSetPinAttenuation(PIN_BATT, ADC_11db);   // GPIO4 range up to ~2.5 V (cell 3.65 V -> 1.83 V)

  BleGamepadConfiguration cfg;
  cfg.setGamepadMode(GamepadMode::XInputSeriesX);   // sets Xbox VID/PID, buttons, D-pad, sticks
  cfg.setAutoReport(false);
  // Report a real Xbox Series controller firmware version (library default "0.8.0" makes
  // macOS show "firmware out of date"). The ESP32 itself is NOT updated by this.
  cfg.setFirmwareRevision("5.23.5.0");
  gamepad.begin(&cfg);
  readBattery();
  Serial.println("ForgeTech Pad Lite firmware " FW_VERSION " - BLE Xbox controller, pair as '" DEVICE_NAME "'");
  printBattery();
  printHelp();
}

void loop() {
  pollSerial();  // works even before a host connects

  // Read all buttons (debounced); each turbo press switches auto-fire on / to the next rate / off.
  // While X is held the turbo button is ignored, so X stopping auto-fire can't be undone by a turbo
  // press at the same moment.
  for (Input& in : inputs) in.btn.update();
  bool turboWasDown = turboBtn.stable;
  if (turboBtn.update() && !turboWasDown) {
    if (isPressed(inputs[X])) Serial.println("[turbo button] ignored while X is held");
    else turboPressed("turbo button");
  }

  static uint32_t lastBatt = 0;
  if (millis() - lastBatt >= BATT_PERIOD_MS) { lastBatt = millis(); readBattery(); }

  static bool wasConnected = false;
  bool connected = gamepad.isConnected();
  statusLed(connected);
  if (!connected) { wasConnected = false; delay(5); return; }

  bool changed = !wasConnected;   // send a full report right after (re)connecting
  wasConnected = true;

  // Auto-fire ON: A fires by itself (pressed in the first half of each period), no need to hold it.
  // If the user presses and holds A, auto-fire pauses and A is held steadily until released;
  // after release, auto-fire continues until it is turned off (X, or the turbo cycle's OFF step).
  // Pressing X turns auto-fire OFF: A is released in its own report first, then X is sent as pressed.
  // It stays off until the turbo button is pressed again (which starts again at 8.5 shots/s).
  if (turbo && isPressed(inputs[X])) {
    setTurbo(false, 0, "X pressed");
    bool a = isPressed(inputs[A]);
    if (a != inputs[A].state) { inputs[A].state = a; sendState(); }
  }
  bool firePhase = ((micros() - turboStartUs) % turboPeriodUs) < turboPeriodUs / 2;

  for (uint8_t i = 0; i < NUM_IN; i++) {
    bool p = isPressed(inputs[i]);
    if (turbo && i == A && !p) p = firePhase;
    if (p != inputs[i].state) { inputs[i].state = p; changed = true; }
  }

  if (changed) sendState();   // only when something changed (saves battery / BLE traffic)
  delay(5);
}
