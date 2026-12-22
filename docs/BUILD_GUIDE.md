# Moonboy bench build guide - v0.22.0

*step-by-step bench prototype assembly. bench prototype: no case.*

Date: ____________

Firmware **0.22.0**. Nothing here has been run on a real board yet: anything marked [TO VERIFY] is unverified. Every fact, pin number, value and rule matches docs/BUILD.md, which stays the reference for facts and sources.

## Page 1: what you are building

You are building the Moonboy bench prototype: a Waveshare ESP32-S3-Touch-LCD-2.8 (SKU 27690) board, an 8-LED WS2812B ECO 5 V strip driven through an SN74AHCT125N level shifter on GPIO18, a 9-button set on an MCP23017 I2C expander at 0x20, a 3.7 V lithium battery on header J1, and an external MT3608 5 V boost module for the strip on battery power. No case in this round. Nothing here has been run on a real board yet: every number or behaviour not seen on a board carries [TO VERIFY]. docs/BUILD.md is the reference for facts and sources; this guide is the bench copy.

## Safety

* Lithium battery: use a protected 3.7 V LiPo with the correct MX1.25/PH1.25 plug and the right polarity for J1. Check it against the board before plugging in. Charge from USB-C; never leave it charging unattended; never use a damaged or swollen cell. Do not short the cell or its leads.
* LED strip (5 V): check polarity and 5 V twice before power; a reversed strip gets hot. Do not power a 5 V strip from 3V3 or directly from the battery rail (3.7-4.2 V); use USB 5 V (J8 pin 2 VBus) or the boost output.
* Boost module: set the output to 5.0 V with a multimeter BEFORE connecting the strip. Never connect strip 5 V to J8 pin 2 VBus and to the boost output at the same time. Never feed the boost input from USB VBus; it is battery-powered only.
* Common ground: the 5 V supply (or boost ground), the shifter, the strip and the board must share GND.

## STOP conditions

| | What you see | What to do |
|---|---|---|
| **STOP** | PSRAM reads 0 in the boot report, or diag page 6 says NONE FOUND. | The build is not configured for the 8 MB part. Nothing below this means anything until it is fixed. |
| **STOP** | Neither 0x1A nor 0x58 answers on the touch bus. | No touch controller. BOOT still works, so the board runs - but do not spend the day testing touch. |

## Step 1 - Check the kit

Tick off every part and tool before you start (docs/BUILD.md section 1). The case/enclosure is not part of this round.

| Have? | Qty | Part | Why |
|---|---|---|---|
| [ ] | 1 | Waveshare ESP32-S3-Touch-LCD-2.8 (SKU 27690) | The console: 240 x 320 ST7789, touch, PCM5101 DAC, amp, microSD, battery charger, native USB-C. Comes with the 2030 speaker |
| [ ] | 1 | WS2812B ECO strip, 5 V, 60 LEDs/m | The prototype uses an 8-LED segment (~13.3 cm). GRB, 800 kHz |
| [ ] | 1 | SN74AHCT125N quad bus buffer, DIP-14 | Shifts the 3.3 V LED data signal up to 5 V |
| [ ] | 1 | MT3608 5 V boost module (rated >= 1 A at 5 V) | 5 V for strip + shifter from the battery; set to 5.0 V with a multimeter before connecting the strip |
| [ ] | 1 | 3.7 V 1000 mAh lithium battery (loose on the bench) | Battery header J1 (one of two) |
| [ ] | 1 | MCP23017 I2C expander (breakout board) | Button expander at 0x20 on the shared I2C bus |
| [ ] | as needed | Buttons, 240-piece set | Active-low buttons to GND on the expander; no direct GPIO buttons on the prototype |
| [ ] | 1 | 0.1 uF ceramic capacitor (100 nF) | Decouples SN74AHCT125N VCC pin 14 to GND |
| [ ] | 1 | 100-1000 uF electrolytic capacitor (>= 6.3 V) | Bulk capacitor across strip 5 V and GND for LED current spikes |
| [ ] | 1 | 330-470 ohm resistor | Series resistor on the strip DIN data line |
| [ ] | 1 | 14-pin DIP socket | Holds the SN74AHCT125N without soldering the IC directly |
| [ ] | 1 | Perfboard or DIP-14 breakout | Mounts the shifter, resistor, capacitors and expander |
| [ ] | - | Hookup wire 22-24 AWG (red/black) and thin wire 26-30 AWG | Power/battery wiring and strip/expander wiring |
| [ ] | 1 | MX1.25 2-pin pigtail/connector pair | Battery plug for header J1 |
| [ ] | 1 | USB-C data cable | Flashing and native USB serial (no CH343P on SKU 27690) |
| [ ] | - | Heat-shrink tubing, Kapton tape, isopropyl alcohol + swabs | Insulate joints, hold wiring, clean flux |
| [ ] | 1 | SH1.0 12-pin cable (supplied with the board) | J8 break-out; the 12-pin interface is SH1.0-12P, not loose pin headers |
| [ ] | 1 | microSD card, FAT32, 8-32 GB | Optional for games; carts load from SD only |

TOOLS:

- [ ] Soldering iron with fine tip - strip pads, DIP socket pins, header and expander joints
- [ ] Solder (0.6 mm)
- [ ] Flux pen - helps solder the strip pads and header pins cleanly
- [ ] Desoldering wick + pump - correct a wrong joint without lifting pads
- [ ] Multimeter with continuity beep - check 5.0 V boost output before the strip, polarity and continuity
- [ ] Wire strippers - 22-30 AWG wire
- [ ] Side cutters - trim component leads and wire ends
- [ ] Tweezers - place small parts and hold wires
- [ ] Helping hands or a small vice
- [ ] USB power meter (optional) - read USB current draw against the section 4 budget

*Figure: Block diagram - not to scale - follows the wiring tables in docs/BUILD.md sections 2-4. No connector positions are drawn.*


## Step 2 - Inspect the board and measure it

Unpack the board and inspect it before fitting anything. Measure the board with calipers or a ruler: Waveshare lists 73.06 x 50.54 mm. Record what you actually measure. [TO VERIFY]

- [ ] Visual check: no bent pins, no bridges on the board, panel and touch glass intact, speaker in its socket
- [ ] Measured length (expected 73.06 mm) [TO VERIFY]: ______ mm
- [ ] Measured width (expected 50.54 mm) [TO VERIFY]: ______ mm
- [ ] Note the board version and silkscreen: ______________________

Source caveat: the schematic also shows alternate SD_D2/SD_D1 routes on IO15 and IO18. The wiki TF table lists SD_D1 and SD_D2 as NC, the wiki 12-pin table calls IO15/IO18 spare, and the demo mounts 1-bit SD; the firmware treats both as free. [TO VERIFY] if the card slot is ever put in a wider mode.

*Figure: Board outline diagram - not to scale - 73.06 x 50.54 mm expected (Waveshare wiki Specifications). Connector positions are not drawn because nobody has measured them.*

*Figure: Rendered from hardware/moonboy-shell-front.stl and hardware/moonboy-shell-back.stl - true dimensions. Front 140.00 x 72.00 x 13.00 mm; back 140.00 x 72.00 x 6.00 mm; overall shell face 140 x 72 mm (STL bounding box). Orthographic shaded views (front, back, side), flat-shaded from each triangle's face normal. The shell/case is not part of this bench round.*


## Step 3 - Flash firmware and first USB boot (nothing fitted)

Fit nothing yet: no LED strip, no button expander, no battery. The firmware works without them: BOOT = A, hold BOOT = START.

Build on any PC with ESP-IDF v5.5.x (the firmware is compiled with 5.5.6):

**Commands**

> cd firmware
> idf.py set-target esp32s3
> idf.py build
> idf.py -p <PORT> flash monitor

If flashing fails, hold BOOT, press RESET, try again. USB-C is native USB (GPIO19/20, no CH343P): check the port appears as a serial device. The console is on native USB Serial/JTAG (firmware/sdkconfig.defaults line 22, CONFIG_ESP_CONSOLE_USB_SERIAL_JTAG=y), not UART0. The BOOT button is GPIO0 (strap).

Boot report lines to write down:

| Result | Boot line |
|---|---|
| ____________ | Moonboy firmware 0.22.0   <- must match the build you just flashed |
| V1 / V2 | touch bus: CST328 at 0x1A (V1 board) OR CST3530 at 0x58 (V2 board)   <- circle which |
| ________ / ________ | PSRAM <n> free of <n>, internal <n> free   <- 0 means STOP |
| ____________ | SD card mounted: <name>   (or: no usable SD card (...)) |
| ____________ | ST7789 ready, landscape 320x240, orientation A |
| ____________ | I2S -> PCM5101 at <rate> Hz, data out on GPIO47, volume <n> |
| ____________ | I2C scan: expect 0x51 (RTC), 0x6B (IMU), 0x7E (Waveshare wiki lists as occupied), and 0x20 with the expander |
| ________ mV | battery <n> mV (multimeter ____ mV); battery power hold on / off |

*Figure: J8 12-pin multi-function header (SH1.0-12P) pinout - wiring accurate, from docs/BUILD.md section 2 (wiki Interface Description table and schematic J8).*


## Step 4 - microSD card and day-one carts

Format a microSD card (8-32 GB) as FAT32. Copy the day-one carts/ folder to the card root (so the card contains /carts/*.mbc); the firmware scans /sdcard/carts and ignores other folders. Insert the card before boot. Optional for board checks: the embedded DIAGNOSTICS cart works without a card, but games load from the SD card only.

- [ ] Card formatted FAT32 (8-32 GB)
- [ ] carts/ copied to the card root; /carts/*.mbc present
- [ ] DIAGNOSTICS (embedded) lists first; SD carts load; games are never built into firmware
- [ ] Day-one samples: slope and storm are SD samples, not embedded; games load from SD only, 5 MB max
- [ ] Card mounted before boot; launcher Settings > ABOUT shows SD CARD IN


## Step 5 - Battery, power key latch, charge LED check

Fit the battery LAST, after the USB-only board checks. Header J1 is MX1.25 2-pin (schematic footprint PH1.25 2P) for a 3.7 V lithium battery: schematic pin 1 is BAT (+), pin 2 is GND. Check the cell's plug wiring against the board before plugging it in - a reversed cell can vent or catch fire. [TO VERIFY] silkscreen polarity on the board in hand.

Charging is onboard hardware only: U1 ETA6098 charges from USB-C (up to 2.5 A, set by R7 82K). There is no software charge flag and no charging code. The red charge LED (LED1 via R6 3K) is on while charging and off when full; Waveshare notes its state is uncertain when no battery is connected. [TO VERIFY] the LED behaviour on the bench.

Black start on battery: hold the power key (GPIO6, Key_BAT, active low) while the board starts. The firmware follows Waveshare's demo PWR_Init (PWR_Key/PWR_Key.c lines 50-58): GPIO6 input, GPIO7 output low, wait 100 ms, and if GPIO6 is still low drive GPIO7 high to latch battery power. On USB the board is powered through D3 regardless of the key. This is a power hold only - no shutdown, long-press menu, sleep or deep-sleep. [TO VERIFY] on the board.

Battery voltage in the firmware: the boot log shows battery <n> mV; the diag cart's FACTS page shows BATTERY <n> mV or NOT PRESENT when the reading is 0. NOT PRESENT reflects a 0 reading only - with USB plugged in the charger node can read battery-like voltage with no cell fitted. Reading: GPIO8 / ADC1 channel 7 through R5 200K / R11 100K, adc_mv * 3.0 / 0.9945.

- [ ] Battery plug polarity checked against J1 (pin 1 = BAT +, pin 2 = GND) [TO VERIFY]: ______
- [ ] On battery: hold power key (GPIO6) while starting; board stays on after release (GPIO7 latches after 100 ms)
- [ ] On USB: board boots without the key
- [ ] Charge LED: red LED on while charging, off when full; no charge flag in software [TO VERIFY]
- [ ] Diag page 6 FACTS: BATTERY ____ mV or NOT PRESENT (multimeter ____ mV)
- [ ] Battery reading vs multimeter recorded [TO VERIFY]: firmware ______ mV / meter ______ mV

*Figure: Battery and power-key wiring block diagram - not to scale - follows docs/BUILD.md sections 2 and 6 and the Waveshare schematic (J1 MX1.25 2-pin: pin 1 BAT +, pin 2 GND; GPIO6 Key_BAT, GPIO7 BAT_Control).*


## Step 6 - Buttons: MCP23017 expander at 0x20

Director ruling 2026-12-19 (UTC): fit the MCP23017 I2C expander at 0x20 for a full button set. No direct-wired buttons on the prototype, and no spare GPIO is spent on buttons (GPIO15, GPIO43 and GPIO44 stay free; UART0 stays on GPIO43/44). The expander sits on the shared I2C bus (GPIO10/11), which also carries the RTC and IMU.

| MCP23017 pin | Connect to |
|---|---|
| VDD | 3V3 (12-pin header J8 pin 6) |
| VSS / GND | GND (board GND) |
| SDA | GPIO11 (J8 pin 8, shared I2C) |
| SCL | GPIO10 (J8 pin 7, shared I2C) |
| A0, A1, A2 | GND (sets address 0x20) |
| RESET | high (3V3) - the MCP23017 RESET pin must be externally biased (Microchip DS20001952 pin 18); on a bare chip tie it to 3V3. Check whether the breakout has its own pull-up [TO VERIFY] |
| GPA0..GPA6, GPB0, GPB1 | buttons (see map below) |
| INT, GPA7, GPB2..GPB7 | leave unconnected |

The firmware probes I2C_ADDR_MCP23017 = 0x20 (firmware/main/hal.h line 60; probe at firmware/main/hal_buttons.c line 31) and sets both ports as inputs with the MCP23017 internal pull-ups enabled (GPPUA/GPPUB = 0xFF, hal_buttons.c lines 32-39). No external pull-up resistors are needed. Each button is wired active-low: switch between the expander pin and GND.

| Button | MCP23017 pin | Bit |
|---|---|---|
| Up | GPA0 | 0x01 of GPIOA |
| Down | GPA1 | 0x02 of GPIOA |
| Left | GPA2 | 0x04 of GPIOA |
| Right | GPA3 | 0x08 of GPIOA |
| A | GPA4 | 0x10 of GPIOA |
| B | GPA5 | 0x20 of GPIOA |
| X | GPA6 | 0x40 of GPIOA |
| Y | GPB0 | 0x01 of GPIOB |
| START | GPB1 | 0x02 of GPIOB |

This is 9 buttons: D-pad 4 + A, B, X, Y, START. The console has no SELECT button. Without the expander the firmware logs "no button expander at 0x20: BOOT button acts as A" and BOOT (GPIO0) still starts a cart and hold-BOOT stands in for START.

- [ ] Address A0, A1, A2 tied to GND (address 0x20)
- [ ] RESET tied to 3V3 (or breakout pull-up confirmed) [TO VERIFY]: ______
- [ ] Boot log: MCP23017 button expander found at 0x20
- [ ] Diag page 2 BUTTONS: every one of the 9 boxes lights; X and Y change the page; START held 3 s leaves
- [ ] No external pull-up resistors fitted (internal pull-ups enabled by firmware)

*Figure: I2C bus map - wiring accurate, from docs/BUILD.md section 2 and section 3 (shared bus GPIO11 SDA / GPIO10 SCL: RTC 0x51, IMU 0x6B, MCP23017 0x20; touch on its own bus, CST328 0x1A or CST3530 0x58).*

*Figure: MCP23017 button wiring - wiring accurate, from docs/BUILD.md section 3 (all nine switches to GND, RESET to 3V3, A0/A1/A2 to GND, internal pull-ups noted).*


## Step 7 - LED strip: cut 8 LEDs (~13.3 cm) at a marked pad

The prototype uses an 8-LED segment of a WS2812B ECO strip (5 V, 60 LEDs/m). 60 LEDs/m means about 16.7 mm per LED; the 8-LED segment is about 133 mm (13.3 cm). [TO VERIFY] the actual pitch and cut marks on the spool.

Cut only at the marked copper pad between two LEDs, in the direction of the arrow printed on the strip. Cutting through a pad or between the wrong pads kills the chain. Data flows DIN -> DOUT: the controller connects to the DIN end of the segment; DOUT is the end that feeds the next LED. Mark the DIN end before cutting. Tin the 5 V, GND and DIN pads first, then solder the wires. Keep heat short - the ECO strip is flexible PCB.

- [ ] DIN end marked before cutting: ______
- [ ] Measured LED pitch (nominal 16.7 mm) [TO VERIFY]: ______ mm
- [ ] Measured 8-LED segment length (expected ~133 mm) [TO VERIFY]: ______ mm
- [ ] Cut at a marked copper pad between LEDs (not through a pad)
- [ ] 5 V, GND and DIN pads tinned; 5 V to 5 V, GND to GND, DIN through 330-470 ohm to SN74AHCT125N pin 3
- [ ] DOUT left unconnected on this single segment
- [ ] Polarity and 5 V double-checked before power

*Figure: WS2812B ECO strip cut diagram - schematic, not a photograph - 8 LEDs at about 16.7 mm pitch = about 133 mm (13.3 cm), data direction DIN -> DOUT, cut at the marked pad. Nominal pitch is [TO VERIFY] on the spool.*


## Step 8 - The SN74AHCT125N shifter on its DIP-14 socket

Fit the 14-pin DIP socket on the perfboard and insert the SN74AHCT125N. Only one gate is used. VCC must be 5 V: 3.3 V is below the AHCT125's 4.5 V minimum. Unused inputs must be held at VCC or GND. WS2812B data input high threshold is VIH = 0.7 x VDD: at 5 V that is 3.5 V (VIL = 0.3 x VDD = 1.5 V); a 3.3 V GPIO is below 3.5 V, so the SN74AHCT125N gives the 5 V push.

| Pin | Name | Connect to |
|---|---|---|
| 1 | 1OE | GND (gate 1 always enabled) |
| 2 | 1A | GPIO18 (12-pin header pin 11) |
| 3 | 1Y | 330-470 ohm series resistor -> strip DIN |
| 4 | 2OE | VCC (gate 2 disabled) |
| 5 | 2A | GND |
| 6 | 2Y | not connected |
| 7 | GND | common ground (board, strip, 5 V source) |
| 8 | 3Y | not connected |
| 9 | 3A | GND |
| 10 | 3OE | VCC |
| 11 | 4Y | not connected |
| 12 | 4A | GND |
| 13 | 4OE | VCC |
| 14 | VCC | 5 V - the same 5 V rail that feeds the strip; 100 nF decoupling to GND close to this pin |

Add the 0.1 uF ceramic capacitor (100 nF) from VCC pin 14 to GND close to the pin. Add the 330-470 ohm resistor between pin 3 (1Y) and strip DIN. Add the 100-1000 uF electrolytic capacitor (>= 6.3 V) across strip 5 V and GND close to the strip as a bulk capacitor for LED current spikes.

- [ ] DIP-14 socket fitted; SN74AHCT125N seated with pin 1 orientation checked
- [ ] Pin 1 (1OE) to GND; pin 2 (1A) to GPIO18 (J8 pin 11)
- [ ] Pin 3 (1Y) -> 330-470 ohm -> strip DIN
- [ ] Pins 4/10/13 (2OE/3OE/4OE) to VCC; pins 5/9/12 (2A/3A/4A) to GND; pins 6/8/11 (2Y/3Y/4Y) not connected
- [ ] Pin 14 (VCC) to the same 5 V rail as the strip; pin 7 (GND) to common ground
- [ ] 0.1 uF decoupling capacitor across pin 14 and GND, close to the pin
- [ ] 100-1000 uF bulk capacitor across strip 5 V and GND, close to the strip

*Figure: SN74AHCT125N DIP-14 shifter - wiring accurate, every pin from docs/BUILD.md section 4.*


## Step 9 - 5 V power: set the MT3608 to 5.0 V BEFORE connecting the strip

Mandatory first step: set the boost output to 5.0 V with a multimeter BEFORE connecting the strip. Connect the battery to the boost input (battery + to IN+, battery - to IN-), put the multimeter on boost OUT+ / OUT-, and adjust the trimpot until it reads 5.0 V. Do not connect the strip until this is done. Boost rated >= 1 A at 5 V.

There is no boost converter on the board: U1 ETA6098 is a 5 V-input switching Li-ion charger only. 12-pin header pin 2 (VBus) is the net USB_5V, straight from the USB-C connector: USB-only. On battery-only power it is 0 V. The battery path through Q1/Q2 AO3401 and VCC feeds the 3.3 V LDO and, through R8 0R, the 5V_PCM rail; on battery VCC and 5V_PCM sit at about the cell voltage 3.7-4.2 V, not 5 V.

Two power configurations - never both at once:

* USB-powered: J8 pin 2 VBus (USB 5 V only) -> strip 5 V and SN74AHCT125N pin 14; common ground. Use this when the board is on USB.
* Battery-powered: battery -> boost IN; boost OUT 5.0 V -> strip 5 V and SN74AHCT125N pin 14; common ground. Use this when the board is on battery (USB not connected).

**What NOT to do**

> Never connect the strip 5 V (or SN74AHCT125N pin 14) to J8 pin 2 VBus and to the boost output at the same time. Two 5 V sources tied together can fight and damage the boost or the USB source.
> Never feed the boost input from J8 pin 2 VBus or USB 5 V. The boost input is the battery (J1 / battery connector) only.
> Never connect 3V3 or the raw battery rail (3.7-4.2 V) directly to the strip or to SN74AHCT125N pin 14.

Strip current budget (8 LEDs, ~13.3 cm). Assumed worst case: 60 mA per LED at full white (WS2812B datasheet / Adafruit NeoPixel guide). The BTF-Lighting WS2812B-ECO listing gives about 36.7 mA per LED; mixed animation averages about 20 mA per LED.

| 8 LEDs | Current |
|---|---|
| 60 mA/LED (size the supply) | 0.48 A |
| 36.7 mA/LED (ECO listing) | 0.29 A |
| 20 mA/LED (mixed animation) | 0.16 A |
| 60 mA/LED with firmware cap 128/255 | 0.24 A |

Firmware brightness cap default is 128 of 255 (CONFIG_MB_LED_BRIGHTNESS_CAP), which halves the per-channel duty; the last row is the worst case with that cap. On a 500 mA USB 2.0 port, use the firmware cap 128 (0.24 A leaves margin for the board); at full white 0.48 A leaves ~20 mA for the board - do not run a full-white test on a 500 mA port. [TO VERIFY] board draw. A USB source rated 1.5 A or more covers 8 LEDs at full white. Battery with the boost (rated >= 1 A at 5 V) covers 8 LEDs at full white; the current drawn from the battery is higher than the 5 V output current (boost conversion; not measured) [TO VERIFY]. Battery without the boost: no 5 V rail on the board; the strip does not run.

Firmware drives 8 LEDs: MB_NUM_LEDS is 8 (core/mb_config.h; Director ruling Round 30, 2026-12-19 UTC); led(i, r, g, b) accepts indices 0..7 and ledall(r, g, b) sets all eight. [TO VERIFY] on hardware.

- [ ] Boost output set to 5.0 V with a multimeter BEFORE connecting the strip (measured: ______ V)
- [ ] Choose ONE configuration: [ ] USB (J8 pin 2 VBus)  [ ] Battery (battery -> boost IN -> boost OUT 5.0 V)
- [ ] Other source disconnected or switched off before connecting
- [ ] Strip 5 V and SN74AHCT125N pin 14 connected to the chosen 5 V source only
- [ ] Common ground: board GND, shifter pin 7, strip GND, and the 5 V source GND (boost GND on battery)
- [ ] Boost IN fed from the battery only (never from VBus / USB 5 V)
- [ ] Measured LED current at cap 128 and full white [TO VERIFY]: ______ mA
- [ ] Boost battery input current measured [TO VERIFY]: ______ mA

*Figure: LED data path and the two 5 V power paths - wiring accurate, from docs/BUILD.md section 4; NEVER BOTH warning drawn on the figure.*


## Step 10 - Final check, self-test gate and send-back

Run the device self-test gate in docs/SELFTEST_GATE.md: one pass/fail checklist covering screen, touch, buttons, LED strip, sound, SD, PSRAM STOP, IMU/RTC scan and battery. Emulator-covered rows have named tests; rows that need the board are marked HARDWARE-DAY. A row with neither is listed under Gaps and is not given invented coverage.

Items still marked [TO VERIFY] and needing the physical board or parts (docs/BUILD.md section 8):

* [TO VERIFY] 1. Board dimensions: expected 73.06 x 50.54 mm - measure and record.
* [TO VERIFY] 2. Board current draw: USB and battery draw against the section 4 current budget.
* [TO VERIFY] 3. Battery reading: compare battery <n> mV with a multimeter at the cell.
* [TO VERIFY] 4. Actual LED current: measure the 8-LED strip at cap 128 and full white.
* [TO VERIFY] 5. Boost battery input current: higher than the 5 V output current (efficiency not measured).
* [TO VERIFY] 6. MCP23017 RESET: confirm whether the breakout has its own pull-up; tie RESET high.
* [TO VERIFY] 7. Strip spool: actual LED pitch (nominal 16.7 mm) and cut-pad markings/silkscreen.
* [TO VERIFY] 8. Battery plug polarity: check the cell's plug wiring against J1 and the board silkscreen.
* [TO VERIFY] 9. Charge LED: on while charging, off when full, including with no battery fitted.
* [TO VERIFY] 10. Battery-only boot: hold the power key to latch power; confirm it stays on.
* [TO VERIFY] 11. Firmware drives all 8 LEDs on the real strip (indices 0..7).
* [TO VERIFY] 12. SD alternate labels: IO15/IO18 show SD_D2/SD_D1 in the schematic; confirm the card slot stays in 1-bit mode if ever put in a wider mode.

**Send back**

> Serial log from reset, this page with notes, photo of diag page 6 FACTS, measured board size.

Long form and sources: docs/BUILD.md. Self-test gate: docs/SELFTEST_GATE.md. Printable one-page bring-up: docs/BRINGUP_ONE_PAGE.md. Running open items: docs/BUILD_READINESS_OPEN.md.

- [ ] Self-test gate rows checked and results recorded (docs/SELFTEST_GATE.md)
- [ ] All [TO VERIFY] measurements recorded on this guide
- [ ] Send-back pack gathered: serial log, notes, diag page 6 photo, measured board size

---

Figures are drawn by tools/make_build_guide.py with reportlab vector drawing. Wiring and topology diagrams are accurate by construction from docs/BUILD.md; diagrams labelled 'not to scale' show topology only. The shell views are rendered from the real STL triangles in hardware/ (true dimensions). No figure is a photograph.

