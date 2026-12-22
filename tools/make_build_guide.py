#!/usr/bin/env python3
"""Builds the Moonboy bench build guide as Markdown and as a printable A4 PDF.

One content source: the CONTENT list below feeds both docs/BUILD_GUIDE.md and docs/BUILD_GUIDE.pdf, so
the printed guide and the repo copy cannot drift. docs/BUILD.md stays the reference for facts and
sources; every fact, pin number, value and rule here matches docs/BUILD.md. Where BUILD.md marks
something [TO VERIFY], this guide carries the same mark.

Figures are drawn with reportlab vector drawing (no new dependencies, no images, no external tools).
Wiring/topology figures are accurate by construction from docs/BUILD.md. The shell views are rendered
from the triangles of hardware/moonboy-shell-front.stl and moonboy-shell-back.stl (true dimensions).

Usage:
  python3 tools/make_build_guide.py            write docs/BUILD_GUIDE.md and docs/BUILD_GUIDE.pdf
  python3 tools/make_build_guide.py --check    compare committed docs/BUILD_GUIDE.md to the generator
"""
import os
import struct
import sys

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')
VERSION = open(os.path.join(ROOT, 'VERSION')).read().strip()


def ascii_only(text, name):
    """Fail loudly if `text` contains any non-ASCII character (same guard as the one-pager)."""
    for lineno, line in enumerate(text.splitlines(True), 1):
        for col, ch in enumerate(line, 1):
            if ord(ch) > 127:
                sys.exit("FAIL: non-ASCII character U+%04X at %s line %d, column %d.\n"
                         "      Generated docs must be plain ASCII; replace it with an ASCII equivalent."
                         % (ord(ch), name, lineno, col))
    return text


def check_ascii_bytes(raw, name):
    for pos, b in enumerate(raw):
        if b > 127:
            line = raw.count(b'\n', 0, pos) + 1
            col = pos - (raw.rfind(b'\n', 0, pos) + 1) + 1
            sys.exit("FAIL: non-ASCII byte 0x%02X at %s line %d, column %d.\n"
                     "      The checked-in guide must be plain ASCII; regenerate it from "
                     "tools/make_build_guide.py." % (b, name, line, col))
    return raw.decode('utf-8').replace('\r\n', '\n')


# ----------------------------------------------------------------------------------------------------
# One content source, used by both the Markdown writer and the PDF writer.
# Block kinds: ("h", text), ("p", text), ("box", title, [lines]), ("bullets", [text]),
# ("table", header, rows, widths), ("checks", [text]), ("fig", key, caption), ("pagebreak",)
# Table rows and checks may contain "|" separated cells; checks has one text cell and a tick box.
# ----------------------------------------------------------------------------------------------------

STOP = [
    ("STOP", "PSRAM reads 0 in the boot report, or diag page 6 says NONE FOUND.",
     "The build is not configured for the 8 MB part. Nothing below this means anything until it is fixed."),
    ("STOP", "Neither 0x1A nor 0x58 answers on the touch bus.",
     "No touch controller. BOOT still works, so the board runs - but do not spend the day testing touch."),
]

COVER = {
    "title": "MOONBOY BENCH BUILD GUIDE",
    "subtitle": "step-by-step bench prototype assembly",
    "firmware": "firmware v%s" % VERSION,
    "date": "Date: ____________",
    "note": "bench prototype: no case",
}

INTRO = {
    "heading": "Page 1: what you are building",
    "para": ("You are building the Moonboy bench prototype: a Waveshare ESP32-S3-Touch-LCD-2.8 "
             "(SKU 27690) board, an 8-LED WS2812B ECO 5 V strip driven through an SN74AHCT125N "
             "level shifter on GPIO18, a 9-button set on an MCP23017 I2C expander at 0x20, a "
             "3.7 V lithium battery on header J1, and an external MT3608 5 V boost module for the "
             "strip on battery power. No case in this round. Nothing here has been run on a real "
             "board yet: every number or behaviour not seen on a board carries [TO VERIFY]. "
             "docs/BUILD.md is the reference for facts and sources; this guide is the bench copy."),
    "safety": [
        "Lithium battery: use a protected 3.7 V LiPo with the correct MX1.25/PH1.25 plug and the "
        "right polarity for J1. Check it against the board before plugging in. Charge from USB-C; "
        "never leave it charging unattended; never use a damaged or swollen cell. Do not short the "
        "cell or its leads.",
        "LED strip (5 V): check polarity and 5 V twice before power; a reversed strip gets hot. Do "
        "not power a 5 V strip from 3V3 or directly from the battery rail (3.7-4.2 V); use USB 5 V "
        "(J8 pin 2 VBus) or the boost output.",
        "Boost module: set the output to 5.0 V with a multimeter BEFORE connecting the strip. "
        "Never connect strip 5 V to J8 pin 2 VBus and to the boost output at the same time. Never "
        "feed the boost input from USB VBus; it is battery-powered only.",
        "Common ground: the 5 V supply (or boost ground), the shifter, the strip and the board "
        "must share GND.",
    ],
}

STEPS = [
    {
        "title": "Step 1 - Check the kit",
        "blocks": [
            ("p", "Tick off every part and tool before you start (docs/BUILD.md section 1). The case/enclosure is not part of this round."),
            ("table", ["Have?", "Qty", "Part", "Why"], [
                ["[ ]", "1", "Waveshare ESP32-S3-Touch-LCD-2.8 (SKU 27690)", "The console: 240 x 320 ST7789, touch, PCM5101 DAC, amp, microSD, battery charger, native USB-C. Comes with the 2030 speaker"],
                ["[ ]", "1", "WS2812B ECO strip, 5 V, 60 LEDs/m", "The prototype uses an 8-LED segment (~13.3 cm). GRB, 800 kHz"],
                ["[ ]", "1", "SN74AHCT125N quad bus buffer, DIP-14", "Shifts the 3.3 V LED data signal up to 5 V"],
                ["[ ]", "1", "MT3608 5 V boost module (rated >= 1 A at 5 V)", "5 V for strip + shifter from the battery; set to 5.0 V with a multimeter before connecting the strip"],
                ["[ ]", "1", "3.7 V 1000 mAh lithium battery (loose on the bench)", "Battery header J1 (one of two)"],
                ["[ ]", "1", "MCP23017 I2C expander (breakout board)", "Button expander at 0x20 on the shared I2C bus"],
                ["[ ]", "as needed", "Buttons, 240-piece set", "Active-low buttons to GND on the expander; no direct GPIO buttons on the prototype"],
                ["[ ]", "1", "0.1 uF ceramic capacitor (100 nF)", "Decouples SN74AHCT125N VCC pin 14 to GND"],
                ["[ ]", "1", "100-1000 uF electrolytic capacitor (>= 6.3 V)", "Bulk capacitor across strip 5 V and GND for LED current spikes"],
                ["[ ]", "1", "330-470 ohm resistor", "Series resistor on the strip DIN data line"],
                ["[ ]", "1", "14-pin DIP socket", "Holds the SN74AHCT125N without soldering the IC directly"],
                ["[ ]", "1", "Perfboard or DIP-14 breakout", "Mounts the shifter, resistor, capacitors and expander"],
                ["[ ]", "-", "Hookup wire 22-24 AWG (red/black) and thin wire 26-30 AWG", "Power/battery wiring and strip/expander wiring"],
                ["[ ]", "1", "MX1.25 2-pin pigtail/connector pair", "Battery plug for header J1"],
                ["[ ]", "1", "USB-C data cable", "Flashing and native USB serial (no CH343P on SKU 27690)"],
                ["[ ]", "-", "Heat-shrink tubing, Kapton tape, isopropyl alcohol + swabs", "Insulate joints, hold wiring, clean flux"],
                ["[ ]", "1", "SH1.0 12-pin cable (supplied with the board)", "J8 break-out; the 12-pin interface is SH1.0-12P, not loose pin headers"],
                ["[ ]", "1", "microSD card, FAT32, 8-32 GB", "Optional for games; carts load from SD only"],
            ], [0.45, 0.45, 2.0, 3.6]),
            ("p", "TOOLS:"),
            ("checks", [
                "Soldering iron with fine tip - strip pads, DIP socket pins, header and expander joints",
                "Solder (0.6 mm)",
                "Flux pen - helps solder the strip pads and header pins cleanly",
                "Desoldering wick + pump - correct a wrong joint without lifting pads",
                "Multimeter with continuity beep - check 5.0 V boost output before the strip, polarity and continuity",
                "Wire strippers - 22-30 AWG wire",
                "Side cutters - trim component leads and wire ends",
                "Tweezers - place small parts and hold wires",
                "Helping hands or a small vice",
                "USB power meter (optional) - read USB current draw against the section 4 budget",
            ]),
            ("fig", "topology",
             "Block diagram - not to scale - follows the wiring tables in docs/BUILD.md sections 2-4. No connector positions are drawn."),
        ],
    },
    {
        "title": "Step 2 - Inspect the board and measure it",
        "blocks": [
            ("p", "Unpack the board and inspect it before fitting anything. Measure the board with calipers or a ruler: Waveshare lists 73.06 x 50.54 mm. Record what you actually measure. [TO VERIFY]"),
            ("checks", [
                "Visual check: no bent pins, no bridges on the board, panel and touch glass intact, speaker in its socket",
                "Measured length (expected 73.06 mm) [TO VERIFY]: ______ mm",
                "Measured width (expected 50.54 mm) [TO VERIFY]: ______ mm",
                "Note the board version and silkscreen: ______________________",
            ]),
            ("p", "Source caveat: the schematic also shows alternate SD_D2/SD_D1 routes on IO15 and IO18. The wiki TF table lists SD_D1 and SD_D2 as NC, the wiki 12-pin table calls IO15/IO18 spare, and the demo mounts 1-bit SD; the firmware treats both as free. [TO VERIFY] if the card slot is ever put in a wider mode."),
            ("fig", "board",
             "Board outline diagram - not to scale - 73.06 x 50.54 mm expected (Waveshare wiki Specifications). Connector positions are not drawn because nobody has measured them."),
            ("fig", "stl",
             "Rendered from hardware/moonboy-shell-front.stl and hardware/moonboy-shell-back.stl - true dimensions. Front 140.00 x 72.00 x 13.00 mm; back 140.00 x 72.00 x 6.00 mm; overall shell face 140 x 72 mm (STL bounding box). Orthographic shaded views (front, back, side), flat-shaded from each triangle's face normal. The shell/case is not part of this bench round."),
        ],
    },
    {
        "title": "Step 3 - Flash firmware and first USB boot (nothing fitted)",
        "blocks": [
            ("p", "Fit nothing yet: no LED strip, no button expander, no battery. The firmware works without them: BOOT = A, hold BOOT = START."),
            ("p", "Build on any PC with ESP-IDF v5.5.x (the firmware is compiled with 5.5.6):"),
            ("box", "Commands", [
                "cd firmware",
                "idf.py set-target esp32s3",
                "idf.py build",
                "idf.py -p <PORT> flash monitor",
            ]),
            ("p", "If flashing fails, hold BOOT, press RESET, try again. USB-C is native USB (GPIO19/20, no CH343P): check the port appears as a serial device. The console is on native USB Serial/JTAG (firmware/sdkconfig.defaults line 22, CONFIG_ESP_CONSOLE_USB_SERIAL_JTAG=y), not UART0. The BOOT button is GPIO0 (strap)."),
            ("p", "Boot report lines to write down:"),
            ("table", ["Result", "Boot line"], [
                ["____________", "Moonboy firmware %s   <- must match the build you just flashed" % VERSION],
                ["V1 / V2", "touch bus: CST328 at 0x1A (V1 board) OR CST3530 at 0x58 (V2 board)   <- circle which"],
                ["________ / ________", "PSRAM <n> free of <n>, internal <n> free   <- 0 means STOP"],
                ["____________", "SD card mounted: <name>   (or: no usable SD card (...))"],
                ["____________", "ST7789 ready, landscape 320x240, orientation A"],
                ["____________", "I2S -> PCM5101 at <rate> Hz, data out on GPIO47, volume <n>"],
                ["____________", "I2C scan: expect 0x51 (RTC), 0x6B (IMU), 0x7E (Waveshare wiki lists as occupied), and 0x20 with the expander"],
                ["________ mV", "battery <n> mV (multimeter ____ mV); battery power hold on / off"],
            ], [1.2, 5.3]),
            ("fig", "j8",
             "J8 12-pin multi-function header (SH1.0-12P) pinout - wiring accurate, from docs/BUILD.md section 2 (wiki Interface Description table and schematic J8)."),
        ],
    },
    {
        "title": "Step 4 - microSD card and day-one carts",
        "blocks": [
            ("p", "Format a microSD card (8-32 GB) as FAT32. Copy the day-one carts/ folder to the card root (so the card contains /carts/*.mbc); the firmware scans /sdcard/carts and ignores other folders. Insert the card before boot. Optional for board checks: the embedded DIAGNOSTICS cart works without a card, but games load from the SD card only."),
            ("checks", [
                "Card formatted FAT32 (8-32 GB)",
                "carts/ copied to the card root; /carts/*.mbc present",
                "DIAGNOSTICS (embedded) lists first; SD carts load; games are never built into firmware",
                "Day-one samples: slope and storm are SD samples, not embedded; games load from SD only, 5 MB max",
                "Card mounted before boot; launcher Settings > ABOUT shows SD CARD IN",
            ]),
        ],
    },
    {
        "title": "Step 5 - Battery, power key latch, charge LED check",
        "blocks": [
            ("p", "Fit the battery LAST, after the USB-only board checks. Header J1 is MX1.25 2-pin (schematic footprint PH1.25 2P) for a 3.7 V lithium battery: schematic pin 1 is BAT (+), pin 2 is GND. Check the cell's plug wiring against the board before plugging it in - a reversed cell can vent or catch fire. [TO VERIFY] silkscreen polarity on the board in hand."),
            ("p", "Charging is onboard hardware only: U1 ETA6098 charges from USB-C (up to 2.5 A, set by R7 82K). There is no software charge flag and no charging code. The red charge LED (LED1 via R6 3K) is on while charging and off when full; Waveshare notes its state is uncertain when no battery is connected. [TO VERIFY] the LED behaviour on the bench."),
            ("p", "Black start on battery: hold the power key (GPIO6, Key_BAT, active low) while the board starts. The firmware follows Waveshare's demo PWR_Init (PWR_Key/PWR_Key.c lines 50-58): GPIO6 input, GPIO7 output low, wait 100 ms, and if GPIO6 is still low drive GPIO7 high to latch battery power. On USB the board is powered through D3 regardless of the key. This is a power hold only - no shutdown, long-press menu, sleep or deep-sleep. [TO VERIFY] on the board."),
            ("p", "Battery voltage in the firmware: the boot log shows battery <n> mV; the diag cart's FACTS page shows BATTERY <n> mV or NOT PRESENT when the reading is 0. NOT PRESENT reflects a 0 reading only - with USB plugged in the charger node can read battery-like voltage with no cell fitted. Reading: GPIO8 / ADC1 channel 7 through R5 200K / R11 100K, adc_mv * 3.0 / 0.9945."),
            ("checks", [
                "Battery plug polarity checked against J1 (pin 1 = BAT +, pin 2 = GND) [TO VERIFY]: ______",
                "On battery: hold power key (GPIO6) while starting; board stays on after release (GPIO7 latches after 100 ms)",
                "On USB: board boots without the key",
                "Charge LED: red LED on while charging, off when full; no charge flag in software [TO VERIFY]",
                "Diag page 6 FACTS: BATTERY ____ mV or NOT PRESENT (multimeter ____ mV)",
                "Battery reading vs multimeter recorded [TO VERIFY]: firmware ______ mV / meter ______ mV",
            ]),
            ("fig", "battery",
             "Battery and power-key wiring block diagram - not to scale - follows docs/BUILD.md sections 2 and 6 and the Waveshare schematic (J1 MX1.25 2-pin: pin 1 BAT +, pin 2 GND; GPIO6 Key_BAT, GPIO7 BAT_Control)."),
        ],
    },
    {
        "title": "Step 6 - Buttons: MCP23017 expander at 0x20",
        "blocks": [
            ("p", "Director ruling 2026-12-19 (UTC): fit the MCP23017 I2C expander at 0x20 for a full button set. No direct-wired buttons on the prototype, and no spare GPIO is spent on buttons (GPIO15, GPIO43 and GPIO44 stay free; UART0 stays on GPIO43/44). The expander sits on the shared I2C bus (GPIO10/11), which also carries the RTC and IMU."),
            ("table", ["MCP23017 pin", "Connect to"], [
                ["VDD", "3V3 (12-pin header J8 pin 6)"],
                ["VSS / GND", "GND (board GND)"],
                ["SDA", "GPIO11 (J8 pin 8, shared I2C)"],
                ["SCL", "GPIO10 (J8 pin 7, shared I2C)"],
                ["A0, A1, A2", "GND (sets address 0x20)"],
                ["RESET", "high (3V3) - the MCP23017 RESET pin must be externally biased (Microchip DS20001952 pin 18); on a bare chip tie it to 3V3. Check whether the breakout has its own pull-up [TO VERIFY]"],
                ["GPA0..GPA6, GPB0, GPB1", "buttons (see map below)"],
                ["INT, GPA7, GPB2..GPB7", "leave unconnected"],
            ], [1.8, 4.7]),
            ("p", "The firmware probes I2C_ADDR_MCP23017 = 0x20 (firmware/main/hal.h line 60; probe at firmware/main/hal_buttons.c line 31) and sets both ports as inputs with the MCP23017 internal pull-ups enabled (GPPUA/GPPUB = 0xFF, hal_buttons.c lines 32-39). No external pull-up resistors are needed. Each button is wired active-low: switch between the expander pin and GND."),
            ("table", ["Button", "MCP23017 pin", "Bit"], [
                ["Up", "GPA0", "0x01 of GPIOA"],
                ["Down", "GPA1", "0x02 of GPIOA"],
                ["Left", "GPA2", "0x04 of GPIOA"],
                ["Right", "GPA3", "0x08 of GPIOA"],
                ["A", "GPA4", "0x10 of GPIOA"],
                ["B", "GPA5", "0x20 of GPIOA"],
                ["X", "GPA6", "0x40 of GPIOA"],
                ["Y", "GPB0", "0x01 of GPIOB"],
                ["START", "GPB1", "0x02 of GPIOB"],
            ], [1.2, 1.6, 1.8]),
            ("p", "This is 9 buttons: D-pad 4 + A, B, X, Y, START. The console has no SELECT button. Without the expander the firmware logs \"no button expander at 0x20: BOOT button acts as A\" and BOOT (GPIO0) still starts a cart and hold-BOOT stands in for START."),
            ("checks", [
                "Address A0, A1, A2 tied to GND (address 0x20)",
                "RESET tied to 3V3 (or breakout pull-up confirmed) [TO VERIFY]: ______",
                "Boot log: MCP23017 button expander found at 0x20",
                "Diag page 2 BUTTONS: every one of the 9 boxes lights; X and Y change the page; START held 3 s leaves",
                "No external pull-up resistors fitted (internal pull-ups enabled by firmware)",
            ]),
            ("fig", "i2c",
             "I2C bus map - wiring accurate, from docs/BUILD.md section 2 and section 3 (shared bus GPIO11 SDA / GPIO10 SCL: RTC 0x51, IMU 0x6B, MCP23017 0x20; touch on its own bus, CST328 0x1A or CST3530 0x58)."),
            ("fig", "buttons",
             "MCP23017 button wiring - wiring accurate, from docs/BUILD.md section 3 (all nine switches to GND, RESET to 3V3, A0/A1/A2 to GND, internal pull-ups noted)."),
        ],
    },
    {
        "title": "Step 7 - LED strip: cut 8 LEDs (~13.3 cm) at a marked pad",
        "blocks": [
            ("p", "The prototype uses an 8-LED segment of a WS2812B ECO strip (5 V, 60 LEDs/m). 60 LEDs/m means about 16.7 mm per LED; the 8-LED segment is about 133 mm (13.3 cm). [TO VERIFY] the actual pitch and cut marks on the spool."),
            ("p", "Cut only at the marked copper pad between two LEDs, in the direction of the arrow printed on the strip. Cutting through a pad or between the wrong pads kills the chain. Data flows DIN -> DOUT: the controller connects to the DIN end of the segment; DOUT is the end that feeds the next LED. Mark the DIN end before cutting. Tin the 5 V, GND and DIN pads first, then solder the wires. Keep heat short - the ECO strip is flexible PCB."),
            ("checks", [
                "DIN end marked before cutting: ______",
                "Measured LED pitch (nominal 16.7 mm) [TO VERIFY]: ______ mm",
                "Measured 8-LED segment length (expected ~133 mm) [TO VERIFY]: ______ mm",
                "Cut at a marked copper pad between LEDs (not through a pad)",
                "5 V, GND and DIN pads tinned; 5 V to 5 V, GND to GND, DIN through 330-470 ohm to SN74AHCT125N pin 3",
                "DOUT left unconnected on this single segment",
                "Polarity and 5 V double-checked before power",
            ]),
            ("fig", "strip",
             "WS2812B ECO strip cut diagram - schematic, not a photograph - 8 LEDs at about 16.7 mm pitch = about 133 mm (13.3 cm), data direction DIN -> DOUT, cut at the marked pad. Nominal pitch is [TO VERIFY] on the spool."),
        ],
    },
    {
        "title": "Step 8 - The SN74AHCT125N shifter on its DIP-14 socket",
        "blocks": [
            ("p", "Fit the 14-pin DIP socket on the perfboard and insert the SN74AHCT125N. Only one gate is used. VCC must be 5 V: 3.3 V is below the AHCT125's 4.5 V minimum. Unused inputs must be held at VCC or GND. WS2812B data input high threshold is VIH = 0.7 x VDD: at 5 V that is 3.5 V (VIL = 0.3 x VDD = 1.5 V); a 3.3 V GPIO is below 3.5 V, so the SN74AHCT125N gives the 5 V push."),
            ("table", ["Pin", "Name", "Connect to"], [
                ["1", "1OE", "GND (gate 1 always enabled)"],
                ["2", "1A", "GPIO18 (12-pin header pin 11)"],
                ["3", "1Y", "330-470 ohm series resistor -> strip DIN"],
                ["4", "2OE", "VCC (gate 2 disabled)"],
                ["5", "2A", "GND"],
                ["6", "2Y", "not connected"],
                ["7", "GND", "common ground (board, strip, 5 V source)"],
                ["8", "3Y", "not connected"],
                ["9", "3A", "GND"],
                ["10", "3OE", "VCC"],
                ["11", "4Y", "not connected"],
                ["12", "4A", "GND"],
                ["13", "4OE", "VCC"],
                ["14", "VCC", "5 V - the same 5 V rail that feeds the strip; 100 nF decoupling to GND close to this pin"],
            ], [0.5, 0.8, 5.2]),
            ("p", "Add the 0.1 uF ceramic capacitor (100 nF) from VCC pin 14 to GND close to the pin. Add the 330-470 ohm resistor between pin 3 (1Y) and strip DIN. Add the 100-1000 uF electrolytic capacitor (>= 6.3 V) across strip 5 V and GND close to the strip as a bulk capacitor for LED current spikes."),
            ("checks", [
                "DIP-14 socket fitted; SN74AHCT125N seated with pin 1 orientation checked",
                "Pin 1 (1OE) to GND; pin 2 (1A) to GPIO18 (J8 pin 11)",
                "Pin 3 (1Y) -> 330-470 ohm -> strip DIN",
                "Pins 4/10/13 (2OE/3OE/4OE) to VCC; pins 5/9/12 (2A/3A/4A) to GND; pins 6/8/11 (2Y/3Y/4Y) not connected",
                "Pin 14 (VCC) to the same 5 V rail as the strip; pin 7 (GND) to common ground",
                "0.1 uF decoupling capacitor across pin 14 and GND, close to the pin",
                "100-1000 uF bulk capacitor across strip 5 V and GND, close to the strip",
            ]),
            ("fig", "dip14",
             "SN74AHCT125N DIP-14 shifter - wiring accurate, every pin from docs/BUILD.md section 4."),
        ],
    },
    {
        "title": "Step 9 - 5 V power: set the MT3608 to 5.0 V BEFORE connecting the strip",
        "blocks": [
            ("p", "Mandatory first step: set the boost output to 5.0 V with a multimeter BEFORE connecting the strip. Connect the battery to the boost input (battery + to IN+, battery - to IN-), put the multimeter on boost OUT+ / OUT-, and adjust the trimpot until it reads 5.0 V. Do not connect the strip until this is done. Boost rated >= 1 A at 5 V."),
            ("p", "There is no boost converter on the board: U1 ETA6098 is a 5 V-input switching Li-ion charger only. 12-pin header pin 2 (VBus) is the net USB_5V, straight from the USB-C connector: USB-only. On battery-only power it is 0 V. The battery path through Q1/Q2 AO3401 and VCC feeds the 3.3 V LDO and, through R8 0R, the 5V_PCM rail; on battery VCC and 5V_PCM sit at about the cell voltage 3.7-4.2 V, not 5 V."),
            ("p", "Two power configurations - never both at once:"),
            ("bullets", [
                "USB-powered: J8 pin 2 VBus (USB 5 V only) -> strip 5 V and SN74AHCT125N pin 14; common ground. Use this when the board is on USB.",
                "Battery-powered: battery -> boost IN; boost OUT 5.0 V -> strip 5 V and SN74AHCT125N pin 14; common ground. Use this when the board is on battery (USB not connected).",
            ]),
            ("box", "What NOT to do", [
                "Never connect the strip 5 V (or SN74AHCT125N pin 14) to J8 pin 2 VBus and to the boost output at the same time. Two 5 V sources tied together can fight and damage the boost or the USB source.",
                "Never feed the boost input from J8 pin 2 VBus or USB 5 V. The boost input is the battery (J1 / battery connector) only.",
                "Never connect 3V3 or the raw battery rail (3.7-4.2 V) directly to the strip or to SN74AHCT125N pin 14.",
            ]),
            ("p", "Strip current budget (8 LEDs, ~13.3 cm). Assumed worst case: 60 mA per LED at full white (WS2812B datasheet / Adafruit NeoPixel guide). The BTF-Lighting WS2812B-ECO listing gives about 36.7 mA per LED; mixed animation averages about 20 mA per LED."),
            ("table", ["8 LEDs", "Current"], [
                ["60 mA/LED (size the supply)", "0.48 A"],
                ["36.7 mA/LED (ECO listing)", "0.29 A"],
                ["20 mA/LED (mixed animation)", "0.16 A"],
                ["60 mA/LED with firmware cap 128/255", "0.24 A"],
            ], [3.5, 1.5]),
            ("p", "Firmware brightness cap default is 128 of 255 (CONFIG_MB_LED_BRIGHTNESS_CAP), which halves the per-channel duty; the last row is the worst case with that cap. On a 500 mA USB 2.0 port, use the firmware cap 128 (0.24 A leaves margin for the board); at full white 0.48 A leaves ~20 mA for the board - do not run a full-white test on a 500 mA port. [TO VERIFY] board draw. A USB source rated 1.5 A or more covers 8 LEDs at full white. Battery with the boost (rated >= 1 A at 5 V) covers 8 LEDs at full white; the current drawn from the battery is higher than the 5 V output current (boost conversion; not measured) [TO VERIFY]. Battery without the boost: no 5 V rail on the board; the strip does not run."),
            ("p", "Firmware drives 8 LEDs: MB_NUM_LEDS is 8 (core/mb_config.h; Director ruling Round 30, 2026-12-19 UTC); led(i, r, g, b) accepts indices 0..7 and ledall(r, g, b) sets all eight. [TO VERIFY] on hardware."),
            ("checks", [
                "Boost output set to 5.0 V with a multimeter BEFORE connecting the strip (measured: ______ V)",
                "Choose ONE configuration: [ ] USB (J8 pin 2 VBus)  [ ] Battery (battery -> boost IN -> boost OUT 5.0 V)",
                "Other source disconnected or switched off before connecting",
                "Strip 5 V and SN74AHCT125N pin 14 connected to the chosen 5 V source only",
                "Common ground: board GND, shifter pin 7, strip GND, and the 5 V source GND (boost GND on battery)",
                "Boost IN fed from the battery only (never from VBus / USB 5 V)",
                "Measured LED current at cap 128 and full white [TO VERIFY]: ______ mA",
                "Boost battery input current measured [TO VERIFY]: ______ mA",
            ]),
            ("fig", "power",
             "LED data path and the two 5 V power paths - wiring accurate, from docs/BUILD.md section 4; NEVER BOTH warning drawn on the figure."),
        ],
    },
    {
        "title": "Step 10 - Final check, self-test gate and send-back",
        "blocks": [
            ("p", "Run the device self-test gate in docs/SELFTEST_GATE.md: one pass/fail checklist covering screen, touch, buttons, LED strip, sound, SD, PSRAM STOP, IMU/RTC scan and battery. Emulator-covered rows have named tests; rows that need the board are marked HARDWARE-DAY. A row with neither is listed under Gaps and is not given invented coverage."),
            ("p", "Items still marked [TO VERIFY] and needing the physical board or parts (docs/BUILD.md section 8):"),
            ("bullets", [
                "[TO VERIFY] 1. Board dimensions: expected 73.06 x 50.54 mm - measure and record.",
                "[TO VERIFY] 2. Board current draw: USB and battery draw against the section 4 current budget.",
                "[TO VERIFY] 3. Battery reading: compare battery <n> mV with a multimeter at the cell.",
                "[TO VERIFY] 4. Actual LED current: measure the 8-LED strip at cap 128 and full white.",
                "[TO VERIFY] 5. Boost battery input current: higher than the 5 V output current (efficiency not measured).",
                "[TO VERIFY] 6. MCP23017 RESET: confirm whether the breakout has its own pull-up; tie RESET high.",
                "[TO VERIFY] 7. Strip spool: actual LED pitch (nominal 16.7 mm) and cut-pad markings/silkscreen.",
                "[TO VERIFY] 8. Battery plug polarity: check the cell's plug wiring against J1 and the board silkscreen.",
                "[TO VERIFY] 9. Charge LED: on while charging, off when full, including with no battery fitted.",
                "[TO VERIFY] 10. Battery-only boot: hold the power key to latch power; confirm it stays on.",
                "[TO VERIFY] 11. Firmware drives all 8 LEDs on the real strip (indices 0..7).",
                "[TO VERIFY] 12. SD alternate labels: IO15/IO18 show SD_D2/SD_D1 in the schematic; confirm the card slot stays in 1-bit mode if ever put in a wider mode.",
            ]),
            ("box", "Send back", [
                "Serial log from reset, this page with notes, photo of diag page 6 FACTS, measured board size.",
            ]),
            ("p", "Long form and sources: docs/BUILD.md. Self-test gate: docs/SELFTEST_GATE.md. Printable one-page bring-up: docs/BRINGUP_ONE_PAGE.md. Running open items: docs/BUILD_READINESS_OPEN.md."),
            ("checks", [
                "Self-test gate rows checked and results recorded (docs/SELFTEST_GATE.md)",
                "All [TO VERIFY] measurements recorded on this guide",
                "Send-back pack gathered: serial log, notes, diag page 6 photo, measured board size",
            ]),
        ],
    },
]

FIG_CAPTIONS = {
    "topology": "Block diagram - not to scale - follows the wiring tables (docs/BUILD.md sections 2-4).",
    "board": "Board outline - not to scale - 73.06 x 50.54 mm expected; connector positions not drawn (not measured).",
    "j8": "J8 12-pin header pinout - wiring accurate (docs/BUILD.md section 2).",
    "i2c": "I2C bus map - wiring accurate (docs/BUILD.md sections 2-3).",
    "buttons": "MCP23017 button wiring - wiring accurate (docs/BUILD.md section 3).",
    "dip14": "SN74AHCT125N DIP-14 shifter - wiring accurate (docs/BUILD.md section 4).",
    "power": "LED data path and 5 V power paths - wiring accurate (docs/BUILD.md section 4).",
    "strip": "WS2812B ECO strip cut diagram - schematic, not a photograph.",
}


# ----------------------------------------------------------------------------------------------------
# Markdown writer (deterministic, plain ASCII)
# ----------------------------------------------------------------------------------------------------

def markdown():
    out = ["# Moonboy bench build guide - v%s" % VERSION, "",
           "*%s. %s.*" % (COVER["subtitle"], COVER["note"]), "",
           COVER["date"], "",
           "Firmware **%s**. Nothing here has been run on a real board yet: anything marked [TO VERIFY] "
           "is unverified. Every fact, pin number, value and rule matches docs/BUILD.md, which stays the "
           "reference for facts and sources." % VERSION, "",
           "## %s" % INTRO["heading"], "", INTRO["para"], "",
           "## Safety", ""]
    for s in INTRO["safety"]:
        out.append("* " + s)
    out += ["", "## STOP conditions", "", "| | What you see | What to do |", "|---|---|---|"]
    for kind, saw, do in STOP:
        out.append("| **%s** | %s | %s |" % (kind, saw, do))
    for st in STEPS:
        out += ["", "## %s" % st["title"], ""]
        for blk in st["blocks"]:
            kind = blk[0]
            if kind == "p":
                out += [blk[1], ""]
            elif kind == "h":
                out += ["### " + blk[1], ""]
            elif kind == "box":
                out += ["**%s**" % blk[1], ""]
                for ln in blk[2]:
                    out.append("> " + ln)
                out.append("")
            elif kind == "bullets":
                for ln in blk[1]:
                    out.append("* " + ln)
                out.append("")
            elif kind == "table":
                hdr, rows = blk[1], blk[2]
                out.append("| " + " | ".join(hdr) + " |")
                out.append("|" + "|".join(["---"] * len(hdr)) + "|")
                for r in rows:
                    out.append("| " + " | ".join(str(c).replace("|", "\\|") for c in r) + " |")
                out.append("")
            elif kind == "checks":
                for ln in blk[1]:
                    out.append("- [ ] " + ln)
                out.append("")
            elif kind == "fig":
                out.append("*Figure: %s*" % blk[2])
                out.append("")
            elif kind == "pagebreak":
                out.append("---")
                out.append("")
    out += ["---", "",
            "Figures are drawn by tools/make_build_guide.py with reportlab vector drawing. Wiring and "
            "topology diagrams are accurate by construction from docs/BUILD.md; diagrams labelled 'not "
            "to scale' show topology only. The shell views are rendered from the real STL triangles in "
            "hardware/ (true dimensions). No figure is a photograph.", ""]
    return "\n".join(out) + "\n"


# ----------------------------------------------------------------------------------------------------
# PDF writer: reportlab canvas. Deterministic (invariant flag, fixed date strings).
# ----------------------------------------------------------------------------------------------------

def pdf(path):
    from reportlab import rl_config
    rl_config.invariant = 1
    from reportlab.lib.pagesizes import A4
    from reportlab.lib.units import mm
    from reportlab.pdfgen import canvas

    W, H = A4
    L, R = 15 * mm, W - 15 * mm
    TOP, BOT = H - 15 * mm, 18 * mm
    c = canvas.Canvas(path, pagesize=A4, pageCompression=1)
    c.setTitle("Moonboy bench build guide")
    c.setAuthor("Moonboy")

    def wrap(text, font, size, width):
        words, lines, cur = text.split(), [], ""
        for w in words:
            trial = (cur + " " + w).strip()
            if c.stringWidth(trial, font, size) <= width or not cur:
                cur = trial
            else:
                lines.append(cur)
                cur = w
        if cur:
            lines.append(cur)
        return lines

    state = {"page": 0}

    def footer():
        c.saveState()
        c.setFont("Helvetica", 7.5)
        c.setFillGray(0.4)
        c.drawString(L, 10 * mm, "Moonboy bench build guide - firmware v%s - bench prototype: no case" % VERSION)
        c.drawRightString(R, 10 * mm, "Page %d" % state["page"])
        c.restoreState()

    def new_page():
        if state["page"] > 0:
            footer()
            c.showPage()
        state["page"] += 1
        c.setFillGray(0)
        return TOP

    def ensure(y, need):
        if y - need < BOT:
            return new_page()
        return y

    def para(text, y, font="Helvetica", size=9.2, x=None, width=None, lead=None):
        x = L if x is None else x
        width = (R - x) if width is None else width
        lead = lead or (size + 2.6)
        c.setFont(font, size)
        for ln in wrap(text, font, size, width):
            y = ensure(y, lead)
            c.drawString(x, y, ln)
            y -= lead
        return y

    def boxed(title, lines, y, font="Helvetica", size=8.8, pad=4):
        text_lines = []
        for ln in lines:
            text_lines += wrap(ln, font, size, R - L - 2 * pad - 4)
        h = 15 + len(text_lines) * (size + 2.4) + 2 * pad
        y = ensure(y, h + 6)
        top = y
        c.setLineWidth(0.8)
        c.rect(L, top - h, R - L, h)
        c.setFont("Helvetica-Bold", size + 1.5)
        c.drawString(L + pad, top - 10, title)
        yy = top - 22
        c.setFont(font, size)
        for ln in text_lines:
            c.drawString(L + pad, yy, ln)
            yy -= size + 2.4
        return top - h - 8

    # ---- figures ---------------------------------------------------------------------
    def set_fill(g):
        c.setFillGray(max(0.0, min(1.0, g)))

    def arrow(x0, y0, x1, y1, label=None, lw=0.9, head=3.2):
        import math
        c.setLineWidth(lw)
        c.line(x0, y0, x1, y1)
        ang = math.atan2(y1 - y0, x1 - x0)
        for da in (0.42, -0.42):
            c.line(x1, y1, x1 - head * math.cos(ang - da), y1 - head * math.sin(ang - da))
        if label:
            c.setFont("Helvetica", 6.8)
            mx, my = (x0 + x1) / 2.0, (y0 + y1) / 2.0
            c.drawString(mx + 2, my + 1.5, label)

    def node(x, y, w, h, text, bold=False, fs=7.2):
        c.setLineWidth(0.7)
        c.rect(x, y, w, h)
        c.setFont("Helvetica-Bold" if bold else "Helvetica", fs)
        lines = text.split("\n")
        ty = y + h / 2.0 + (len(lines) - 1) * (fs + 1.5) / 2.0 - fs / 3.0
        for ln in lines:
            c.drawCentredString(x + w / 2.0, ty, ln)
            ty -= fs + 1.5

    def fig_topology(x, y, w, h):
        # Header block diagram; not to scale.
        b = (x + 0.30 * w, y + 0.42 * h, 0.40 * w, 0.34 * h)
        node(*b, "Waveshare ESP32-S3-Touch-LCD-2.8\nSKU 27690 (board)", bold=True, fs=7.4)
        node(x + 0.02 * w, y + 0.78 * h, 0.22 * w, 0.16 * h, "USB-C\nnative USB\n(flashing + serial)", fs=6.6)
        node(x + 0.76 * w, y + 0.78 * h, 0.22 * w, 0.16 * h, "microSD\nFAT32\ncarts/", fs=6.6)
        node(x + 0.02 * w, y + 0.10 * h, 0.23 * w, 0.20 * h, "MCP23017\nexpander 0x20\n9 buttons to GND", fs=6.6)
        node(x + 0.75 * w, y + 0.40 * h, 0.23 * w, 0.18 * h, "SN74AHCT125N\nshifter (5 V)\n+ 330-470 ohm", fs=6.6)
        node(x + 0.75 * w, y + 0.10 * h, 0.23 * w, 0.20 * h, "8-LED WS2812B\nECO strip\n5 V (~13.3 cm)", fs=6.6)
        node(x + 0.36 * w, y + 0.84 * h, 0.28 * w, 0.14 * h, "J8 12-pin header\n3V3, GND, SDA/SCL,\nGPIO18, VBus", fs=6.2)
        node(x + 0.02 * w, y + 0.42 * h, 0.22 * w, 0.22 * h, "J1 battery\n3.7 V LiPo\n+ MT3608 boost\n5.0 V (battery only)", fs=6.0)
        arrow(b[0], b[1] + b[3] * 0.6, x + 0.24 * w, y + 0.78 * h + 0.08 * h)
        arrow(x + 0.76 * w, y + 0.86 * h, b[0] + b[2], b[1] + b[3] * 0.6)
        arrow(b[0] + b[2] * 0.5, b[1], x + 0.25 * w, y + 0.20 * h + 0.10 * h, "I2C GPIO10/11", 0.8)
        arrow(b[0] + b[2], b[1] + b[3] * 0.5, x + 0.75 * w, y + 0.49 * h, "GPIO18", 0.8)
        arrow(x + 0.865 * w, y + 0.40 * h, x + 0.865 * w, y + 0.30 * h, "DIN", 0.8)
        arrow(x + 0.13 * w, y + 0.64 * h, b[0] + b[2] * 0.2, b[1] + b[3] * 0.2, "GND", 0.8)
        c.setFont("Helvetica-Oblique", 6.6)
        c.drawString(x, y + 0.03 * h, "Not to scale - connector positions not drawn (not measured). Power paths: Step 9.")

    def fig_board(x, y, w, h):
        bw, bh = 0.78 * w, min(0.62 * h, 0.78 * w * 50.54 / 73.06)
        bx, by = x + (w - bw) / 2.0, y + 0.25 * h
        c.setLineWidth(1.1)
        c.rect(bx, by, bw, bh)
        c.setFont("Helvetica-Bold", 9)
        c.drawCentredString(x + w / 2.0, by + bh / 2.0 + 6, "ESP32-S3-Touch-LCD-2.8 (SKU 27690)")
        c.setFont("Helvetica", 8)
        c.drawCentredString(x + w / 2.0, by + bh / 2.0 - 8, "expected: 73.06 x 50.54 mm")
        c.drawCentredString(x + w / 2.0, by + bh / 2.0 - 20, "measured: ______ x ______ mm")
        c.setFont("Helvetica-Oblique", 7.4)
        c.drawCentredString(x + w / 2.0, by - 12, "Not to scale. Connector positions not drawn (nobody has measured them).")
        c.drawCentredString(x + w / 2.0, by - 22, "240 x 320 ST7789 panel; landscape 320 x 240; CST328 0x1A or CST3530 0x58 touch.")

    def fig_j8(x, y, w, h):
        pins = [
            ("1", "GND", "Ground"),
            ("2", "VBus", "USB 5 V only - see Step 9"),
            ("3", "D-", "GPIO19 / USB D-"),
            ("4", "D+", "GPIO20 / USB D+"),
            ("5", "GND", "Ground"),
            ("6", "3V3", "3.3 V output (max 800 mA from ME6217 LDO, shared with the board)"),
            ("7", "SCL", "GPIO10 - I2C only"),
            ("8", "SDA", "GPIO11 - I2C only"),
            ("9", "TXD", "GPIO43 / UART0 TX - or a regular GPIO"),
            ("10", "RXD", "GPIO44 / UART0 RX - or a regular GPIO"),
            ("11", "IO18", "GPIO18 - used for LED data in this build"),
            ("12", "IO15", "GPIO15 - free"),
        ]
        row_h = min(15.5, (h - 14) / 12.0)
        c.setFont("Helvetica-Bold", 8)
        c.drawString(x, y + h - 8, "J8 (SH1.0-12P) - pin 1 at the left; numbering as wiki Interface Description / schematic J8")
        c.setFont("Helvetica", 7.0)
        cols = [x, x + 0.07 * w, x + 0.21 * w, x + 0.42 * w]
        c.drawString(cols[0], y + h - 20, "Pin")
        c.drawString(cols[1], y + h - 20, "Label")
        c.drawString(cols[2], y + h - 20, "Function")
        yy = y + h - 26
        for num, label, func in pins:
            c.setLineWidth(0.4)
            c.line(x, yy - 2, x + w, yy - 2)
            c.setFont("Helvetica-Bold", 7.2)
            c.drawString(cols[0], yy - 10.5, num)
            c.drawString(cols[1], yy - 10.5, label)
            c.setFont("Helvetica", 7.0)
            c.drawString(cols[2], yy - 10.5, func)
            yy -= row_h
        c.setLineWidth(0.4)
        c.line(x, yy - 2, x + w, yy - 2)

    def fig_i2c(x, y, w, h):
        c.setFont("Helvetica-Bold", 8)
        c.drawString(x, y + h - 8, "Shared I2C bus: SDA = GPIO11 (J8 pin 8), SCL = GPIO10 (J8 pin 7)")
        y1 = y + h - 34
        c.setLineWidth(0.9)
        c.line(x + 10, y1, x + w - 10, y1)
        c.line(x + 10, y1 - 10, x + w - 10, y1 - 10)
        c.setFont("Helvetica", 6.8)
        c.drawString(x + 10, y1 + 3, "SDA (GPIO11)")
        c.drawString(x + 10, y1 - 19, "SCL (GPIO10)")
        devs = [("RTC PCF85063", "0x51"), ("IMU QMI8658", "0x6B"), ("MCP23017 expander", "0x20 (fitted)")]
        for i, (name, addr) in enumerate(devs):
            bx = x + 0.04 * w + i * 0.31 * w
            node(bx, y1 - 44, 0.26 * w, 26, name + "\n" + addr, fs=6.8)
            c.line(bx + 0.13 * w, y1 - 18, bx + 0.13 * w, y1 - 10)
        c.setFont("Helvetica-Bold", 8)
        c.drawString(x, y + h / 2.0 - 6, "Touch bus (its own bus): SDA = GPIO1, SCL = GPIO3")
        y2 = y + h / 2.0 - 42
        c.setLineWidth(0.9)
        c.line(x + 10, y2, x + w - 10, y2)
        c.setFont("Helvetica", 6.8)
        c.drawString(x + 10, y2 + 3, "SDA GPIO1 / SCL GPIO3")
        node(x + 0.30 * w, y2 - 32, 0.40 * w, 26, "Touch controller\nCST328 0x1A (V1) OR CST3530 0x58 (V2)", fs=6.8)
        c.line(x + 0.50 * w, y2, x + 0.50 * w, y2 - 6)
        c.setFont("Helvetica-Oblique", 6.6)
        c.drawString(x, y2 - 42, "Wiki lists 0x7E as an occupied onboard address (device unnamed; firmware names no device).")
        c.drawString(x, y2 - 52, "Firmware probes 0x1A and 0x58 and uses whichever answers.")

    def fig_buttons(x, y, w, h):
        cx, cy = x + 0.30 * w, y + 0.16 * h
        cw, ch = 0.40 * w, 0.66 * h
        c.setLineWidth(1.0)
        c.rect(cx, cy, cw, ch)
        c.setFont("Helvetica-Bold", 8.5)
        c.drawCentredString(cx + cw / 2.0, cy + ch - 12, "MCP23017")
        c.setFont("Helvetica", 7)
        c.drawCentredString(cx + cw / 2.0, cy + ch - 22, "address 0x20")
        # left side pins
        left = [("VDD", "3V3 (J8 pin 6)"), ("SDA", "GPIO11 (J8 pin 8)"), ("SCL", "GPIO10 (J8 pin 7)"),
                ("A0", "GND"), ("A1", "GND"), ("A2", "GND"), ("RESET", "3V3")]
        for i, (pin, conn) in enumerate(left):
            py = cy + ch - 28 - i * ((ch - 38) / 7.0)
            c.setFont("Helvetica-Bold", 6.4)
            c.drawString(cx + 3, py - 2, pin)
            c.setFont("Helvetica", 6.2)
            c.drawRightString(cx - 6, py - 2, conn)
            c.setLineWidth(0.4)
            c.line(cx - 3, py, cx, py)
        buttons = ["GPA0 Up", "GPA1 Down", "GPA2 Left", "GPA3 Right", "GPA4 A", "GPA5 B", "GPA6 X", "GPB0 Y", "GPB1 START"]
        for i, b in enumerate(buttons):
            py = cy + ch - 26 - i * ((ch - 34) / 9.0)
            c.setFont("Helvetica-Bold", 6.2)
            c.drawRightString(cx + cw - 3, py - 2, b)
            c.setLineWidth(0.4)
            c.line(cx + cw, py, cx + cw + 10, py)
            # switch symbol to GND
            sx = cx + cw + 10
            c.line(sx, py, sx + 8, py + 5)
            c.line(sx + 10, py, sx + 18, py)
            c.line(sx + 18, py, sx + 26, py)
            c.setFont("Helvetica", 6.0)
            c.drawString(sx + 27, py - 2, "button to GND")
        c.setFont("Helvetica-Oblique", 6.6)
        c.drawString(x, y + 28, "Internal pull-ups enabled by firmware (GPPUA/GPPUB = 0xFF): no external resistors.")
        c.drawString(x, y + 17, "Each button is active-low: switch between the expander pin and GND.")
        c.drawString(x, y + 6, "RESET must be externally biased to 3V3 (or confirm breakout pull-up [TO VERIFY]).")
        c.drawString(cx + cw + 8, cy + 2, "INT, GPA7, GPB2..GPB7: unconnected")

    def fig_dip14(x, y, w, h):
        cx, cy = x + 0.27 * w, y + 0.10 * h
        cw, ch = 0.46 * w, 0.80 * h
        c.setLineWidth(1.0)
        c.rect(cx, cy, cw, ch)
        c.setFont("Helvetica-Bold", 9)
        c.drawCentredString(cx + cw / 2.0, cy + ch + 14, "SN74AHCT125N (DIP-14, top view)")
        c.setFont("Helvetica", 6.5)
        c.drawCentredString(cx + cw / 2.0, cy + ch - 12, "pin 1 dot at lower-left")
        left = [
            ("1", "1OE", "GND"),
            ("2", "1A", "GPIO18 (J8 pin 11)"),
            ("3", "1Y", "330-470 ohm -> strip DIN"),
            ("4", "2OE", "VCC (5 V)"),
            ("5", "2A", "GND"),
            ("6", "2Y", "not connected"),
            ("7", "GND", "common ground"),
        ]
        right = [
            ("14", "VCC", "5 V rail + 100 nF to GND"),
            ("13", "4OE", "VCC (5 V)"),
            ("12", "4A", "GND"),
            ("11", "4Y", "not connected"),
            ("10", "3OE", "VCC (5 V)"),
            ("9", "3A", "GND"),
            ("8", "3Y", "not connected"),
        ]
        step = (ch - 22) / 7.0
        for i, (num, name, conn) in enumerate(left):
            py = cy + ch - 18 - i * step
            c.setFont("Helvetica-Bold", 7)
            c.drawString(cx + 4, py - 2, num + " " + name)
            c.setFont("Helvetica", 6.4)
            c.drawRightString(cx - 6, py - 2, conn)
            c.setLineWidth(0.5)
            c.line(cx, py, cx - 5, py)
        for i, (num, name, conn) in enumerate(right):
            py = cy + ch - 18 - i * step
            c.setFont("Helvetica-Bold", 7)
            c.drawRightString(cx + cw - 4, py - 2, name + " " + num)
            c.setFont("Helvetica", 6.4)
            c.drawString(cx + cw + 8, py - 2, conn)
            c.setLineWidth(0.5)
            c.line(cx + cw, py, cx + cw + 5, py)
        c.setFont("Helvetica-Oblique", 6.6)
        c.drawString(x, y + 8, "Only gate 1 is used. VCC must be 5 V (AHCT125 minimum 4.5 V). Unused inputs held at VCC or GND.")
        c.drawString(x, y - 2, "Add 100-1000 uF (>= 6.3 V) bulk capacitor across strip 5 V and GND, close to the strip.")

    def fig_power(x, y, w, h):
        # Data path
        yy = y + h - 20
        c.setFont("Helvetica-Bold", 8)
        c.drawString(x, yy + 6, "DATA PATH (always): GPIO18 (J8 pin 11) -> SN74AHCT125N 1A (pin 2) -> 1Y (pin 3) -> 330-470 ohm -> strip DIN")
        c.setLineWidth(0.8)
        node(x + 10, yy - 34, 0.17 * w, 28, "GPIO18\n(J8 pin 11)", fs=6.6)
        node(x + 0.31 * w, yy - 34, 0.20 * w, 28, "SN74AHCT125N\npin 2 (1A)", fs=6.6)
        node(x + 0.55 * w, yy - 34, 0.17 * w, 28, "pin 3 (1Y)\n330-470 ohm", fs=6.6)
        node(x + 0.77 * w, yy - 34, 0.18 * w, 28, "strip DIN\n(8 LEDs)", fs=6.6)
        arrow(x + 10 + 0.17 * w, yy - 20, x + 0.31 * w, yy - 20)
        arrow(x + 0.51 * w, yy - 20, x + 0.55 * w, yy - 20)
        arrow(x + 0.72 * w, yy - 20, x + 0.77 * w, yy - 20)
        # Two power paths
        py = y + h * 0.48
        c.setFont("Helvetica-Bold", 8)
        c.drawString(x, py + 12, "POWER PATH (choose ONE - NEVER connect both at the same time):")
        # USB path
        node(x + 6, py - 44, 0.26 * w, 30, "USB: J8 pin 2 VBus\n(USB 5 V only)", fs=6.6)
        node(x + 0.52 * w, py - 44, 0.26 * w, 30, "strip 5 V + SN74AHCT125N\npin 14 (VCC)", fs=6.6)
        arrow(x + 6 + 0.26 * w, py - 29, x + 0.52 * w, py - 29, "USB config", 0.9)
        # battery path
        node(x + 6, py - 96, 0.26 * w, 34, "Battery: J1 / battery\nconnector -> MT3608\nboost IN", fs=6.4)
        node(x + 0.36 * w, py - 96, 0.14 * w, 34, "MT3608\nOUT 5.0 V\n(set BEFORE strip)", fs=6.2)
        node(x + 0.54 * w, py - 96, 0.26 * w, 34, "strip 5 V + SN74AHCT125N\npin 14 (VCC)\ncommon ground", fs=6.4)
        arrow(x + 6 + 0.26 * w, py - 79, x + 0.36 * w, py - 79)
        arrow(x + 0.50 * w, py - 79, x + 0.54 * w, py - 79)
        # Warning box drawn on the figure
        c.setLineWidth(1.2)
        wx, wy, ww, wh = x, y + 4, w, 0.19 * h
        c.rect(wx, wy, ww, wh)
        c.setFont("Helvetica-Bold", 9)
        c.drawString(wx + 5, wy + wh - 12, "NEVER BOTH:")
        c.setFont("Helvetica-Bold", 7.6)
        c.drawString(wx + 70, wy + wh - 12, "never connect strip 5 V / pin 14 to J8 pin 2 VBus AND the boost output at the same time.")
        c.setFont("Helvetica", 7.0)
        c.drawString(wx + 5, wy + wh - 23, "Never feed the boost input from J8 pin 2 VBus / USB 5 V: the boost input is the battery only.")
        c.drawString(wx + 5, wy + wh - 33, "Never connect 3V3 or the raw battery rail (3.7-4.2 V) directly to the strip or to SN74AHCT125N pin 14.")
        c.drawString(wx + 5, wy + wh - 43, "Common ground: board GND, shifter pin 7, strip GND, and the 5 V source GND (boost GND on battery).")

    def fig_strip(x, y, w, h):
        n = 8
        pitch = (w - 40) / float(n)
        lw_ = min(pitch * 0.72, 34)
        by = y + h * 0.42
        bh = min(0.26 * h, 30)
        for i in range(n):
            bx = x + 20 + i * pitch + (pitch - lw_) / 2.0
            c.setLineWidth(0.8)
            c.rect(bx, by, lw_, bh)
            c.setFont("Helvetica", 6.0)
            c.drawCentredString(bx + lw_ / 2.0, by + bh / 2.0 - 2, str(i))
        # pads and cut marks
        c.setLineWidth(0.5)
        for i in range(n + 1):
            cx = x + 20 + i * pitch
            c.line(cx, by - 5, cx, by + bh + 5)
        c.setFont("Helvetica", 6.2)
        c.drawString(x + 20, by + bh + 12, "mark pad / cut pads between LEDs")
        # DIN / DOUT arrow
        c.setLineWidth(1.0)
        arrow(x + 20, by - 16, x + 20 + n * pitch, by - 16, None)
        c.setFont("Helvetica-Bold", 7.2)
        c.drawString(x + 20, by - 28, "DIN (controller end)")
        c.drawRightString(x + 20 + n * pitch, by - 28, "DOUT (leave unconnected on a single segment)")
        c.setFont("Helvetica", 6.8)
        c.drawString(x, y + 24, "8 LEDs at ~16.7 mm pitch = ~133 mm (13.3 cm). Cut ONLY at the marked copper pad between two LEDs.")
        c.drawString(x, y + 13, "Follow the arrow printed on the strip. Data flows DIN -> DOUT. Mark the DIN end before cutting.")
        c.drawString(x, y + 2, "Nominal pitch and cut-pad markings are [TO VERIFY] on the spool.")

    # ---- STL renderer ----------------------------------------------------------------
    def load_stl(path):
        data = open(path, 'rb').read()
        n = struct.unpack('<I', data[80:84])[0]
        tris = []
        lo = [1e30, 1e30, 1e30]
        hi = [-1e30, -1e30, -1e30]
        for i in range(n):
            off = 84 + i * 50
            v = struct.unpack('<12f', data[off:off + 48])
            a = v[3:6]
            b = v[6:9]
            cc = v[9:12]
            tris.append((a, b, cc))
            for p in (a, b, cc):
                for k in range(3):
                    lo[k] = min(lo[k], p[k])
                    hi[k] = max(hi[k], p[k])
        return tris, lo, hi

    def render_stl(c, tris, lo, hi, x, y, w, h, view, flip_y=False):
        # view: 'xy' (front/back along z), 'xz' (side along y)
        if view == 'xy':
            u_i, v_i, d_i = 0, 1, 2
        elif view == 'xz':
            u_i, v_i, d_i = 0, 2, 1
        else:
            u_i, v_i, d_i = 1, 2, 0
        u0, u1 = lo[u_i], hi[u_i]
        v0, v1 = lo[v_i], hi[v_i]
        d0, d1 = lo[d_i], hi[d_i]
        scale = min((w - 8) / max(u1 - u0, 1e-6), (h - 8) / max(v1 - v0, 1e-6))
        cu = x + 4 + (w - 8 - (u1 - u0) * scale) / 2.0
        cv = y + 4 + (h - 8 - (v1 - v0) * scale) / 2.0
        # light direction (in projected axes + depth)
        Lv = (0.35, 0.55, 0.75)
        Ln = (Lv[0] ** 2 + Lv[1] ** 2 + Lv[2] ** 2) ** 0.5
        Lv = (Lv[0] / Ln, Lv[1] / Ln, Lv[2] / Ln)
        items = []
        for a, b, cc in tris:
            # face normal
            e1 = (b[0] - a[0], b[1] - a[1], b[2] - a[2])
            e2 = (cc[0] - a[0], cc[1] - a[1], cc[2] - a[2])
            nx = e1[1] * e2[2] - e1[2] * e2[1]
            ny = e1[2] * e2[0] - e1[0] * e2[2]
            nz = e1[0] * e2[1] - e1[1] * e2[0]
            nl = (nx * nx + ny * ny + nz * nz) ** 0.5
            if nl < 1e-12:
                continue
            nx, ny, nz = nx / nl, ny / nl, nz / nl
            # brightness: abs dot so both sides of thin shell shade
            dot = abs(nx * Lv[0] + ny * Lv[1] + nz * Lv[2])
            g = 0.25 + 0.65 * dot
            depth = (a[d_i] + b[d_i] + cc[d_i]) / 3.0
            pts = [((p[u_i] - u0) * scale + cu, (p[v_i] - v0) * scale + cv) for p in (a, b, cc)]
            if flip_y:
                pts = [(px, y + 4 + (h - 8) - (py - (y + 4))) for px, py in pts]
            items.append((depth, g, pts))
        # painter's algorithm: far first (viewer at +d)
        items.sort(key=lambda t: t[0])
        c.setLineWidth(0.15)
        for depth, g, pts in items:
            set_fill(g)
            c.setStrokeGray(max(0.0, g * 0.85))
            pth = c.beginPath()
            pth.moveTo(pts[0][0], pts[0][1])
            pth.lineTo(pts[1][0], pts[1][1])
            pth.lineTo(pts[2][0], pts[2][1])
            pth.close()
            c.drawPath(pth, stroke=1, fill=1)
        c.setFillGray(0)

    def fig_battery(x, y, w, h):
        c.setFont("Helvetica-Bold", 8)
        c.drawString(x, y + h - 10, "Battery J1 (MX1.25 2-pin / PH1.25 footprint): pin 1 = BAT +, pin 2 = GND")
        node(x + 6, y + h - 52, 0.22 * w, 30, "J1 pin 1: BAT +", fs=6.8)
        node(x + 6, y + h - 88, 0.22 * w, 30, "J1 pin 2: GND", fs=6.8)
        node(x + 0.34 * w, y + h - 70, 0.30 * w, 46, "Board battery path\nQ1/Q2 AO3401 P-MOSFET\nswitch -> VCC -> 3V3 LDO U4\nME6217C33 (and 5V_PCM via R8 0R)", fs=6.4)
        node(x + 0.72 * w, y + h - 62, 0.25 * w, 30, "U1 ETA6098\ncharger only (USB-C)\nred charge LED1 + R6 3K", fs=6.2)
        arrow(x + 6 + 0.22 * w, y + h - 40, x + 0.34 * w, y + h - 50)
        arrow(x + 6 + 0.22 * w, y + h - 76, x + 0.34 * w, y + h - 60)
        # power key and hold
        c.setFont("Helvetica-Bold", 8)
        c.drawString(x, y + h - 108, "Power key latch (firmware follows Waveshare demo PWR_Init):")
        node(x + 6, y + 22, 0.26 * w, 34, "Power key\nGPIO6 Key_BAT\n(active low, input)", fs=6.4)
        node(x + 0.38 * w, y + 22, 0.28 * w, 34, "GPIO7 BAT_Control\n(output, active high)\nlatches battery power", fs=6.4)
        arrow(x + 6 + 0.26 * w, y + 39, x + 0.38 * w, y + 39)
        c.setFont("Helvetica", 6.6)
        c.drawString(x, y + 12, "Sequence: GPIO6 input; GPIO7 output low; wait 100 ms; if GPIO6 still low, drive GPIO7 high to hold power.")
        c.drawString(x, y + 3, "On USB the board is powered through D3 regardless of the key. Power hold only: no shutdown, sleep or deep-sleep. [TO VERIFY]")

    def fig_stl(x, y, w, h):
        front_path = os.path.join(ROOT, 'hardware', 'moonboy-shell-front.stl')
        back_path = os.path.join(ROOT, 'hardware', 'moonboy-shell-back.stl')
        ft, flo, fhi = load_stl(front_path)
        bt, blo, bhi = load_stl(back_path)
        fsz = "front: %.2f x %.2f x %.2f mm" % (fhi[0] - flo[0], fhi[1] - flo[1], fhi[2] - flo[2])
        bsz = "back: %.2f x %.2f x %.2f mm" % (bhi[0] - blo[0], bhi[1] - blo[1], bhi[2] - blo[2])
        pane_w = w / 3.0
        # Front view of front shell
        c.setFont("Helvetica-Bold", 7.4)
        c.drawCentredString(x + pane_w * 0.5, y + h - 10, "FRONT (hardware/moonboy-shell-front.stl)")
        render_stl(c, ft, flo, fhi, x, y + 26, pane_w - 4, h - 40, 'xy')
        # Back view of back shell (flipped horizontally)
        c.drawCentredString(x + pane_w * 1.5, y + h - 10, "BACK (hardware/moonboy-shell-back.stl)")
        render_stl(c, bt, blo, bhi, x + pane_w, y + 26, pane_w - 4, h - 40, 'xy', flip_y=True)
        # Side view (yz) of both shells, drawn in separate halves
        c.drawCentredString(x + pane_w * 2.5, y + h - 10, "SIDE (front shell then back shell)")
        render_stl(c, ft, flo, fhi, x + 2 * pane_w, y + 26, pane_w / 2.0 - 3, h - 40, 'yz')
        render_stl(c, bt, blo, bhi, x + 2 * pane_w + pane_w / 2.0 + 2, y + 26, pane_w / 2.0 - 3, h - 40, 'yz')
        c.setFont("Helvetica", 6.8)
        c.drawString(x, y + 12, "Rendered from hardware/moonboy-shell-front.stl and moonboy-shell-back.stl - true dimensions: " + fsz + "; " + bsz)
        c.drawString(x, y + 3, "Overall shell face 140 x 72 mm (from the STL bounding box). Orthographic shaded views, flat-shaded from each triangle's face normal.")

    FIG_DRAW = {
        "topology": fig_topology,
        "board": fig_board,
        "j8": fig_j8,
        "i2c": fig_i2c,
        "buttons": fig_buttons,
        "dip14": fig_dip14,
        "power": fig_power,
        "strip": fig_strip,
        "battery": fig_battery,
    }
    FIG_HEIGHT = {
        "topology": 62 * mm,
        "board": 62 * mm,
        "j8": 88 * mm,
        "i2c": 78 * mm,
        "buttons": 92 * mm,
        "dip14": 84 * mm,
        "power": 106 * mm,
        "strip": 58 * mm,
        "battery": 76 * mm,
    }

    def place_figure(key, caption, y):
        if key == "stl":
            h = 88 * mm
            y = ensure(y, h + 22)
            fig_stl(L, y - h, R - L, h)
            y -= h + 4
        else:
            h = FIG_HEIGHT[key]
            y = ensure(y, h + 22)
            FIG_DRAW[key](L, y - h, R - L, h)
            y -= h + 4
        y = para(caption, y, "Helvetica-Oblique", 7.6, width=R - L, lead=9.4)
        return y - 6

    # ---- cover -----------------------------------------------------------------------
    new_page()
    y = H - 70 * mm
    c.setFont("Helvetica-Bold", 26)
    c.drawCentredString(W / 2.0, y, COVER["title"])
    y -= 26
    c.setFont("Helvetica", 14)
    c.drawCentredString(W / 2.0, y, COVER["subtitle"])
    y -= 30
    c.setFont("Helvetica", 12)
    c.drawCentredString(W / 2.0, y, COVER["firmware"])
    y -= 22
    c.drawCentredString(W / 2.0, y, COVER["date"])
    y -= 22
    c.drawCentredString(W / 2.0, y, COVER["note"])
    y -= 50
    c.setFont("Helvetica", 9)
    c.drawCentredString(W / 2.0, y, "Printable bench companion to docs/BUILD.md (the reference for facts and sources).")
    y -= 14
    c.drawCentredString(W / 2.0, y, "One content source: tools/make_build_guide.py writes both the Markdown and this PDF.")

    # ---- page 1 ----------------------------------------------------------------------
    y = new_page()
    c.setFont("Helvetica-Bold", 15)
    c.drawString(L, y, "Page 1: what you are building")
    y -= 22
    y = para(INTRO["para"], y)
    y -= 8
    c.setFont("Helvetica-Bold", 11)
    c.drawString(L, y, "Safety")
    y -= 15
    for s in INTRO["safety"]:
        y = para("* " + s, y, "Helvetica", 8.6, x=L + 4, width=R - L - 4, lead=11)
        y -= 2
    y -= 6
    # STOP box
    sw = R - L
    laid = []
    for kind, saw, do in STOP:
        laid.append((kind, wrap(saw, "Helvetica-Bold", 8.4, sw - 42), wrap(do, "Helvetica", 8.2, sw - 42)))
    h = 22 + sum((len(a) + len(b)) * 11.0 + 4 for _, a, b in laid)
    y = ensure(y, h + 6)
    top = y
    c.setLineWidth(1.3)
    c.rect(L, top - h, sw, h)
    c.setFont("Helvetica-Bold", 10.5)
    c.drawString(L + 5, top - 14, "STOP CONDITIONS - decide these before you are tired")
    yy = top - 28
    for kind, a, b in laid:
        c.setFont("Helvetica-Bold", 9.2)
        c.drawString(L + 5, yy, kind)
        for ln in a:
            c.setFont("Helvetica-Bold", 8.4)
            c.drawString(L + 40, yy, ln)
            yy -= 11
        for ln in b:
            c.setFont("Helvetica", 8.2)
            c.drawString(L + 40, yy, ln)
            yy -= 11
        yy -= 4
    y = top - h - 12

    # ---- steps -----------------------------------------------------------------------
    for st in STEPS:
        y = new_page()
        c.setFont("Helvetica-Bold", 15)
        for ln in wrap(st["title"], "Helvetica-Bold", 15, R - L):
            c.drawString(L, y, ln)
            y -= 18
        y -= 6
        for blk in st["blocks"]:
            kind = blk[0]
            if kind == "p":
                y = para(blk[1], y)
                y -= 5
            elif kind == "h":
                y = ensure(y, 16)
                c.setFont("Helvetica-Bold", 10.5)
                c.drawString(L, y, blk[1])
                y -= 14
            elif kind == "box":
                y = boxed(blk[1], blk[2], y)
            elif kind == "bullets":
                for ln in blk[1]:
                    y = para("- " + ln, y, "Helvetica", 8.8, x=L + 3, width=R - L - 3, lead=11)
                y -= 4
            elif kind == "table":
                hdr, rows, widths = blk[1], blk[2], blk[3]
                total = sum(widths)
                cols = [w / total * (R - L) for w in widths]
                pad = 3
                # measure each row
                def row_h(cells, font, size):
                    mx = 1
                    for cell, cw in zip(cells, cols):
                        lines = wrap(str(cell), font, size, cw - 2 * pad)
                        mx = max(mx, len(lines))
                    return mx * (size + 2.0) + 2 * pad
                rh = row_h(hdr, "Helvetica-Bold", 7.8)
                y = ensure(y, rh + 14)
                c.setLineWidth(0.5)
                cx = L
                c.setFont("Helvetica-Bold", 7.8)
                for cell, cw in zip(hdr, cols):
                    c.rect(cx, y - rh, cw, rh)
                    c.drawString(cx + pad, y - 9, str(cell))
                    cx += cw
                y -= rh
                for r in rows:
                    rh = row_h(r, "Helvetica", 7.6)
                    if y - rh < BOT:
                        y = new_page()
                    cx = L
                    c.setLineWidth(0.4)
                    for cell, cw in zip(r, cols):
                        c.rect(cx, y - rh, cw, rh)
                        c.setFont("Helvetica", 7.6)
                        lines = wrap(str(cell), "Helvetica", 7.6, cw - 2 * pad)
                        ty = y - pad - 7
                        for ln in lines:
                            c.drawString(cx + pad, ty, ln)
                            ty -= 9.6
                        cx += cw
                    y -= rh
                y -= 8
            elif kind == "checks":
                for ln in blk[1]:
                    lines = wrap(ln, "Helvetica", 8.8, R - L - 24)
                    h = len(lines) * 11.0 + 3
                    if y - h < BOT:
                        y = new_page()
                    c.setLineWidth(0.8)
                    c.rect(L, y - 9, 8, 8)
                    c.setFont("Helvetica", 8.8)
                    for ln2 in lines:
                        c.drawString(L + 14, y - 8, ln2)
                        y -= 11
                    y -= 2
                y -= 4
            elif kind == "fig":
                key, caption = blk[1], blk[2]
                if key == "stl":
                    y = place_figure("stl", caption, y)
                else:
                    y = place_figure(key, caption, y)
            elif kind == "pagebreak":
                y = new_page()

    # Shell STL figure: place at end of Step 2 (after the board outline) for the inspection page.
    # Simpler and deterministic: add it as part of Step 2 if not present; we instead insert it explicitly
    # by appending a separate figure page before Step 3. See below.

    footer()
    c.showPage()
    c.save()
    return state["page"]


# The STL shell views belong with the kit/inspection (the case is not part of this round, but the shell
# files exist in hardware/ and the guide shows their true dimensions). It is drawn on its own figure
# after Step 2 so it does not crowd the wiring figures. This keeps the content source single: the
# Markdown carries the same caption text.
SHELL_CAPTION = ("Rendered from hardware/moonboy-shell-front.stl and hardware/moonboy-shell-back.stl - "
                 "true dimensions. Front 140.00 x 72.00 x 13.00 mm; back 140.00 x 72.00 x 6.00 mm; overall "
                 "shell face 140 x 72 mm (STL bounding box). Orthographic shaded views (front, back, side), "
                 "flat-shaded from each triangle's face normal. The shell/case is not part of this bench round.")


if __name__ == "__main__":
    root = ROOT
    md_path = os.path.join(root, 'docs', 'BUILD_GUIDE.md')
    rel_md = 'docs/BUILD_GUIDE.md'
    if "--check" in sys.argv:
        raw = open(md_path, 'rb').read() if os.path.exists(md_path) else b""
        on_disk = check_ascii_bytes(raw, rel_md)
        generated = ascii_only(markdown(), rel_md + ' (generated source)')
        if on_disk != generated:
            sys.exit("docs/BUILD_GUIDE.md is not what tools/make_build_guide.py produces.\n"
                     "Edit the script, not the guide, then run it to regenerate both files.")
        print("build guide matches its generator (ASCII only)")
        raise SystemExit(0)
    content = ascii_only(markdown(), rel_md)
    with open(md_path, 'w', encoding='utf-8', newline='\n') as f:
        f.write(content)
    out_pdf = os.path.join(root, 'docs', 'BUILD_GUIDE.pdf')
    pages = pdf(out_pdf)
    print("wrote %s and %s (%d pages)" % (md_path, out_pdf, pages))
