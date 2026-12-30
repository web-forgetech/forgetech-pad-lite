#pragma once
// ESP32-C3-MINI-1 dev board (CH340K COM port, RGB LED on GPIO8)
// All inputs: wire to GND, internal pull-ups used

// Face buttons
#define PIN_BTN_A   5
#define PIN_BTN_B   6
#define PIN_BTN_X   10
#define PIN_BTN_Y   18   // native USB D- pin used as GPIO: the "ESP32-C3 USB" port stops working,
                         // upload/Serial via the CH340K COM port is unaffected.

// Direction buttons (reported as the Xbox LEFT analog stick)
#define PIN_UP      0
#define PIN_DOWN    1
#define PIN_LEFT    3
#define PIN_RIGHT   9    // GPIO9 = boot strapping pin (also the onboard BOOT button, which now acts as Right).
                         // Don't hold Right while pressing RESET or powering on, or the board starts in flash mode.

// Turbo button: GPIO7 -> GND (not a strapping pin, safe at boot)
//   first press = auto-fire on (A fires by itself; holding A = steady hold),
//   further presses cycle the rate 8.5 -> 10 -> 10.5 -> 11 ... -> 14 -> 15 shots/s -> OFF;
//   pressing X also turns it off
#define PIN_TURBO   7

// Battery sense: LiFePO4 cell (powering the board on 3V3) through a 68k + 68k divider.
//   Cell + -> 68k -> GPIO4 -> 68k -> GND   (GPIO4 sees half the cell voltage)
#define PIN_BATT    4    // ADC1_4

// Onboard WS2812 RGB LED
#define PIN_RGB     8
