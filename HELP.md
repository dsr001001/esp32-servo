# ESP32 Servo Project — Help & History

## What this project is

A CLI-driven workflow for writing, compiling, and deploying Arduino sketches to an ESP32
board — without ever opening the Arduino IDE. Supports both USB flashing and WiFi OTA
(Over-The-Air) updates.

---

## Hardware

| Component | Detail |
|-----------|--------|
| Board | ESP32-D0WD-V3 rev 3.1, 240 MHz, 4 MB flash |
| MAC | 28:05:a5:6f:a0:2c |
| Servo | Connected to **GPIO 13**, PWM 50 Hz, pulse 500–2400 µs |
| Built-in LED | **GPIO 2** (must be defined manually — `#define LED_PIN 2`) |
| USB port | `/dev/ttyUSB0` |
| WiFi SSID | `RDS1` (2.4 GHz — ESP32 does not support 5 GHz) |
| Board IP | `192.168.1.80` (DHCP — may change after router restart) |
| OTA hostname | `esp32-servo.local` |

To rediscover the board IP after a router restart:
```bash
avahi-browse -rt _arduino._tcp
```

---

## Directory layout

```
~/servo/
  Makefile                        build + upload automation
  HELP.md                         this file
  server.py                       Flask telemetry server (receives data from ESP32)
  sketches/
    LED_blink/                    prog 1 — original LED blink
    Servo_try/                    prog 2 — original 3-position servo
    gradual_sweep_servo/          prog 3 — original smooth sweep
    prog4_three_pos_sweep/        prog 4 — 60/90/120° sweep (30° apart)
    prog5_servo_blink/            prog 5 — servo + LED 1-2-2 pattern
    prog6_ota/                    prog 6 — prog5 + WiFi OTA
    prog7_sweep_flicker/          prog 7 — fast sweep + rapid LED flicker (OTA demo)
    prog9_slow/                   prog 9 — slow sweep, low power
    prog10_telemetry/             prog 10 — prog9 + HTTP POST telemetry (RUNNING)
  build/
    <sketch>/                     compiled artefacts, one folder per sketch
  LED_blink_speed_110k.txt        original source files (keep for reference)
  Servo_try.txt
  gradual_sweep_servo.txt
```

---

## Tool stack

| Tool | Path | Purpose |
|------|------|---------|
| `arduino-builder` | `/usr/bin/arduino-builder` | compiles `.ino` sketches |
| ESP32 board pkg | `~/.arduino15/packages/esp32/hardware/esp32/3.3.8/` | board definitions, cores |
| `esptool` | `~/.arduino15/packages/esp32/tools/esptool_py/5.2.0/esptool` | USB flash |
| `espota.py` | `~/.arduino15/packages/esp32/hardware/esp32/3.3.8/tools/espota.py` | WiFi OTA flash |
| `ESP32Servo` lib | `~/Arduino/libraries/ESP32Servo/` | servo control (not standard Arduino Servo.h) |
| `python3-serial` | system package | serial port reading |
| `python3-flask` | system package | telemetry HTTP server |

---

## Makefile commands

```bash
make list                                    # list sketch names in sketches/
make compile SKETCH=<name>                   # compile only → build/<name>/
make upload  SKETCH=<name> [PORT=/dev/ttyUSBx]  # USB upload (pre-compiled)
make flash   SKETCH=<name> [PORT=/dev/ttyUSBx]  # compile + USB upload
make ota     SKETCH=<name> IP=<board-ip>    # compile + WiFi OTA upload
make new     SKETCH=<name>                  # create blank servo sketch template
make clean   SKETCH=<name>                  # delete build/<name>/
make help                                   # show all targets
```

Default USB port: `/dev/ttyUSB0`  
Default baud: `460800` (921600 caused mid-transfer drops on this board)

### Typical daily workflow (WiFi)
```bash
# edit sketches/prog6_ota/prog6_ota.ino
make ota SKETCH=prog6_ota IP=192.168.1.80
```

### Fallback (USB, e.g. if OTA is lost)
```bash
make flash SKETCH=prog6_ota PORT=/dev/ttyUSB0
```

---

## Programs

### Prog 1 — LED_blink
Simple 1 Hz blink of the built-in LED (GPIO 2). Hello-world equivalent.
No servo involved. `#define LED_BUILTIN 2` is needed because the ESP32 board
package doesn't always define it.

### Prog 2 — Servo_try
Moves servo to three hard-coded positions (90°, 45°, 135°) with 1.5 s hold each.
Sanity-check that servo wiring and library work.

### Prog 3 — gradual_sweep_servo
Sweeps 0° → 90° in 10° steps every 30 ms, holds 5 s, sweeps back. Three
constants at the top (`STEP`, `STEP_DELAY`, `HOLD`) make it easy to retune.

### Prog 4 — prog4_three_pos_sweep
Three positions 30° apart: 60° → 90° → 120° → back, 800 ms hold each.
This was the first sketch written and uploaded entirely by AI via CLI.

### Prog 5 — prog5_servo_blink
Servo + LED running together. Positions 60°/90°/120°, LED blinks 1/2/2 at each
stop, then servo snaps back to 60°. Produces the 1-2-2-1-2-2-1 rhythm.
Uses blocking `delay()` — fine for USB-only use.

### Prog 6 — prog6_ota
Same behaviour as prog 5 but:
- Connects to WiFi on boot, prints IP over serial (115200 baud)
- Runs ArduinoOTA so subsequent uploads need no USB cable
- Rewrote all `delay()` calls as a `millis()`-based state machine so
  `ArduinoOTA.handle()` is called every ~1 ms (long `delay()` blocks OTA)
- 15 s WiFi timeout; runs servo without OTA if WiFi fails

### Prog 7 — prog7_sweep_flicker
First sketch deployed purely over WiFi (no USB). Visually distinct from prog 6:
smooth continuous sweep 45°→135°→45° over 0.9 s with rapid LED flickering during
motion, then servo centres at 90° and LED goes dark for 1.2 s. Used to verify OTA
was working end-to-end.

### Prog 9 — prog9_slow
Low-power variant. Sweep slowed to 2 s each direction, rest at centre extended to
4 s (servo draws least current when stationary). LED does one 80 ms blip per cycle
then stays dark. Spends ~50% of its time completely at rest.

### Prog 10 — prog10_telemetry ← currently on board
Prog 9 behaviour plus HTTP POST telemetry. Every 10 seconds the ESP32 POSTs a JSON
payload to `server.py` running on this machine:
```json
{"cycle": 23, "pos": 90, "uptime_s": 190, "rssi": -69, "heap": 214292}
```
Fields: sweep cycle count, current servo angle, uptime in seconds, WiFi signal
strength (dBm), free heap RAM (bytes). Heap stays flat — confirms no memory leak.

---

## OTA — how it works

1. Board boots, connects to `RDS1`, starts listening on UDP port 3232
2. `espota.py` sends an invite packet to the board IP
3. Board acknowledges, `espota.py` streams the `.bin`
4. Board writes new firmware to the OTA partition, reboots into it

**Rule:** every OTA-capable sketch must include WiFi + ArduinoOTA boilerplate
AND call `ArduinoOTA.handle()` in a tight loop (not buried inside long delays).
If you flash a sketch without OTA, you lose wireless access and need USB once
to restore it.

---

## Servo notes

- Uses `ESP32Servo` library, NOT the standard Arduino `Servo.h` (incompatible with ESP32 PWM)
- `myservo.attach(13, 500, 2400)` — pin 13, min pulse 500 µs, max 2400 µs
- `myservo.setPeriodHertz(50)` — standard 50 Hz servo signal
- Angle 0° = 500 µs pulse, 180° = 2400 µs pulse (calibrated to this servo)

---

## Known issues / gotchas

| Issue | Detail |
|-------|--------|
| 921600 baud drops | This board loses connection mid-flash at 921600. Use 460800 (set as default in Makefile). |
| OTA needs non-blocking loop | `delay()` in loop starves `ArduinoOTA.handle()`. Use `millis()` state machine for any sketch that must support OTA. |
| GPIO 2 = LED = boot strapping | GPIO 2 is also a boot strapping pin. Driving it LOW during boot can prevent flashing. If flashing fails, disconnect servo/LED, try again. |
| 5 GHz WiFi | ESP32 only supports 2.4 GHz. `RDS1` must be a 2.4 GHz network. |
| IP may change | Board gets IP from DHCP. If `make ota` fails, run `avahi-browse -rt _arduino._tcp` to get the current IP. |
| Arduino sketch dir rule | `arduino-builder` requires the `.ino` file to sit inside a folder with the exact same name. The Makefile handles this automatically. |

---

## Reading serial output

```bash
python3 -c "
import serial, time
s = serial.Serial('/dev/ttyUSB0', 115200, timeout=2)
deadline = time.time() + 20
while time.time() < deadline:
    line = s.readline().decode(errors='replace').strip()
    if line: print(line)
s.close()
"
```
Requires `python3-serial` (`sudo apt install python3-serial`).

---

## Adding a new sketch

```bash
make new SKETCH=my_sketch
# edit sketches/my_sketch/my_sketch.ino
make ota SKETCH=my_sketch IP=192.168.1.80   # or: make flash SKETCH=my_sketch
```

The template created by `make new` includes the servo boilerplate.
To also include OTA, copy the WiFi/ArduinoOTA block from `prog6_ota.ino`.

---

## ESP32 → computer: receiving data (HTTP POST)

The ESP32 can POST data back over WiFi using the `HTTPClient` library (built into
the ESP32 Arduino core — no extra install needed).

### How it works
1. ESP32 sends a JSON POST to a Flask server on this machine every N seconds
2. Flask server receives, parses, and prints the payload
3. No USB cable involved — fully wireless in both directions

### Running the server
```bash
cd ~/servo
python3 -u server.py
```
Output looks like:
```
[22:56:35]  cycle=   20  pos= 90°  uptime=  170s  rssi= -69 dBm  heap=214292 B
[22:56:46]  cycle=   21  pos= 98°  uptime=  180s  rssi= -68 dBm  heap=214292 B
```
The `-u` flag disables Python output buffering so lines appear immediately.

### ESP32 side (from prog10_telemetry)
```cpp
#include <HTTPClient.h>

void postTelemetry() {
  HTTPClient http;
  http.begin("http://192.168.1.3:5000/telemetry");
  http.addHeader("Content-Type", "application/json");
  String body = "{\"cycle\":" + String(cycle) + ",\"pos\":" + String(curPos) + ...}
  http.POST(body);
  http.end();
}
```
Call `postTelemetry()` from `loop()` on a `millis()` timer — never from inside a
`delay()`. The `http.end()` is important: without it the ESP32 leaks connections.

### This machine's IP
`192.168.1.3` — hardcoded in prog10. If this machine's IP changes:
```bash
ip route get 192.168.1.80 | grep -oP 'src \K\S+'
```
Then update `SERVER` in the sketch and reflash via OTA.

### Other data-back options (not yet implemented)
| Method | When to use |
|--------|-------------|
| Serial (USB) | Debugging only — needs cable |
| HTTP POST | Periodic telemetry — simplest, already working |
| MQTT | Real-time, multiple consumers, needs Mosquitto broker |
| WebSocket | Bidirectional real-time — send commands down, stream data up |

---

## Planned / not yet done

- Audio: passive buzzer on a free GPIO, `tone()` / `ledcWriteTone()` for notes
- Coordinate servo position + LED pattern + buzzer note in one rhythm
- WebSocket for bidirectional control (send servo position commands from PC)
