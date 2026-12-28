#include <ESP32-HUB75-MatrixPanel-I2S-DMA.h>
#include <FastLED.h>

// ==========================================
// 1. HUB75 64x32 P2.5 PANEL (WAVESHARE S3)
// ==========================================
#define R1_PIN 4
#define G1_PIN 5
#define B1_PIN 6
#define R2_PIN 7
#define G2_PIN 15
#define B2_PIN 16
#define A_PIN  18
#define B_PIN  8
#define C_PIN  3
#define D_PIN  42
#define E_PIN  -1   // 64x32 = 1/16 scan
#define LAT_PIN 40
#define OE_PIN  2
#define CLK_PIN 41

#define PANEL_RES_X 64
#define PANEL_RES_Y 32
#define PANEL_CHAIN 1

MatrixPanel_I2S_DMA *dma_display = nullptr;

// ==========================================
// 2. FASTLED WS2812B (OPTIONAL / SYNCED)
// ==========================================
#define STRIP_PIN   45
#define MATRIX_PIN  46

#define NUM_STRIP   300
#define NUM_CHAIN2  384

CRGB stripLeds[NUM_STRIP];
CRGB matrixChain[NUM_CHAIN2];

// ==========================================
// 3. PARTICLE & IMPACT ENGINE
// ==========================================
struct Particle {
  float x, y;
  float vx, vy;
  float life;
  float decay;
  bool active;
};

const int MAX_PARTICLES = 180;
Particle particles[MAX_PARTICLES];

// ---------- Animated Background ----------
struct RainDrop {
  float x, y;
  float speed;
  uint8_t len;
  bool active;
};
#define MAX_RAIN 40
RainDrop rain[MAX_RAIN];

struct Ember {
  float x, y;
  float vx, vy;
  float life;
  bool active;
};
#define MAX_EMBERS 25
Ember embers[MAX_EMBERS];

int lightningTimer = 120;
int flashIntensity = 0;
int flashPhase = 0;   // 0=idle, 1=main, 2=afterglow

// Target word
const char* WORD = "SCHEID";
const int NUM_LETTERS = 6;
const int LETTER_X[NUM_LETTERS] = { 4, 14, 24, 34, 44, 54 };
const int LETTER_Y = 12;

// Style: 0 = Polished Gold, 1 = Neon Green
const int LETTER_STYLE = 0;

enum State { TRACER_IN, LETTER_LOCKED, HOLD_WORD, RESET_WAIT };
State state = TRACER_IN;
int currentLetter = 0;
bool letterVisible[NUM_LETTERS] = {false};
int letterRecoilY[NUM_LETTERS] = {0};

float tracerX = 0, tracerY = 0;
float tracerTargetX = 0, tracerTargetY = 0;
float tracerVX = 0, tracerVY = 0;

int flashFrames = 0;
float ringX = 0, ringY = 0, ringRadius = 0;
bool ringActive = false;

float sheenPos = -12.0f;
unsigned long stateTimer = 0;

void spawnDebris(float cx, float cy, int count) {
  int spawned = 0;
  for (int i = 0; i < MAX_PARTICLES && spawned < count; i++) {
    if (!particles[i].active) {
      float angle = random(0, 360) * 0.0174533f;
      float speed = random(40, 220) / 100.0f;
      particles[i].x = cx + random(-2, 3);
      particles[i].y = cy + random(-3, 4);
      particles[i].vx = cos(angle) * speed;
      particles[i].vy = sin(angle) * speed - 0.6f;
      particles[i].life = 1.0f;
      particles[i].decay = random(25, 60) / 1000.0f;
      particles[i].active = true;
      spawned++;
    }
  }
}

void spawnRain() {
  for (int i = 0; i < MAX_RAIN; i++) {
    if (!rain[i].active) {
      rain[i].x = random(0, PANEL_RES_X);
      rain[i].y = -random(0, 8);
      rain[i].speed = 0.4f + random(0, 40) / 100.0f;
      rain[i].len = random(2, 5);
      rain[i].active = true;
      return;
    }
  }
}

void spawnEmber() {
  for (int i = 0; i < MAX_EMBERS; i++) {
    if (!embers[i].active) {
      embers[i].x = random(0, PANEL_RES_X);
      embers[i].y = PANEL_RES_Y + random(0, 4);
      embers[i].vx = (random(-15, 16)) / 40.0f;
      embers[i].vy = -0.15f - random(0, 25) / 100.0f;
      embers[i].life = 0.6f + random(0, 40) / 100.0f;
      embers[i].active = true;
      return;
    }
  }
}

void triggerLightning() {
  flashPhase = 1;
  flashIntensity = 180 + random(0, 50);
  lightningTimer = 160 + random(0, 200);
}

void triggerFastLEDImpact() {
  fill_solid(stripLeds, NUM_STRIP, CRGB(255, 160, 40));
  fill_solid(matrixChain, NUM_CHAIN2, CRGB(255, 220, 120));
}

void launchNextTracer() {
  if (currentLetter >= NUM_LETTERS) {
    state = HOLD_WORD;
    stateTimer = millis();
    return;
  }

  tracerTargetX = LETTER_X[currentLetter] + 3;
  tracerTargetY = LETTER_Y + 4;

  if (currentLetter % 2 == 0) {
    tracerX = -4;
    tracerY = random(0, 32);
  } else {
    tracerX = 68;
    tracerY = random(0, 32);
  }

  float dx = tracerTargetX - tracerX;
  float dy = tracerTargetY - tracerY;
  float dist = sqrt(dx * dx + dy * dy);
  float speed = 5.5f;

  tracerVX = (dx / dist) * speed;
  tracerVY = (dy / dist) * speed;
  state = TRACER_IN;
}

uint16_t sparkColor(float life) {
  if (life > 0.78f) return dma_display->color565(255, 255, 255);
  if (life > 0.55f) return dma_display->color565(255, 230, 50);
  if (life > 0.30f) return dma_display->color565(255, 110, 10);
  uint8_t r = (uint8_t)(255 * (life / 0.30f));
  return dma_display->color565(r, 15, 0);
}

void setup() {
  Serial.begin(115200);
  randomSeed(analogRead(1));

  HUB75_I2S_CFG::i2s_pins _pins = {
    R1_PIN, G1_PIN, B1_PIN, R2_PIN, G2_PIN, B2_PIN,
    A_PIN, B_PIN, C_PIN, D_PIN, E_PIN, LAT_PIN, OE_PIN, CLK_PIN
  };
  HUB75_I2S_CFG mxconfig(PANEL_RES_X, PANEL_RES_Y, PANEL_CHAIN, _pins);
  mxconfig.clkphase = false;

  dma_display = new MatrixPanel_I2S_DMA(mxconfig);
  dma_display->begin();
  dma_display->setBrightness8(110);
  dma_display->clearScreen();

  FastLED.addLeds<WS2812B, STRIP_PIN, GRB>(stripLeds, NUM_STRIP);
  FastLED.addLeds<WS2812B, MATRIX_PIN, GRB>(matrixChain, NUM_CHAIN2);
  FastLED.setMaxPowerInVoltsAndMilliamps(5, 10000);
  FastLED.setBrightness(80);
  FastLED.clear(true);

  for (int i = 0; i < MAX_RAIN; i++) rain[i].active = false;
  for (int i = 0; i < MAX_EMBERS; i++) embers[i].active = false;
  for (int i = 0; i < MAX_PARTICLES; i++) particles[i].active = false;

  launchNextTracer();
}

void loop() {
  // ---------- Lightning state ----------
  if (lightningTimer > 0) lightningTimer--;
  else if (flashPhase == 0 && random(0, 100) < 6) triggerLightning();

  if (flashPhase == 1) {
    flashIntensity -= 16;
    if (flashIntensity < 35) {
      flashPhase = 2;
      flashIntensity = 70 + random(0, 40);
    }
  } else if (flashPhase == 2) {
    flashIntensity -= 10;
    if (flashIntensity <= 0) {
      flashIntensity = 0;
      flashPhase = 0;
    }
  }

  // ---------- Background base + lightning tint ----------
  uint8_t bgR = 3, bgG = 5, bgB = 14;
  if (flashIntensity > 0) {
    bgR = min(255, bgR + flashIntensity);
    bgG = min(255, bgG + flashIntensity);
    bgB = min(255, bgB + (int)(flashIntensity * 1.15f));
  }
  dma_display->fillScreen(dma_display->color565(bgR, bgG, bgB));

  // ---------- Soft vertical rain ----------
  if (random(0, 100) < 55) spawnRain();

  for (int i = 0; i < MAX_RAIN; i++) {
    if (!rain[i].active) continue;
    rain[i].y += rain[i].speed;

    if (rain[i].y > PANEL_RES_Y + 4) {
      rain[i].active = false;
      continue;
    }

    int px = (int)rain[i].x;
    for (int t = 0; t < rain[i].len; t++) {
      int ty = (int)rain[i].y - t;
      if (ty < 0 || ty >= PANEL_RES_Y) continue;
      uint8_t bri = 110 - t * 28;
      dma_display->drawPixel(px, ty, dma_display->color565(bri/5, bri/3, bri));
    }
  }

  // ---------- Floating distant embers ----------
  if (random(0, 100) < 12) spawnEmber();

  for (int i = 0; i < MAX_EMBERS; i++) {
    if (!embers[i].active) continue;
    embers[i].x += embers[i].vx;
    embers[i].y += embers[i].vy;
    embers[i].life -= 0.008f;

    if (embers[i].life <= 0 || embers[i].y < -2 || embers[i].x < -2 || embers[i].x > PANEL_RES_X + 2) {
      embers[i].active = false;
      continue;
    }

    uint8_t b = (uint8_t)(embers[i].life * 180);
    dma_display->drawPixel((int)embers[i].x, (int)embers[i].y,
                           dma_display->color565(b, b/3, b/8));
  }

  // ---------- FastLED ambient fade ----------
  fadeToBlackBy(stripLeds, NUM_STRIP, 35);
  fadeToBlackBy(matrixChain, NUM_CHAIN2, 35);

  // ---------- STATE MACHINE ----------
  if (state == TRACER_IN) {
    for (int t = 0; t < 4; t++) {
      int tx = (int)(tracerX - tracerVX * (t * 0.35f));
      int ty = (int)(tracerY - tracerVY * (t * 0.35f));
      uint8_t br = 255 - t * 60;
      if (tx >= 0 && tx < 64 && ty >= 0 && ty < 32) {
        dma_display->drawPixelRGB888(tx, ty, br, br * 0.85, br * 0.4);
      }
    }

    tracerX += tracerVX;
    tracerY += tracerVY;

    float dist = sqrt(pow(tracerTargetX - tracerX, 2) + pow(tracerTargetY - tracerY, 2));
    if (dist < 4.0f) {
      letterVisible[currentLetter] = true;
      letterRecoilY[currentLetter] = -3;
      flashFrames = 2;

      ringX = tracerTargetX;
      ringY = tracerTargetY;
      ringRadius = 1.0f;
      ringActive = true;

      spawnDebris(tracerTargetX, tracerTargetY, 28);
      triggerFastLEDImpact();

      currentLetter++;
      state = LETTER_LOCKED;
      stateTimer = millis();
    }
  }
  else if (state == LETTER_LOCKED) {
    if (millis() - stateTimer > 380) launchNextTracer();
  }
  else if (state == HOLD_WORD) {
    if (millis() - stateTimer > 3000) {
      for (int i = 0; i < NUM_LETTERS; i++) letterVisible[i] = false;
      currentLetter = 0;
      launchNextTracer();
    }
  }

  // ---------- Shockwave ring ----------
  if (ringActive) {
    uint8_t fade = (uint8_t)max(0, 255 - (int)(ringRadius * 28));
    dma_display->drawCircle((int)ringX, (int)ringY, (int)ringRadius,
                            dma_display->color565(fade, fade * 0.7, fade * 0.2));
    ringRadius += 1.4f;
    if (ringRadius > 10.0f) ringActive = false;
  }

  // ---------- Letters + sheen ----------
  if (state == HOLD_WORD) {
    sheenPos += 1.6f;
    if (sheenPos > 80.0f) sheenPos = -12.0f;
  } else {
    sheenPos = -12.0f;
  }

  dma_display->setTextSize(1);
  for (int i = 0; i < NUM_LETTERS; i++) {
    if (letterVisible[i]) {
      if (letterRecoilY[i] < 0) letterRecoilY[i]++;

      int x = LETTER_X[i];
      int y = LETTER_Y + letterRecoilY[i];

      if (i == currentLetter - 1 && flashFrames > 0) {
        dma_display->setCursor(x, y);
        dma_display->setTextColor(dma_display->color565(255, 255, 255));
        dma_display->print(WORD[i]);
      }
      else if (LETTER_STYLE == 0) {
        // Polished Gold Bar
        dma_display->setCursor(x + 1, y + 1);
        dma_display->setTextColor(dma_display->color565(90, 45, 0));
        dma_display->print(WORD[i]);

        float distFromSheen = fabs((float)(x + 2) - sheenPos);
        uint16_t faceColor;
        if (state == HOLD_WORD && distFromSheen < 5.0f)
          faceColor = dma_display->color565(255, 250, 200);
        else if (state == HOLD_WORD && distFromSheen < 10.0f)
          faceColor = dma_display->color565(255, 220, 75);
        else
          faceColor = dma_display->color565(245, 175, 20);

        // Extra brightness during lightning
        if (flashIntensity > 40) {
          faceColor = dma_display->color565(255, 240, 180);
        }

        dma_display->setCursor(x, y);
        dma_display->setTextColor(faceColor);
        dma_display->print(WORD[i]);
      }
      else {
        // Neon Green
        dma_display->setCursor(x + 1, y + 1);
        dma_display->setTextColor(dma_display->color565(0, 75, 25));
        dma_display->print(WORD[i]);

        float distFromSheen = fabs((float)(x + 2) - sheenPos);
        uint16_t faceColor = (state == HOLD_WORD && distFromSheen < 6.0f)
          ? dma_display->color565(180, 255, 200)
          : dma_display->color565(30, 255, 45);

        dma_display->setCursor(x, y);
        dma_display->setTextColor(faceColor);
        dma_display->print(WORD[i]);
      }
    }
  }

  // ---------- Impact debris ----------
  for (int i = 0; i < MAX_PARTICLES; i++) {
    if (particles[i].active) {
      particles[i].x += particles[i].vx;
      particles[i].y += particles[i].vy;
      particles[i].vy += 0.14f;
      particles[i].life -= particles[i].decay;

      if (particles[i].y >= 31.0f) {
        particles[i].y = 31.0f;
        particles[i].vy *= -0.45f;
        particles[i].vx *= 0.80f;
      }

      if (particles[i].life <= 0.0f || particles[i].x < 0 || particles[i].x >= 64) {
        particles[i].active = false;
      } else {
        dma_display->drawPixel((int)particles[i].x, (int)particles[i].y, sparkColor(particles[i].life));
      }
    }
  }

  if (flashFrames > 0) flashFrames--;

  FastLED.show();
  delay(22);
}
