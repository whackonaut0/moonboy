# Moonbase ideas — the ledger before the ledger

**Status: vision only.** The decisions ledger still says *Moonbase — vision only, not designed until
after v1*. This file is the holding pen, not a design. Nothing here is a promise, a spec or a
decision; nothing here may leak into v1 firmware, SDK or Moon Studio work until the Director
says so.

Opened 2026-12-18. Source: whacko (Director), captured from two Picotron desktop screenshots.

Note (2026-12-22 UTC): the Director's editor roadmap (`docs/WHACKO_WORLD_ROADMAP.md`, summarised in
`docs/EDITORS.md`) now names the Moonbase editors (SoulSphere, NotEnoughMana, MerlinScroll,
RandomSelect, ClickingBooks, Moonpal Studio) and the retro/romhacking suites. This draft is still
an unedited holding pen.

---

## How to read this

Each entry has:

- **Pitch** — one or two plain sentences.
- **Tags** — `ui`, `launcher`, `apps`, `audio`, `editor`, `network`, `hardware`, `community`, `fun`.
- **Touches** — what it would need from the console that does not exist today. Problems, not plans.
- **Open** — the question that has to be answered before it can be designed.

State words, used sparingly, only when the Director has actually said:

| | |
|---|---|
| **IDEA** | captured, nothing decided |
| **LEANING** | the Director gave a preference in passing |
| **DECIDED** | the Director ruled it. Goes into `docs/DECISIONS_LEDGER.md`, not here |

---

## The vibe (not an entry — the thing all entries answer to)

The Moonbase should feel like a **relic from an alternate reality**. Reference is whacko's Picotron
desktop: pixelated chrome, wobbly windows with a title bar and a close knob, a dense little system
tray, a live wallpaper (sprite centred, waving like a Geocities flag, starfield scrolling behind),
and a file manager that looks like it came out of 1995 but runs on 2026 hardware.

The look is cheap. The *feel* is the work: windows that wobble slightly when moved, icons that
click, a cursor with a little trail, sounds for open/close/error. If it does not feel good to
touch, the project has not landed.

---

## The list

### MB-01 — Pixelated UI shell
**Tags:** ui · launcher
Windows 95 / Windows 1 / Apple II / Red Hat 6 era look: grey bevels, 1-pixel borders, hard-cornered
dialogs, a proper title bar on every window, draggable "wobbly" windows. Like Picotron's desktop
and its `/carts/games` window.

**Touches:** Moonbase needs its own windowing layer, not the single-card launcher Moonboy has. The
existing launcher is a cart, 320×240, one card at a time — that stays for Moonboy.
**Open:** Moonbase screen size and palette rules first. Moonboy's 50 × 5-shade palette is fixed in
the console and "a game may not define colours — this is the charm". Does moonOS keep that rule,
or does the OS get a wider palette than the games?

---

### MB-02 — Browser, fake internet, or neither
**Tags:** network · apps
**State:** LEANING (torn — "part of me thinks it would be cool if the moonbase could act as a daily
driver, part of me feels giving it internet access defeats the point of the console").

Three shapes, not one question:

1. **No browser, no network.** The console stays a console.
2. **A fake internet ("MoonNet").** An app that looks and feels like browsing: curated "pages" made
   by creators, a directory, maybe a guestbook. No real internet. Fits the relic-from-another-
   reality vibe exactly — a 1996 web that never existed.
3. **Real browser + real network.** Daily-driver territory.

**Separate but related:** online multiplayer for games (Soulsphere was built for it and wants to
come to Moonbase). That is not the same decision as a browser — a console can do multiplayer
without a browser, and a browser without multiplayer.

**Touches:** the ledger holds "**no other new cart API without asking first**" — anything that lets
a cart talk to the network is a new cart API and comes to the Director as an options memo first.
Also: Wi-Fi on the board, and the ESP32-S3 has one radio shared with everything else.
**Open:** which shape for the browser; and separately, which shape for multiplayer.

---

### MB-03 — Dynamic wallpaper engine
**Tags:** ui · fun
Built into moonOS, easy to use. A user uploads a PNG, centres it on the screen, picks an effect
from a menu (waving flag, float, bounce, spin, glow…), and chooses a dynamic background behind it
(scrolling starfield, etc.). Picotron's is the reference: the whackonaut PNG waving like a Geocities
flag, starfield behind.

**Touches:** needs a PNG reader in the OS, a small effect list, and enough CPU to animate the
background without starving whatever window is open. "Wallpapers" already exist as a concept in
the Picotron `/desktop` folder — the directory listing suggests files, not a single setting.
**Open:** are effects a fixed built-in list (safe, shippable) or a scriptable plugin format
(risky, later)?

---

### MB-04 — Anaglyphic 3D
**Tags:** hardware · fun · community
Red/cyan glasses. Already discussed to death — the Director is confident: if Virtual Boy homebrew
can be ported, it is on.

**Touches:** the panel is a colour LCD at 320×240 on Moonboy; anaglyph means drawing each frame in
red and cyan offset. Whether a Virtual Boy game is *portable* at all depends on the emulator's
hardware assumptions (it was a 384×224 dual-screen system with its own weirdness) — this is a
porting project, not a switch.
**Open:** is anaglyph a game-level feature (a mode a cart asks for) or an OS-level display mode?

---

### MB-05 — A workstation: run Moon Studio inside moonOS
**Tags:** editor · apps
The Moonbase as a device that can make the games that run on itself. Inside moonOS: Moon Studio
Editor, plus a **sprite editor** and a **music and sound effect editor**. Workhouse and playhouse.

**Touches:** Moon Studio today is an SDL2 desktop app in C, written for a mouse and a keyboard.
A Moonbase build means: a different windowing/input layer, a screen the size of a small tablet, and
touch or controller instead of a mouse. The limits doc already says maps bigger than 256×256 cells
are "for the Moonbase or for export in sections" — so the Moonbase is already expected to be the
bigger canvas.
**Open:** is the in-OS editor a port of Moon Studio, or a separate lighter editor that shares
its file format? (Porting is honest but expensive; a second editor means two codebases to keep in
sync.)

---

### MB-06 — Screensavers
**Tags:** ui · fun
Old screensavers — flying windows, starfield, pipes, bouncing logo, maze — ported to moonOS. Many
are common knowledge and small.

**Touches:** needs an idle timer and a way to draw full-screen without a window. Cheap and high
charm.
**Open:** none really. This one is nearly free.

---

### MB-07 — Moonboy ↔ Moonbase link play
**Tags:** network · hardware · fun
Can the two consoles touch tips and play certain games together?

**Touches:** depends entirely on MB-02's network answer. Local wireless (same room) is a different
problem from internet play — and much easier. A cable is out unless the boards have a spare port.
**Open:** link play over Wi-Fi, or nothing. If Wi-Fi: same-room only, or internet?

---

### MB-08 — Moonbase Agents (the Microsoft Agent revival)
**Tags:** ui · apps · community · fun
Original characters, prerendered sprites, in the spirit of the old desktop assistants — Merlin,
Peedy, the Genie — and desktop pets. They do the old Assistant jobs: scheduling, tips and tricks,
tell a joke, reminders. Two halves:

- **The agent itself** — lives on the desktop, talks, animates.
- **An agent editor** — sculpt your own, and an **Adoption Agency** where devs download pets and
  share their own.

**Touches:** the assistant needs a UI and a script/behaviour format that is simple enough for a
creator to author. Scheduling needs a clock that survives a power cycle (RTC on the board, listed
as unassigned in the ledger).
**Open (legal, not ours to guess):** Microsoft Agent the *software* is dead and its characters are
Microsoft's — the safe path is original characters, which is what the Director already proposed.
**Check, do not assume:** the names Merlin / Peedy / Bonzi Buddy may be live trademarks; the
concept of a desktop assistant is not. Worth a look before any name is printed, not before the art
is drawn.

---

### MB-09 — Media player (VLC-like)
**Tags:** apps · audio
A built-in media player. The Moonbase is never sold — it is a device you keep, so a good media
player is a real reason to pick it up.

**Touches:** VLC itself is a desktop application under GPL; "VLC built in" more likely means
"a media player with a VLC-grade feature list" or a licensed/ported core. Decoding video on an
ESP32-S3 is possible for small resolutions and a few codecs — this is a real question to cost,
not a given.
**Open:** what does the Director actually want to play — music files, short video, or streams?

---

### MB-10 — Controller scheme, BYOC at launch
**Tags:** hardware
At launch Moonbase is **BYOC — bring your own controller**. A Moonbase controller comes later.
The button scheme matches Moonboy's, with the extra inputs:

```
d-pad  (up/down/left/right)
left analogue stick
right analogue stick
A  B        (bottom row of the face buttons)
X  Y        (above A and B)
L1  L2
R1  R2
```

**Touches:** Moonboy's input today is nine buttons plus touch — a cart sees those nine. Two sticks,
four shoulders and two extra face buttons would be new inputs a Moonboy game does not have. Either
Moonbase-only carts use them, or the SDK grows them for both consoles (a new cart API → options memo).
**Open (legal):** the Director asked about renaming L1/L2/R1/R2 "for legal purposes". Two plain
letters and a number are a weak trademark, and the Microsoft precedent he is thinking of
(Start/Back, not shoulder buttons) was a different fight — but this is the sort of thing to check
before printing, not before drawing. The *layout* is the part worth being careful with.

---

## Also on the table from the existing ledger

These are already written down as **REVISIT IF THE LIBRARY GROWS** and are natural Moonbase
candidates — carried here so the checklist does not miss them:

| Idea | Where it is now |
|---|---|
| **Denser multi-card launcher** | the single-card launcher is deliberate on a 2.8″ panel; a Moonbase-class screen is where density starts to make sense |
| **Streaming cart audio** | costed: 8 KB a voice, 32 KB for four, ~9% of SD bandwidth, 5–10 ms to start |
| **Lifting the editor's shell for another console** | waits until Moon Studio settles — the same question MB-05 asks about porting it into moonOS |

---

## Checklist (empty — filled in when Moonbase work starts)

| # | Item | Shape chosen | First step | Done |
|---|---|---|---|---|
| 01 | Pixelated UI shell | — | — | ☐ |
| 02 | Browser / fake internet / multiplayer | — | — | ☐ |
| 03 | Dynamic wallpaper engine | — | — | ☐ |
| 04 | Anaglyphic 3D | — | — | ☐ |
| 05 | Moon Studio + sprite + music editors in moonOS | — | — | ☐ |
| 06 | Screensavers | — | — | ☐ |
| 07 | Moonboy ↔ Moonbase link play | — | — | ☐ |
| 08 | Moonbase Agents | — | — | ☐ |
| 09 | Media player | — | — | ☐ |
| 10 | BYOC controller scheme | — | — | ☐ |

---

## How to keep this honest

- Nothing leaves this file for `docs/DECISIONS_LEDGER.md` until the Director rules, with a date.
- A blank "shape chosen" cell means the question is still open, not that a default was picked.
  **A default is a decision** — `handoff/WORKING_STANDARDS.md` §11.
- Any entry that needs a new cart API goes to the Director as an options memo first: the ledger
  row "no other new cart API without asking first" has not been repealed.
