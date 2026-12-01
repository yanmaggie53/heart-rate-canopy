// The canopy's palettes, shared by index.html (the bench page) and kiosk.html (the visitors' chooser).
// Must match PALETTES in firmware/include/palette.h: the same names and stops, from the calmest end (0) to the
// most stirred (1). The stops are screen colors; the board gamma-decodes them for the string.
const PALETTES = {
  hearth: ['#FF3D0D', '#FF7A1F', '#FF9A3A', '#FFAC55'],   // ember, amber, orange, light orange (honey FFB347 and whites FFDDB0, FFCB8A, FFBE70 read cool on the string, 2026-12-01)
  coral:  ['#E8344A', '#FF6B5A', '#FFA07A', '#FFD6B8'],   // deep coral, coral, salmon, peach white
  candle: ['#FF8A2A', '#FFB061', '#FFD29A', '#FFE9CF'],   // amber to candle white: a narrower range
  honey:  ['#FF9A3A'],                                    // one color: the hearth's orange, where a sitter starts
  tide:   ['#123E6B', '#1F6F8B', '#3FA7A3', '#8FD3C4'],   // deep sea blue, sea, teal, sea glass
  dusk:   ['#3B1F6B', '#6A3FA0', '#A77BCA', '#D9B8E6'],   // indigo, violet, lavender, lilac
  moss:   ['#1E4D2B', '#3F7D3A', '#8DB86B', '#C8E0A4'],   // forest, moss, sage, pale green
};

// What the visitors' chooser offers, in order. candle stays a bench option: it is too close to honey and hearth.
const KIOSK_PALETTES = ['honey', 'hearth', 'coral', 'tide', 'dusk', 'moss'];

// The board's palette characteristic (canopy.cpp): read it for the palette on the string, write a palette's name to
// change it, subscribe to hear when it changes. Lowercase, as Web Bluetooth wants 128-bit UUIDs.
const CANOPY_SERVICE = 'fcaef050-fc21-44fa-af96-7b66f4b60a81';
const PALETTE_CHAR   = '7d45c537-e8d1-4269-b09c-978773ff31fb';
