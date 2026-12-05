// Light test for the heart rate canopy: proves the ESP32 -> fairy lights half of the pipeline,
// with no heart rate involved. It repeats three stages, and the serial monitor says what you should see.
//
//   1. Counting. Lights come on one at a time, dim white with every tenth one red, so you can check
//      that NUM_LEDS matches the string and the signal reaches the far end.
//   2. Color order. The whole string goes red, then green, then blue, 2 s each. If the colors come out
//      in a different order, change COLOR_ORDER below (most fairy strings are GRB, RGB or BGR;
//      watch which color comes FIRST, since a wrong order still cycles through all three).
//   3. The canopy palette, dimming and warming. The string does what it does for a sitter whose heart
//      slows: full brightness and pale warm white at RISE_BPM above a pretend start of 75 bpm, down to the
//      dimmest, deepest ember at CALM_DROP below it, and back up, using the same mapping as the web page
//      (include/mapping.h) and the warm gradient in include/palette.h, each light a little apart from the
//      others on it, at the canopy's average breath and twinkle. The monitor prints the level for each bpm
//      and says when SUPPLY_MA is holding the string back (then the top end stops getting brighter).
//      This is for checking the colors; judge how dim the calm end is in the canopy sketch itself, which
//      breathes with the cue: type 75 in its serial monitor, wait 30 s, then type 63. If the calm end doesn't read as a
//      warm glow through the fabric, raise DIM_FLOOR (or BRIGHTNESS, once SUPPLY_MA is set from the adapter).
//
// Wiring for a 3-wire WS2812B fairy string:
//   string 5V    -> + of the separate 5V supply (not the ESP32's 5V pin)
//   string GND   -> - of the 5V supply AND a GND pin on the ESP32 (the grounds must be joined)
//   string DATA  -> ESP32 GPIO DATA_PIN through a 330 ohm resistor near the string (fit it: it limits
//                   the current into the pin if the string is unpowered or its GND comes loose)
//   1000 uF cap  -> across the string's 5V and GND at its input, striped leg to GND
//   ESP32        -> laptop by a USB cable that carries data, on the port labeled USB
// Power-up order, uploads included: 5 V adapter first, then USB. Power-down: USB first. Data sent
// into an unpowered string tries to run the lights from the data pin.
// If the first light flickers or shows random colors, the ESP32's 3.3 V data signal may be too weak
// for 5 V lights; a 74AHCT125 level shifter powered from the 5 V supply fixes that.

#include <Arduino.h>
#include <FastLED.h>
#include "mapping.h"
#include "palette.h"

// ---------- hardware: change these to match the bench ----------
constexpr int    DATA_PIN     = 4;     // GPIO the string's data wire goes to (pin labeled 4 on the board;
                                       // on a WROOM-2 never use 35, 36 or 37)
constexpr int    NUM_LEDS     = 200;   // lights on the string (the canopy string has 200)
constexpr EOrder COLOR_ORDER  = BGR;   // checked on the canopy string 2026-11-20 by sending pure red (showed green with
                                       // GRB) and pure blue (showed red). The 2026-11-10 note of GRB was a misread:
                                       // with GRB the stage below shows green, blue, red, which also looks like a cycle.
constexpr int    SUPPLY_VOLTS = 5;
constexpr int    SUPPLY_MA    = 6700;  // FastLED's current limit in mA; it dims the whole string to stay
                                       // under it. FastLED estimates ~43 mA per light at full white but
                                       // real lights draw up to ~60 mA, so set this to about two thirds
                                       // of the adapter's rating. 200 lights at full white would be ~12 A.
                                       // The adapter is an Adafruit 658, 5 V 10 A (confirmed 2026-12-01).
constexpr int    BRIGHTNESS   = 255;   // 0..255. Full since 2026-12-01: the hung string looked right at full with the 10 A adapter.

CRGB leds[NUM_LEDS];
float paletteOffset[NUM_LEDS];   // how far ahead of or behind the others each light sits on the gradient (-1..1)

// Counting takes about 4 s whatever the string length (20 ms per light for 200).
constexpr int COUNT_STEP_MS = (4000 / NUM_LEDS > 10) ? 4000 / NUM_LEDS : 10;

void countLights() {
  Serial.printf("\n1. counting: %d lights should come on one by one, dim white, every tenth one red\n", NUM_LEDS);
  FastLED.clear(true);
  for (int i = 0; i < NUM_LEDS; i++) {
    leds[i] = (i % 10 == 9) ? CRGB(160, 0, 0) : CRGB(90, 90, 90);
    FastLED.show();
    delay(COUNT_STEP_MS);
  }
  Serial.printf("   all %d on. More lights than that past the end stay dark: raise NUM_LEDS.\n", NUM_LEDS);
  delay(2000);
}

void colorOrder() {
  Serial.println("\n2. color order: the whole string should go red, then green, then blue");
  const struct { CRGB color; const char* name; } steps[] = {
    { CRGB::Red, "red" }, { CRGB::Green, "green" }, { CRGB::Blue, "blue" },
  };
  for (const auto& s : steps) {
    Serial.printf("   now %s\n", s.name);
    fill_solid(leds, NUM_LEDS, s.color);
    FastLED.show();
    delay(2000);
  }
  Serial.println("   wrong order? change COLOR_ORDER at the top of light_test.cpp (red showing green and blue showing red means BGR)");
}

// Dim and warm the string between two whole-number heart rates in tenths of a bpm, about 10 s each way, as the
// canopy would for a sitter who started at START_BPM: the same colors (decoded for the LEDs) and the same average
// brightness, but without the breathing, twinkle and easing. Like the canopy, it works out the supply limit for the
// top of a breath and applies it evenly, and says when that is holding the canopy back. Prints the level at every whole bpm.
constexpr int   STEPS_PER_BPM = 10;
constexpr float START_BPM = 75;

void sweep(int fromBpm, int toBpm) {
  const int dir = toBpm > fromBpm ? 1 : -1;
  const int steps = abs(toBpm - fromBpm) * STEPS_PER_BPM;
  const int stepMs = 10000 / steps;
  for (int i = 0; i <= steps; i++) {
    const float bpm = fromBpm + dir * (float)i / STEPS_PER_BPM;
    const float t = levelT(bpm, START_BPM), level = levelFor(t);
    auto fill = [&](float breathSwell) {
      const float a = lightFor(level) * breathSwell * twinkleFor(0, t);   // the level is for the eye, as in canopy.cpp
      for (int j = 0; j < NUM_LEDS; j++) {
        const CRGB c = ledColor(PALETTES[CANOPY_PALETTE], lightPos(t, paletteOffset[j]));
        leds[j] = CRGB(lroundf(c.r * a), lroundf(c.g * a), lroundf(c.b * a));
      }
    };
    fill(swellFor(1));   // the top of a breath, to work out the supply limit as the canopy does
    const uint8_t scale = calculate_max_brightness_for_power_mW(BRIGHTNESS, (uint32_t)SUPPLY_VOLTS * SUPPLY_MA);
    fill(swellFor(0.5f));   // then the canopy's average over a breath and a twinkle
    FastLED.show(scale);
    if (i % STEPS_PER_BPM == 0)
      Serial.printf("   %3.0f bpm  (%+3.0f from the start)  level %.2f%s\n", bpm, bpm - START_BPM, level,
                    scale < BRIGHTNESS ? "  (held back by SUPPLY_MA)" : "");
    delay(stepMs);
  }
}

void setup() {
  Serial.begin(115200);
  delay(500);
  FastLED.addLeds<WS2812B, DATA_PIN, COLOR_ORDER>(leds, NUM_LEDS);
  FastLED.setMaxPowerInVoltsAndMilliamps(SUPPLY_VOLTS, SUPPLY_MA);
  FastLED.setBrightness(BRIGHTNESS);
  FastLED.setDither(DISABLE_DITHER);   // so the supply estimate in sweep() counts the same thing as show()
  FastLED.clear(true);
  for (int i = 0; i < NUM_LEDS; i++) paletteOffset[i] = random8() / 127.5f - 1;
  Serial.printf("\nlight test: %d lights on GPIO %d, brightness %d/255, supply limit %d mA\n",
                NUM_LEDS, DATA_PIN, BRIGHTNESS, SUPPLY_MA);
}

void loop() {
  countLights();
  colorOrder();
  const int hi = START_BPM + RISE_BPM, lo = START_BPM - CALM_DROP;
  Serial.printf("\n3. canopy palette (%s), dimming and warming as a heart slows from %d to %d bpm (started at %.0f), then back up\n",
                PALETTES[CANOPY_PALETTE].name, hi, lo, START_BPM);
  sweep(hi, lo);
  sweep(lo, hi);
}
