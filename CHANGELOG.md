# Moonboy changelog

Versions are `MAJOR.MINOR.PATCH`. Before 1.0 the minor number moves whenever a build
adds or changes something you would notice; the patch number moves for fixes alone.
Every binary prints its version and build date (`moonboy-emu --version`), Moon Studio shows
both in its title bar and in the bottom right corner, and every package is named with
the version, so two zips on a desktop can always be told apart.

**Editor note (2026-12-22 UTC):** entries below that mention Moon Studio describe the editor
in this tree (the `moonstudio/` code still exists and builds). Moon Studio is retired as the
product plan; the Director's editor family and roadmap are in `docs/EDITORS.md`.

## 0.21.0 - 2026-12-14

**The launcher draws at 320 x 240.** Every position on the home screen and in
settings was a pixel count for a 160 x 120 panel, so changing the resolution
alone left the whole composition in the top third with half the screen empty.
They derive from the screen now: 160 x 120 is byte-identical to before, and
320 x 240 is the same picture at twice the size.

**The cart ceiling and the Lua heap are one decision: 5 MB and 2 MB.** They were
8 MB and 4 MB, which cannot both come out of 8 MB of PSRAM - a maximum-size cart
could never have loaded, and nothing would have said so. A cart is held whole in
memory, so it is a neighbour of the heap, not of other carts in flash.

**`docs/DECISIONS_LEDGER.md`** - one page saying what is settled, what is waiting
on a measurement, and what nobody has decided. Every row that could fail on
hardware has its fallback chosen in advance.

**Boot-time memory instrumentation.** The firmware logs what internal SRAM a game
actually has and what it needs in both flat and 3D modes, and warns when 3D
leaves too little. If it does not fit, the tile sheet moves to PSRAM; the
framebuffer stays internal.

**Docs.** The LLM guide and the instrument docs still told games they could not
carry their own samples, which had become the opposite of true - and the LLM
guide is what a model reads before writing a cart. Also 45 palettes to 50, in
six places.

## 0.20.0 - 2026-12-14

**Sound works at all.** Moon Studio never started SDL's audio subsystem, so every
attempt to open an audio device failed, and the one line that opened it threw
the result away. The play buttons worked, the piano roll worked, the meters
moved, and the room stayed quiet. It had never worked on any build.

**The console carries three instruments; a game brings the rest.** The built-in
bank went from 48 instruments and 1,106 KB to three and 130.8 KB - Concert Harp,
Marimba and Vibraphone, which is what the console's own menus need. Instrument
numbers are not renumbered: 6, 19 and 20 are what they always were, so a cart
asking for 19 gets a Marimba or a clear error, never a different instrument.

Nothing was thrown away. The 48-instrument VCSL set is now `default.mbsf`, the
soundfont Moon Studio starts you with and writes into every cart it exports - 1,108
KB, about 14% of a cart. It is a plain file beside the editor, so you can
replace it, and a game that needs twelve instruments rather than forty-eight
should ship a smaller one.

No streaming machinery, because none is needed: a cart is already held whole in
memory and the engine already points straight into it, so a soundfont inside one
costs its own bytes and not one more.

**MB_AUDIO_RATE is fixed at 22050 Hz**, settled before a cart ecosystem existed
because changing it later invalidates every sound ever baked. It is the output
rate; each sample carries its own, so samples that do not need the top octave are
stored at 16000 and take 27% less room.

**Two allocation faults fixed.** The cart blob let the allocator decide where an
8 MB cart went, which with 512 KB of internal memory was a configuration-
dependent crash waiting for whoever loaded a big one. And the internal-versus-
PSRAM split written during the board migration was never actually installed, so
the framebuffer could have ended up in PSRAM and been written pixel by pixel
across a slow bus.

**Docs.** Fourteen files still described the ESP32-C6 board. The build guide told
you to wire the LED stick's data line to GPIO4, which on the S3 is the touch
panel's interrupt.

## 0.19.0 - 2026-12-14

**Sixteen steps instead of eight.** Eight was not a scene, it was a door. The
console never cared - it runs whatever list the cart gives it - so this was only
ever the editor's own storage.

**A step can ask whether it should run.** A trigger has always had an "Only if"
box deciding whether it runs at all. Every step now has the same box, with the
same wording and the same five comparisons: the player has this item, and this
variable is / is not / is over / is under / is at least some value. A step whose
condition fails is skipped and the list carries on - skipping a step is not
abandoning the scene.

**"Stop here"** is a new kind of step. It drops whatever is still queued for
that trigger. Together with the conditions above, that is a fork: do these, and
if such-and-such, go no further, otherwise carry on.

Branching a flat list can hold and a person can still read from the top. A step
that only sometimes runs says so on its own row, in gold, after what it does.

## 0.18.0 - 2026-12-14

**Play from here.** Trying a scene meant playing the game from the beginning
until you reached it. ctrl+click the map to put the start marker where you want
to begin, then press "> Play from here". The game still begins where you put
it - the marker only moves where a test run starts.

While proving that worked, it turned out a game could not begin at the top-left
corner of its first map. The cart leaves zeros out to save room and the engine
reads a missing field as zero everywhere except the starting position, where it
read it as two. Zero went in, the player came out at 2,2.

**Art that was not drawn in the console's colours can be read three ways.**
Importing a PNG that is not already in the five guide greys used to snap every
pixel to whichever of five fixed greys it sat nearest. A drawing is lit, and a
lit drawing lives in the middle of the range: a shaded ball came out in two
shades of the five. Now, on the ART tab:

- **Nearest shade** - what it did before. Right for art already drawn in the
  console's colours, where exact matches have to stay exact.
- **Spread** - stretch the art's own darkest and lightest across the five
  shades. The same ball uses all five.
- **Silhouette** - every solid pixel one shade.

With a **Levels** control to shift the picture lighter or darker before it is
cut, and a say in **what counts as nothing**: real transparency, the top-left
pixel, or the darkest or lightest colour in the picture - for art drawn on a
backdrop rather than on transparency. Changing any of them re-reads the file.

**Smaller.** A palette field gave 46% of the panel to its label, leaving the
palette's name seven characters to say "Sadness" in.

## 0.17.0 - 2026-12-14

Moon Studio starts behaving like a game editor rather than a set of tables.

**A trigger's steps are a list you write.** Saying "the door creaks, someone
speaks, you go inside" used to mean going to the ACTIONS tab, making a record,
naming it, coming back to TRIGGERS and finding that name in a dropdown - three
times over. Six tab changes and three names nobody will ever read, for three
lines of a scene. Now the steps are on the trigger:

      1  Show some words    Say:  The door is unlocked. Someone has been here.
      2  Play a sound       Sound:  Creak
      3  Go to another map  Go to map 0 at 4,4
      Add  [ + add a step  v ]

Each row says what the step does, not what it is called. Click one and its own
questions open in place. Drag it, or use the arrows, to move it. Choosing a
kind from the menu makes the step for you and opens it. Taking a step off the
list leaves the step itself in the ACTIONS tab; nothing you wrote is thrown
away because you moved it.

**Triggers are drawn on the map.** Triggers is the seventh tool over the map:
drag a box where something should happen and the trigger is made there. Click
one to pick it up, drag it to move it. The panel shows its name, when it fires,
and a line for each thing it does, with a button through to its steps. Typing
x, y, width and height into four boxes and then going to look at where they
landed was arithmetic, not editing.

**The map has a toolbar.** Paint, Fill, Rectangle, Pick, Erase, Actors and
Triggers in a row over the map. The tool used to be the last thing in the
left-hand panel, under the layers, the actors and the palette.

## 0.16.0 - 2026-12-14

Three things the editor was asking you for and then throwing away.

**Every variable you made was deleted on export.** Variables are the switches and
counters a game is built on - has the player got the key, how many crystals, is the
gate open. The exporter looked them up under the wrong name, found nothing, wrote an
empty list, and said nothing. Every game built in Moon Studio shipped with no memory of
anything that had happened in it.

**Every projectile went the same way**, for the same reason. Anything that fires,
throws, spits or shoots was missing from the cart.

**Half of every trigger was dropped.** The whole "Only if" section - *needs this item*,
*and this variable is...*, *set off by* - along with *wait first* and *every X seconds*,
was asked for in the form and never written out. A locked door that needed a key was
simply an unlocked door. The engine has understood all of it for weeks; nothing was
arriving.

**The check that should have caught this now asks a question it cannot fudge.** It used
to look for a field's name in the exported file, and only in two of the nineteen tabs -
the two already known to have been wrong once. It now changes a field, exports again and
sees whether a single byte of the cart moved, across all nineteen tabs, in under five
seconds. It then reads every name back out of the cart and looks it up in the engine the
cart ships with: 188 names written, 164 read, and the remaining 24 listed by name with
the reason each is not read yet. A name that is neither read nor on that list fails the
build, so the list can only shrink.

**The map editor has a toolbar.** Paint, Fill, Rectangle, Pick, Erase and Actors sit in a
row over the map. The tool used to be the last thing in the left-hand panel, under the
layers, the actors and the palette - the control you reach for most, below the fold.

**Smaller things.** Empty tabs say what the tab is for and offer a button, instead of
"this tab is empty" nineteen times over. Help text that ran off the edge of the panel
wraps. Animation previews are captioned "as it will look" rather than repeating the name
of the thing, and the empty preview no longer has the word "no" sitting in it. An export
that stops for a reason it has already written down says that reason instead of "Could
not write into <dir>". Moon Studio was reporting the wrong version number in its corner.

## 0.15.0 - 2026-12-08

The console stops being smaller than a Game Boy Color.

**4,096 tiles, up from 256.** One sheet holds every 8x8 block a whole game can draw. It
was 256 - half a GBC, and with 16-pixel art that came to **64 unique pieces of art for
an entire game**, a quarter of which the player's own walk frames used up. It is now
512x512 pixels: **4,096 tiles, or 1,024 unique 16x16 pieces.** Eight times a GBC, past
a GBA.

**One area is 2048x2048 pixels, up from 512x512.** That was a screen and a half on a
320x240 screen - a room. It is now about six screens by eight: a town, or a floor of a
dungeon, in one piece. Past what a GBC, GBA or SNES gave a single scrolling map.

**50 palettes, up from 45.** Five new ones for monster types the library covered badly:
Permafrost, Obsidian, Deep Trench, Static Shock, Venom. Fifty is a hard ceiling, not a
preference - a screen pixel is one byte holding `palette * 5 + shade`, and `(50+1) * 5`
is exactly 255. Ten more palettes are written and parked in `data/palettes-extra.txt`.

Measured on a full 2048x2048 map with 256 distinct tiles and four decorated layers: 974
of 4,096 tiles used, 592 KB live of the 4 MB a cart may have, packing to a 1.2 MB cart
of the 8 MB allowed.

### Fixed

- `memset(mb->sheet, 0, sizeof mb->sheet)` kept compiling after `sheet` became a
  pointer, clearing 8 bytes of a 256 KB buffer. Four of those, and the same trap in the
  tests.
- The system cart had the star sprites' tile number written down as 224. The sheet went
  from 16 columns to 64 and tile 224 moved. `SHEET_COLS`, `SPRITES`, `MAP_W` and `MAP_H`
  are Lua constants now so a cart can work a tile number out instead of writing it down.
- The console's own error messages said "palette must be 0..44" and "the console has 45
  fixed palettes" as typed-in text. Both come from the one constant now.
- `make_system_art.py` silently wiped the hand-pasted star sprites every time it ran. It
  still does, but it says so.

### Note for anyone with a cart built before this

The cart format changed: tile numbers need two bytes. `map.bin`, the ground strings and
the decoration lists all carry two bytes a tile now, and an old cart is refused by size
rather than loaded wrongly. Re-export from Moon Studio.

## 0.14.0 - 2026-12-08

The last four top-down systems that were tabs in Moon Studio with nothing behind them.

**People who come with you.** An NPC whose role is "Gun for hire" or "Joins you as an
ally" can now be hired, for money or for a particular item, and will come along. The
five ally styles all do what they say: follows and fights, follows and hangs back,
holds position, guards a place, carries your things. One who carries your things
doubles what you can take. An ally fights with the weapon their record names, and
leaves if the faction they belong to thinks too little of you.

**Making things.** A recipe can be made: its station, its four ingredients and counts,
and its output. Recipes marked "Known from the start" are available at once; the rest
are learned by using the item that teaches them. The making list opens with X at a
workbench tile.

**Growing things.** A seed planted where you stand comes up over the stages and days
its crop asks for. Crops that need watering do not grow until they are watered. Crops
that regrow come back when harvested; the rest clear the patch. X plants, X harvests.

**Riding.** A mount beside you is ridden with A and left with A. Its speed, its fuel
and what it runs on, its stamina and how fast it rests, its armour, whether you may
shoot from the saddle, what it runs down and what it cannot cross are all live. A boat
crosses water a truck cannot. A truck that runs dry puts you out on the road, and the
fuel item fills the tank rather than being eaten.

### Fixed

- Any NPC with a Damage value attacked the player on sight. That field is what they hit
  with as an ally; because the actor loop runs over everything alike it was read as an
  enemy's attack, so a gun for hire punched you across the room before you could hire
  him. Attacking and chasing now require actually meaning harm, which also makes NPC
  mood "Hostile" and role "Enemy in disguise" work for the first time.
- An item whose only job was to teach a recipe could never be used.

### Known limit

A packed cart now peaks at about 93% of the Lua memory a 160x120 cart is allowed. The
engine ships inside every cart, so that ceiling is shared between the runtime and your
game's data. A large game will reach it. Reducing it is the next piece of work.

## 0.13.0 - 2026-12-08

**Added**
- **People who are somebody.** Pressing A at whoever is in front of you talks to them, and what
  happens is decided by what they are: a shopkeeper opens their shop after their line, a quest giver
  hands over their quest, a healer puts you right, anybody else says their piece, and somebody
  marked Silent says nothing. Before this an NPC stood where it was put and sold nothing unless a
  trigger did the work.
- **Routines.** Stay put, go home at night, work by day and sleep at night, appear only at night, or
  live on one map and be nowhere else.
- **Every quest kind.** The dropdown offered seven and counted two. Reach a place, Talk to someone,
  Survive for a time and Escort someone all work, and the three with no way to say WHERE or WHO have
  the fields for it now.
- **A quest log on START**: what you have taken on, what it said, how far along you are, your level.
  A quest's Description had never been shown anywhere at all.

**Fixed**
- The player kept acting while a dialogue box was open, so pressing A to read a line also pressed A
  at whoever was standing in front of you and the conversation started over for ever.
- `_init` was setting two globals instead of its own variables, so the quest log and a half-finished
  conversation survived a restart.

## 0.12.0 - 2026-12-08

**Added — the things the editor offered and the game never did**
- **Ranged weapons and projectiles.** Pistols, rifles, shotguns with real pellets and spread,
  automatic fire while you hold the button, thrown things that fall as they fly. Magazines that
  empty, reload from your pockets and refuse to fire when you are out. Projectiles that pierce,
  bounce off walls, home onto a target, leave a status on what they hit and play their own
  fired / flying / hit / missed sounds. Enemies spit and throw them too. Two reference fields were
  missing entirely, which is why none of it could ever have worked: a weapon had no way to say what
  it fires and an enemy had no way to say what it spits.
- **An NPC can ask you something.** A conversation can end in a question with up to three answers,
  each running an action. Before this, dialogue ran in a straight line and the only branch in the
  whole editor was a trigger condition.
- **The meters are finished.** "Drawn as" chooses a bar, hearts, pips, a number or hidden; the icon
  is drawn beside it; "Where" puts it in any of five places; a swing or a shot costs what you said;
  an empty meter can stop you running or swinging, kill you, hurt you over time, apply a status or
  drain another meter; a full one can apply a status or spill into health; coming back waits out
  the rest delay. Twelve of the twenty-five fields used to do nothing.
- **Levels.** XP was counted and thrown away. Levelling follows the curve you chose and is worth
  health.
- **Day and night**, which the meters needed.
- **Movement with weight**: acceleration and friction, and a camera deadzone. Left at zero,
  movement snaps the way it always did.
- **Strafing**: "Hold a button to lock your facing" never locked anything.

**Fixed — more fields that were lying**
- A trigger's **"Wait first"** held nothing back.
- An effect's **"Lights the area"** did nothing.
- An enemy's **headshot**, **calls others nearby** and **can infect the player** did nothing - the
  last one in a zombie game. Its Death dropdown offered Explode and Split into two and both behaved
  as Vanish. Its corpse could be told to block the way and never did.
- **Variables** were plain numbers: flag, number and timer kinds, minimum and maximum all did
  nothing. A new variable defaulted to a flag, so "add 7" quietly became 1; the whole-number kind
  is first in the list now.
- A quest's **time limit** never ran out, and pleasing a faction did nothing.
- **Map changes** offered a fade, a wipe and a push, and all three cut.
- The **frame rate** setting never reached the console.
- **Pressing X** to use what you were holding crashed the cart, because the code behind it sat
  below the place that called it.
- **"Sprite size"** on a record was read by nothing - the art sheet's cell size decides it - so the
  five copies of that field are gone rather than left sitting there.

## 0.11.0 - 2026-12-07

**Fixed — Moonboy is not an 8 x 8 console**
- **A 16 x 16 character did not work anywhere.** Sprites went into a cart as one tile number and one
  8 x 8 block a frame, so every enemy drew its top-left quarter and nothing else, and the player came
  out scrambled. A sprite is now written as the list of tiles it is made of and the engine assembles
  it, which also keeps the sharing: a 16 x 16 sprite with empty corners pays for the empty tile once.
- **A walk cycle needs all four directions.** Four frames means sixteen cells; only the first quarter
  was written, so an enemy vanished the moment it turned.
- **Every ground tile drew as the one before it**, and whichever tile was interned first was invisible
  in every cart ever exported.
- The player's start was the only place not converted from editor tiles to console tiles, so a game
  placed at tile 20 started at tile 10.
- A hurting floor damaged the first meter instead of the player, so standing in acid did nothing in
  any game without meters.
- The health hearts and the first meter both drew in the top-left corner, on top of each other.

**Fixed — things the editor offered and the runtime ignored**
- A trigger's **"Only if"** was never read: a locked door that wanted a key opened for anybody.
- **"Set off by"** was never read, so only the player could trip anything.
- **"Every time" and "While inside" were the same thing** - both fired on every frame you stood in
  the box. The four repeat modes now mean four different things, and "once ever" survives a reload.
- **A kill quest counted nothing.** Kills and fetched items are counted now, and a quest pays out
  when it is met.
- The exporter hand-wrote the game settings and the actions, and carried 8 of the 69 settings and 10
  of the 23 action fields. Both are generated from the schema now, and a test fails if a field the
  editor offers does not reach the cart.
- A blank reference and the first record looked identical to the exporter, so record 0 of every table
  was unpickable: your first item could never be a drop or a reward.

**Added**
- **Statuses, effects, quests, shops and saving** all work. Poison that slows you and turns you,
  explosions that shake the screen, a trader who charges in whichever item you call money, and a
  game that comes back where it left off.
- **Conversations.** A new TALK tab: one record holds up to six boxes with their speakers, and one
  action plays the lot. Dialogue wraps, pages, types at the speed you choose, and names the speaker.
- **A dialogue box frame you can draw.** Point the new setting at a 24 x 24 patch of your own art and
  the box is drawn with its nine pieces. The shop window uses the same frame.
- **A saved project keeps its artwork.** It records where its sheets came from and keeps a copy
  beside itself, so handing somebody the folder is enough. Before this, reopening a saved project
  gave you a map of tile numbers with no art behind them.
- **Moon of the Dead** ships in `carts/` as a playable slice, and `tools/make_demo.py` rebuilds it.

**Fixed — memory**
- The engine's own code took 112 KB of the console's 192 KB before a game put anything in it. Line
  numbers are dropped from carts too big to afford them (small carts keep them; `--lua-lines` brings
  them back), and the collector, which on this heap never ran at all, now does. Engine code is 71 KB
  and a sample game holds 133 KB of the 192.

## 0.10.1 - 2026-12-07

**Fixed**
- The Windows packages shipped with no `carts` folder, so the emulator opened on "NO GAMES FOUND"
  and the sample games - MOON SLOPE among them - were nowhere. The package is built by a script now
  which packs every cart in the source tree and refuses to produce one with fewer than three.
- "NO GAMES FOUND" never said WHERE it looked. The window title now names the folder it searched,
  so an empty shelf is a thing you can act on rather than a riddle.
- **F5 at the home screen looks again**, so dropping a .mbc into the folder no longer means
  restarting the emulator to see it.

## 0.10.0 - 2026-12-07

**Added — export a cart and play it**
- **export** builds the cart and packs it into a **`.mbc` beside your project**, which is the file
  the emulator opens and the file you can send to somebody. It used to leave a folder of loose
  files and say nothing about what to do with it.
- **> play** does that and opens it in the emulator sitting next to Moon Studio. If the emulator is not
  there it says so, with the path it looked in, rather than doing nothing.
- The command line does the same, so `--export` and the button cannot come to mean different things.
- Packing goes through the same `mb_pack_dir` the emulator's `--pack` uses rather than a second copy
  in the editor. A second copy is how a cart once carried `sfx.txt` where the console wanted
  `sfx.bin` and played silence.
- The export test now plays **the .mbc Moon Studio itself packed**, not one re-packed by the emulator,
  because the path from the button to the emulator is the whole claim the editor makes.

## 0.9.1 - 2026-12-07

**Fixed**
- The desktop build had the phone's on-screen controls in it: two FULL SCREEN buttons under the
  device and a touch pad over the picture. A desktop has a keyboard, so they were clutter in front
  of the thing you are looking at and nothing else. They are built into the Android app only now.
- On Windows and Linux: **Alt+Enter goes fullscreen, Alt+Enter again leaves it.** That is the whole
  of it. F2 still shows and hides the device around the screen.

## 0.9.0 - 2026-12-07

**Added — actors can be placed on maps**
- The largest hole in the editor is closed. The MAP tab has an **Actors** mode: pick Enemy, NPC or
  Mount and which one, then click the map to put it down. Click to select, drag to move.
- Each placed one has its own **facing, behaviour** (stand, patrol either way, wander, chase on
  sight, asleep), **range**, palette override and a **tag** a trigger can name it by. So one enemy
  record can be a sleeper in a doorway and a patroller on a rooftop without being two records.
- Patrol ranges draw as a line on the map and wander and chase ranges as a box, where they will
  happen, rather than being a number you have to picture.
- The exporter writes them into the cart and the engine spawns and moves them.
- Undo covers placing, dragging and every setting; dragging one across the map is one step.

**Added — the piano roll**
- The SOUNDS tab has a grid: pitch up the side, the sound's 32 steps across. Click to write a note,
  drag to draw a run, click one again to take it out, wheel to move up and down the keyboard. It
  opens centred on whatever notes are already in the sound.
- It reads the record's own step text and writes it straight back, so the roll, the shape sliders
  and anything typed by hand can never disagree - there is only ever one copy of the notes.
- Drawing a note switches the shape sliders off for that sound, because the notes are now yours and
  nothing should write over them.

**Added — a project saved today opens in a later Moon Studio**
- Project files carry a format number. Readers skip sections and keys they do not know and default
  the ones that are missing, so adding a field is safe in both directions; a file from a newer
  Moon Studio opens here and says what this build has never heard of.
- `tests/project_v1.moon` is a real saved project frozen into the repository - six actors with
  their tags, a shape-driven sound, a painted map - and every build has to open it and find it
  intact. Renaming one field key makes it fail.

**Fixed**
- The engine used `abs()` and `flr()`, which Moonboy's Lua does not have; only `rnd()` is global.
- `check_engine2_current.sh` fails if the engine that actually ships is stale. There is a legacy
  `engine.lua` next to it, and running the wrong generator looks like it worked.

## 0.8.0 - 2026-12-07

**Changed — the phone views, after using them**
- **The d-pad is the director's own art.** It was four thin capsules; it is now four fat buttons,
  drawn from `assets/dpad.png` with a pressed frame per direction. Nearest-neighbour, so pixel art
  stays pixel art at any size.
- **Full screen now means the biggest picture, not a smaller one.** Two separate mistakes made it
  shrink. The two view buttons reserved a strip at the bottom of the shell, squeezing the device to
  make room for them; they float over the lower bezel instead. And the pad view fitted the picture
  into whatever was left above its controls, so FULL SCREEN + PAD could show a smaller Moonboy than
  the shell did - the controls float over the picture now, the way a phone does it.
- **The back button goes home.** In a fullscreen view it brings the shell back and goes to the home
  screen in one press, so the clean view - which draws nothing to aim at - can always be left without
  knowing where the invisible buttons are. X + Y + START still works.
- `--check-views` now holds full screen to being at least as large as the shell showed it, which is
  the rule that was broken, and checks that the two buttons never cover the device's screen.

## 0.7.1 - 2026-12-07

**Fixed**
- The picture sheared diagonally and walked off the right-hand edge after loading a cart whose screen
  size differs from the home screen's. The screen size became the cart's choice in 0.6.0, but the
  emulator built its texture once at startup and kept it, so SDL then wrote rows of the cart's width
  into rows of the old width. That does not fail or log anything - it just slides each row further
  right than the one above it. The texture follows the cart now.
- `--check-screen-sizes` holds the texture to the picture's size across repeated changes, so this
  cannot come back unnoticed.

## 0.7.0 - 2026-12-07

**Added — the sound effects editor**
- A sound effect is one instrument playing up to 32 notes. You could always type those notes, and you
  still can, but nobody finds a laser they like by reasoning about semitones. So the SOUNDS tab now
  has sliders that write the notes for you: starting note, how long, **slide** (how far the pitch
  travels - this one slider is most of what makes a laser a laser), **arpeggio**, **wobble**,
  **fade in / fade out / loudest**, and **scatter** for explosions and static.
- **Keep to** snaps every note to a scale, so a scattered or randomised sound still sounds like music
  rather than noise. That is what makes Randomize usable instead of a novelty.
- **Randomize** rolls a whole new sound and **Mutate** nudges the one you have, so you can walk
  towards what you are after. Both play it immediately.
- Twelve starting points as one click each: Blip, Coin, Jump, Laser, Hurt, Explosion, Powerup,
  Footstep, Pickup, Alarm, Sweep, Thud. You are never looking at zeros.
- Turn the shape off and the notes are yours to place by hand; nothing overwrites them. A new project
  now seeds one sound of each kind so both ways of working are visible.
- `--check-shapes` compiles and renders every starting point, 300 random rolls and 200 mutations in a
  row through the console's own mixer, and fails if any is silent or will not compile. It caught a
  real one on its first run: randomising the length of a looping family left the loop pointing past
  the last note, and the console refused the whole sound.

**Fixed**
- A dropdown whose option list was not the instrument bank drew as empty, showing "-" whatever its
  value was. Four of the new fields hit it at once. A list that ends in NULL now counts itself.
- The include guard in gamedata.h closed a third of the way down the file, leaving everything below
  it unprotected. Nothing had included that header twice, so it had never shown.

## 0.6.0 - 2026-12-07

**Added**
- Two buttons under the device in the emulator, which is the only way into these on a phone:
  **FULL SCREEN** puts the picture up on its own with nothing drawn over it - a Moonboy running on a
  shelf - and **FULL SCREEN + PAD** puts the picture up with touch controls.
- **Hold X + Y + START for three seconds** to come back from either. A bar across the top fills while
  you hold, so the wait does not feel like nothing happening. It is the same chord in both views
  because the clean view draws nothing to aim at: you are pressing where the buttons would be.
  START held on its own still goes home; the chord claims START only when X and Y are held with it.
- In the clean view the controls are NOT passed to the game, so a thumb resting on the glass cannot
  play it by accident. The chord still reads through. In the pad view everything works normally.
- The picture takes whichever hole the pad leaves is larger - above the controls on a tall phone,
  between them on a wide one - rather than always sitting above them.
- `--check-views` checks every layout; `--view-png PREFIX --view-size W H` draws all three.

**Fixed**
- The screen-only view assumed a 160x120 cart. It now uses whatever size the cart asked for.
- A build that does not go through the root CMakeLists (the Android app has its own) no longer fails
  to compile over the new version defines; it reports `0.0.0-dev` instead.

**Known gaps**
- The Android APK is NOT rebuilt in this release. The change is in `emu/main.c`, which the APK
  compiles, so it will appear in the next APK build - but that needs the Android SDK.

## 0.5.0 - 2026-12-07

**Added**
- A real instrument bank. 48 instruments cut from the Versilian Community Sample
  Library (CC0): pianos, harpsichord, FM keys, pipe organ, harps, strumstick, dan
  tranh, psaltery, kalimba, sax, saxello, recorders, ocarina, harmonica, didgeridoo,
  marimba, vibraphone, xylophone, glockenspiel, balafon, tubular bells, hand chimes,
  and a full kit. 1105 KB of the 1536 KB budget.
- `tools/build_vcsl_bank.py` selects and trims the samples; the octave of each one is
  measured from the recording rather than read off its file name, because VCSL names
  octaves inconsistently between instruments.
- `tools/check_bank_pitch.sh` plays nine pitched instruments on the console and fails
  if any sounds an octave from the note it was asked for.
- Version and build date on every binary, and this file.

**Fixed**
- Changing the editor's colours crashed Moon Studio. Both pickers cleared their own target
  pointer in the middle of drawing their list, and the next row read through it. The
  sprite picker had the same bug. `ui_test` now clicks a colour, so neither can
  come back quietly.

**Changed, and it breaks things**
- **Instrument numbers all moved.** The old bank had 23 synthesised instruments; the
  new one has 48 recordings, in a different order. Any `inst=` in an `sfx.txt`, or any
  `inote()` in Lua, now names a different instrument than it did before 0.5.0.
  The system cart and the SDK carts have been remapped by hand; a game of your own
  written before this build needs the same treatment. `docs/INSTRUMENTS.md` is the
  list. A drum kit used to be one instrument whose note chose the drum - each drum
  now has its own number instead.
- The boot jingle keeps its tune but plays on the new bank: the falling cascade is
  the Vibraphone (the one glassy bell that still sounds like itself three octaves
  down) and the sparkle over it is the Concert Harp.

**Known gaps**
- The sound effects editor, the piano roll and the tracker are not built yet, in that
  order. The SOUND and MUSIC tabs play what is in them but are awkward to author with.
- Actors cannot be placed on maps. Enemies, NPCs and mounts can be authored in full
  with nowhere to put them. This is the largest hole in the editor.
