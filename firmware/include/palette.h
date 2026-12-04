// The canopy's colors: a warm gradient that the sitter's calm moves along (decided 2026-11-20).
//
// Position 0 is the calmest end (deep ember in hearth, the default), 1 the most stirred (light orange). In hearth every stop is warm, so the
// canopy already feels calm when someone sits down; as their heart slows below where they started, the lights
// move toward the ember end while they dim, like a fire burning down. The position comes from the same t that
// sets brightness (levelT in include/mapping.h, eased like the brightness), so color and brightness move
// together, and since t is measured from each sitter's own start, no color stands for a fixed bpm.
// Each light sits a little ahead of or behind the others along the gradient (SPREAD), so the canopy shows a few
// neighboring warm tones at once rather than one flat color.
//
// Must match PALETTES in web/palettes.js, which both web pages use. The canopy sketch switches palettes on the
// string when a palette's name is typed into the serial monitor or written to its palette characteristic over
// Bluetooth (by web/kiosk.html, the visitors' chooser, or the Tuning menu in web/index.html).

#pragma once
#include <FastLED.h>
#include <string.h>

struct Palette {
  const char* name;
  int         n;          // how many stops are used
  uint32_t    stops[4];   // 0xRRGGBB from the calmest end to the most stirred, blended evenly
};

constexpr Palette PALETTES[] = {
  { "hearth", 4, { 0xFF3D0D, 0xFF7A1F, 0xFF9A3A, 0xFFAC55 } },   // ember, amber, orange, light orange (honey FFB347 and whites FFDDB0, FFCB8A, FFBE70 read cool on the string, 2026-12-01)
  { "coral",  4, { 0xE8344A, 0xFF6B5A, 0xFFA07A, 0xFFD6B8 } },   // deep coral, coral, salmon, peach white
  { "candle", 4, { 0xFF8A2A, 0xFFB061, 0xFFD29A, 0xFFE9CF } },   // amber to candle white: a narrower range
  // Added 2026-12-01 for the palette chooser (web/kiosk.html), where a visitor picks one before sitting down. Every
  // one still dims with the heart; the gradients also move toward their deep end as it slows.
  { "honey",  1, { 0xFF9A3A } },                                   // one color: the hearth's orange, where a sitter starts
  { "tide",   4, { 0x123E6B, 0x1F6F8B, 0x3FA7A3, 0x8FD3C4 } },   // deep sea blue, sea, teal, sea glass
  { "dusk",   4, { 0x3B1F6B, 0x6A3FA0, 0xA77BCA, 0xD9B8E6 } },   // indigo, violet, lavender, lilac
  { "moss",   4, { 0x1E4D2B, 0x3F7D3A, 0x8DB86B, 0xC8E0A4 } },   // forest, moss, sage, pale green
};
constexpr int NUM_PALETTES = sizeof PALETTES / sizeof PALETTES[0];

constexpr int   CANOPY_PALETTE = 0;     // index into PALETTES: the one the canopy starts with (0 = hearth)
constexpr float SPREAD         = 0.12;  // how far each light may sit from the others along the gradient (0..0.5)

// Index of the palette with this name, or -1.
inline int findPalette(const char* name) {
  for (int i = 0; i < NUM_PALETTES; i++) if (strcmp(PALETTES[i].name, name) == 0) return i;
  return -1;
}

// Where one light sits on the gradient: t (0 calmest .. 1) squeezed into SPREAD..1-SPREAD, plus that light's
// own offset (-1..1) times SPREAD, so every light stays inside the gradient whatever t is.
inline float lightPos(float t, float offset) {
  t = t < 0 ? 0 : (t > 1 ? 1 : t);
  offset = offset < -1 ? -1 : (offset > 1 ? 1 : offset);
  return SPREAD + t * (1 - 2 * SPREAD) + offset * SPREAD;
}

// Color at `pos` (0..1) along a palette, blending between neighboring stops, as a screen color (like the web page).
inline CRGB paletteColor(const Palette& p, float pos) {
  if (p.n == 1) return CRGB(p.stops[0]);
  float x = (pos < 0 ? 0 : pos > 1 ? 1 : pos) * (p.n - 1);
  int i = (int)x;
  if (i >= p.n - 1) i = p.n - 2;
  const CRGB a(p.stops[i]), b(p.stops[i + 1]);
  return blend(a, b, (uint8_t)((x - i) * 255));
}

// The stops are screen colors (sRGB, gamma-encoded), but an LED's PWM duty is linear light: sent as they are, ember
// comes out light orange and warm white nearly white. Decoding them (gamma 2.2) makes the string show the hue the
// web page shows. Only the color is decoded; brightness is applied afterwards, linearly, and the web page matches that
// by drawing each light with alpha^(1/2.2).
inline uint8_t screenToLed(uint8_t v) {
  static uint8_t lut[256];
  static bool ready = false;
  if (!ready) { for (int i = 0; i < 256; i++) lut[i] = (uint8_t)lroundf(255 * powf(i / 255.0f, 2.2f)); ready = true; }
  return lut[v];
}

// Color for an LED at `pos` along a palette, full brightness.
inline CRGB ledColor(const Palette& p, float pos) {
  const CRGB c = paletteColor(p, pos);
  return CRGB(screenToLed(c.r), screenToLed(c.g), screenToLed(c.b));
}

// ---------- the look: breathing cue and twinkle, shared by both sketches and drawn the same way in the web page ----------

// The breathing cue (decided 2026-11-20, replacing breathing at the heart rate): the whole canopy swells for INHALE_S as if
// breathing in and fades for EXHALE_S, about six breaths a minute with a longer out-breath, the pace slow-breathing studies
// use. The sitter can breathe with it without being told a number. It keeps the same pace whether or not anyone is
// sitting, so the empty canopy invites a slow breath too, and it doesn't follow the heart rate, which shows only as
// brightness and warmth.
constexpr float INHALE_S = 4;
constexpr float EXHALE_S = 6;

// How full the breath is (0 empty .. 1 full), `s` seconds into a cycle: a smooth rise over INHALE_S, a smooth fall over
// EXHALE_S, with no jolt where they meet.
inline float breathAt(float s) {
  const float cycle = INHALE_S + EXHALE_S, pi = 3.14159265f;
  s = fmodf(s, cycle);
  if (s < 0) s += cycle;
  return s < INHALE_S ? 0.5f - 0.5f * cosf(pi * s / INHALE_S) : 0.5f + 0.5f * cosf(pi * (s - INHALE_S) / EXHALE_S);
}

// Brightness factor for the breath, shaped for the eye: the dimmest point of each breath looks about 0.2 as bright as the
// peak (full), and the swell looks even over the whole in-breath and out-breath. The eye sees brightness roughly as a power
// of 1/2.2 of the light, so the curve is eased in that space and raised to 2.2 for the LEDs: in linear light the trough is
// about 0.03. Earlier, in linear light: 0.5 to 0.9 until 2026-12-01, 0.7 to 1.0 until the exhibition evening of 2026-12-04,
// then 0.4 to 1.0 for an hour; on the hung string those looked like about 75% to 100% to the eye, with most of the visible
// change in the middle of each phase, and a visitor said they saw little difference. A trough of 0.3 to the eye followed for
// half an hour and the author still wanted it more obvious. The same ratio at every level.
inline float swellFor(float breath) { return powf(0.2f + 0.8f * breath, 2.2f); }

// A light's slow twinkle: wave (-1..1) is that light's own slow sine; depth is 0 at the dimmest, calmest end and 1 at full
// brightness. The twinkle gets shallower as the canopy calms, so a calm canopy is a still one apart from the breath.
inline float twinkleFor(float wave, float depth) { return 1 - (0.08f + 0.17f * depth) * (0.5f - 0.5f * wave); }   // dip 8..25% (was 15..50% until 2026-12-01)
