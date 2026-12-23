# WS2812B LED strip tester with ESP8266, voltage/current display and 3D printed enclosure

> 📖 **Full article with step-by-step explanations (in Italian):**  
> **[WS2812B LED strip tester with ESP8266 - www.emgi.it](https://www.emgi.it/2026/12/23/tester-strisce-led-ws2812b-esp8266/)**
>
> More electronics, Arduino, ESP32, Home Assistant and 3D printing projects at **[www.emgi.it](https://www.emgi.it)**

![WS2812B LED strip tester with ESP8266](images/cover.png)

> 🚧 **Work in progress.** Design complete, prototype not yet built. The enclosure is checked in CAD (no collisions between parts and modules, no supports needed) and the firmware compiles with no errors and no warnings, but the tester **has not been printed or tested on real hardware yet**. Images are renders of the 3D model. **Check the module dimensions with calipers before printing** (list below). Photos and fixes will follow.

A bench tester for **WS2812B strips, rings and panels**. Clamp the strip into the spring terminals on the front, pick a colour with a button and read on the panel meter **how much voltage and current the LEDs are drawing**. An **ESP8266 NodeMCU** drives the LEDs and serves a web page, so the tester can also be used from a phone. It runs from a 12 V adapter; an **LM2596** buck module makes the 5 V for the LEDs, and its trimmer can be adjusted from outside through a hole in the back while reading the voltage on the display.

## What it does

- **solid colours** on all LEDs: red, green, blue, white, off
- **single LED** mode: one LED at a time, moved with UP/DOWN (auto-repeat when held): the first LED that stays dark is the faulty one (or the one before, if it doesn't pass the data on)
- **fill** mode: LEDs light up one after the other, so you see where the chain breaks; speed and colour from the web page
- **LED count 1–300**, set with UP/DOWN (steps of 10 when held), saved in flash (LittleFS)
- **brightness from a potentiometer**, filtered (average + hysteresis)
- **software current limit**: 1.8 A max (0.5–1.8 A from the web page); brightness is reduced automatically above the limit
- **voltage/current panel meter** that measures the LEDs only, not the ESP8266
- **web page** at `http://tester-ws2812b.local`: mode, colour, LED count, single LED, brightness, current limit, live status every second
- **GRB / RGB colour order**, **OTA** firmware updates
- it can't count the LEDs by itself: the WS2812B only receives data, it never answers

## Hardware

| Part | Qty | Notes |
|---|---|---|
| ESP8266 NodeMCU v3 (ESP-12E), 25.6×57.6 mm | 1 | powered on VIN at 5 V |
| LM2596 3 A buck module | 1 | set to 5.0 V before connecting anything else |
| 74AHCT125 (DIP-14) + socket | 1 | 3.3 V → 5 V level shifter for DIN |
| DC voltmeter/ammeter, dual display, 0–100 V 10 A | 1 | 47×27 mm panel cut-out |
| 3-pole spring terminal (speaker type) for panel mounting | 1 | +5V / DIN / GND, 58 mm hole spacing |
| DC panel jack + 12 V 2 A adapter | 1 | 8 mm hole |
| 10 kΩ linear potentiometer WH148 + knob | 1 | 6 mm shaft |
| 12×12 tactile button + A14 cap | 3 | MODE, UP, DOWN |
| 1N5822 Schottky diode | 1 | reverse polarity protection on 12 V |
| 1000 µF 35 V, 100 nF ×2, 330 Ω | – | 5 V reservoir, decoupling, DIN series resistor |
| Perfboards 70×50 and 80×24, wire | – | wire-by-wire list in the guide |
| M3 / M2.5 / M2 screws, 4 rubber feet | – | full list in the assembly guide |
| PETG (or PLA) | ~180 g | base and top |

## Wiring

| Signal | NodeMCU | Notes |
|---|---|---|
| LED data | D4 (GPIO2) | → 74AHCT125 1A → 1Y → 330 Ω → DIN terminal; NeoPixelBus UART1 method, stable with WiFi on |
| Buttons MODE / UP / DOWN | D5 / D6 / D7 | to GND, internal pull-up |
| Potentiometer | A0 | ends to 3.3 V and GND |
| 74AHCT125 | – | 5 V supply; 1OE to GND, unused inputs to GND, other OE to 5 V |
| Power | VIN | from the LM2596 5 V output, never from USB |

The ammeter shunt sits on the **LED ground**, between the supply ground and the GND terminal; the NodeMCU and the 74AHCT125 take their ground **before** the shunt, so the display shows the strip current only. Diagram and wire list: [`docs/`](docs/).

![Wiring diagram](docs/schema_tester_ws2812b.png)

## Enclosure

150×100×55 mm, two parts (base and top), designed in FreeCAD with a parameter sheet: change a value in the `Parametri` sheet and run [`freecad/genera_contenitore.py`](freecad/) again to rebuild both parts. 2.5 mm walls, rounded edges, chamfers on the bed side, **no supports**.

| File | Part |
|---|---|
| `stl/tester_ws2812b_fondo.stl` | base: display and terminal on the front (+5V DIN GND raised labels), 12 V jack, USB and **5V ADJ** trimmer hole on the back, standoffs for NodeMCU, perfboard and LM2596 |
| `stl/tester_ws2812b_coperchio.stl` | top, already upside down for printing: 3 button holes (MODE/SU/GIÙ), potentiometer hole with anti-rotation slot, engraved labels |
| `step/tester_ws2812b_contenitore.step` | both parts |
| `freecad/` | parametric FreeCAD model and generator script |

PETG, 0.20 mm layers, 4 perimeters, 20 % infill, no supports (Kobra: 235 °C, bed 80 °C). The step-by-step **assembly guide** (10 steps from the 3D model, screws, wiring, first power-on, testing) is in [`docs/`](docs/) (in Italian: download it and open it in the browser).

**Check with calipers before printing** (aliases in the `Parametri` sheet): LM2596 trimmer screw position (17.5 mm from the OUT edge, 7 mm from the OUT+/IN+ edge) and mounting holes; NodeMCU size and holes (20.3×52.3; LoLin v3 and Amica v2 differ); display, spring terminal and jack; potentiometer tab distance; button cap height above the perfboard.

![Front](images/front.png)
![Back](images/back.png)
![Printed parts](images/printed-parts.png)
![Inside](images/inside.png)

## Firmware

`firmware/tester_ws2812b/`: one sketch, board *NodeMCU 1.0 (ESP-12E Module)*, esp8266 core 3.1.2, 4 MB flash with 2 MB file system, libraries **NeoPixelBus by Makuna** and **WiFiManager** (tzapu); the others come with the core. State machine with no `delay()`; buttons debounced on `millis()`.

| Control | Short press | Long press |
|---|---|---|
| MODE | next mode: red → green → blue → white → single LED → fill → off | 3 s: save LED count, fill speed/colour, current limit, colour order (3 green blinks) |
| UP / DOWN | LED count ±1, or move the single LED | LED count in steps of 10, or scroll the single LED |
| Potentiometer | brightness 0–100 %; after a web command it takes over again as soon as you turn it | |

**WiFi** without credentials in the code: on first boot the tester opens the **Tester-WS2812B** access point for 3 minutes (WiFiManager); connect with a phone and choose your network. Buttons and LEDs work in the meantime; if nobody configures it, the tester simply stays offline. Names can be changed with `NOME_AP` and `NOME_HOST`, pins with the `PIN_*` constants (GPIO numbers; LED data must stay on GPIO2).

> Code comments and on-screen texts are in Italian (e.g. `pulsanti` = buttons, `riempimento` = fill, `luminosità` = brightness).

💡 **You don't need to know how to program: ask Claude.** Attach the firmware to a chat with Claude and ask for help compiling, uploading and connecting it to WiFi, one step at a time.

Last modified: 23/12/2026

## License

- Code: [MIT](LICENSE)
- 3D models, diagrams, guides and images: [CC BY-SA 4.0](https://creativecommons.org/licenses/by-sa/4.0/)

---

**Author:** Massimiliano Sandrin - **[eMGi.it](https://www.emgi.it)** · Questions and comments below the article on the website.
