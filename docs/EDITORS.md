# Moonboy and Moonbase editors

**One genre = one creator.** The Director's ruling of 2026-12-22 (UTC): "Moon Studio is out, we
decided to instead make several different editors that each focus on making a different kind of
game for moonboy." This is the same pattern as Moonbase, where SoulSphere, NotEnoughMana and
RedVoid are separate creators for separate kinds of game, not one universal editor. The source of
truth for names, genres, hosts, forks and status is the Director's roadmap,
`docs/WHACKO_WORLD_ROADMAP.md` (committed verbatim in Round 33). Where a later ruling differs from
the roadmap text, the ruling wins and the roadmap spelling is noted.

Whacko Philosophy lines from the roadmap that belong here:

> "Not every single tool has to be a Swiss army knife."
>
> "game development doesn't have to be gate kept behind hard to use engines and software."

## Moonboy Editors

### Questboy

* **Name:** Questboy
* **Genre / kind of game:** top-down games - RPGs, action RPGs, monster taming / creature
  collector RPGs (like Pokemon and Digimon), roguelikes, strategy games (Advance Wars), and
  anything top-down. Has a small section for platforming mechanics (for Link's Awakening-like
  platforming levels between top-down levels).
* **Host:** Moonboy
* **Fork-of:** not stated
* **Status:** planned
* **One-line description:** the Moonboy top-down game creator for RPGs, monster taming,
  roguelikes, strategy and other top-down games.

### Jumpboy

* **Name:** Jumpboy
* **Genre / kind of game:** platformers - Mario-likes, Sonic the Hedgehog-likes, Megaman-likes,
  Metroidvanias, infinite runners, Worms, Lemmings, and anything needing extensive platforming.
* **Host:** Moonboy
* **Fork-of:** not stated
* **Status:** planned
* **One-line description:** Moonboy's platformer game creator flagship.

### Pinboy

* **Name:** Pinboy
* **Genre / kind of game:** pinball.
* **Host:** Moonboy
* **Fork-of:** not stated
* **Status:** planned
* **One-line description:** a pinball game creator that imports sprites, sprite sheets or GIF
  files into the pinball engine and can use the screen's gyroscope for tilting or as the whole
  mechanic.

### Dungeonboy

* **Name:** Dungeonboy
* **Genre / kind of game:** pseudo-3D / first-person dungeon crawlers, with dynamic character
  portraits; less focused on top-down mechanics than Questboy.
* **Host:** Moonboy
* **Fork-of:** Questboy ("This will likely be a fork of questboy")
* **Status:** planned (fork)
* **One-line description:** a pseudo-3D dungeon crawling game maker built on Questboy's RPG DNA.

### Fightboy

* **Name:** Fightboy
* **Genre / kind of game:** fighting games and beat-em-ups (Streets of Rage / OPENBOR kind).
* **Host:** Moonboy
* **Fork-of:** not stated
* **Status:** planned
* **One-line description:** a Moonboy fighting game creator (sprites crunched for Moonboy).

## Moonbase Editors

### SoulSphere

* **Name:** SoulSphere (roadmap note: formally "Soulsphere"; the second "S" was capitalized as a
  branding change)
* **Genre / kind of game:** Doom / Strife-like games.
* **Host:** Moonbase
* **Fork-of:** not stated
* **Status:** exists today, mostly built; needs a lot of polish and some updating. Has multiplayer
  capabilities already (see OPEN below).
* **One-line description:** the Doom / Strife-like game creator for Moonbase.

### NotEnoughMana

* **Name:** NotEnoughMana (NEM; formally "Warbox")
* **Genre / kind of game:** old-school RTS / Diablo / Baldur's Gate-like games. Can import `.glb`
  models, individual sprites, sprite sheets, or `.gif` files for each sprite's animations.
* **Host:** Moonbase
* **Fork-of:** not stated
* **Status:** exists today, already being worked on; still needs a lot of work.
* **One-line description:** the Moonbase old-school RTS / action RPG creator.
* Roadmap philosophy line: "People are less likely to use vibe coding if tools to make the games
  are a lot easier to use. Robot made tools, human made experiences."

### MerlinScroll

* **Name:** MerlinScroll
* **Genre / kind of game:** full 3D RPGs - Morrowind-type big open fantasy worlds reminiscent of
  2000s-era 3D computer RPGs; works with `.glb` files.
* **Host:** Moonbase
* **Fork-of:** SoulSphere
* **Status:** planned (fork)
* **One-line description:** a full 3D RPG engine and game creator forked from SoulSphere.

### RandomSelect

* **Name:** RandomSelect (roadmap text: "Fighboy DX"; Director ruling 2026-12-22 renamed it to
  RandomSelect)
* **Genre / kind of game:** fighting games and beat-em-ups (Streets of Rage / OPENBOR-like
  capabilities); `.glb` model import capable; fewer limitations than the Moonboy fighting editor.
* **Host:** Moonbase
* **Fork-of:** Fightboy ("a Moonbase version of the Moonboy editor, probably a fork")
* **Status:** planned (fork)
* **One-line description:** Moonbase's fighting / beat-em-up engine, the equivalent of MUGEN but
  easier to use and better balanced.

### ClickingBooks

* **Name:** ClickingBooks
* **Genre / kind of game:** point-and-click adventure games (similar to Adventure Game Studio,
  much easier to use and more powerful); `.glb` model import capable.
* **Host:** Moonbase
* **Fork-of:** not stated
* **Status:** planned
* **One-line description:** Moonbase's point-and-click adventure game creator. A possible Moonboy
  exporter depends on the fidelity of the game made (OPEN below).

### Moonpal Studio

* **Name:** Moonpal Studio
* **Genre / kind of game:** virtual pets.
* **Host:** Moonpal (listed under Moonbase Editors in the roadmap; exports a custom pal/pet to
  Moonpal devices)
* **Fork-of:** not stated
* **Status:** planned
* **One-line description:** the virtual pet creator that exports a custom pal/pet to Moonpal
  devices.

## Retro System Editors

### RedVoid

* **Name:** RedVoid (formally "Redboy")
* **Genre / kind of game:** Virtual Boy (and VB Color) games.
* **Host:** Moonbase (retro system editor; target is Virtual Boy / VB Color). RedVoid games will
  not port to Moonboy (anaglyph 3D is too expensive on Moonboy for the screen size).
* **Fork-of:** not stated
* **Status:** planned
* **One-line description:** the Virtual Boy (and VB Color) game creator, with anaglyph 3D.

### SuperDragon

* **Name:** SuperDragon
* **Genre / kind of game:** SNES games. Exports a rom patch, a `.sfc` rom file, and to Moonbase.
  SuperDragon games will not be playable on Moonboy.
* **Host:** Moonbase (retro system editor; target is SNES)
* **Fork-of:** RedVoid ("forked from redvoid"; Virtual Boy-specific features gutted, remaining
  code targeted at SNES architecture)
* **Status:** planned (fork)
* **One-line description:** the SNES game creator forked from RedVoid.

## Romhacking Suites

### Helix

* **Name:** Helix
* **Genre / kind of game:** Pokemon Polished Crystal romhacking (Game Boy / Game Boy Color).
  Exports a rom patch file, a `.gbc` rom, and a game package (cart) to both Moonboy and Moonbase.
* **Host:** Moonboy and Moonbase (Game Boy / Game Boy Color romhacking suite; makes games
  compatible with Moonboy)
* **Fork-of:** not stated
* **Status:** planned
* **One-line description:** the Pokemon Polished Crystal romhacking suite. Ported Game Boy /
  Game Boy Color games show a special Game Boy (or Game Boy Color) splash screen, and on Moonboy
  their colours are changed to match Moonboy palettes as closely as possible.

### Magicant

* **Name:** Magicant
* **Genre / kind of game:** Earthbound romhacking (SNES). Exports a rom patch file, a `.sfc` rom,
  and a game cart to Moonbase.
* **Host:** Moonbase (SNES romhacking suite; SNES games are not a Moonboy focus at this time)
* **Fork-of:** not stated
* **Status:** planned
* **One-line description:** the Earthbound romhacking suite. Ported SNES games show a special
  Super Nintendo splash screen; Moonbase SNES colour palettes are still open (OPEN below).

## Shared rules across all editors

Taken from the roadmap and the Director rulings:

* All game creators/editors export to Windows, Linux, Mac and Moonbase.
* All editors run on Windows, Linux, Mac and Moonbase (Director ruling 2026-12-21).
* Moonboy editors are not usable on Moonboy devices; they run on Moonbase machines and export a
  Moonboy cart in addition to the four targets above.
* Moonbase games are not compatible with Moonboy devices.
* All Moonbase editors have anaglyph 3D features, optional for the developer.
* Romhacking suites export to Moonbase; only the Game Boy / Game Boy Color suites (Helix) make
  games compatible with Moonboy.
* Literal forks are the chosen model where the roadmap says fork-of.
* The roadmap is a five-year plan: editors may be cut, added, or combined.

## OPEN (what the roadmap leaves undecided)

In the roadmap's own words where it has them:

* **Online multiplayer on Moonbase:** "We need to have a conversation about online multiplayer
  gaming on Moonbase, because SoulSphere has multiplayer capabilities already." (SoulSphere section)
* **Moonbase colour palettes for SNES games:** "Not sure on Moonbase color palettes yet, that is
  something we still need to discuss." (Magicant section)
* **A possible Moonboy exporter for ClickingBooks:** "A possible Moonboy exporter, depending on
  fidelity of the game made? Let's discuss it when the time comes." (ClickingBooks section)
* **SNES games on Moonboy:** "We will not focus on running SNES games on Moonboy, at least not at
  this time." (Magicant section)
* **Dungeonboy and RandomSelect forks:** the roadmap says "likely" / "probably" a fork
  (Dungeonboy of Questboy, RandomSelect of Fightboy); the fork relationship is not final.
* **Renames for branding:** "some of the editors we are currently working on will be renamed for
  branding purposes" (roadmap opening). The 2026-12-22 ruling already renamed "Fighboy DX" to
  RandomSelect.
* **Editors may be cut, added or combined:** "We may choose to cut some of these editors, or
  possibly add, or even combine others." (roadmap opening)
* **Moonpal Studio host:** listed under "Moonbase Editors" in the roadmap, but it exports to
  Moonpal devices; whether the editor itself runs on Moonpal hardware is not stated.
* **Moon Studio in the tree:** the `moonstudio/` tree still exists, builds and is documented as
  Moon Studio in `docs/MOONSTUDIO.md`; its rename or repurpose to Questboy is not decided (see the
  ledger, UNASSIGNED).
