#include <FastLED.h>

#define LED_PIN     4          // change if you used a different GPIO
#define NUM_LEDS    256
#define WIDTH       16
#define HEIGHT      16
#define BRIGHTNESS  110

CRGB leds[NUM_LEDS];

// ---------- XY mapping for vertically parallel (column-major) ----------
// Assumes: starts at bottom-left, each column goes bottom → top,
// then next column to the right. Adjust the three lines inside if your
// panel starts top-left or runs top → bottom.
uint16_t XY(uint8_t x, uint8_t y) {
  if (x >= WIDTH || y >= HEIGHT) return 0;
  // Column-major progressive (vertically parallel)
  return x * HEIGHT + y;               // bottom-left origin, bottom→top
  // return x * HEIGHT + (HEIGHT-1-y); // use this instead if columns run top→bottom
}

// ---------- Snow ----------
#define MAX_SNOW 48
struct Flake {
  float x, y;
  float vy, vx;
  bool  active;
};
Flake flakes[MAX_SNOW];

void spawnFlake() {
  for (int i = 0; i < MAX_SNOW; i++) {
    if (!flakes[i].active) {
      flakes[i].x      = random(0, WIDTH);
      flakes[i].y      = 0;
      flakes[i].vy     = random(35, 90) / 100.0f;   // fall speed
      flakes[i].vx     = random(-25, 26) / 100.0f;  // slight drift
      flakes[i].active = true;
      return;
    }
  }
}

// ---------- 3D-ish letters (very compact for 16-wide) ----------
// Glyphs are 2 columns wide × 8 rows tall
// '#' = front face, '=' = top highlight, '|' = side shadow
const char* letters[6][8] = {
  // S
  { " =",
    "#|",
    "# ",
    " =",
    " |#",
    "  #",
    "#| ",
    " = " },
  // C
  { " =",
    "#|",
    "# ",
    "# ",
    "# ",
    "# ",
    "#| ",
    " = " },
  // H
  { "# #",
    "#|#",
    "# #",
    "===",
    "#|#",
    "# #",
    "# #",
    "# #" },
  // E
  { "===",
    "#| ",
    "#  ",
    "== ",
    "#| ",
    "#  ",
    "#| ",
    "===" },
  // I
  { " = ",
    " # ",
    " # ",
    " # ",
    " # ",
    " # ",
    " # ",
    " = " },
  // D
  { "== ",
    "#|#",
    "# #",
    "# #",
    "# #",
    "# #",
    "#|#",
    "== " }
};

void drawWord() {
  // Center the 6 letters (each ~2–3 px wide) with a little spacing
  const int letterWidth = 2;
  const int gap = 1;
  const int totalW = 6 * letterWidth + 5 * gap;
  int startX = (WIDTH - totalW) / 2;

  for (int L = 0; L < 6; L++) {
    int x0 = startX + L * (letterWidth + gap);
    for (int row = 0; row < 8; row++) {
      int y = 4 + row;                     // vertical position of the word
      const char* line = letters[L][row];
      for (int col = 0; col < 3; col++) {  // up to 3 chars per glyph line
        if (line[col] == '\0') break;
        int x = x0 + col;
        if (x < 0 || x >= WIDTH || y < 0 || y >= HEIGHT) continue;

        CRGB color;
        if      (line[col] == '#') color = CRGB(30, 80, 190);   // front
        else if (line[col] == '=') color = CRGB(140, 200, 255); // top highlight
        else if (line[col] == '|') color = CRGB(10, 25, 60);    // side shadow
        else continue;

        leds[XY(x, y)] = color;
      }
    }
  }
}

void setup() {
  FastLED.addLeds<WS2812B, LED_PIN, GRB>(leds, NUM_LEDS);
  FastLED.setBrightness(BRIGHTNESS);
  FastLED.clear(true);
  randomSeed(esp_random());

  for (int i = 0; i < MAX_SNOW; i++) flakes[i].active = false;
}

void loop() {
  // gentle fade so trails don’t smear
  fadeToBlackBy(leds, NUM_LEDS, 45);

  // spawn a few flakes
  if (random8() < 40) spawnFlake();

  // move & draw snow
  for (int i = 0; i < MAX_SNOW; i++) {
    if (!flakes[i].active) continue;

    flakes[i].y += flakes[i].vy;
    flakes[i].x += flakes[i].vx;

    int px = (int)flakes[i].x;
    int py = (int)flakes[i].y;

    if (py >= HEIGHT || px < 0 || px >= WIDTH) {
      flakes[i].active = false;
      continue;
    }

    // land on the word → brighter “pile”
    CRGB& pixel = leds[XY(px, py)];
    if (pixel.r > 20 || pixel.g > 20 || pixel.b > 40) {
      flakes[i].active = false;
      pixel = CRGB(210, 230, 255);          // settled snow
      continue;
    }

    // falling flake
    pixel = CRGB(170, 195, 230);
  }

  // redraw the 3-D word on top every frame
  drawWord();

  FastLED.show();
  delay(28);
}
