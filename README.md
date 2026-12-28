# scheid-snow-matrix

ESP32-S3 + 16×16 WS2812 matrix effect: a 3D-style **SCHEID** with falling + accumulating snow.

Built with [FastLED](https://fastled.io/). Matrix is wired **vertically parallel** (column-major progressive).

## Hardware

- ESP32-S3 dev board (onboard regulator)
- 16×16 WS2812 / NeoPixel matrix
- 5 V 10 A PSU (power the matrix directly from the supply, not through the ESP32)
- Level shifter recommended for the data line (3.3 V → 5 V)

## Wiring notes

- 5 V + GND from PSU → matrix (inject power at both ends if possible)
- Same 5 V + GND → ESP32-S3 5 V / GND pins
- Data: ESP32 GPIO → level shifter → matrix DIN
- Common ground everywhere

Default data pin in the sketch: **GPIO 4**

## Mapping

```cpp
uint16_t XY(uint8_t x, uint8_t y) {
  return x * HEIGHT + y;   // vertically parallel, bottom-left origin
}
```

If the image is upside-down, swap to:
```cpp
return x * HEIGHT + (HEIGHT - 1 - y);
```

## Usage

1. Install FastLED in Arduino IDE / PlatformIO
2. Open `scheid_snow.ino`
3. Select your ESP32-S3 board + port
4. Upload

Snowflakes fall, land on the letters, and pile up. The word is redrawn every frame so the 3D shading stays clean.

## License

Do whatever you want with it.
