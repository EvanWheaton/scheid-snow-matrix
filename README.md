# scheid-snow-matrix

Cool LED matrix effects featuring the word **SCHEID**.

## Sketches

### 1. `scheid_snow.ino` (original)
- 16×16 WS2812 matrix
- 3D-style SCHEID with falling + accumulating snow
- FastLED

### 2. `scheid_impact_tracer.ino` (new)
- **64×32 P2.5 HUB75** panel on Waveshare ESP32-S3-RGB-Matrix
- High-impact cinematic version:
  - Tracers shoot in from the sides and lock each letter one-by-one
  - Impact flash + expanding shockwave ring
  - Hot spark debris particles with gravity + bounce
  - Letter recoil on hit
  - Optional FastLED sync (strip + secondary matrices) for muzzle-flash style bursts

## Hardware (HUB75 version)

- Waveshare **ESP32-S3-RGB-Matrix** controller
- 64×32 P2.5 HUB75 panel
- Mean Well LRS-100-5 (or similar 5 V high-current supply) powering the panel directly

### Board settings (Arduino IDE)
- Board: `ESP32S3 Dev Module` (or Waveshare ESP32-S3-RGB-Matrix if listed)
- USB CDC On Boot: **Enabled**
- Flash Size: **32MB**
- PSRAM: **OPI PSRAM**
- CPU: 240 MHz

### Library required
**ESP32 HUB75 LED MATRIX PANEL DMA Display** (mrcodetastic)

## License

Do whatever you want with it.
