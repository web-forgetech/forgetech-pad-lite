# ForgeTech Pad Lite

**A wireless Bluetooth Xbox-style controller built on an ESP32-C3. By ForgeTech, Lahore.**

ForgeTech Pad Lite is a small game controller with **4 direction buttons, A, B, X, Y and a Turbo (auto-fire) button**.
The ESP32-C3 pretends to be an **Xbox Series X Wireless Controller** over Bluetooth Low Energy, so computers treat it
like a real Xbox pad: no driver, no app. The main goal: **one controller that works on a Mac and in Windows running in
Parallels at the same time.**

![How the controller reaches macOS and Windows](docs/system.png)

---

## Contents
1. [Features](#features)
2. [Parts needed](#parts-needed)
3. [Controller layout](#controller-layout)
4. [Wiring](#wiring)
5. [How it works](#how-it-works)
6. [Auto-fire (Turbo)](#auto-fire-turbo)
7. [Battery (LiFePO4)](#battery-lifepo4)
8. [Status LED](#status-led)
9. [Build and flash](#build-and-flash)
10. [Pairing (Mac + Parallels)](#pairing-mac--parallels)
11. [Testing without buttons (Serial Monitor)](#testing-without-buttons-serial-monitor)
12. [Customising](#customising)
13. [Troubleshooting](#troubleshooting)
14. [Project files](#project-files)

---

## Features
- **Xbox controller emulation** (XInput, Series X profile): recognised natively by macOS, Windows and Linux.
- **Works inside Parallels**: pair once with the Mac, Windows gets it automatically as a *Virtual Xbox Controller*.
- **Direction buttons act as the left analog stick** (full tilt, proper diagonals).
- **Turbo / auto-fire on A**: A fires by itself at 13.5 or 8.5 presses a second (chosen with the Turbo button); hold A to override with a steady press.
- **Battery powered (LiFePO4)** with **battery level shown on the Mac / Windows**, measured on GPIO4.
- **RGB status LED** whose **colour shows the battery level** (green / yellow / red), plus pairing and auto-fire state.
- **Debounced inputs** (20 ms) so one press is always one press.
- **Battery-friendly**: a Bluetooth report is sent only when something changes.
- **Serial test mode**: press any button from the Serial Monitor without wiring anything.

## Parts needed
| Qty | Part | Notes |
|---|---|---|
| 1 | ESP32-C3-MINI-1 dev board | the version with CH340K USB-serial, RGB LED on GPIO8 |
| 9 | Push buttons (tactile switch, e.g. 6×6 mm) | Up, Down, Left, Right, A, B, X, Y, Turbo |
| 1 | LiFePO4 cell (1S, 3.2 V nominal) | powers the board through the **3V3 pin** |
| 2 | 68 kΩ resistors | battery-sense voltage divider |
| 1 | 100 nF capacitor (optional) | GPIO4 to GND, steadies the battery reading |
| – | Hook-up wire | one wire per button + a shared GND wire |
| 1 | USB cable | for flashing (and power when no battery is fitted) |

The buttons need no resistors: the ESP32's internal pull-up resistors are used.

## Controller layout
![Controller layout](docs/layout.png)

| Button | What the computer sees |
|---|---|
| Up / Down / Left / Right | **Left analog stick** pushed fully in that direction. Two buttons together = diagonal. Opposite buttons cancel out. |
| A | Xbox **A** (with auto-fire, see below) |
| B | Xbox **B** |
| X | Xbox **X** |
| Y | Xbox **Y** |
| Turbo | Not sent to the computer: switches auto-fire on A on, further presses change its rate |

## Wiring
![Button pinout](docs/wiring.png)

Every button has **two legs**: one leg goes to its **GPIO pin**, the other leg goes to **GND**. All GND wires can be joined together.

| Button | GPIO | Board pin |
|---|---|---|
| Up | GPIO0 | left header, pin 9 |
| Down | GPIO1 | left header, pin 10 |
| Left | GPIO3 | left header, pin 5 |
| Right | GPIO9 | right header, pin 5 (boot strapping pin, see note below) |
| A | GPIO5 | right header, pin 10 |
| B | GPIO6 | right header, pin 9 |
| X | GPIO10 | left header, pin 11 |
| Y | GPIO18 | right header, pin 13 (native USB D- pin, see note below) |
| Turbo | GPIO7 | right header, pin 8 |
| GND (all buttons) | GND | left pin 15 / right pin 15 (any GND works) |
| Battery sense | GPIO4 | right header, pin 11 (middle of the 68 kΩ / 68 kΩ divider) |
| Battery + | 3V3 | left header, pin 2 |
| Status LED | GPIO8 | onboard RGB LED, nothing to wire |

**How a button is read:** the pin is held HIGH by the internal pull-up. Pressing the button connects it to GND, so the
pin reads LOW = pressed.

**Pins kept free on purpose:**
- **GPIO2, GPIO8, GPIO9** are *strapping pins*: they decide how the chip boots. GPIO2 and GPIO8 stay unused.
- **GPIO9 is used for Right.** It is also the board's onboard **BOOT** button, so pressing BOOT acts as Right. **Don't hold Right (or BOOT) while pressing RESET or powering on**: the board then starts in flash (download) mode instead of running. Nothing is damaged; let go and press RESET. Pressing Right while the pad is running is completely safe.
- **GPIO20, GPIO21** are used by the CH340K chip for USB upload and the Serial Monitor.
- **GPIO18** (Y) is the native USB D- pin. Using it as a button turns off the board's second USB port ("ESP32-C3 USB"). Upload and the Serial Monitor go through the **COM** (CH340K) port, which is not affected.
- **GPIO4** is used for battery sensing because it is one of the ADC1 pins (GPIO0–GPIO4), the pins that measure voltage reliably.
- **GPIO19** is still free for one more button (see [Customising](#customising)).

## How it works
![Firmware main loop](docs/firmware-flow.png)

1. **Start-up:** all button pins get their pull-ups switched on and the battery is read once. Bluetooth starts and advertises as **"ForgeTech Pad Lite"**
   using the Xbox Series X profile (Microsoft's VID `0x045E` / PID `0x0B13`). That ID is why macOS and Windows load their
   built-in Xbox support.
2. **Read buttons:** every 5 ms each pin is read. A change only counts once the pin has been stable for 20 ms (debounce).
   Every 5 seconds the battery is measured as well (see [Battery](#battery-lifepo4)).
3. **Turbo button:** the first press turns auto-fire on; further presses cycle its rate and finally turn it off (see [Auto-fire](#auto-fire-turbo)).
4. **Connected?** Until a computer connects, the LED blinks blue and nothing is sent.
5. **Work out the controller state:**
   - A, B, X, Y become Xbox buttons 1–4 (the library maps them to Xbox A, B, X, Y). When auto-fire is ON, A follows the auto-fire rule below.
   - The direction buttons become the left stick: full value (±32767) on one axis, or 70.7 % on both axes for a diagonal, so the stick stays on a circle like a real thumbstick.
6. **Send:** if anything changed since last time, one Bluetooth report is sent. If nothing changed, nothing is sent (saves battery and radio time).

**About "firmware out of date" on the Mac:** the controller reports firmware version `5.23.5.0` (a real Xbox controller
version) so macOS does not ask for an update. **Never try to update it** from the Xbox Accessories app: it is an ESP32,
not a real Xbox controller. Its firmware is changed only by flashing from PlatformIO.

## Auto-fire (Turbo)
![Auto-fire behaviour](docs/autofire.png)

| Situation | What A does |
|---|---|
| Turbo OFF (LED steady) | Normal button: pressed while you hold it |
| Turbo ON (LED blinking fast), A not touched | **Fires by itself**, starting at 13.5 presses per second (half of each period pressed, half released) |
| Turbo ON, you press and **hold A** | Auto-fire pauses, A is **held steadily** for as long as you hold it |
| You release A (Turbo still ON) | Auto-fire **continues** |
| Press Turbo again (Turbo ON) | Next fire rate: 13.5 → 8.5 shots/s → **OFF** (next press starts again at 13.5) |
| Press **X** (Turbo ON) | Auto-fire turns **OFF** (A is released first, then X is sent), LED steady again. It stays off until Turbo is pressed again (starts at 13.5). Turbo presses while X is held are ignored |

- Auto-fire works only on **A**. B, X, Y and the stick are never auto-fired.
- Auto-fire is always **OFF after a restart**.
- Auto-fire only runs while a computer is connected.

## Battery (LiFePO4)
![Power and battery sense](docs/battery.png)

The pad runs from **one LiFePO4 cell connected straight to the 3V3 pin** (no regulator). Espressif specifies the
ESP32-C3 for a **3.0–3.6 V** supply. A LiFePO4 cell spends almost all of its capacity at 3.2–3.3 V, inside that range,
which is why it can power the board directly. Its full range is wider (2.5 V empty to 3.65 V just charged), so the
very start (on the charger) and the very end (below 3.0 V) are outside the ESP32-C3's range.

**How the level is measured:**
1. Two **68 kΩ** resistors halve the cell voltage (cell + → 68 kΩ → GPIO4 → 68 kΩ → GND), so GPIO4 sees 1.25–1.83 V, inside the ADC's range.
2. Every 5 seconds the firmware takes **16 readings** with Espressif's calibrated `analogReadMilliVolts()`, averages them and doubles the result.
3. The voltage is turned into a percentage with a **LiFePO4 table** (below), and sent to the computer as the controller's **battery level**.
4. The status LED's **colour shows the level** (see [Status LED](#status-led)). At **20 % or less** (about 3.258 V) it turns **red and flashes** every second: charge now.

| Cell voltage | Charge (approx.) |
|---|---|
| 3.32 V or more | **100 %** (fully charged, pad running) |
| 3.30 V | 75 % |
| 3.27 V | 49 % (LED turns yellow at 50 % and below) |
| 3.26 V | 25 % (LED red and flashing from 20 %) |
| 3.25 V or less | **0 %**: recharge |

**Why 100 % is 3.32 V:** a LiFePO4 cell reads well above 3.4 V straight off the charger, but once the pad is running
with Bluetooth on, a fully charged cell settles at about **3.32 V**. Counting 100 % from 3.40 V made a full cell show
under 50 % (yellow LED), so the scale now runs from 3.25 V (0 %) to 3.32 V (100 %): a window of only **70 mV**.

**Why 0 % is 3.25 V and not 2.5 V:** in testing this pad started **restarting at about 3.25 V** (what a standard LiFePO4
table calls ~40 %). The most likely cause is that the cell's voltage dips during the short current peaks of Bluetooth
transmissions and briefly falls below what the ESP32-C3 needs. So the firmware treats 3.25 V as empty: the
percentage on the computer and the LED now show the charge the pad can actually use.

**Tip to get more run time:** a **470–1000 µF capacitor** across 3V3 and GND, close to the board, can carry the
Bluetooth current peaks so the voltage dips less. If the restarts stop, you can lower the 0 % point in `LFP_MV[]`.

**Limits to know:**
- LiFePO4 has a very **flat voltage curve**: between about 80 % and 20 % the voltage barely changes, so the percentage there is only an estimate. Near full and near empty it is reliable.
- The table was **set for this pad** (0 % = 3.25 V, where it started restarting). A different cell or wiring can need a different 0 % point.
- If nothing is connected to GPIO4 (below 1.0 V, e.g. running on USB only), the pad reports **100 %** and gives no warning.
- **Do not** power the pad from the board's **5V pin** with this cell, and **do not run the pad while the cell is on its charger**: a cell on charge can sit above 3.6 V, the ESP32-C3's maximum supply voltage.
- The divider always draws about **25 µA**, negligible next to Bluetooth.

**Calibrating:** measure the cell with a multimeter, type `battery` in the Serial Monitor, and set
`BATT_CAL` in `src/main.cpp` to *multimeter ÷ reading* (e.g. 3.31 ÷ 3.28 = `1.009`).

## Status LED
| LED | Meaning |
|---|---|
The LED's **colour is the battery level**; how it **blinks** shows what the pad is doing.

| Colour | Battery |
|---|---|
| Green | above 50 % (also when no battery is fitted) |
| Yellow | 21–50 % |
| Red, flashing once a second | 20 % or less: charge soon |

| Pattern | Meaning |
|---|---|
| Battery colour for 2 s after power-on | quick battery check at start-up |
| Blue, blinking slowly | waiting for a computer to pair/connect |
| Battery colour, steady | connected, auto-fire OFF |
| Battery colour, blinking fast (4× per second) | connected, auto-fire ON |

## Build and flash
The project uses **PlatformIO** (VS Code extension or CLI).

```
pio run -t upload        # build and flash
pio device monitor       # open the Serial Monitor (115200 baud)
```

- Plug the USB cable into the port marked **COM** (the CH340K port), not the one marked "ESP32-C3 USB".
- Libraries are downloaded automatically: `lemmingdev/ESP32-BLE-Gamepad 0.8.0` and `h2zero/NimBLE-Arduino ^2.5.2`.
- Platform: `espressif32 @ 8.0.0`, board `esp32-c3-devkitm-1`, Arduino framework.

## Pairing (Mac + Parallels)
1. Flash the board. The LED starts **blinking blue**.
2. On the **Mac**: System Settings → Bluetooth → connect **ForgeTech Pad Lite**. The LED shows the battery colour (green, yellow or red).
   *(If an older "Forgetech Pad Lite" or "Forgetech Pad Keys" (old spelling) is listed, click ⓘ → **Forget This Device** first.
   Older firmware versions used a different controller type and macOS may remember it.)*
3. Start **Windows in Parallels**. Do **not** pair from inside Windows.
4. In Windows, open **Control Panel → Devices and Printers**: it appears as **Virtual Xbox Controller**.
5. Test it: press `Win + R`, type `joy.cpl`, Enter → select the controller → **Properties**. Buttons and the stick move live.

Parallels requirements (from Parallels' documentation): **Parallels Desktop 18 or later**, **Windows 10 or newer**,
and a controller that the macOS Game Controller framework accepts. Parallels then creates the Virtual Xbox Controller in Windows.

On **Windows without Parallels**, pair it directly in Windows Bluetooth settings: it shows up as an Xbox Wireless Controller.

## Testing without buttons (Serial Monitor)
Open the Serial Monitor (115200 baud). Every input counts as pressed if its **real button is pressed OR the Serial
Monitor says so**, so you can test before soldering anything. Several commands can go on one line, separated by `;`.

| Command | What it does |
|---|---|
| `a`, `up`, `left 500` … | short press (150 ms, or the number of ms you give) |
| `press a` / `release a` | hold / let go |
| `turbo`, `turbo on`, `turbo off` | same as the Turbo button (on / next rate / off) / on at 13.5 shots/s / off |
| `reset` | release everything |
| `status` | show firmware version, connection, auto-fire state, reports sent, what is pressed and the battery |
| `battery` | read the battery now: cell voltage (mV) and charge % |
| `help` | list the commands |

Names: `a`, `b`, `x`, `y` (or `1`–`4`), `up`, `down`, `left`, `right`. Example: `press up; press right` = stick diagonally up-right.

## Customising
All settings are near the top of the two source files:

| What | Where | Default |
|---|---|---|
| Auto-fire speed | `TURBO_PERIOD_US` in `src/main.cpp` | `100000` → 10 shots/s (`66667` ≈ 15/s, `50000` = 20/s) |
| Auto-fire rate steps | `TURBO_RATE_PCT` in `src/main.cpp` | `{35, -15}` (% change from the 10 shots/s base rate: 13.5, 8.5 shots/s) |
| Debounce time | `DEBOUNCE_MS` in `src/main.cpp` | `20` ms |
| Bluetooth name | `DEVICE_NAME` in `src/main.cpp` | `ForgeTech Pad Lite` |
| Button / battery pins | `include/pins.h` | see [Wiring](#wiring) |
| Battery calibration | `BATT_CAL` in `src/main.cpp` | `0.988` (calibrated on this unit: meter 3.30 V) |
| Low-battery warning level | `BATT_LOW_PCT` in `src/main.cpp` | `20` % |
| Battery check interval | `BATT_PERIOD_MS` in `src/main.cpp` | `5000` ms |
| LiFePO4 voltage table | `LFP_MV[]` / `LFP_PCT[]` in `src/main.cpp` | see [Battery](#battery-lifepo4) |

**Adding more buttons (e.g. Start, LB, RB):** **GPIO19** is still free (native USB D+ pin; usable as a button like GPIO18).
Beyond that only GPIO2 (strapping pin) and GPIO20/GPIO21 (the USB-serial link used for uploading) remain, so more
buttons would need a different approach, such as several buttons on one ADC pin through a resistor ladder, or an I/O expander. In this library's Xbox mode, `BUTTON_5` = LB, `BUTTON_6` = RB,
`BUTTON_9` = View/Select, `BUTTON_10` = Menu/Start.

## Troubleshooting
| Problem | Fix |
|---|---|
| Not visible in Bluetooth list | LED must be blinking blue. Press RESET on the board. If it was paired before, forget it on the computer and pair again. |
| Works on Mac, not in Windows | Pair with the **Mac**, not inside Windows. Check Parallels 18+ and Windows 10+. Look for "Virtual Xbox Controller" in Devices and Printers. |
| Mac says "firmware out of date" | Harmless. Forget the device and pair again so the Mac reads the new version. Do not try to update it. |
| A button does nothing | Check that its second leg goes to GND. Use `status` in the Serial Monitor while pressing it. |
| Board does not start / stuck in flashing mode | Right (GPIO9) or BOOT was held during power-up/RESET. Let go and press RESET. Make sure nothing is wired to GPIO2 or GPIO8. |
| Auto-fire not working | 1) Flash the latest firmware: the Serial Monitor must show `firmware 2.0` (or newer) at start-up (older versions only fired while A was held). 2) The LED must be **blinking fast** (auto-fire ON). 3) Type `status` twice a second apart: `reports-sent` should climb by about 20 per second while auto-fire runs. 4) Watch button A in `joy.cpl` (Windows): it should blink. |
| Battery shows 100 % all the time | Check the divider: `battery` should show the cell voltage (2500–3650 mV). "not detected" means GPIO4 reads below 1 V: check the 68 kΩ resistors and the wire to GPIO4. |
| Battery % jumps around | Normal for LiFePO4 in its flat middle range. Fit the optional 100 nF capacitor from GPIO4 to GND. |
| Battery % wrong compared to a multimeter | Set `BATT_CAL` (see [Battery](#battery-lifepo4)). |
| Right button does nothing | Right is on **GPIO9** from firmware 1.6 (GPIO4 is battery sense). Check the wire goes to GPIO9 and its other leg to GND. |
| Upload fails | Use the **COM** USB port; close the Serial Monitor before uploading. |

## Project files
```
forgetech-pad-lite/
├── platformio.ini      build settings and libraries
├── include/pins.h      which GPIO each button and the battery sense use
├── src/main.cpp        the firmware
└── docs/               diagrams used in this README (.png + .svg)
    └── src/            scripts that generate the diagrams (gen.py, wiring.py, render.js)
```

---
© ForgeTech, Lahore, Pakistan.
