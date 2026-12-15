# Moonboy Constitution

Read this first, every session. It is short on purpose. Direction comes from the director (whacko); when this file and an older document disagree, this file wins. Technical details live in `docs/API.md` and the Developer Starter Guide; this file says what is settled.

Last updated 2026-12-01: Pivot Directive v1.0, the director's rulings of 2026-11-30 (60 fps, 5 colours, credits page, touch, editor renamed) and of 2026-12-01 (eight fonts, START held 3 s, the logo's live palette, the shell measured off the dimension drawing, the printed shell). If any of this contradicts working code, the code adapts or the contradiction is reported to the director. Nobody resolves it silently.

## 1. Mission

Moonboy is the Game Boy Advance that should have been: a beefed-up Game Boy Color that keeps continuity with the GBC. Chunky, whimsical, familiar but more. It is not a mini-PC and not an emulation box.

Test for every design decision: **"Would this feel natural in the hand of someone who loved their GBC?"**

Moonbase is the planned TV console (a beefed-up SNES). It is not specified yet and is not to be designed until after Moonboy v1. See section 3 for the one rule that matters now.

## 2. Settled (frozen: extend, do not rebuild or argue)

| Item | Spec |
|---|---|
| Board | **Waveshare ESP32-S3-Touch-LCD-2.8 (SKU 27690)** - ESP32-S3R8, 8 MB PSRAM, 16 MB flash, PCM5101 I2S DAC, CST328/CST3530 touch, 73.06 x 50.54 mm. Changed 2026-12-14 from the ESP32-C6-Touch-LCD-2.8, which had 512 KB of SRAM and no PSRAM and had forced the screen down to 160 x 120 |
| Screen | 2.8 in panel, 320x240 physical, **160x120 logical**, integer 2x scaling, sharp square pixels. Panel-locked; 24 rows fewer than the GBC's 160x144. Accepted on purpose. |
| Colour | Exactly **50 console palettes x 5 colours + transparency (shade 0)** (ruled 2026-11-30: the system should look like the GBC with a few upgrades). Games cannot define, mix or change colours (the packer and runtime refuse). Art is drawn in guide greys (five of them; the code still uses four until the 5-colour palettes arrive, see section 6). Palette 0 is the system default. The director supplies the palettes with credits; the list may change before launch. **One exception, ruled 2026-12-01: the Moonboy logo on the splash screen.** It draws from a 46th *live* palette (`LIVE_PALETTE`, colour ids 225-229) whose five shades the system cart re-tints every frame, so the wordmark fades through the whole spectrum the way an LED does. Only the system cart may touch it (`sys.tint`); a game passing 45 to `palette()` is refused exactly as before. The logo is the only thing on the device allowed to break the palette rule, and it breaks it proudly. |
| Buttons | D-pad (4), A, B, X, Y, START = 9 buttons. **No SELECT and no MENU button** (confirmed 2026-11-30: the emulator used to draw one; it was wrong and is gone). **START held for 3 s** always closes whatever is running and returns to the home screen, which starts over from its splash (ruled 2026-12-01, replacing the old X+Y+START chord); games cannot change it. BOOT, RST, the battery switch and the microSD slot are on the top edge, not the face. |
| Touch | Players may use touch to navigate the console's menus; they never have to (buttons always work). Developers may use touch in their games. The director personally dislikes touch for gaming, but the console is not made only for him. The Apollo Editor must have simple touch controls. Developers can build any game they want: a game **may require touch** (ruled 2026-11-30). Whether that is a good idea is up to the players. No safeguard, no warning: a game that needs touch cannot be played on a build without touch. |
| LEDs | Four **WS2812B-V6** RGB LEDs under the screen (the "mood strip"). The V6 revision is required, not incidental: it runs on the board's 3.3 V with a 3.3 V data line, where the original WS2812B needs 5 V and a level shifter (settled 2026-12-01 from the datasheet).: `led(i,r,g,b)`, `ledall(r,g,b)`. Firmware caps brightness and turns them off on low battery. The shell needs a light window for them. Games should use them for atmosphere. |
| 3D | Red/cyan anaglyph. `depth()` -8..8, `stereo()`, red lens over the LEFT eye. Off by default, a per-player setting. Games must be fully readable flat; essentials at depth 0. |
| Sound | Text files `sfx.txt` and `music.txt`. 4 lanes, 64 effects x 32 steps, 64 patterns. Every sound is an instrument of the console's built-in bank (no beeps, no audio import). Mono, 22050 Hz, integer maths, identical on every platform. **The 23-instrument bank is a PLACEHOLDER**; mark it so everywhere. The final bank is a launch deliverable. |
| Cart | Plain folder: `main.lua` (plus other `.lua` files via `include`, up to 52), `sheet.png` (max 128x128 = 256 sprites of 8x8), `map.csv` (max 64x64, cell `tile:palette`), `flags.txt`, `sfx.txt`, `music.txt`, `icon.png` (24x24), `meta.txt`. Packed to `.mbc` (format MBC2): 64 files and 512 KB at most in the emulator; 128 KB proposed for the device. `palette.txt` is refused. |
| Save | One string per cart, 4096 bytes, keyed by the `id:` line in `meta.txt`. The id never changes after release. |
| Lua | 5.4, 32-bit integers and floats, no `io`, `os`, `require`, `load`. 192 KB Lua memory (proposed). 5,000,000 VM instructions per callback (runaway guard). `_init`, `_update`, `_draw`. `setfps(60)` is the **default** (ruled: "smooth as butter"), including the home screen; `setfps(30)` stays available. Whether the board holds 60 is unproven. |
| Splash | Owned by the console (ruled 2026-11-30 evening). The logo pans down from above the screen, settles in the middle and waves gently like a flag; a starfield streams right to left behind it, every star in a colour taken at random from one of the 50 palettes; the LED strip twinkles with it. It **holds until the player presses a button** and never advances on its own. "PRESS A TO BEGIN" appears under the logo. The director's star sprites tumble across it, nine at a time, each spinning at its own rate and in its own direction, the near ones passing in front of the logo and the far ones behind. **LEFT and RIGHT drive the starfield** (added 2026-12-01): they are the only buttons that do not move the screen on, so they run a throttle from a slow drift the other way, through a dead stop, up to four times normal. It is a toy and resets at every boot. The logo itself cycles hue continuously on the live palette (see Colour); rolling the 50 palettes across its rows was tried first and rejected 2026-12-01 as banded and hard to look at. The boot sound is a shooting star, the sort that crosses the Game Freak logo in the early Pokemon games. |
| Home screen | Owned by the console. Settings > CREDITS is a small starfield app: each palette author's name is shown in that palette's own colours (every letter one of its three lightest), then software and sound credits. Credits are never shown on the THEME row. Everyone credited is honoured there. The cart owns the full 160x120 in game. Cards show the 24x24 icon at 2x (selected, 60x60 frame, bobbing) and 1x (neighbours, 36x36 frame). Title up to 23 characters, description up to 63, scrolling. Icon palette from `palette:` in `meta.txt`. |
| Printed shell | `hardware/moonboy-shell-front.stl` and `-back.stl`, generated from `tools/shell_dims.py`, which holds the director's measured layout in millimetres and is **the single source of truth**: the same file generates the emulator's layout header, so the picture and the part cannot drift. The front is modelled outer-face-up (looking down at it, the d-pad is on the left) and turned over in the slicer to print; built the other way it came out as the console's mirror image. **The logo patch at the bottom left is never cut** - the logo is UV printed onto it - and the generator refuses to write an STL if any post or opening lands on it, or if two posts foul each other. Nothing has been printed yet; every clearance is a guess. |
| Emulator shell | The emulator draws the real 140 x 72 mm shell. **The drawn screen rectangle and the touch hit-test must come from one function** (`screen_rect`): on 2026-12-01 they drifted apart and the pointer landed 8 mm from where it was pointing. |
| Emulator | `moonboy-emu` (Windows, Linux and Android): `--watch --carts-dir --pack --info --headless --png --wav --input --touch --3d --screen-only --fullscreen`; keys F2 F3 F5 F9 F11 Tab Esc. Draws the real 140 x 72 mm shell. **F11 fills the whole display with the Moonboy screen alone** (no shell), which is what a Steam Deck or a handheld PC wants; F2 shows and hides the shell. Ships with the SDK. |
| Text | **Eight console fonts** (ruled 2026-11-30, trimmed from ten on 2026-12-01), carried like the palettes and the instruments: `font(n)` picks one of 0..7, a game cannot supply its own, and the player picks the system font in Settings > FONT. Font 0 "Chunky Sans" is the default (5 px capitals, about 26 a line, 15 lines). Seven are Not Jam's CC0 pixel fonts; font 3 is the console's own Moonboy Round. **Every font must fit a whole screen of text: at least 20 capitals across and at least 10 lines down.** Fonts that spilled were dropped (ruled 2026-12-01); nothing in the pack fills the last two slots without spilling, so the set is eight. Measure with `textw()` and lay out rows with `fontline()`; never count characters. See `docs/API.md` section 3. |

## 3. Moonbase and what is shared

| Rule | Detail |
|---|---|
| Direction of compatibility | The Moonboy never runs Moonbase games. The Moonbase can run Moonboy games. |
| How | The Moonbase plays a Moonboy game **exactly as it is on the Moonboy**, on the TV, minus the LED strip. Same cart, unchanged. |
| What we do NOT do | Nothing extra is designed into Moonboy games, the cart format or the tools to look fancy or run differently on the Moonbase. No Moonbase fields, versions or reserved keys. (Ruled 2026-11-30: the director is not interested in that.) |
| One cart format, one palette grammar | Falls out of the rule above: the Moonbase runs the Moonboy's own carts with the Moonboy's own 50 palettes. |
| One editor | **Apollo Editor** (formerly called Lunar Base): free, for everyone, menu-based, drag-and-drop, no programming needed. It reads and writes the same plain folders and `.mbc` carts the SDK uses. No hidden format. The text formats are its storage format, so they stay simple and human-readable. Built around Moonboy's limits. |
| One personality | Crescent-moon character logo with a pie-cut eye, star motifs, whimsical. |

**The ledger: `docs/DECISIONS_LEDGER.md`** - one page listing every value as DECIDED, AWAITING
HARDWARE (with its fallback already chosen) or UNASSIGNED. Start there on bring-up day.

## 4. Open rulings (the director decides; do not assume)

| # | Question | State |
|---|---|---|
| 1 | ~~4 shades or 5 colours per palette~~ | **Ruled 2026-11-30: 5 colours + transparency. DONE 2026-11-30 evening:** 50 palettes x 5 colours are in the code, the art, the docs and the guides. |
| 6 | ~~May a game require touch?~~ | **Ruled 2026-11-30: yes, it is the developer's choice.** The directive's "must declare it" and "playable with buttons" rules no longer apply. |
| 2 | ~~Final instrument bank~~ | **Ruled 2026-12-14: the console does not carry a general instrument bank.** It carries only what its own menus need - Concert Harp (6), Marimba (19), Vibraphone (20), 130.8 KB, `const` in flash and read in place, so it costs no RAM. Games bring their own samples on the cart. The full 48-instrument VCSL bank is archived at `data/soundbank/archive/bank-full-48-instruments.txt` with every WAV still in `samples/`; it is no longer flashed. **Instrument numbers were not renumbered**: 6, 19 and 20 are what they always were, so a cart asking for 19 gets a Marimba or an error, never a different instrument. |
| 2c | ~~Cart ceiling and Lua heap~~ | **Ruled 2026-12-14: MB_CART_MAX_BYTES 5 MB and MB_LUA_MEM_LIMIT 2 MB. These are ONE DECISION and are revisitable only as a matched set, never one without the other.** A cart is held whole in memory and the engine points straight into it, so the cart and the heap come out of the same 8 MB of PSRAM: 8 MB of cart and 4 MB of heap, as the config said until today, could not both fit, and a maximum cart could not physically load. 8192 KB less a 2048 KB heap, 192 KB of map and palettes and about 200 KB of IDF, audio DMA and fragmentation leaves 5752 KB; 5 MB is that with headroom. The heap exists to catch a runaway, and at 2 MB it is still about twenty times what the engine plus a large game was measured to use. If hardware testing says otherwise, move both together and redo the arithmetic - the failure mode of moving one is a cart that will not load, and nothing will warn you. |
| 2d | ~~Internal SRAM in 3D~~ | **Ruled 2026-12-14: keep the current layout, measure, and the fallback is already chosen.** At 320 x 240 the tile sheet (256 KB), two framebuffers (150 KB), sprite flags (4 KB) and the display's DMA strips (25 KB) come to about 435 KB of the 512 KB of internal SRAM, before task stacks and ESP-IDF's own use - an estimate of roughly 60 KB that nobody has measured. The firmware logs free internal SRAM in both modes at boot so bring-up replaces the estimate with a number. **IF 3D overflows on hardware: the tile sheet moves to PSRAM.** It is read while drawing rather than written per pixel, so it survives the slower bus; the framebuffer stays in internal SRAM unconditionally. Decision made, execution pending measurement. |
| 2b | ~~Audio sample rate~~ | **Ruled 2026-12-14: 22050 Hz, fixed.** This is the output and mixing rate; each sample carries its own recorded rate and the mixer resamples, so samples are recorded at 16000 where the material does not need the top end. Settled before a cart ecosystem existed because changing it later invalidates every baked sfx and every cart's audio. |
| 3 | Final palette list | **Supplied 2026-11-30 (Color Palettes PDF): 50 palettes, palette 0 (Sadness, by finn) is the system default.** Palette 1 keeps its artist's order; palette 3 has its last two colours swapped (director's ruling). Lock before any game ships publicly. |
| 4 | Cartridge / SD physical format | Carts are `.mbc` files in a `carts` folder on a microSD card; the physical cartridge, if there is ever to be one, is not specified. **The shell is settled** (2026-12-01): see the Printed shell row in section 2. |
| 5 | Moonbase scope | Vision only. Not designed until after Moonboy v1. |

## 5. Not verified on real hardware

The board has not arrived. Untested: 60 fps, speaker loudness and bass, touch accuracy, LED brightness, anaglyph appearance on the panel, display orientation and colour order, button map, audio pins, battery readings, RAM fit, speed of 12 instrument voices, the Windows emulator, the Android build. Say so in every document. When hardware arrives: measure first, amend documents second.

## 6. Not built yet (decided in direction, absent from the code)

| Item | State |
|---|---|
| Palette numbers as named constants in Lua | Only `PALETTES` (= 45) exists. Games still use bare numbers. |
| ~~Startup animation~~ | **Built 2026-11-30 evening.** See the Splash row in section 2. The owner's first idea (a logo that smears in with a GBA-style gleam playing the palettes as a rainbow) was superseded by his second: a Game Boy-style pan, a flag wave, coloured stars and a hold until a button. |
| ~~Font~~ | **Settled 2026-11-30 evening, trimmed 2026-12-01:** eight fonts, default Chunky Sans. All CC0 except the console's own Moonboy Round. The earlier candidates (BoldPixels, 7pxMONOkeychain) were dropped on licence grounds: one disagreed with itself (CC BY-SA in the file, CC BY on its page) and the other named no licence at all. |
| Apollo Editor | Not started. Build order, once the director agrees: data viewers (sprites, map, sfx) -> scene and object editing -> music and effects editor -> pack to `.mbc`. |

## 7. Working rules

* Minimal changes. No speculative refactors and no rewrites of settled systems. Ask before creating a file that duplicates an existing document.
* Never delete earlier work. Mark superseded files or move them to an archive folder. Commit messages in plain language.
* The director decides art direction, the palette list, game design, hardware limits and branding. Builders propose.
* Plain language. Lists over jargon; offer simpler step-by-step forms when instructions get complex.
* When asked to verify: re-derive, cross-check against the documents, and report uncertainty instead of guessing.
* Public-facing text must not read as AI-written. No cutesy banter. Do not use the word "honestly".
* Do not work on Moonbase or the editor without the director's go.
