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
#define STRIP_PIN   45    // IO45 on 4-pin GPIO header
#define MATRIX_PIN  46    // IO46 on 4-pin GPIO header

#define NUM_STRIP   300
#define NUM_CHAIN2  384   // 16x16 (256) + 8x8 (64) + 8x8 (64)

CRGB stripLeds[NUM_STRIP];
CRGB matrixChain[NUM_CHAIN2];

// ==========================================
// 3. PARTICLE & IMPACT ENGINE
// ==========================================
struct Particle {
  float x, y;
  float vx, vy;
  float life;     // 1.0 = fresh white-hot, 0.0 = dead
  float decay;
  bool active;
};

const int MAX_PARTICLES = 180;
Particle particles[MAX_PARTICLES];

// Target word: "SCHEID" (6 letters, centered across 64x32)
const char* WORD = "SCHEID";
const int NUM_LETTERS = 6;
const int LETTER_X[NUM_LETTERS] = { 4, 14, 24, 34, 44, 54 };
const int LETTER_Y = 12;

// Style switch: 0 = Polished Gold Bar, 1 = Neon Green
const int LETTER_STYLE = 0;

enum State {
  TRACER_IN,
  LETTER_LOCKED,
  HOLD_WORD,
  RESET_WAIT
};

State state = TRACER_IN;
int currentLetter = 0;
bool letterVisible[NUM_LETTERS] = {false};
int letterRecoilY[NUM_LETTERS] = {0};

// Tracer state
float tracerX = 0, tracerY = 0;
float tracerTargetX = 0, tracerTargetY = 0;
float tracerVX = 0, tracerVY = 0;

// Impact flash & shockwave
int flashFrames = 0;
float ringX = 0, ringY = 0, ringRadius = 0;
bool ringActive = false;

// Sweeping metallic sheen position
float sheenPos = -12.0f;

unsigned long stateTimer = 0;

// Spawn hot spark debris bursting off the letter
void spawnDebris(float cx, float cy, int count) {
  int spawned = 0;
  for (int i = 0; i < MAX_PARTICLES && spawned < count; i++) {
    if (!particles[i].active) {
      float angle = random(0, 360) * 0.0174533f;
      float speed = random(40, 220) / 100.0f; // 0.4 to 2.2 px/frame
      particles[i].x = cx + random(-2, 3);
      particles[i].y = cy + random(-3, 4);
      particles[i].vx = cos(angle) * speed;
      particles[i].vy = sin(angle) * speed - 0.6f; // slight upward kick
      particles[i].life = 1.0f;
      particles[i].decay = random(25, 60) / 1000.0f; // 0.025 to 0.06
      particles[i].active = true;
      spawned++;
    }
  }
}

void triggerFastLEDImpact() {
  fill_solid(stripLeds, NUM_STRIP, CRGB(255, 160, 40)); // warm muzzle flash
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

  // Alternate shooting from bottom-left or bottom-right corners for drama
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
  float speed = 5.5f; // pixels per frame (fast bullet streak)

  tracerVX = (dx / dist) * speed;
  tracerVY = (dy / dist) * speed;
  state = TRACER_IN;
}

uint16_t sparkColor(float life) {
  if (life > 0.78f) return dma_display->color565(255, 255, 255); // white-hot
  if (life > 0.55f) return dma_display->color565(255, 230, 50);  // bright yellow
  if (life > 0.30f) return dma_display->color565(255, 110, 10);  // orange
  uint8_t r = (uint8_t)(255 * (life / 0.30f));
  return dma_display->color565(r, 15, 0);                       // dying ember
}

void setup() {
  Serial.begin(115200);
  randomSeed(analogRead(1));

  // Init HUB75
  HUB75_I2S_CFG::i2s_pins _pins = {
    R1_PIN, G1_PIN, B1_PIN, R2_PIN, G2_PIN, B2_PIN,
    A_PIN, B_PIN, C_PIN, D_PIN, E_PIN, LAT_PIN, OE_PIN, CLK_PIN
  };
  HUB75_I2S_CFG mxconfig(PANEL_RES_X, PANEL_RES_Y, PANEL_CHAIN, _pins);
  mxconfig.clkphase = false;
  // Uncomment if panel stays blank (FM6126A/ICN2038S drivers):
  // mxconfig.driver = HUB75_I2S_CFG::FM6126A;

  dma_display = new MatrixPanel_I2S_DMA(mxconfig);
  dma_display->begin();
  dma_display->setBrightness8(110);
  dma_display->clearScreen();

  // Init FastLED
  FastLED.addLeds<WS2812B, STRIP_PIN, GRB>(stripLeds, NUM_STRIP);
  FastLED.addLeds<WS2812B, MATRIX_PIN, GRB>(matrixChain, NUM_CHAIN2);
  FastLED.setMaxPowerInVoltsAndMilliamps(5, 10000);
  FastLED.setBrightness(80);
  FastLED.clear(true);

  launchNextTracer();
}

void loop() {
  dma_display->clearScreen();

  // Subtle ambient fade on FastLED outputs
  fadeToBlackBy(stripLeds, NUM_STRIP, 35);
  fadeToBlackBy(matrixChain, NUM_CHAIN2, 35);

  // --- STATE MACHINE ---
  if (state == TRACER_IN) {
    // Draw tracer streak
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

    // Check impact
    float dist = sqrt(pow(tracerTargetX - tracerX, 2) + pow(tracerTargetY - tracerY, 2));
    if (dist < 4.0f) {
      letterVisible[currentLetter] = true;
      letterRecoilY[currentLetter] = -3; // kick upward on impact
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
    if (millis() - stateTimer > 380) { // pause between shots
      launchNextTracer();
    }
  } 
  else if (state == HOLD_WORD) {
    if (millis() - stateTimer > 3000) { // hold full "SCHEID" for 3 sec
      for (int i = 0; i < NUM_LETTERS; i++) letterVisible[i] = false;
      currentLetter = 0;
      launchNextTracer();
    }
  }

  // --- DRAW SHOCKWAVE RING ---
  if (ringActive) {
    uint8_t fade = (uint8_t)max(0, 255 - (int)(ringRadius * 28));
    dma_display->drawCircle((int)ringX, (int)ringY, (int)ringRadius,
                            dma_display->color565(fade, fade * 0.7, fade * 0.2));
    ringRadius += 1.4f;
    if (ringRadius > 10.0f) ringActive = false;
  }

  // --- DRAW LOCKED LETTERS ("SCHEID") ---
  // Advance the sweeping metallic sheen when the whole word is locked in
  if (state == HOLD_WORD) {
    sheenPos += 1.6f;
    if (sheenPos > 80.0f) sheenPos = -12.0f;
  } else {
    sheenPos = -12.0f;
  }

  dma_display->setTextSize(1);
  for (int i = 0; i < NUM_LETTERS; i++) {
    if (letterVisible[i]) {
      // Smooth recoil recovery
      if (letterRecoilY[i] < 0) letterRecoilY[i]++;

      int x = LETTER_X[i];
      int y = LETTER_Y + letterRecoilY[i];

      if (i == currentLetter - 1 && flashFrames > 0) {
        // Pure white-hot flash on the exact impact frame
        dma_display->setCursor(x, y);
        dma_display->setTextColor(dma_display->color565(255, 255, 255));
        dma_display->print(WORD[i]);
      } 
      else if (LETTER_STYLE == 0) {
        // === POLISHED GOLD BAR ===
        // 1. Deep bronze-brown 1px drop shadow for 3D ingot depth
        dma_display->setCursor(x + 1, y + 1);
        dma_display->setTextColor(dma_display->color565(90, 45, 0));
        dma_display->print(WORD[i]);

        // 2. Main gold bar face (rich warm gold)
        //    Brightens to crisp cream-white when the sweeping sheen passes over it
        float distFromSheen = fabs((float)(x + 2) - sheenPos);
        uint16_t faceColor;
        if (state == HOLD_WORD && distFromSheen < 5.0f) {
          // Bright specular gleam like light catching a gold bar
          faceColor = dma_display->color565(255, 250, 200);
        } else if (state == HOLD_WORD && distFromSheen < 10.0f) {
          // Soft warm highlight halo
          faceColor = dma_display->color565(255, 220, 75);
        } else {
          // Base polished gold
          faceColor = dma_display->color565(245, 175, 20);
        }

        dma_display->setCursor(x, y);
        dma_display->setTextColor(faceColor);
        dma_display->print(WORD[i]);
      } 
      else {
        // === NEON GREEN ===
        // 1. Deep emerald-green glow/shadow
        dma_display->setCursor(x + 1, y + 1);
        dma_display->setTextColor(dma_display->color565(0, 75, 25));
        dma_display->print(WORD[i]);

        // 2. Electric neon green face (pulses bright mint-white on sheen pass)
        float distFromSheen = fabs((float)(x + 2) - sheenPos);
        uint16_t faceColor = (state == HOLD_WORD && distFromSheen < 6.0f)
          ? dma_display->color565(180, 255, 200)   // laser-bright mint highlight
          : dma_display->color565(30, 255, 45);    // vivid neon green

        dma_display->setCursor(x, y);
        dma_display->setTextColor(faceColor);
        dma_display->print(WORD[i]);
      }
    }
  }

  // --- UPDATE & DRAW PARTICLE DEBRIS ---
  for (int i = 0; i < MAX_PARTICLES; i++) {
    if (particles[i].active) {
      particles[i].x += particles[i].vx;
      particles[i].y += particles[i].vy;
      particles[i].vy += 0.14f; // gravity
      particles[i].life -= particles[i].decay;

      // Bounce sparks off the bottom edge of the 64x32 panel
      if (particles[i].y >= 31.0f) {
        particles[i].y = 31.0f;
        particles[i].vy *= -0.45f; // dampened bounce
        particles[i].vx *= 0.80f;  // friction
      }

      if (particles[i].life <= 0.0f || particles[i].x < 0 || particles[i].x >= 64) {
        particles[i].active = false;
      } else {
        dma_display->drawPixel((int)particles[i].x, (int)particles[i].y, sparkColor(particles[i].life));
      }
    }
  }

  // Brief impact flash overlay on the hit frame
  if (flashFrames > 0) {
    flashFrames--;
  }

  FastLED.show();
  delay(22); // ~45 FPS smooth animation
}
