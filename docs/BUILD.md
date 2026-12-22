# Building a Moonboy — bench prototype

**Status: bench build only, no case in this round. Nothing here has been run on real hardware
yet.** Every number or behaviour that has not been seen on a board is marked **[TO VERIFY]**.
The console is a Waveshare **ESP32-S3-Touch-LCD-2.8, SKU 27690**: 240 x 320 ST7789 screen,
CST328 touch at 0x1A (V2 boards carry a CST3530 at 0x58; the firmware probes for both).

This page replaces the old build notes. Corrections from the board's own wiki,
schematic and demo code are built in; where those sources disagree, the disagreement is stated.

**Device self-test gate:** the single pass/fail checklist the bench runs is
`docs/SELFTEST_GATE.md`. **Bench build guide (printable, step by step, with figures):**
`docs/BUILD_GUIDE.md` (PDF: `docs/BUILD_GUIDE.pdf`).

**Sources used for the pin map and power claims** (retrieved 2026-12-19 UTC):

* Waveshare docs: <https://docs.waveshare.com/ESP32-S3-Touch-LCD-2.8> and the wiki page
  <https://www.waveshare.com/wiki/ESP32-S3-Touch-LCD-2.8> ("Interface Description" and
  "Internal Hardware Connection" tables, version note, dimensions).
* Official schematic, page 1:
  <https://files.waveshare.com/wiki/ESP32-S3-Touch-LCD-2.8/ESP32-S3-Touch-LCD-2.8.pdf>.
* Official demo zip (V1):
  <https://files.waveshare.com/wiki/ESP32-S3-Touch-LCD-2.8/ESP32-S3-Touch-LCD-2.8-Demo.zip>.
  Files below are under the ESP-IDF demo's `main/` folder.
* Component datasheets: TI SNx4AHCT125, Worldsemi WS2812B, ETA6098; Adafruit NeoPixel guide
  for the 60 mA/LED worst case.

---

## 1. What you build (this prototype)

| Part | Qty | Why |
|---|---|---|
| Waveshare ESP32-S3-Touch-LCD-2.8 (**SKU 27690**) | 1 | The console. 240 x 320 ST7789, touch, PCM5101 DAC, amp, microSD, battery charger, native USB-C. Comes with the 2030 speaker |
| WS2812B **ECO** strip, 5 V, 60 LEDs/m, cuttable every LED | 1 spool | The prototype uses an **8-LED segment (~13.3 cm)** cut from it. (GRB, 800 kHz) |
| **SN74AHCT125N** quad bus buffer, DIP-14 | 1 | Shifts the 3.3 V LED data signal up to 5 V |
| **MT3608** 5 V boost module (or similar; rated >= 1 A at 5 V) | 1 | 5 V for the strip + SN74AHCT125N from the battery; set to 5.0 V with a multimeter before connecting the strip (§4) |
| 3.7 V 1000 mAh lithium battery (loose on the bench, no case) | 1 (of 2) | Battery header J1 |
| **MCP23017** I2C expander (breakout board) | 1 | Button expander at 0x20 on the shared I2C bus (§3) |
| Buttons, 240-piece set | as needed | Active-low buttons to GND on the expander; no direct GPIO buttons on the prototype (§3) |
| 0.1 uF ceramic capacitor (100 nF) | 1 | Decouples SN74AHCT125N VCC pin 14 to GND (§4) |
| 100-1000 uF electrolytic capacitor (>= 6.3 V) | 1 | Bulk capacitor across strip 5 V and GND for LED current spikes (Round 31) |
| 330-470 ohm resistor | 1 | Series resistor on the strip DIN data line (§4) |
| 14-pin DIP socket | 1 | Holds the SN74AHCT125N without soldering the IC directly |
| Perfboard or DIP-14 breakout | 1 | Mounts the shifter, resistor, capacitors and expander |
| Hookup wire 22-24 AWG (red/black) and thin wire 26-30 AWG | - | Power/battery wiring and strip/expander wiring |
| MX1.25 2-pin pigtail/connector pair | 1 | Battery plug for header J1 (§6) |
| USB-C data cable | 1 | Flashing and native USB serial (no CH343P on SKU 27690) |
| Heat-shrink tubing, Kapton tape, isopropyl alcohol + swabs | - | Insulate joints, hold wiring, clean flux |
| SH1.0 12-pin cable (supplied with the board; spare if lost) | 1 | J8 break-out; the board's 12-pin interface is an SH1.0 connector, not loose pin headers (Waveshare product page: "SH1.0 12PIN header"; package list includes an SH1.0 12PIN cable ~100 mm) |
| microSD card, FAT32, 8-32 GB | 1 | Optional for games; carts load from SD only |

### Kit checklist - tick off on the bench before you start

**PARTS TO BUY**

- [ ] Waveshare ESP32-S3-Touch-LCD-2.8 (SKU 27690, with 2030 speaker) - the console.
- [ ] WS2812B ECO 5 V strip, 60 LEDs/m, one spool - cut the 8-LED prototype segment (~13.3 cm), §5.
- [ ] SN74AHCT125N quad bus buffer, DIP-14 - shifts the 3.3 V LED data signal up to 5 V, §4.
- [ ] MT3608 5 V boost module (rated >= 1 A at 5 V) - 5 V for the strip and shifter from the battery; set to 5.0 V before connecting the strip, §4.
- [ ] MCP23017 I2C expander breakout - button expander at 0x20, A0/A1/A2 to GND, §3.
- [ ] 0.1 uF ceramic capacitor (100 nF) - decouples SN74AHCT125N VCC pin 14 to GND, §4.
- [ ] 100-1000 uF electrolytic capacitor (>= 6.3 V) - bulk capacitor across strip 5 V and GND, §4.
- [ ] 330-470 ohm resistor - series resistor on the strip DIN data line, §4.
- [ ] 14-pin DIP socket - lets you fit the SN74AHCT125N without soldering the IC directly.
- [ ] Perfboard or DIP-14 breakout - mounting and wiring for the shifter, resistor, capacitors and expander.
- [ ] Buttons, 240-piece set (as needed) - active-low buttons to GND on the expander, §3.
- [ ] 3.7 V 1000 mAh lithium battery (one of the two) - bench power, fitted last, §6.
- [ ] MX1.25 2-pin pigtail/connector pair - battery plug for header J1; check pin 1 = BAT +, pin 2 = GND, §6.
- [ ] Hookup wire 22-24 AWG (red/black) - 5 V, GND and battery wiring.
- [ ] Thin wire 26-30 AWG - LED strip pads and expander button wiring.
- [ ] microSD card (8-32 GB, FAT32) - carts load from SD only; optional for board checks.
- [ ] USB-C data cable - flashing and native USB serial.
- [ ] Heat-shrink tubing - insulate soldered joints and connectors.
- [ ] Kapton tape - hold the strip and wiring without shorting pads.
- [ ] Isopropyl alcohol + swabs - clean flux from the board and joints.
- [ ] SH1.0 12-pin cable (supplied with the board; spare if lost) - J8 break-out for VBus, GND, 3V3, GPIO18 and SDA/SCL; the interface is SH1.0-12P, not loose pin headers.

**TOOLS**

- [ ] Soldering iron with fine tip - strip pads, DIP socket pins, header and expander joints.
- [ ] Solder (0.6 mm) - small electronic joints.
- [ ] Flux pen - helps solder the strip pads and header pins cleanly.
- [ ] Desoldering wick + pump - correct a wrong joint without lifting pads.
- [ ] Multimeter with continuity beep - check 5.0 V boost output before the strip, polarity and continuity.
- [ ] Wire strippers - clean wire ends for 22-30 AWG wire.
- [ ] Side cutters - trim component leads and wire ends.
- [ ] Tweezers - place small parts and hold wires.
- [ ] Helping hands or a small vice - hold the board or strip while soldering.
- [ ] USB power meter (optional) - read USB current draw against the §4 current budget.

The case/enclosure is **not** part of this round. The board does **not** make 5 V from the
battery: the strip runs from USB 5 V (J8 pin 2 VBus) or, on battery, from the external 5 V
boost module (set to 5.0 V, rated >= 1 A). See §4.

---

## 2. Pin map for SKU 27690

[TO VERIFY] means the source is documented but has not been measured on the board in hand.

| Function | Signal | GPIO | Source |
|---|---|---|---|
| **ST7789 LCD** (SPI) | MOSI | **45** | schematic page 1 LCD table; wiki LCD table; demo `LCD_Driver/ST7789.h` line 27 |
| | SCLK | **40** | same, line 28 |
| | CS | **42** | same, line 29 |
| | DC | **41** | same, line 30 |
| | RST | **39** | same, line 31 |
| | Backlight | **5** | same, line 32 (clean timer / LEDC drive) |
| | MISO | NC | demo `ST7789.h` line 26; panel is write-only |
| | Panel | 240 x 320 | demo `ST7789.h` lines 34-35 (driven sideways as 320 x 240) |
| **Touch CST328** (own I2C bus) | SDA | **1** | demo `Touch_Driver/CST328.h` line 45; wiki LCD table `TP_SDA` |
| | SCL | **3** | demo `CST328.h` line 44 |
| | INT | **4** | demo `CST328.h` line 46; wiki `TP_INT` |
| | RST | **2** | demo `CST328.h` line 47; wiki `TP_RST` |
| | Address | **0x1A** | demo `CST328.h` line 12. V2 boards (CST3530) use **0x58**; firmware probes both |
| **QMI8658 IMU** | SDA | **11** | wiki QMI table; demo `I2C_Driver/I2C_Driver.h` line 12 |
| | SCL | **10** | wiki QMI table; demo `I2C_Driver.h` line 11 |
| | INT1 | **13** | wiki QMI table (not used by the firmware) |
| | INT2 | **12** | wiki QMI table (not used by the firmware) |
| | Address | **0x6B** | demo `QMI8658/QMI8658.h` line 6 |
| **PCF85063 RTC** | SDA / SCL | **11 / 10** | wiki RTC table (shared bus) |
| | INT | **9** | wiki RTC table (not used by the firmware) |
| | Address | **0x51** | demo `PCF85063/PCF85063.h` line 7 |
| | RTC battery header | J7, SH1.0-2P | schematic page 1: pin 1 to D5 B5819WS / C19 1 uF, pin 2 to GND |
| **microSD (TF)** | CLK | **14** | wiki TF Card table; demo `SD_Card/SD_MMC.h` line 16 |
| | CMD (MOSI) | **17** | wiki TF Card table; demo `SD_MMC.h` line 17 |
| | D0 (MISO) | **16** | wiki TF Card table; demo `SD_MMC.h` line 18 |
| | D1 / D2 | NC | wiki TF Card table; demo `SD_MMC.h` lines 19-20 (`-1`) |
| | D3 / CS | **21** | wiki TF Card table; demo `SD_MMC.h` line 23; unused: firmware mounts **1-bit SD** |
| **PCM5101 audio** (I2S) | BCLK | **48** | wiki Speaker table; demo `Audio_Driver/PCM5101.h` line 14 |
| | LRCK | **38** | wiki Speaker table; demo `PCM5101.h` line 16 |
| | DOUT | **47** | wiki Speaker table; demo `PCM5101.h` line 17 |
| | MCLK | NC | demo `PCM5101.h` line 15 |
| **Amplifier** APA2068 (U7) | Inputs | from PCM5101 OUTL/OUTR | schematic page 1; outputs on J9 4-pin speaker header (LOUT-, LOUT+, ROUT+, ROUT-) |
| | Enable/mute | none to the MCU | schematic: MUTE/SD sit on a fixed R36 10K / R46 1K divider |
| **Volume knob** | analogue | **not a GPIO** | schematic: the knob sets the APA2068 VOLUME pin 7 (pin 8 tied to GND) |
| **Power key** | Key_BAT (active low) | **6** | demo `PWR_Key/PWR_Key.h` line 4; schematic net `Key_BAT` |
| **Power hold** | BAT_Control | **7** | demo `PWR_Key/PWR_Key.h` line 5; schematic net `BAT_Control` |
| **Battery voltage** | BAT_ADC (ADC1 ch 7) | **8** | schematic: R5 200K / R11 100K divider, C6 100 nF; demo `BAT_Driver/BAT_Driver.h` lines 13-14 and 16; formula `BAT_Driver.c` line 113 |
| **USB-C** (native USB) | D- / D+ | **19 / 20** | schematic Type-C to ESP32; wiki 12-pin table |
| **UART0** | TXD / RXD | **43 / 44** | wiki Interface Description; schematic. 4-pin UART header and 12-pin header pins 9-10 |
| **Boot button** | BOOT (strap) | **0** | schematic GPIO table; firmware `firmware/main/hal.h` |

### 12-pin multi-function header (J8, SH1.0-12P)

Source: wiki "Interface Description" table and schematic J8.

| Pin | Label | Function |
|---|---|---|
| 1 | GND | Ground |
| 2 | VBus | **USB 5 V only** — see §4 |
| 3 | D- | GPIO19 / USB D- |
| 4 | D+ | GPIO20 / USB D+ |
| 5 | GND | Ground |
| 6 | 3V3 | 3.3 V output (max 800 mA from the ME6217 LDO, shared with the board) |
| 7 | SCL | GPIO10 — I2C only, not a regular GPIO |
| 8 | SDA | GPIO11 — I2C only, not a regular GPIO |
| 9 | TXD | GPIO43 / UART0 TX — or a regular GPIO |
| 10 | RXD | GPIO44 / UART0 RX — or a regular GPIO |
| 11 | IO18 | **GPIO18 — used for LED data in this build** |
| 12 | IO15 | **GPIO15 — free** |

There is **no CH343P** on SKU 27690; USB-C is wired straight to the ESP32-S3's native USB
(GPIO19/20). The CH343P belongs to the 2.8C board. **Console route (closed from source):**
`firmware/sdkconfig.defaults` line 22 sets `CONFIG_ESP_CONSOLE_USB_SERIAL_JTAG=y`, so logs and
the console appear on USB-C (native USB Serial/JTAG, GPIO19/20), not on the UART0 header.

### Truly free pins

After the LED data line takes **GPIO18**, the free pins are:

* **GPIO15** — 12-pin header pin 12.
* **GPIO43 / GPIO44** — TXD/RXD on the 12-pin header pins 9-10 and the 4-pin UART header.
  They are "UART transmit/receive data or as GPIO" in the wiki table, so they work as ordinary
  GPIO. The cost is the UART0 header: no boot log or UART console on those pins, and any
  external UART wiring must be removed. Because this board has no CH343P, USB-C native USB
  (GPIO19/20) is unaffected. If a bridge chip *were* on those lines (as on the 2.8C), it would
  drive GPIO44 and listen on GPIO43, so the bridge and any external circuit would fight over
  the pins; that does not apply here.
* GPIO19/20 are on the header but are the native USB pair — using them as GPIO gives up USB-C.
* GPIO10/11 are I2C-only per the wiki and cannot be regular GPIO.
* Not spare: 0 (BOOT), 6/7 (power), 8 (battery ADC), 9 (RTC INT), 12/13 (IMU INT),
  14/16/17/21 (SD), 1-5 (touch/LCD), 38/47/48 (audio), 39-42/45/46 (LCD).
* Source caveat: the schematic GPIO table also shows alternate SD_D2 / SD_D1 routes on IO15
  and IO18. The wiki TF table lists SD_D1 and SD_D2 as **NC**, the wiki 12-pin table calls
  IO15/IO18 "spare pinout", and the demo mounts 1-bit SD (`SD_MMC.h` lines 19-20). The
  firmware therefore treats both as free. [TO VERIFY] on the real board if the card slot is
  ever put in a wider mode.

---

## 3. Buttons — MCP23017 expander at 0x20 (DECIDED Round 30)

**Director ruling 2026-12-19 (UTC): fit the MCP23017 I2C expander at 0x20 for a full button
set. No direct-wired buttons on the prototype.** No spare GPIO is spent on buttons: GPIO15,
GPIO43 and GPIO44 stay free, and the UART0 console stays on GPIO43/44.

### Wiring

The expander sits on the shared I2C bus (GPIO10/11), which also carries the RTC and IMU:

| MCP23017 pin | Connect to |
|---|---|
| VDD | **3V3** (12-pin header J8 pin 6) |
| VSS / GND | **GND** (board GND) |
| SDA | **GPIO11** (J8 pin 8, shared I2C) |
| SCL | **GPIO10** (J8 pin 7, shared I2C) |
| A0, A1, A2 | **GND** (sets address 0x20) |
| RESET | high (3V3) — the MCP23017 RESET pin **must be externally biased** (Microchip DS20001952 pin 18); on a bare chip tie it to 3V3. Check whether the breakout has its own pull-up [TO VERIFY] |
| GPA0..GPA6, GPB0, GPB1 | buttons (see map below) |
| INT, GPA7, GPB2..GPB7 | leave unconnected |

The firmware probes `I2C_ADDR_MCP23017` = **0x20** (`firmware/main/hal.h` line 60; probe at
`firmware/main/hal_buttons.c` line 31) and sets both ports as inputs with the **MCP23017
internal pull-ups enabled** (`GPPUA`/`GPPUB` = 0xFF, `hal_buttons.c` lines 32-39). **No
external pull-up resistors are needed.** Each button is wired **active-low: switch between
the expander pin and GND**.

### Button map — follow the firmware

The firmware's fixed map (`firmware/main/mb_fw_pure.c` lines 55-68) is:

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

This is 9 buttons: D-pad 4 + A, B, X, Y, START. The console has **no SELECT** button
(`CONSTITUTION.md`; `core/mb_config.h`: "Moonboy has no SELECT button: D-pad, A, B, X, Y,
START"). That differs from the 8-button proposal (D-pad, A, B, START, SELECT): follow the
firmware map above. The Director can adjust the **button labels** (which physical button
you wire to which pin), but the mapping is fixed in firmware and no firmware change is made
in this round. Unused pins: GPA7 and GPB2..GPB7.

### Firmware coverage check (Round 30 Task 2)

Confirmed in the source, no gap found:

* **Both 8-bit ports read (16 bits):** `hal_buttons_read()` reads GPIOA (0x12) and GPIOB
  (0x13) and combines both through `mbfw_buttons_from_mcp(a, b)` (`hal_buttons.c` lines
  45-52; two byte reads, not one 16-bit transaction). Only the 9 map bits above are used.
* **Internal pull-ups enabled:** `GPPUA`/`GPPUB` = 0xFF in `hal_buttons_init()`
  (`hal_buttons.c` lines 32-39).
* **Startup I2C scan:** `hardware_report()` scans 0x08..0x77 and labels 0x51 as the RTC
  (expected), 0x6A/0x6B as the IMU (expected) and 0x20 as "(MCP23017 button expander,
  ours)" only when it answers (`firmware/main/main.c` lines 75-89). It does not fail when
  0x20 is absent.
* **Fallback:** without the expander the firmware logs "no button expander at 0x20: BOOT
  button acts as A" (`hal_buttons.c` lines 40-41); BOOT (GPIO0) still starts a cart and
  hold-BOOT stands in for START.

---

## 4. LED data path and 5 V power

```
Data path (always):
GPIO18 (J8 pin 11) ──► SN74AHCT125N 1A (pin 2)
                       SN74AHCT125N 1Y (pin 3) ──► 330-470 Ω ──► strip DIN

Power path (choose ONE - never connect both):
 USB:     J8 pin 2 VBus (USB 5 V only) ──► strip 5 V and SN74AHCT125N VCC (pin 14)
 Battery: battery (J1 / battery connector) ──► MT3608 boost IN;
          boost OUT 5.0 V ──► strip 5 V and SN74AHCT125N VCC (pin 14)

GND common: board GND, shifter pin 7, strip GND, and the 5 V source GND (boost GND on battery)
```

### Why a level shifter

* WS2812B data input high threshold is **VIH = 0.7 x VDD**: at 5 V that is **3.5 V**
  (VIL = 0.3 x VDD = 1.5 V). Source: Worldsemi WS2812B datasheet. A 3.3 V GPIO is below
  3.5 V, so the ECO strip gets the 5 V push from the SN74AHCT125N.
* SN74AHCT125N: recommended VCC **4.5-5.5 V**; input VIH **2 V** min (TTL compatible), so a
  3.3 V output drives it. Unused inputs must be held at VCC or GND. Source: TI SNx4AHCT125
  datasheet.
* A 3.3 V LED data arrangement is **not** this build; the ECO strip is 5 V only.

### SN74AHCT125N wiring (DIP-14, exact pins)

| Pin | Name | Connect to |
|---|---|---|
| 1 | 1OE | **GND** (gate 1 always enabled) |
| 2 | 1A | **GPIO18** (12-pin header pin 11) |
| 3 | 1Y | **330-470 Ω series resistor** -> strip DIN |
| 4 | 2OE | VCC (gate 2 disabled) |
| 5 | 2A | GND |
| 6 | 2Y | not connected |
| 7 | GND | **common ground** (board, strip, 5 V source) |
| 8 | 3Y | not connected |
| 9 | 3A | GND |
| 10 | 3OE | VCC |
| 11 | 4Y | not connected |
| 12 | 4A | GND |
| 13 | 4OE | VCC |
| 14 | VCC | **5 V** — the same 5 V rail that feeds the strip; 100 nF decoupling to GND close to this pin |

Only one gate is used. VCC must be 5 V: 3.3 V is below the AHCT125's 4.5 V minimum. The
300-500 Ω series resistor on the data line is standard WS2812B practice (Adafruit NeoPixel
guide; 330-470 Ω is inside that range). Add the **100-1000 uF electrolytic capacitor
(>= 6.3 V)** across the strip 5 V and GND close to the strip as a bulk capacitor for LED
current spikes (§1 checklist).

### Where 5 V comes from — the important truth

From schematic page 1:

* **12-pin header pin 2 (VBus) is the net `USB_5V`**, straight from the USB-C connector:
  **USB-only**. On battery-only power it is **0 V**.
* The battery path is J1 pin 1 (`BAT`) -> Q1 AO3401 -> Q2 AO3401 -> `VCC`, a back-to-back
  P-MOSFET switch (Q2 gate on `USB_5V` with R29 100K pulldown; Q1 gate held off by R2 100K
  to `BAT` and pulled low by T2 8050 from `BAT_Control` GPIO7 through R9 1K, or by the power
  key through D4). `VCC` feeds the 3.3 V LDO U4 ME6217C33 and, through R8 0R, the `5V_PCM`
  rail (PCM5101 and APA2068 supply).
* **There is no boost converter.** U1 ETA6098 is a 5 V-input switching Li-ion **charger**
  only (up to 2.5 A charge, VIN `USB_5V`, BAT; STAT drives the red LED1 through R6 3K). On
  battery, `VCC` and `5V_PCM` sit at about the cell voltage **3.7-4.2 V**, not 5 V.
* Therefore the board has **no 5 V current budget from the battery path**. On USB, 5 V is
  limited only by the USB source and cable: CC1/CC2 have 5.1K pull-downs R4/R10 (USB-C sink,
  no PD negotiation) and the board publishes no 5 V output rating. A USB 2.0 port guarantees
  **500 mA**; a USB-C charger or 5 V supply rated 1.5-2 A can give more. The board's own
  current draw is unmeasured. **[TO VERIFY]**

**Director ruling 2026-12-19 (UTC): add an external 5 V boost module (MT3608 type, set to
5.0 V, rated >= 1 A) for battery use.** The boost is **not onboard**. Wiring: battery ->
boost IN (battery + to IN+, battery - to IN-), boost OUT 5 V -> strip 5 V and SN74AHCT125N
pin 14, common ground. The strip still runs on USB 5 V (VBus) when USB is plugged in, in the
USB configuration below.

**Two power configurations - never both at once:**

* **USB-powered:** J8 pin 2 VBus (USB 5 V only) -> strip 5 V and SN74AHCT125N pin 14;
  common ground. Use this when the board is on USB.
* **Battery-powered:** battery -> boost IN; boost OUT 5.0 V -> strip 5 V and SN74AHCT125N
  pin 14; common ground. Use this when the board is on battery (USB not connected).

**What NOT to do:**

* **Never connect the strip 5 V (or SN74AHCT125N pin 14) to J8 pin 2 VBus and to the boost
  output at the same time.** Two 5 V sources tied together can fight and damage the boost or
  the USB source. Choose one configuration and disconnect or switch off the other source
  before connecting.
* **Never feed the boost input from J8 pin 2 VBus or USB 5 V.** The boost input is the
  battery (J1 / battery connector) only.
* **Never connect 3V3 or the raw battery rail (3.7-4.2 V) directly to the strip or to
  SN74AHCT125N pin 14.**

### Strip current budget (8 LEDs, ~13.3 cm)

Assumed worst case: **60 mA per LED at full white** (20 mA per channel; WS2812B datasheet /
Adafruit NeoPixel guide). Note: the BTF-Lighting WS2812B-ECO listing gives 60 LEDs/m max
11 W/m, about **36.7 mA per LED**; and a mixed-colour animation averages about **20 mA per
LED**. Use 60 mA for sizing the supply.

| 8 LEDs | Current |
|---|---|
| 60 mA/LED (size the supply) | **0.48 A** |
| 36.7 mA/LED (ECO listing) | **0.29 A** |
| 20 mA/LED (mixed animation) | **0.16 A** |
| 60 mA/LED with firmware cap 128/255 | **0.24 A** |

Firmware brightness cap default is 128 of 255 (`CONFIG_MB_LED_BRIGHTNESS_CAP`), which halves
the per-channel duty; the last row is the worst case with that cap.

**Power budget for the 8-LED segment:**

* **USB 2.0 port (500 mA guarantee):** at full white 0.48 A leaves ~20 mA for the board —
  do not run a full-white test on a 500 mA port. With cap 128, **0.24 A** leaves margin for
  the board. [TO VERIFY] board draw.
* **USB source rated 1.5 A or more:** 8 LEDs at full white (0.48 A) with room for the board.
* **Battery with the boost module (rated >= 1 A at 5 V):** covers 8 LEDs at full white
  (0.48 A). The current drawn from the battery is higher than the 5 V output current (boost
  conversion; not measured). [TO VERIFY]
* **Battery without the boost:** no 5 V rail on the board; the strip does not run.

**GPIO18 is free:** the wiki 12-pin table lists IO18 as "spare pinout"; schematic, wiki and
demo agree it is not used by LCD, touch, IMU, RTC, SD (1-bit), USB, UART, audio or power
(only the schematic's alternate SD_D1 label exists, unused as above). Firmware uses GPIO18
only for `PIN_LED_DATA`.

**Firmware drives 8 LEDs:** `MB_NUM_LEDS` is **8** (`core/mb_config.h`; Director ruling
Round 30, 2026-12-19 UTC), matching the 8-LED prototype segment. `led(i, r, g, b)` accepts
indices 0..7 and `ledall(r, g, b)` sets all eight. No new cart API is needed: both calls
already exist. [TO VERIFY] on hardware.

---

## 5. Cutting and soldering the WS2812B ECO strip

* 60 LEDs/m means about **16.7 mm per LED**; the **8-LED segment is about 133 mm (13.3 cm)**.
  [TO VERIFY] the actual pitch and cut marks on the spool.
* **Cut only at the marked copper pad between two LEDs**, in the direction of the arrow
  printed on the strip. Cutting through a pad or between the wrong pads kills the chain.
* Data flows **DIN -> DOUT**: the controller connects to the DIN end of the segment; DOUT is
  the end that feeds the next LED. Mark the DIN end before cutting.
* Tin the 5 V, GND and DIN pads first (solder paste or a tinned iron with a short touch),
  then solder the wires. Keep heat short — the ECO strip is flexible PCB.
* Wire the segment: 5 V to 5 V, GND to GND, DIN through the 330-470 Ω resistor to the
  SN74AHCT125N pin 3. DIN -> DOUT -> DIN stays on the strip; do not connect DOUT to anything
  on a single segment.
* Double-check polarity and 5 V before power. A reversed strip gets hot.

---

## 6. Battery, charging and battery boot

* **Header:** J1, MX1.25 2-pin (schematic footprint PH1.25 2P), for a 3.7 V lithium battery.
  Schematic pin 1 is `BAT` (+), pin 2 is `GND`. **Check the cell's plug wiring against the
  board before plugging it in** — a reversed cell can vent or catch fire. [TO VERIFY]
  silkscreen polarity on the board in hand.
* **Battery:** 3.7 V 1000 mAh LiPo, loose on the bench, no case. Fit the battery **last**,
  after the USB-only board checks.
* **Charging is onboard hardware only.** U1 ETA6098 charges from USB-C (up to 2.5 A, set by
  R7 82K); there is **no software charge flag and no charging code**. The red charge LED
  (LED1 via R6 3K) is **on while charging and off when full**; Waveshare notes its state is
  uncertain when no battery is connected. [TO VERIFY] the LED behaviour on the bench.
* **Manual charge check (no software task):** with a battery fitted and USB-C plugged in,
  look at the red charge LED — on means charging; when it goes off the charger has finished
  (or the battery is full). If it never lights, unplug and check the cell polarity and
  connection. Never leave a charging battery unattended.
* **Black start on battery:** hold the power key (GPIO6, `Key_BAT`, active low) while the
  board starts. The firmware follows Waveshare's demo `PWR_Init` (`PWR_Key/PWR_Key.c` lines
  50-58): GPIO6 input, GPIO7 output low, wait 100 ms, and if GPIO6 is still low drive GPIO7
  high to latch battery power. On USB the board is powered through D3 regardless of the key.
  This is a **power hold only** — no shutdown, long-press menu, sleep or deep-sleep.
  [TO VERIFY] on the board.
* **Battery voltage in the firmware:** the boot log shows `battery <n> mV`; the diag cart's
  FACTS page shows `BATTERY <n> mV` or `NOT PRESENT` when the reading is 0. `NOT PRESENT`
  reflects a 0 reading only — with USB plugged in the charger node can read battery-like
  voltage with no cell fitted, so it does **not** reliably detect an absent battery. The
  reading is GPIO8 / ADC1 channel 7 through R5 200K / R11 100K: `adc_mv * 3.0 / 0.9945`
  (Waveshare demo `BAT_Driver/BAT_Driver.h` lines 13-16, `BAT_Driver.c` line 113).

---

## 7. Firmware build and first power-on

Build on any PC with ESP-IDF v5.5.x:

```
cd firmware
idf.py set-target esp32s3
idf.py build
idf.py -p <PORT> flash monitor
```

If flashing fails, hold BOOT, press RESET, try again. USB-C is native USB (GPIO19/20, no
CH343P) — check the port appears as a serial device. The console is on native USB Serial/JTAG
(`firmware/sdkconfig.defaults` line 22, `CONFIG_ESP_CONSOLE_USB_SERIAL_JTAG=y`), not UART0.

**First power-on checklist** — the full long form is `docs/BRINGUP.md`; the printable bench
page is `docs/BRINGUP_ONE_PAGE.pdf`.

1. **Before any power:** measure the board. Waveshare lists **73.06 x 50.54 mm**; record what
   you actually measure: ____ x ____ mm. [TO VERIFY]
2. **Fit nothing first:** no LED strip and no buttons for the first run. The firmware works
   without them (BOOT = A, hold BOOT = START).
3. **STOP conditions (do not pass these):**
   * PSRAM reads **0** in the boot report (`PSRAM <n> free of <n>`), or diag page 6 says
     `NONE FOUND` -> STOP. The build is not configured for the 8 MB part. Nothing below this
     means anything until it is fixed.
   * **Neither 0x1A nor 0x58** answers on the touch bus (`touch bus: nothing answered`) ->
     STOP touch testing. The buttons and BOOT still work, so the board runs.
4. **Boot report to write down:** firmware version; touch chip (CST328 at 0x1A for V1, or
   CST3530 at 0x58 for V2); PSRAM free/total; SD mount or `no usable SD card`; `ST7789
   ready, landscape 320x240, orientation A`; `I2S -> PCM5101 ... data out on GPIO47`;
   I2C scan (expect 0x51 RTC, 0x6B IMU, 0x7E — Waveshare wiki lists 0x51, 0x6B and 0x7E as
   occupied onboard addresses — and 0x20 when the expander is fitted);
   `battery <n> mV` and the `battery power hold` line.
5. **Diag cart:** page 1 SCREEN (TOP arrow at top, orange/green/blue/white bars), page 2
   BUTTONS, page 3 TOUCH (cross under finger, far corner 319,239), page 4 PALETTES, page 5
   SOUND, page 6 FACTS (photograph it; it includes the BATTERY row).
6. **Battery boot check:** with the battery fitted, unplug USB, hold the power key, confirm
   the board stays on after release. On USB it boots without the key.
7. **LED strip (only after the board boots on USB):**
   * **Mandatory first step: set the boost output to 5.0 V with a multimeter BEFORE
     connecting the strip.** Connect the battery to the boost input (battery + to IN+,
     battery - to IN-), put the multimeter on boost OUT+ / OUT-, and adjust the trimpot
     until it reads **5.0 V**. Do not connect the strip until this is done.
   * Data path: GPIO18 -> SN74AHCT125N -> 330-470 Ω -> strip DIN; SN74AHCT125N pin 7 to
     common ground, pin 14 to the same 5 V rail as the strip.
   * **USB configuration:** J8 pin 2 VBus (USB 5 V only) -> strip 5 V and AHCT pin 14.
     Prototype segment is 8 LEDs (~13.3 cm); on a 500 mA USB 2.0 port use the firmware cap
     128 (0.24 A).
   * **Battery configuration:** battery -> boost IN; boost OUT 5.0 V -> strip 5 V and AHCT
     pin 14; common ground. Boost rated >= 1 A covers 8 LEDs at full white (0.48 A).
   * **Never connect strip 5 V to J8 pin 2 VBus and to the boost output at the same time.**
8. **Buttons (after the board boots):** fit the MCP23017 expander per §3. The boot log must
   show `MCP23017 button expander found at 0x20`; diag page 2 BUTTONS lights each box.
9. **Manual charge check:** see §6.

---

## 8. Hardware-day list (still [TO VERIFY], needs the physical board)

The single running list of every deliberately deferred or open item (including this list) is
`docs/BUILD_READINESS_OPEN.md`.

Closed from documentation in Round 31: console route (`firmware/sdkconfig.defaults` line 22:
USB Serial/JTAG) and the 12-pin interface (SH1.0-12P connector with an SH1.0 12PIN cable in the
box; no loose pin headers). Everything below still needs the board or the parts in hand.

1. **Board dimensions:** expected 73.06 x 50.54 mm (Waveshare wiki Specifications). Measure
   and record; this is the prototype measurement ask.
2. **Board current draw:** USB and battery draw against the §4 current budget.
3. **Battery reading:** compare `battery <n> mV` with a multimeter at the cell.
4. **Actual LED current:** measure the 8-LED strip at cap 128 and full white.
5. **Boost battery input current:** higher than the 5 V output current (efficiency not
   measured).
6. **MCP23017 RESET:** confirm whether the breakout has its own pull-up; tie RESET high
   (datasheet requires external bias).
7. **Strip spool:** actual LED pitch (nominal 16.7 mm) and cut-pad markings/silkscreen.
8. **Battery plug polarity:** check the cell's plug wiring against J1 and the board
   silkscreen.
9. **Charge LED:** on while charging, off when full, including with no battery fitted.
10. **Battery-only boot:** hold the power key to latch power; confirm it stays on.
11. **Firmware drives all 8 LEDs** on the real strip (indices 0..7).
12. **SD alternate labels:** IO15/IO18 show SD_D2/SD_D1 in the schematic; confirm the card
    slot stays in 1-bit mode if it is ever put in a wider mode.

**Unmeasured values:** board current draw, battery voltage vs a multimeter, actual LED
current, charge LED behaviour, battery-only boot — all [TO VERIFY] at bring-up.

---

## 9. Safety

* **Lithium battery:** use a protected 3.7 V LiPo with the correct MX1.25/PH1.25 plug and
  the right polarity for J1. Check it against the board before plugging in. Charge it from
  USB-C as above; never leave it charging unattended; never use a damaged or swollen cell.
* The battery is loose on the bench in this prototype. Do not short the cell or its leads.
* **LED strip:** check polarity and 5 V twice before power; a reversed strip gets hot. Do
  not power a 5 V strip from 3V3 or directly from the battery rail (3.7-4.2 V); use USB 5 V
  (VBus) or the boost output.
* **Boost module:** set the output to 5.0 V with a multimeter before connecting the strip.
  Never connect the strip 5 V to J8 pin 2 VBus and to the boost output at the same time.
  Never feed the boost input from USB VBus; it is battery-powered only.
* **Common ground:** the 5 V supply (or boost ground), the shifter, the strip and the board
  must share GND.
* The LED strip runs from USB 5 V (VBus) or the external boost module, one at a time; nothing
  in this build opens or modifies a mains supply.
