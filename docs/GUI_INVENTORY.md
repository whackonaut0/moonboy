# Moon Studio GUI inventory

Round 34, Order 5. This is a reading inventory, not a design change. No GUI code changed.

It lists every screen and tab of Moon Studio in tab order. For each tab it gives the purpose, the 
controls, the schema fields that build the form, and the tests that cover it. Field lists come from 
the schema arrays in `moonstudio/gamedata.c`. Tab names, order and groups come from `TABNAME` and 
`GROUPTABS` in `moonstudio/moonstudio.c`. Custom panels come from the tab functions in 
`moonstudio/moonstudio.c` and `moonstudio/mapedit.c`. Shared form controls come from `moonstudio/schema.c` 
and `moonstudio/schema.h`.

Test coverage text names only tests that exist in `moonstudio/CMakeLists.txt` and `CMakeLists.txt`. 
Where no test clicks a tab, this document says so.

## How the screenshots were made

Every tab has one screenshot in `build/gui-shots/tab_NN.png` (1280x800). They are not committed. 
They are made with the editor itself:

```
Moon Studio.exe --tab N --frames 1 --shot <file>
```

The `--shot` option writes a BMP image, also when the file name ends in `.png`. The capture step 
converted each BMP to PNG with PIL. `--tab N` uses the tab numbers in this document. 
The screenshots show the editor on the empty test project, not a filled project.

## The start screen

Moon Studio has no separate start screen, menu or title page. The first thing it shows is the editor 
frame. On top of that frame, `brand_splash()` in `moonstudio/brand.c` draws a short brand overlay for 
2.1 seconds (fade in 0.5 s, hold 1.1 s, fade out 0.5 s) and shows the icon, the words MOON STUDIO 
and the byline. It covers the whole window, takes no input and has no buttons. A mouse click or a key 
skips it. 
`--frames 1 --shot` does not show this overlay, so there is no screenshot of it. 
The editor starts on tab 0 (ART) with an empty project, or on the tab it was asked to open.

## The editor frame (all tabs)

These controls sit above and below the tab area and apply to every tab (`editor_frame` in 
`moonstudio/moonstudio.c`):

- **Group row**: seven group buttons, WORLD, RULES, ACTORS, THINGS, SOUND, LOGIC and PLAY. Click a group to show its tabs.
- **Top controls**: `undo`, `redo`, `export`, `> play`, `save`, `reload`, and a theme button that opens the palette picker.
- **Tab row**: the tabs of the current group, in group order.
- **Brand mark**: a small icon at the top left (`brand_corner` in `moonstudio/brand.c`).
- **Status line**: the message area at the bottom of the window. It shows messages, errors and undo labels.
- **The tab area**: the selected tab fills the middle of the window. A dropdown may open over it.

## Tab order and groups

Moon Studio has 23 tabs: four custom tabs (`ART`, `TILES`, `MAP`, `GAME`) and 19 data tabs. 
`NTAB` is 23 and `NDATA` is 19 (`FIRST_DATA` is 4).

| # | Tab | Group | Kind | Panel / schema | Screenshot |
|---|-----|-------|------|----------------|------------|
| 0 | ART | WORLD | custom | `tab_art` | `build/gui-shots/tab_00.png` |
| 1 | TILES | WORLD | custom | `tab_tileset` | `build/gui-shots/tab_01.png` |
| 2 | MAP | WORLD | custom | `tab_map` | `build/gui-shots/tab_02.png` |
| 3 | GAME | RULES | one form, not a list | `GAMEPLAY_S` (title `GAMEPLAY`, max 1) | `build/gui-shots/tab_03.png` |
| 4 | METERS | RULES | data list + form | `METER_S` (title `METERS`, meter, max 16) | `build/gui-shots/tab_04.png` |
| 5 | VARIABLES | RULES | data list + form | `VAR_S` (title `VARIABLES`, variable, max 128) | `build/gui-shots/tab_05.png` |
| 6 | ENEMIES | ACTORS | data list + form | `ENEMY_S` (title `ENEMIES`, enemy, max 128) | `build/gui-shots/tab_06.png` |
| 7 | NPCs | ACTORS | data list + form | `NPC_S` (title `NPCs`, npc, max 128) | `build/gui-shots/tab_07.png` |
| 8 | MOUNTS | ACTORS | data list + form | `MOUNT_S` (title `MOUNTS`, mount, max 32) | `build/gui-shots/tab_08.png` |
| 9 | WEAPONS | THINGS | data list + form | `WEAPON_S` (title `WEAPONS`, weapon, max 64) | `build/gui-shots/tab_09.png` |
| 10 | PROJECTILES | THINGS | data list + form | `PROJ_S` (title `PROJECTILES`, projectile, max 64) | `build/gui-shots/tab_10.png` |
| 11 | ITEMS | THINGS | data list + form | `ITEM_S` (title `ITEMS`, item, max 255) | `build/gui-shots/tab_11.png` |
| 12 | EFFECTS | THINGS | data list + form | `EFFECT_S` (title `EFFECTS`, effect, max 64) | `build/gui-shots/tab_12.png` |
| 13 | STATUSES | THINGS | data list + form | `STATUS_S` (title `STATUSES`, status, max 32) | `build/gui-shots/tab_13.png` |
| 14 | SOUNDS | SOUND | data list + form | `SOUND_S` (title `SOUNDS`, sound, max 64) | `build/gui-shots/tab_14.png` |
| 15 | MUSIC | SOUND | data list + form | `PATTERN_S` (title `MUSIC`, pattern, max 64) | `build/gui-shots/tab_15.png` |
| 16 | TRIGGERS | LOGIC | data list + form | `TRIGGER_S` (title `TRIGGERS`, trigger, max 128) | `build/gui-shots/tab_16.png` |
| 17 | ACTIONS | LOGIC | data list + form | `ACTION_S` (title `ACTIONS`, action, max 255) | `build/gui-shots/tab_17.png` |
| 18 | QUESTS | PLAY | data list + form | `QUEST_S` (title `QUESTS`, quest, max 128) | `build/gui-shots/tab_18.png` |
| 19 | CRAFTING | PLAY | data list + form | `RECIPE_S` (title `CRAFTING`, recipe, max 128) | `build/gui-shots/tab_19.png` |
| 20 | FARMING | PLAY | data list + form | `CROP_S` (title `FARMING`, crop, max 64) | `build/gui-shots/tab_20.png` |
| 21 | FACTIONS | PLAY | data list + form | `FACTION_S` (title `FACTIONS`, faction, max 32) | `build/gui-shots/tab_21.png` |
| 22 | TALK | LOGIC | data list + form | `TALK_S` (title `TALK`, talk, max 128) | `build/gui-shots/tab_22.png` |

The group order on screen is not the numeric order of the tabs. LOGIC holds tabs 16, 17 and 22; 
TALK (22) is shown last on the LOGIC row, after ACTIONS (17).

## Shared controls on data tabs

Tabs 4 to 22 use `tbl_list_panel` and `ui_form` on the right (`moonstudio/schema.c`). Every data tab has:

- **Left list panel**: the panel title is the schema title. It has three buttons: `+ new`, `copy` and `delete`. 
  The line `n of max` shows the count and the schema limit. A list below selects one record.
- **Right panel**: the title is `TITLE - record name`, or `TITLE - nothing yet` when the table has no record.
- **Form**: fields in schema order. `F_TITLE` rows are section headings. Fields with a `when` condition 
  are shown only when their condition applies. `F_ANIM` draws a preview and stores nothing.
- **Undo**: form edits and list changes go to the undo history. The undo label is `a <record kind>`
  (for example `an enemy` or `a sound`). The GAME tab uses `a game rule`.

The control labels in `moonstudio/schema.h` are: text box (`F_TEXT`), multi-line text box (`F_NOTE`), 
number box (`F_INT`, `F_FLOAT`), slider (`F_SLIDER`), checkbox (`F_BOOL`), dropdown (`F_ENUM`), 
sprite picker (`F_SPRITE`), record picker (`F_REF`), palette picker (`F_PALETTE`), animation preview (`F_ANIM`) 
and section heading (`F_TITLE`).

## Tab details

### 0. ART (WORLD)

**Screenshot:** `build/gui-shots/tab_00.png`

**Purpose:** The art library. It holds the PNG sheets imported by drag and drop. Every other tab points at a picture here.

**Code:** `tab_art` in `moonstudio/moonstudio.c`.

**Panels and controls:**

- **IMPORTED ART** panel (left): a text line `Drag a PNG onto this window.`; the sheet list or `Nothing imported yet.`; 
  the sheet source line `<w> x <h> pixels`; `Cut into squares of:` toggles 8, 16, 32 and 64; 
  a count line `<n> pictures (<n> across, <n> down)`; `Show in` palette picker; `Shades` dropdown; 
  `Nothing is` dropdown; when shades are spread, a `Levels` number box from -4 to 4 and a 
  `Uses <lo> to <hi> of 255` line; a report box with the import verdict; 
  the `Use as the map tileset` button and the `Remove this sheet` button.
- **WHAT IS IN IT** panel (middle): a scrollable view of the sheet cut into cells, with an empty message 
  when no sheet is loaded.
- **PROJECT COVER** panel (right): `Launcher cover`, `PNG, 64 x 96 max`, a drop box for the cover PNG, 
  a cover file line when loaded, a message box and a remove control. The panel is hidden when the window is too narrow 
  (`cover_w` 330, 250 or 150).
- The ART tab is never empty. It has no schema form.

**Test coverage:** Tests: `moonstudio_import_rules` and `moonstudio_import` (`--check-import`) cover the import and sheet rules. `moonstudio_art_saved` (`--check-art-saved`) saves a project with imported art and checks it comes back. `moonstudio_export_cart` (`tools/check_export.sh`) imports art and builds a cart. `moonstudio_schema_roundtrip` covers the import path of a saved project. `moonstudio_palette_picker` (`--check-palettes`) covers the palette picker used by "Show in". `moonstudio_widgets_respond` covers the shared widgets. No test clicks the ART tab as a tab.

### 1. TILES (WORLD)

**Screenshot:** `build/gui-shots/tab_01.png`

**Purpose:** Tile behaviour. Pick a tile on the map tileset and say what it does (solid, slow, damage, door and more).

**Code:** `tab_tileset` in `moonstudio/mapedit.c`.

**Panels and controls:**

- **TILESET** panel (left): the tileset line or `No artwork yet.`; sheet source line; `Which sheet are the tiles on?` 
  list; `Tile size of this sheet` toggles 8, 16, 32 and 64; tile count line; `Preview in` palette picker; 
  tile behaviour controls for the selected tile: `Behaviour` dropdown with the tile types (none, solid, slow, 
  damage, water, door, ice and others from `TT_NAME`), extra number fields for the chosen type, and 
  `Show colours` checkbox.
- **SHEET - click a tile** panel (right): the tileset sheet, drawn in the preview palette. Click a tile to select it.
- The TILES tab is never empty. It has no schema form.

**Test coverage:** Tests: `moonstudio_platformer_e2e` clicks WORLD -> TILES, selects a tile behaviour and checks the exported game uses it. `moonstudio_undo` (`--check-undo`) covers world edits, including tile and map changes. No other test clicks the TILES tab.

### 2. MAP (WORLD)

**Screenshot:** `build/gui-shots/tab_02.png`

**Purpose:** The map editor. It holds the maps, their layers, placed actors and triggers, and the canvas you paint on.

**Code:** `tab_map` in `moonstudio/mapedit.c`.

**Panels and controls:**

- **MAPS** panel (left): `+ new`, `resize` and `delete` buttons; map list; `Name` text box, `Width` and `Height` 
  number boxes; a line `<w> x <h> tiles at <n>px`; `> Play from here` button and the start-marker line; 
  a **Triggers** section with the trigger `When` dropdown and `Say what happens >` button when trigger mode is on; 
  a **Layers** section with layer toggles and the layer help text; checkboxes `Dim the other layers`, 
  `Show grid`, `Show triggers`, `Show screen frame`; the screen frame size line; an **Actors** section with 
  the `Kind` dropdown, actor list, `Facing` and `Does` dropdowns, a tag line, `remove this one` button and 
  the placed count; `Painting in` palette picker.
- **Canvas** (middle): the map grid on the selected layer. A bar over the canvas has the tool toggles from `TOOLS` 
  (paint, fill, pick and so on), `Actors` and `Triggers` mode toggles, and the canvas hint 
  `ctrl+wheel zooms   right-drag pans`. Click and drag to paint or place; ctrl+click moves the test start marker.
- **TILES** panel (right): a palette of tiles from the tileset. Click one to select the tile to paint.
- The MAP tab is never empty. It has no schema form.

**Test coverage:** Tests: `moonstudio_platformer_e2e` clicks WORLD -> MAP, paints on the canvas and checks the exported game. `moonstudio_play_from_here` (`--check-play`) covers the test-run start marker and its export override. `moonstudio_undo` (`--check-undo`) covers map paint, fill and undo. `moonstudio_export_cart` paints and exports. No test clicks the trigger, actor or layer controls on the MAP tab.

### 3. GAME (RULES)

**Screenshot:** `build/gui-shots/tab_03.png`

**Purpose:** The rules of the whole game. One record, not a list. Fields that do not apply stay hidden.

**Code:** `GAME` branch in `editor_frame` (`moonstudio/moonstudio.c`). Schema: `GAMEPLAY_S` in `moonstudio/gamedata.c`.

**Panel and controls:**

- **THE RULES OF YOUR GAME** panel, with the line `These apply to the whole game. Fields that do not apply stay hidden.`
- One form, built from `GAMEPLAY_F` (77 entries, including 12 section headings and 1 note). There is no list panel, 
  no `+ new`, `copy` or `delete`. The form scrolls.
- The form has 1 text box, 17 dropdowns, 2 sprite pickers, 3 palette pickers, 1 animation preview, 16 number boxes, 
  16 checkboxes, 5 decimal boxes, 2 sliders, 1 record picker, 1 note and the section headings. Field list below.
- When the view changes, the code moves the seeded action button: side-on moves it to Up, top-down moves it to the talk/attack button, 
  unless the author picked one.

**Fields (`GAMEPLAY_F`, `moonstudio/gamedata.c`):**

- **Game title** (`title`) - text box
**The player**

- **First frame** (`player_spr`) - sprite picker
- **Size** (`player_size`) - dropdown
- **Palette** (`player_pal`) - palette picker (50 console palettes)
- **Walking, as it will look** (``) - live animation preview (not stored in the record)
- **Starts at x** (`start_x`) - number box
- **Starts at y** (`start_y`) - number box
- **Menus and text** (`ui_pal`) - palette picker (50 console palettes)
- **Start the music** (`music_on`) - checkbox
**What kind of game is this**

- **Genre** (`genre`) - dropdown
- **Camera angle** (`view`) - dropdown
- **Movement** (`move_style`) - dropdown
- **Allow diagonals** (`diagonals`) - checkbox
- **Walk speed** (`walk`) - number box (decimal)
- **Run speed** (`run`) - number box (decimal)
- **Gets going in** (`accel`) - slider
- **Stops in** (`friction`) - slider
**Buttons**

- **Jump** (`btn_jump`) - dropdown
- **Run / hold** (`btn_run`) - dropdown
- **Talk / attack** (`btn_action`) - dropdown
- **Use / craft** (`btn_use`) - dropdown
- **Quick slots** (`btn_slots`) - dropdown
- **Players can change the buttons** (`players_remap`) - checkbox
**Gravity and jumping**

- **Things fall** (`gravity_on`) - checkbox - shown only when `view` applies
- **Gravity** (`gravity`) - number box (decimal) - shown only when `view` applies
- **Jump height** (`jump`) - number box (decimal) - shown only when `view` applies
- **Fastest fall** (`fall_max`) - number box (decimal) - shown only when `view` applies
- **Jumps in a row** (`jumps`) - number box - shown only when `view` applies
- **Grace after a ledge** (`coyote`) - number box - shown only when `view` applies
- **Taller jump if held** (`var_jump`) - checkbox - shown only when `view` applies
**Camera**

- **Camera** (`camera`) - dropdown
- **Slack before it moves** (`deadzone`) - number box - shown only when `camera` applies
- **Screen shake** (`shake`) - checkbox
**The player**

- **Show health as hearts** (`hearts`) - checkbox
- **Starting health** (`max_hp`) - number box
- **Safe after a hit** (`iframes`) - number box
- **Knocked back when hit** (`knockback`) - checkbox
- **When you die** (`respawn`) - dropdown
- **One life only** (`permadeath`) - checkbox
**Fighting**

- **Aiming** (`aim`) - dropdown
- **Can shoot while moving** (`shoot_moving`) - checkbox
**Day and night**

- **Day and night** (`daynight`) - checkbox
- **Minutes in a day** (`day_len`) - number box - shown only when `daynight` applies
**Carrying things**

- **Inventory slots** (`slots`) - number box
- **Quick slots** (`hotbar`) - number box
- **Weight limit** (`weight_on`) - checkbox
- **Can carry** (`weight_max`) - number box - shown only when `weight_on` applies
- **What people trade in** (`money_item`) - record picker (list of records from another tab)
- **Drop everything on death** (`drop_on_death`) - checkbox
**Getting stronger**

- **Experience and levels** (`xp_on`) - checkbox
- **Highest level** (`max_level`) - number box - shown only when `xp_on` applies
- **Levels get harder** (`xp_curve`) - dropdown - shown only when `xp_on` applies
**Sneaking**

- **Stealth** (`stealth`) - checkbox
- **Can crouch** (`crouch`) - checkbox - shown only when `stealth` applies
- **Walking is heard from** (`noise_walk`) - number box - shown only when `stealth` applies
- **Running is heard from** (`noise_run`) - number box - shown only when `stealth` applies
- **A gunshot is heard from** (`noise_shot`) - number box - shown only when `stealth` applies
**The console**

- **Screen** (`screen`) - dropdown
- **Frames per second** (`fps`) - dropdown
- **Starting map** (`start_map`) - number box
- **Text speed** (`text_speed`) - dropdown
- **Dialogue box frame** (`frame_spr`) - sprite picker
- **Frame palette** (`frame_pal`) - palette picker (50 console palettes)
- **Between maps** (`transition`) - dropdown
- **Designer notes** (`notes`) - multi-line text box

**Test coverage:** Tests: `moonstudio_platformer_e2e` clicks RULES -> GAME and edits genre, view, start_x and start_y. `moonstudio_export_covers` checks that every field of `GAMEPLAY_F` reaches the exported cart. `moonstudio_widgets_respond` covers the form widgets. No other test clicks the GAME tab.

### 4. METERS (RULES)

**Screenshot:** `build/gui-shots/tab_04.png`

**Purpose:** A meter is a bar that goes up and down. Health, fuel, hunger, a boss shield - anything the player watches.

**Code:** data tab `T[cur - FIRST_DATA]` in `editor_frame` (`moonstudio/moonstudio.c`). Schema: `METER_S`, array `METER_F` in `moonstudio/gamedata.c`.

**Panel and controls:**

- **Left list panel** `METERS`: `+ new`, `copy`, `delete`, the line `n of 16`, and a list of records of kind `meter`.
- **Right panel**: `METERS - <record name>` (or `METERS - nothing yet`), with a scrolling form built from `METER_F`.

**Fields (`METER_F`, `moonstudio/gamedata.c`):**

- **Name** (`name`) - text box
- **Icon** (`icon`) - sprite picker
- **Palette** (`pal`) - palette picker (50 console palettes)
**How it reads**

- **Drawn as** (`units`) - dropdown
- **Shown on screen** (`hud`) - checkbox
- **Where** (`hud_slot`) - dropdown - shown only when `hud` applies
- **Shade** (`colour_shade`) - number box - shown only when `hud` applies
**The numbers**

- **Maximum** (`maximum`) - number box
- **Starts at** (`start`) - number box
**What empties it**

- **Drains a minute** (`drain_per_min`) - number box
- **Extra while running** (`drain_running`) - number box
- **Cost per swing or shot** (`drain_attacking`) - number box
- **Extra at night** (`drain_at_night`) - number box
**What fills it**

- **Refilled by** (`refill_kind`) - dropdown
- **Comes back a minute** (`regen_per_min`) - number box
- **After resting (seconds)** (`regen_delay`) - number box
**When it runs out**

- **At zero** (`empty_does`) - dropdown
- **Damage a second** (`empty_dps`) - number box - shown only when `empty_does` applies
- **Applies** (`empty_status`) - record picker (list of records from another tab) - shown only when `empty_does` applies
- **Drains** (`empty_meter`) - record picker (list of records from another tab) - shown only when `empty_does` applies
- **Cannot run at zero** (`blocks_running`) - checkbox
- **Cannot attack at zero** (`blocks_attacking`) - checkbox
- **Counts as low below** (`low_at`) - number box
- **Sound when low** (`snd_low`) - record picker (list of records from another tab)
**When it is full**

- **At full** (`full_does`) - dropdown
- **Applies** (`full_status`) - record picker (list of records from another tab) - shown only when `full_does` applies
- **Designer notes** (`notes`) - multi-line text box

**Test coverage:** Data and export: `moonstudio_schema_roundtrip` (`--selftest`) saves and reloads every data table, including this one, and checks that keys are unique. `moonstudio_export_covers` (`--check-export-covers`) changes every field of every data tab and checks that the exported cart changes. Shared controls: `moonstudio_widgets_respond` (`ui_test`) drives the form widget types and the reference-list popup through synthetic mouse and key events. No test clicks this tab.

### 5. VARIABLES (RULES)

**Screenshot:** `build/gui-shots/tab_05.png`

**Purpose:** A variable remembers one thing for you. Whether a door is open, how many coins, which ending the player earned.

**Code:** data tab `T[cur - FIRST_DATA]` in `editor_frame` (`moonstudio/moonstudio.c`). Schema: `VAR_S`, array `VAR_F` in `moonstudio/gamedata.c`.

**Panel and controls:**

- **Left list panel** `VARIABLES`: `+ new`, `copy`, `delete`, the line `n of 128`, and a list of records of kind `variable`.
- **Right panel**: `VARIABLES - <record name>` (or `VARIABLES - nothing yet`), with a scrolling form built from `VAR_F`.

**Fields (`VAR_F`, `moonstudio/gamedata.c`):**

- **Name** (`name`) - text box
- **Kind** (`kind`) - dropdown
- **Starts at** (`start`) - number box
- **Lowest** (`minimum`) - number box - shown only when `kind` applies
- **Highest** (`maximum`) - number box - shown only when `kind` applies
- **Kept in the save file** (`saved`) - checkbox
- **Shown on screen** (`shown`) - checkbox
- **Beside this icon** (`show_icon`) - sprite picker - shown only when `shown` applies
- **Designer notes** (`notes`) - multi-line text box

**Test coverage:** Data and export: `moonstudio_schema_roundtrip` (`--selftest`) saves and reloads every data table, including this one, and checks that keys are unique. `moonstudio_export_covers` (`--check-export-covers`) changes every field of every data tab and checks that the exported cart changes. Shared controls: `moonstudio_widgets_respond` (`ui_test`) drives the form widget types and the reference-list popup through synthetic mouse and key events. No test clicks this tab.

### 6. ENEMIES (ACTORS)

**Screenshot:** `build/gui-shots/tab_06.png`

**Purpose:** An enemy is something that wants to hurt the player. How much it takes, how hard it hits, how it moves and when it notices you.

**Code:** data tab `T[cur - FIRST_DATA]` in `editor_frame` (`moonstudio/moonstudio.c`). Schema: `ENEMY_S`, array `ENEMY_F` in `moonstudio/gamedata.c`.

**Panel and controls:**

- **Left list panel** `ENEMIES`: `+ new`, `copy`, `delete`, the line `n of 128`, and a list of records of kind `enemy`.
- **Right panel**: `ENEMIES - <record name>` (or `ENEMIES - nothing yet`), with a scrolling form built from `ENEMY_F`.

**Fields (`ENEMY_F`, `moonstudio/gamedata.c`):**

**Identity**

- **Name** (`name`) - text box
- **Sprite** (`sprite`) - sprite picker
- **Palette** (`pal`) - palette picker (50 console palettes)
- **Walk frames** (`frames`) - number box
**Animation**

- **Walking - first frame** (`spr_move`) - sprite picker
- **Walking - how many** (`n_move`) - number box
- **Walking - ticks a frame** (`spd_move`) - number box
- **Walking, as it will look** (``) - live animation preview (not stored in the record)
- **Attacking - first frame** (`spr_attack`) - sprite picker
- **Attacking - how many** (`n_attack`) - number box
- **Attacking - ticks a frame** (`spd_attack`) - number box
- **Attacking, as it will look** (``) - live animation preview (not stored in the record)
- **Being hurt - first frame** (`spr_hurt`) - sprite picker
- **Being hurt - how many** (`n_hurt`) - number box
- **Dying - first frame** (`spr_death`) - sprite picker
- **Dying - how many** (`n_death`) - number box
- **Dying - ticks a frame** (`spd_death`) - number box
- **Dying, as it will look** (``) - live animation preview (not stored in the record)
**The corpse**

- **Corpse picture** (`spr_corpse`) - sprite picker
- **Corpses** (`corpse_mode`) - dropdown
- **Stays for (seconds)** (`corpse_secs`) - number box - shown only when `corpse_mode` applies
- **Corpse blocks the way** (`corpse_blocks`) - checkbox - shown only when `corpse_mode` applies
**Body**

- **Health** (`hp`) - number box
- **Armour** (`armour`) - number box
- **Headshot kills it** (`headshot`) - checkbox
- **Walk speed** (`speed`) - number box (decimal)
- **Chase speed** (`chase_speed`) - number box (decimal)
**Brain**

- **Idle behaviour** (`move`) - dropdown
- **Notices the player by** (`spot`) - dropdown
- **Notice range** (`sight`) - slider
- **Gives up after** (`lose`) - number box
- **Calls others nearby** (`calls`) - checkbox
**Attack**

- **Attack** (`attack`) - dropdown
- **What it spits or throws** (`proj`) - record picker (list of records from another tab) - shown only when `attack` applies
- **Damage** (`damage`) - number box
- **Reach** (`reach`) - number box (decimal)
- **Frames between attacks** (`cooldown`) - number box
- **Can infect the player** (`infects`) - checkbox
**When it dies**

- **Death** (`death`) - dropdown
- **Usually drops** (`drop`) - record picker (list of records from another tab)
- **Drop chance** (`drop_pct`) - slider
- **XP given** (`xp`) - number box
- **Is a boss** (`boss`) - checkbox
- **Designer notes** (`notes`) - multi-line text box

**Test coverage:** Data and export: `moonstudio_schema_roundtrip` (`--selftest`) saves and reloads every data table, including this one, and checks that keys are unique. `moonstudio_export_covers` (`--check-export-covers`) changes every field of every data tab and checks that the exported cart changes. Shared controls: `moonstudio_widgets_respond` (`ui_test`) drives the form widget types and the reference-list popup through synthetic mouse and key events. No test clicks this tab.

### 7. NPCs (ACTORS)

**Screenshot:** `build/gui-shots/tab_07.png`

**Purpose:** An NPC is somebody who is not trying to kill you. They talk, sell things, follow you, or just stand there looking like they live here.

**Code:** data tab `T[cur - FIRST_DATA]` in `editor_frame` (`moonstudio/moonstudio.c`). Schema: `NPC_S`, array `NPC_F` in `moonstudio/gamedata.c`.

**Panel and controls:**

- **Left list panel** `NPCs`: `+ new`, `copy`, `delete`, the line `n of 128`, and a list of records of kind `npc`.
- **Right panel**: `NPCs - <record name>` (or `NPCs - nothing yet`), with a scrolling form built from `NPC_F`.

**Fields (`NPC_F`, `moonstudio/gamedata.c`):**

- **Name** (`name`) - text box
- **Sprite** (`sprite`) - sprite picker
- **Palette** (`pal`) - palette picker (50 console palettes)
- **Mood** (`mood`) - dropdown
- **What they are** (`role`) - dropdown
**Animation**

- **Standing - first frame** (`spr_idle`) - sprite picker
- **Standing - how many** (`n_idle`) - number box
- **Standing - ticks a frame** (`spd_idle`) - number box
- **Standing, as it will look** (``) - live animation preview (not stored in the record)
- **Walking - first frame** (`spr_move`) - sprite picker
- **Walking - how many** (`n_move`) - number box
- **Walking - ticks a frame** (`spd_move`) - number box
- **Walking, as it will look** (``) - live animation preview (not stored in the record)
- **Talking - first frame** (`spr_talk`) - sprite picker
- **Talking - how many** (`n_talk`) - number box
- **Being hurt - first frame** (`spr_hurt`) - sprite picker
- **Being hurt - how many** (`n_hurt`) - number box
- **Dying - first frame** (`spr_death`) - sprite picker
- **Dying - how many** (`n_death`) - number box
- **Dying - ticks a frame** (`spd_death`) - number box
- **Dying, as it will look** (``) - live animation preview (not stored in the record)
- **Corpse picture** (`spr_corpse`) - sprite picker
- **Corpses** (`corpse_mode`) - dropdown
- **Stays for (seconds)** (`corpse_secs`) - number box - shown only when `corpse_mode` applies
**Shop**

- **Sells** (`sells1`) - record picker (list of records from another tab) - shown only when `role` applies
- **Sells** (`sells2`) - record picker (list of records from another tab) - shown only when `role` applies
- **Sells** (`sells3`) - record picker (list of records from another tab) - shown only when `role` applies
- **Sells** (`sells4`) - record picker (list of records from another tab) - shown only when `role` applies
- **Buys** (`buys_kind`) - dropdown - shown only when `role` applies
- **Mark-up (per cent)** (`markup`) - number box - shown only when `role` applies
- **Restocks every (days)** (`restock`) - number box - shown only when `role` applies
**Hiring and allying**

- **Costs to hire** (`hire_cost`) - number box - shown only when `role` applies
- **Or wants this item** (`hire_item`) - record picker (list of records from another tab) - shown only when `role` applies
- **Leaves if standing drops below** (`loyalty`) - number box - shown only when `role` applies
- **While with you they** (`ally_style`) - dropdown - shown only when `role` applies
- **Fights with** (`ally_weapon`) - record picker (list of records from another tab) - shown only when `role` applies
- **Can be revived when downed** (`revive`) - checkbox - shown only when `role` applies
**If it comes to a fight**

- **Armed** (`armed`) - checkbox
- **Carries** (`weapon`) - record picker (list of records from another tab) - shown only when `armed` applies
- **Damage** (`damage`) - number box
**Where they are**

- **Routine** (`schedule`) - dropdown
- **Lives on map** (`home_map`) - number box
- **Faction** (`faction`) - record picker (list of records from another tab)
- **Behaviour** (`move`) - dropdown
- **Health** (`hp`) - number box
- **Cannot be killed** (`essential`) - checkbox
**Talking**

- **First line** (`greeting`) - multi-line text box
- **Gives the quest** (`gives`) - record picker (list of records from another tab)
- **Sells** (`trades`) - checkbox
- **Designer notes** (`notes`) - multi-line text box

**Test coverage:** Data and export: `moonstudio_schema_roundtrip` (`--selftest`) saves and reloads every data table, including this one, and checks that keys are unique. `moonstudio_export_covers` (`--check-export-covers`) changes every field of every data tab and checks that the exported cart changes. Shared controls: `moonstudio_widgets_respond` (`ui_test`) drives the form widget types and the reference-list popup through synthetic mouse and key events. No test clicks this tab.

### 8. MOUNTS (ACTORS)

**Screenshot:** `build/gui-shots/tab_08.png`

**Purpose:** A mount is something the player rides. A horse, a truck, a boat - faster than walking, and it can cross what you cannot.

**Code:** data tab `T[cur - FIRST_DATA]` in `editor_frame` (`moonstudio/moonstudio.c`). Schema: `MOUNT_S`, array `MOUNT_F` in `moonstudio/gamedata.c`.

**Panel and controls:**

- **Left list panel** `MOUNTS`: `+ new`, `copy`, `delete`, the line `n of 32`, and a list of records of kind `mount`.
- **Right panel**: `MOUNTS - <record name>` (or `MOUNTS - nothing yet`), with a scrolling form built from `MOUNT_F`.

**Fields (`MOUNT_F`, `moonstudio/gamedata.c`):**

- **Name** (`name`) - text box
- **Kind** (`kind`) - dropdown
- **Sprite** (`sprite`) - sprite picker
- **Palette** (`pal`) - palette picker (50 console palettes)
**Animation**

- **Standing - first frame** (`spr_idle`) - sprite picker
- **Standing - how many** (`n_idle`) - number box
- **Moving - first frame** (`spr_move`) - sprite picker
- **Moving - how many** (`n_move`) - number box
- **Moving - ticks a frame** (`spd_move`) - number box
- **Moving, as it will look** (``) - live animation preview (not stored in the record)
**Handling**

- **Top speed** (`speed`) - number box (decimal)
- **Gets going in** (`accel`) - slider
- **Turning** (`turn`) - slider
- **Takes (frames) to get on** (`mount_time`) - number box
**Keeping it going**

- **Burns fuel** (`fuel_on`) - checkbox
- **Runs on** (`fuel_item`) - record picker (list of records from another tab) - shown only when `fuel_on` applies
- **Tank holds** (`fuel_max`) - number box - shown only when `fuel_on` applies
- **Seconds a unit lasts** (`fuel_burn`) - number box - shown only when `fuel_on` applies
- **Tires out** (`stamina_on`) - checkbox
- **Seconds of running** (`stamina_max`) - number box - shown only when `stamina_on` applies
- **Seconds to recover fully** (`rest_rate`) - number box - shown only when `stamina_on` applies
- **Spooked by** (`scared_by`) - dropdown
**Taking damage**

- **Condition** (`hp`) - number box
- **Protects the rider by** (`armour`) - number box
- **Can be wrecked** (`can_break`) - checkbox
- **Repaired with** (`repair_item`) - record picker (list of records from another tab) - shown only when `can_break` applies
**Carrying and fighting**

- **Seats** (`seats`) - number box
- **Extra inventory slots** (`cargo`) - number box
- **Can shoot while riding** (`shoot_riding`) - checkbox
- **Runs actors down** (`run_over`) - checkbox
- **Damage done by ramming** (`run_over_damage`) - number box - shown only when `run_over` applies
**The world**

- **Noise** (`noise`) - dropdown
- **Draws listeners to it** (`draws_horde`) - checkbox
- **Crosses water** (`crosses_water`) - checkbox
- **Crosses rubble** (`crosses_rubble`) - checkbox
- **Stopped by** (`blocked_by`) - dropdown
- **Stays where you leave it** (`stays_put`) - checkbox
- **Designer notes** (`notes`) - multi-line text box

**Test coverage:** Data and export: `moonstudio_schema_roundtrip` (`--selftest`) saves and reloads every data table, including this one, and checks that keys are unique. `moonstudio_export_covers` (`--check-export-covers`) changes every field of every data tab and checks that the exported cart changes. Shared controls: `moonstudio_widgets_respond` (`ui_test`) drives the form widget types and the reference-list popup through synthetic mouse and key events. No test clicks this tab.

### 9. WEAPONS (THINGS)

**Screenshot:** `build/gui-shots/tab_09.png`

**Purpose:** A weapon is what the player attacks with. Its reach, its damage, how fast it swings, and what it sounds like.

**Code:** data tab `T[cur - FIRST_DATA]` in `editor_frame` (`moonstudio/moonstudio.c`). Schema: `WEAPON_S`, array `WEAPON_F` in `moonstudio/gamedata.c`.

**Panel and controls:**

- **Left list panel** `WEAPONS`: `+ new`, `copy`, `delete`, the line `n of 64`, and a list of records of kind `weapon`.
- **Right panel**: `WEAPONS - <record name>` (or `WEAPONS - nothing yet`), with a scrolling form built from `WEAPON_F`.

**Fields (`WEAPON_F`, `moonstudio/gamedata.c`):**

**Identity**

- **Name** (`name`) - text box
- **Kind** (`kind`) - dropdown
- **Sprite** (`sprite`) - sprite picker
- **Palette** (`pal`) - palette picker (50 console palettes)
**Damage**

- **Damage per hit** (`damage`) - number box
- **Shots per trigger** (`pellets`) - number box
- **Spread** (`spread`) - slider
- **Range** (`range`) - number box (decimal)
- **Knockback** (`knockback`) - slider
**Handling**

- **Frames between shots** (`rate`) - number box
- **What it fires** (`proj`) - record picker (list of records from another tab) - shown only when `kind` applies
- **Ammo type** (`ammo`) - dropdown
- **Magazine** (`mag`) - number box
- **Reload frames** (`reload`) - number box
- **Noise** (`noise`) - dropdown
**Wear**

- **Durability** (`durability`) - number box
- **Repaired with** (`repair`) - record picker (list of records from another tab)
- **Two handed** (`two_handed`) - checkbox
- **Designer notes** (`notes`) - multi-line text box

**Test coverage:** Data and export: `moonstudio_schema_roundtrip` (`--selftest`) saves and reloads every data table, including this one, and checks that keys are unique. `moonstudio_export_covers` (`--check-export-covers`) changes every field of every data tab and checks that the exported cart changes. Shared controls: `moonstudio_widgets_respond` (`ui_test`) drives the form widget types and the reference-list popup through synthetic mouse and key events. No test clicks this tab.

### 10. PROJECTILES (THINGS)

**Screenshot:** `build/gui-shots/tab_10.png`

**Purpose:** A projectile is anything that flies. Bullets, arrows, fireballs, a thrown rock. What it hits and what it does on the way.

**Code:** data tab `T[cur - FIRST_DATA]` in `editor_frame` (`moonstudio/moonstudio.c`). Schema: `PROJ_S`, array `PROJ_F` in `moonstudio/gamedata.c`.

**Panel and controls:**

- **Left list panel** `PROJECTILES`: `+ new`, `copy`, `delete`, the line `n of 64`, and a list of records of kind `projectile`.
- **Right panel**: `PROJECTILES - <record name>` (or `PROJECTILES - nothing yet`), with a scrolling form built from `PROJ_F`.

**Fields (`PROJ_F`, `moonstudio/gamedata.c`):**

- **Name** (`name`) - text box
- **Sprite** (`sprite`) - sprite picker
- **Palette** (`pal`) - palette picker (50 console palettes)
- **Frames** (`frames`) - number box
- **Ticks a frame** (`spd_frame`) - number box - shown only when `frames` applies
- **In flight, as it will look** (``) - live animation preview (not stored in the record)
- **Spins as it flies** (`spin`) - checkbox
**Flight**

- **Speed** (`speed`) - number box (decimal)
- **Range** (`range`) - number box (decimal)
- **Falls** (`gravity`) - number box (decimal)
- **Follows its target** (`homing`) - slider
- **Size** (`size`) - dropdown
- **Stopped by** (`stopped_by`) - dropdown
- **Passes through** (`pierce`) - number box
- **Bounces** (`bounces`) - number box
**What it does**

- **Damage** (`damage`) - number box
- **Leaves behind** (`applies`) - record picker (list of records from another tab)
**What you see**

- **Trail** (`trail`) - record picker (list of records from another tab)
- **When it hits** (`hit_effect`) - record picker (list of records from another tab)
- **When it misses** (`miss_effect`) - record picker (list of records from another tab)
**What you hear**

- **Fired** (`snd_fire`) - record picker (list of records from another tab)
- **While flying** (`snd_fly`) - record picker (list of records from another tab)
- **Hit something** (`snd_hit`) - record picker (list of records from another tab)
- **Missed** (`snd_miss`) - record picker (list of records from another tab)
- **Bounced** (`snd_bounce`) - record picker (list of records from another tab) - shown only when `bounces` applies
- **Designer notes** (`notes`) - multi-line text box

**Test coverage:** Data and export: `moonstudio_schema_roundtrip` (`--selftest`) saves and reloads every data table, including this one, and checks that keys are unique. `moonstudio_export_covers` (`--check-export-covers`) changes every field of every data tab and checks that the exported cart changes. Shared controls: `moonstudio_widgets_respond` (`ui_test`) drives the form widget types and the reference-list popup through synthetic mouse and key events. No test clicks this tab.

### 11. ITEMS (THINGS)

**Screenshot:** `build/gui-shots/tab_11.png`

**Purpose:** An item is anything the player can carry. Keys, food, ammunition, treasure, the thing a quest asked for.

**Code:** data tab `T[cur - FIRST_DATA]` in `editor_frame` (`moonstudio/moonstudio.c`). Schema: `ITEM_S`, array `ITEM_F` in `moonstudio/gamedata.c`.

**Panel and controls:**

- **Left list panel** `ITEMS`: `+ new`, `copy`, `delete`, the line `n of 255`, and a list of records of kind `item`.
- **Right panel**: `ITEMS - <record name>` (or `ITEMS - nothing yet`), with a scrolling form built from `ITEM_F`.

**Fields (`ITEM_F`, `moonstudio/gamedata.c`):**

- **Name** (`name`) - text box
- **Kind** (`kind`) - dropdown
- **Sprite** (`sprite`) - sprite picker
- **Palette** (`pal`) - palette picker (50 console palettes)
- **Stacks up to** (`stack`) - number box
- **Weight** (`weight`) - number box (decimal)
- **Which ammo** (`ammo`) - dropdown - shown only when `kind` applies
- **Trade value** (`value`) - number box
**Using it**

- **What it does** (`use`) - dropdown
- **How much** (`amount`) - number box
- **Lasts (frames)** (`duration`) - number box
- **Used up** (`consumed`) - checkbox
- **Designer notes** (`notes`) - multi-line text box

**Test coverage:** Data and export: `moonstudio_schema_roundtrip` (`--selftest`) saves and reloads every data table, including this one, and checks that keys are unique. `moonstudio_export_covers` (`--check-export-covers`) changes every field of every data tab and checks that the exported cart changes. Shared controls: `moonstudio_widgets_respond` (`ui_test`) drives the form widget types and the reference-list popup through synthetic mouse and key events. No test clicks this tab.

### 12. EFFECTS (THINGS)

**Screenshot:** `build/gui-shots/tab_12.png`

**Purpose:** An effect is something you see or feel for a moment. An explosion, a screen shake, a flash of light, a puff of dust.

**Code:** data tab `T[cur - FIRST_DATA]` in `editor_frame` (`moonstudio/moonstudio.c`). Schema: `EFFECT_S`, array `EFFECT_F` in `moonstudio/gamedata.c`.

**Panel and controls:**

- **Left list panel** `EFFECTS`: `+ new`, `copy`, `delete`, the line `n of 64`, and a list of records of kind `effect`.
- **Right panel**: `EFFECTS - <record name>` (or `EFFECTS - nothing yet`), with a scrolling form built from `EFFECT_F`.

**Fields (`EFFECT_F`, `moonstudio/gamedata.c`):**

- **Name** (`name`) - text box
- **First frame** (`sprite`) - sprite picker
- **Palette** (`pal`) - palette picker (50 console palettes)
- **Frames** (`frames`) - number box
- **Ticks a frame** (`spd_frame`) - number box
- **How it plays** (``) - live animation preview (not stored in the record)
- **Repeats** (`loops`) - number box
- **Drawn over everything** (`above`) - checkbox
- **Sound** (`sound`) - record picker (list of records from another tab)
- **Shakes the screen** (`shake`) - number box
- **Lights the area** (`light`) - dropdown
- **Hurts anything nearby** (`damage`) - number box
- **Out to (tiles)** (`radius`) - number box - shown only when `damage` applies
- **Leaves behind** (`applies`) - record picker (list of records from another tab)
- **Designer notes** (`notes`) - multi-line text box

**Test coverage:** Data and export: `moonstudio_schema_roundtrip` (`--selftest`) saves and reloads every data table, including this one, and checks that keys are unique. `moonstudio_export_covers` (`--check-export-covers`) changes every field of every data tab and checks that the exported cart changes. Shared controls: `moonstudio_widgets_respond` (`ui_test`) drives the form widget types and the reference-list popup through synthetic mouse and key events. No test clicks this tab.

### 13. STATUSES (THINGS)

**Screenshot:** `build/gui-shots/tab_13.png`

**Purpose:** A status is something that sticks to you for a while. Poisoned, burning, slowed, shielded. It ticks away and then it is gone.

**Code:** data tab `T[cur - FIRST_DATA]` in `editor_frame` (`moonstudio/moonstudio.c`). Schema: `STATUS_S`, array `STATUS_F` in `moonstudio/gamedata.c`.

**Panel and controls:**

- **Left list panel** `STATUSES`: `+ new`, `copy`, `delete`, the line `n of 32`, and a list of records of kind `status`.
- **Right panel**: `STATUSES - <record name>` (or `STATUSES - nothing yet`), with a scrolling form built from `STATUS_F`.

**Fields (`STATUS_F`, `moonstudio/gamedata.c`):**

- **Name** (`name`) - text box
- **Icon** (`icon`) - sprite picker
- **Palette** (`pal`) - palette picker (50 console palettes)
**How long**

- **Lasts (seconds)** (`seconds`) - number box
- **Can stack** (`stacks`) - checkbox
- **Up to** (`max_stacks`) - number box - shown only when `stacks` applies
**What it does**

- **Damage a second** (`dps`) - number box
- **Healing a second** (`hps`) - number box
- **Speed** (`speed_pct`) - number box
- **Damage dealt** (`damage_pct`) - number box
- **Damage taken** (`defence_pct`) - number box
- **Flashes the sprite** (`flashes`) - checkbox
- **Shows** (`effect`) - record picker (list of records from another tab)
**Starting and ending**

- **Sound when it starts** (`snd_start`) - record picker (list of records from another tab)
- **Sound when it ends** (`snd_end`) - record picker (list of records from another tab)
- **Cured by** (`cured_by`) - record picker (list of records from another tab)
- **Cure works (per cent)** (`cure_chance`) - number box
- **When the time runs out** (`on_end`) - dropdown
- **Turns into** (`becomes`) - record picker (list of records from another tab) - shown only when `on_end` applies
- **Designer notes** (`notes`) - multi-line text box

**Test coverage:** Data and export: `moonstudio_schema_roundtrip` (`--selftest`) saves and reloads every data table, including this one, and checks that keys are unique. `moonstudio_export_covers` (`--check-export-covers`) changes every field of every data tab and checks that the exported cart changes. Shared controls: `moonstudio_widgets_respond` (`ui_test`) drives the form widget types and the reference-list popup through synthetic mouse and key events. No test clicks this tab.

### 14. SOUNDS (SOUND)

**Screenshot:** `build/gui-shots/tab_14.png`

**Purpose:** A sound is one noise. A footstep, a gunshot, a door. Built from one instrument of the console bank.

**Code:** data tab `T[cur - FIRST_DATA]` in `editor_frame` (`moonstudio/moonstudio.c`). Schema: `SOUND_S`, array `SOUND_F` in `moonstudio/gamedata.c`.

**Panel and controls:**

- **Left list panel** `SOUNDS`: `+ new`, `copy`, `delete`, the line `n of 64`, and a list of records of kind `sound`.
- **Right panel**: `SOUNDS - <record name>` (or `SOUNDS - nothing yet`), with a scrolling form built from `SOUND_F`.

**Fields (`SOUND_F`, `moonstudio/gamedata.c`):**

- **Name** (`name`) - text box
**SHAPE**

- **Drive it with sliders** (`shape`) - checkbox
- **Starting point** (`family`) - dropdown
- **Instrument** (`inst`) - dropdown
- **Starting note** (`note`) - number box
- **Steps long** (`len`) - number box
- **Slide** (`slide`) - number box
- **Slide shape** (`curve`) - dropdown
- **Arpeggio** (`arp`) - dropdown
- **Jump every** (`arp_every`) - number box - shown only when `arp` applies
- **Wobble depth** (`vib`) - number box
- **Wobble every** (`vib_rate`) - number box - shown only when `vib` applies
- **Fade in** (`attack`) - number box
- **Fade out** (`release`) - number box
- **Loudest** (`level`) - number box
- **Scatter** (`scatter`) - number box
- **Keep to** (`scale`) - dropdown
- **Roll** (`seed`) - number box - shown only when `scatter` applies
**TIMING**

- **Ticks a step** (`speed`) - number box
- **Loop from step** (`loop_a`) - number box
- **Loop to step** (`loop_b`) - number box
**THE NOTES THEMSELVES**

- **Steps** (`steps`) - multi-line text box

**Test coverage:** Data and export: `moonstudio_schema_roundtrip` (`--selftest`) saves and reloads every data table, including this one, and checks that keys are unique. `moonstudio_export_covers` (`--check-export-covers`) changes every field of every data tab and checks that the exported cart changes. Shared controls: `moonstudio_widgets_respond` (`ui_test`) drives the form widget types and the reference-list popup through synthetic mouse and key events. Sound: `moonstudio_sound_audible` (`--check-sound`) covers sound output. `moonstudio_sfx_shapes` (`--check-shapes`) covers the sound shape settings. `moonstudio_export_cart` checks the exported cart. No test clicks the SOUNDS tab.

### 15. MUSIC (SOUND)

**Screenshot:** `build/gui-shots/tab_15.png`

**Purpose:** A song is patterns played in order. Four sounds at once, one to a lane. Write a few patterns and arrange them.

**Code:** data tab `T[cur - FIRST_DATA]` in `editor_frame` (`moonstudio/moonstudio.c`). Schema: `PATTERN_S`, array `PATTERN_F` in `moonstudio/gamedata.c`.

**Panel and controls:**

- **Left list panel** `MUSIC`: `+ new`, `copy`, `delete`, the line `n of 64`, and a list of records of kind `pattern`.
- **Right panel**: `MUSIC - <record name>` (or `MUSIC - nothing yet`), with a scrolling form built from `PATTERN_F`.

**Fields (`PATTERN_F`, `moonstudio/gamedata.c`):**

- **Name** (`name`) - text box
- **Position in the song** (`order`) - number box
**Four at once, one per lane**

- **Lane 1** (`lane1`) - record picker (list of records from another tab)
- **Lane 2** (`lane2`) - record picker (list of records from another tab)
- **Lane 3** (`lane3`) - record picker (list of records from another tab)
- **Lane 4** (`lane4`) - record picker (list of records from another tab)
- **Afterwards** (`flag`) - dropdown
- **Designer notes** (`notes`) - multi-line text box

**Test coverage:** Data and export: `moonstudio_schema_roundtrip` (`--selftest`) saves and reloads every data table, including this one, and checks that keys are unique. `moonstudio_export_covers` (`--check-export-covers`) changes every field of every data tab and checks that the exported cart changes. Shared controls: `moonstudio_widgets_respond` (`ui_test`) drives the form widget types and the reference-list popup through synthetic mouse and key events. No test clicks the MUSIC tab.

### 16. TRIGGERS (LOGIC)

**Screenshot:** `build/gui-shots/tab_16.png`

**Purpose:** A trigger is a patch of the map that makes something happen. Walk in and a door opens, a fight starts, somebody speaks.

**Code:** data tab `T[cur - FIRST_DATA]` in `editor_frame` (`moonstudio/moonstudio.c`). Schema: `TRIGGER_S`, array `TRIGGER_F` in `moonstudio/gamedata.c`.

**Panel and controls:**

- **Left list panel** `TRIGGERS`: `+ new`, `copy`, `delete`, the line `n of 128`, and a list of records of kind `trigger`.
- **Right panel**: `TRIGGERS - <record name>` (or `TRIGGERS - nothing yet`), with a scrolling form built from `TRIGGER_F`.

**Fields (`TRIGGER_F`, `moonstudio/gamedata.c`):**

- **Name** (`name`) - text box
- **When** (`when`) - dropdown
- **How often** (`repeat`) - dropdown
- **Every (seconds)** (`every_sec`) - number box
- **Wait first (frames)** (`delay`) - number box
**Where**

- **On map** (`map`) - number box
- **x** (`x`) - number box
- **y** (`y`) - number box
- **width** (`w`) - number box
- **height** (`h`) - number box
- **Draw it on the Map tab** (`show_on_map`) - checkbox
**Only if**

- **Set off by** (`by_who`) - dropdown
- **Needs this item** (`needs_item`) - record picker (list of records from another tab)
- **And this variable** (`needs_var`) - record picker (list of records from another tab)
- **** (`needs_var_op`) - dropdown
- **This value** (`needs_var_val`) - number box
**Then, in order**

- **1.** (`act1`) - record picker (list of records from another tab)
- **2.** (`act2`) - record picker (list of records from another tab)
- **3.** (`act3`) - record picker (list of records from another tab)
- **4.** (`act4`) - record picker (list of records from another tab)
- **5.** (`act5`) - record picker (list of records from another tab)
- **6.** (`act6`) - record picker (list of records from another tab)
- **7.** (`act7`) - record picker (list of records from another tab)
- **8.** (`act8`) - record picker (list of records from another tab)
- **9.** (`act9`) - record picker (list of records from another tab)
- **10.** (`act10`) - record picker (list of records from another tab)
- **11.** (`act11`) - record picker (list of records from another tab)
- **12.** (`act12`) - record picker (list of records from another tab)
- **13.** (`act13`) - record picker (list of records from another tab)
- **14.** (`act14`) - record picker (list of records from another tab)
- **15.** (`act15`) - record picker (list of records from another tab)
- **16.** (`act16`) - record picker (list of records from another tab)
- **Designer notes** (`notes`) - multi-line text box

**Test coverage:** Data and export: `moonstudio_schema_roundtrip` (`--selftest`) saves and reloads every data table, including this one, and checks that keys are unique. `moonstudio_export_covers` (`--check-export-covers`) changes every field of every data tab and checks that the exported cart changes. Shared controls: `moonstudio_widgets_respond` (`ui_test`) drives the form widget types and the reference-list popup through synthetic mouse and key events. The MAP tab also edits trigger placement and `when`. No test clicks the TRIGGERS tab.

### 17. ACTIONS (LOGIC)

**Screenshot:** `build/gui-shots/tab_17.png`

**Purpose:** An action is one thing the game does. Give an item, play a sound, move the camera. Triggers and conversations run them in order.

**Code:** data tab `T[cur - FIRST_DATA]` in `editor_frame` (`moonstudio/moonstudio.c`). Schema: `ACTION_S`, array `ACTION_F` in `moonstudio/gamedata.c`.

**Panel and controls:**

- **Left list panel** `ACTIONS`: `+ new`, `copy`, `delete`, the line `n of 255`, and a list of records of kind `action`.
- **Right panel**: `ACTIONS - <record name>` (or `ACTIONS - nothing yet`), with a scrolling form built from `ACTION_F`.

**Fields (`ACTION_F`, `moonstudio/gamedata.c`):**

- **Name** (`name`) - text box
- **What happens** (`what`) - dropdown
- **The words** (`text`) - multi-line text box
- **Said by** (`npc`) - record picker (list of records from another tab)
- **Which item** (`item`) - record picker (list of records from another tab)
- **How many** (`count`) - number box
- **Which meter** (`meter`) - record picker (list of records from another tab)
- **By how much** (`amount`) - number box
- **Which status** (`status`) - record picker (list of records from another tab)
- **Which variable** (`var`) - record picker (list of records from another tab)
- **To what** (`var_val`) - number box
- **Which sound** (`sound`) - record picker (list of records from another tab)
- **Which pattern to start at** (`music`) - record picker (list of records from another tab)
- **Which effect** (`effect`) - record picker (list of records from another tab)
- **Which enemy** (`enemy`) - record picker (list of records from another tab)
- **Which person** (`spawn_npc`) - record picker (list of records from another tab)
- **How many** (`amount2`) - number box
- **Which map** (`target_map`) - number box
- **Arrive at x** (`tx`) - number box
- **Arrive at y** (`ty`) - number box
- **How** (`transition`) - dropdown
- **Look at x** (`cam_x`) - number box
- **Look at y** (`cam_y`) - number box
- **How hard** (`shake`) - number box
- **For how long (frames)** (`frames`) - number box
- **Which quest** (`quest`) - record picker (list of records from another tab)
- **Whose shop** (`who`) - record picker (list of records from another tab)
- **Which conversation** (`talk`) - record picker (list of records from another tab)
**Only if**

- **The player has** (`only_item`) - record picker (list of records from another tab)
- **And this variable** (`only_var`) - record picker (list of records from another tab)
- **** (`only_var_op`) - dropdown
- **This value** (`only_var_val`) - number box
- **Designer notes** (`notes`) - multi-line text box

**Test coverage:** Data and export: `moonstudio_schema_roundtrip` (`--selftest`) saves and reloads every data table, including this one, and checks that keys are unique. `moonstudio_export_covers` (`--check-export-covers`) changes every field of every data tab and checks that the exported cart changes. Shared controls: `moonstudio_widgets_respond` (`ui_test`) drives the form widget types and the reference-list popup through synthetic mouse and key events. No test clicks this tab.

### 18. QUESTS (PLAY)

**Screenshot:** `build/gui-shots/tab_18.png`

**Purpose:** A quest is something the player is trying to finish. Fetch this, kill that, reach here, talk to them - and what they get for doing it.

**Code:** data tab `T[cur - FIRST_DATA]` in `editor_frame` (`moonstudio/moonstudio.c`). Schema: `QUEST_S`, array `QUEST_F` in `moonstudio/gamedata.c`.

**Panel and controls:**

- **Left list panel** `QUESTS`: `+ new`, `copy`, `delete`, the line `n of 128`, and a list of records of kind `quest`.
- **Right panel**: `QUESTS - <record name>` (or `QUESTS - nothing yet`), with a scrolling form built from `QUEST_F`.

**Fields (`QUEST_F`, `moonstudio/gamedata.c`):**

- **Title** (`name`) - text box
- **Kind** (`kind`) - dropdown
- **Description** (`brief`) - multi-line text box
**What finishes it**

- **Bring this item** (`target_item`) - record picker (list of records from another tab)
- **Kill this enemy** (`target_enemy`) - record picker (list of records from another tab)
- **How many** (`count`) - number box
- **Who to talk to** (`target_npc`) - record picker (list of records from another tab) - shown only when `kind` applies
- **Which map** (`target_map`) - number box - shown only when `kind` applies
- **Reach x** (`target_x`) - number box - shown only when `kind` applies
- **Reach y** (`target_y`) - number box - shown only when `kind` applies
- **Time limit (seconds)** (`time_limit`) - number box
**Reward**

- **Gives item** (`reward_item`) - record picker (list of records from another tab)
- **How many** (`reward_count`) - number box
- **Gives XP** (`reward_xp`) - number box
- **Pleases faction** (`faction`) - record picker (list of records from another tab)
- **Standing change** (`standing`) - number box
- **Needs this quest first** (`needs`) - record picker (list of records from another tab)
- **Designer notes** (`notes`) - multi-line text box

**Test coverage:** Data and export: `moonstudio_schema_roundtrip` (`--selftest`) saves and reloads every data table, including this one, and checks that keys are unique. `moonstudio_export_covers` (`--check-export-covers`) changes every field of every data tab and checks that the exported cart changes. Shared controls: `moonstudio_widgets_respond` (`ui_test`) drives the form widget types and the reference-list popup through synthetic mouse and key events. No test clicks this tab.

### 19. CRAFTING (PLAY)

**Screenshot:** `build/gui-shots/tab_19.png`

**Purpose:** A recipe turns things you have into something you do not. Two scraps and a rag make a bandage. Known from the start, or taught by an item.

**Code:** data tab `T[cur - FIRST_DATA]` in `editor_frame` (`moonstudio/moonstudio.c`). Schema: `RECIPE_S`, array `RECIPE_F` in `moonstudio/gamedata.c`.

**Panel and controls:**

- **Left list panel** `CRAFTING`: `+ new`, `copy`, `delete`, the line `n of 128`, and a list of records of kind `recipe`.
- **Right panel**: `CRAFTING - <record name>` (or `CRAFTING - nothing yet`), with a scrolling form built from `RECIPE_F`.

**Fields (`RECIPE_F`, `moonstudio/gamedata.c`):**

- **Name** (`name`) - text box
- **Made at** (`station`) - dropdown
- **Makes** (`out_item`) - record picker (list of records from another tab)
- **How many** (`out_count`) - number box
**Ingredients**

- **Ingredient 1** (`in1`) - record picker (list of records from another tab)
- **How many** (`n1`) - number box
- **Ingredient 2** (`in2`) - record picker (list of records from another tab)
- **How many** (`n2`) - number box
- **Ingredient 3** (`in3`) - record picker (list of records from another tab)
- **How many** (`n3`) - number box
- **Ingredient 4** (`in4`) - record picker (list of records from another tab)
- **How many** (`n4`) - number box
**Conditions**

- **Takes (seconds)** (`time`) - number box
- **Known from the start** (`known`) - checkbox
- **Taught by item** (`taught_by`) - record picker (list of records from another tab)

**Test coverage:** Data and export: `moonstudio_schema_roundtrip` (`--selftest`) saves and reloads every data table, including this one, and checks that keys are unique. `moonstudio_export_covers` (`--check-export-covers`) changes every field of every data tab and checks that the exported cart changes. Shared controls: `moonstudio_widgets_respond` (`ui_test`) drives the form widget types and the reference-list popup through synthetic mouse and key events. No test clicks this tab.

### 20. FARMING (PLAY)

**Screenshot:** `build/gui-shots/tab_20.png`

**Purpose:** A crop is something the player plants and comes back for. A seed goes in the ground and grows over a few days into something worth picking.

**Code:** data tab `T[cur - FIRST_DATA]` in `editor_frame` (`moonstudio/moonstudio.c`). Schema: `CROP_S`, array `CROP_F` in `moonstudio/gamedata.c`.

**Panel and controls:**

- **Left list panel** `FARMING`: `+ new`, `copy`, `delete`, the line `n of 64`, and a list of records of kind `crop`.
- **Right panel**: `FARMING - <record name>` (or `FARMING - nothing yet`), with a scrolling form built from `CROP_F`.

**Fields (`CROP_F`, `moonstudio/gamedata.c`):**

- **Name** (`name`) - text box
- **Grown from** (`seed`) - record picker (list of records from another tab)
- **Harvests into** (`yield`) - record picker (list of records from another tab)
- **How many** (`yield_n`) - number box
- **Growth stages** (`stages`) - number box
- **First stage sprite** (`sprite`) - sprite picker
- **Days per stage** (`days`) - number box
- **Palette** (`pal`) - palette picker (50 console palettes)
- **Needs watering** (`water`) - checkbox
- **Season** (`season`) - dropdown
- **Regrows after harvest** (`regrows`) - checkbox
- **Attracts** (`attracts`) - record picker (list of records from another tab)

**Test coverage:** Data and export: `moonstudio_schema_roundtrip` (`--selftest`) saves and reloads every data table, including this one, and checks that keys are unique. `moonstudio_export_covers` (`--check-export-covers`) changes every field of every data tab and checks that the exported cart changes. Shared controls: `moonstudio_widgets_respond` (`ui_test`) drives the form widget types and the reference-list popup through synthetic mouse and key events. No test clicks this tab.

### 21. FACTIONS (PLAY)

**Screenshot:** `build/gui-shots/tab_21.png`

**Purpose:** A faction is a side. Bandits, villagers, the army. Who they fight, who they trade with, what they think of you.

**Code:** data tab `T[cur - FIRST_DATA]` in `editor_frame` (`moonstudio/moonstudio.c`). Schema: `FACTION_S`, array `FACTION_F` in `moonstudio/gamedata.c`.

**Panel and controls:**

- **Left list panel** `FACTIONS`: `+ new`, `copy`, `delete`, the line `n of 32`, and a list of records of kind `faction`.
- **Right panel**: `FACTIONS - <record name>` (or `FACTIONS - nothing yet`), with a scrolling form built from `FACTION_F`.

**Fields (`FACTION_F`, `moonstudio/gamedata.c`):**

- **Name** (`name`) - text box
- **Starting attitude** (`start`) - dropdown
- **Starting standing** (`standing`) - number box
- **Attacks on sight below** (`attacks`) - number box
- **Will trade above** (`trades`) - number box
- **Enemy of** (`enemy_of`) - record picker (list of records from another tab)
- **Standing spills over by** (`spill`) - number box
- **Designer notes** (`notes`) - multi-line text box

**Test coverage:** Data and export: `moonstudio_schema_roundtrip` (`--selftest`) saves and reloads every data table, including this one, and checks that keys are unique. `moonstudio_export_covers` (`--check-export-covers`) changes every field of every data tab and checks that the exported cart changes. Shared controls: `moonstudio_widgets_respond` (`ui_test`) drives the form widget types and the reference-list popup through synthetic mouse and key events. No test clicks this tab.

### 22. TALK (LOGIC)

**Screenshot:** `build/gui-shots/tab_22.png`

**Purpose:** A conversation is a thing somebody says. Up to six boxes of talking, and a question the player can answer.

**Code:** data tab `T[cur - FIRST_DATA]` in `editor_frame` (`moonstudio/moonstudio.c`). Schema: `TALK_S`, array `TALK_F` in `moonstudio/gamedata.c`.

**Panel and controls:**

- **Left list panel** `TALK`: `+ new`, `copy`, `delete`, the line `n of 128`, and a list of records of kind `talk`.
- **Right panel**: `TALK - <record name>` (or `TALK - nothing yet`), with a scrolling form built from `TALK_F`.

**Fields (`TALK_F`, `moonstudio/gamedata.c`):**

- **Name** (`name`) - text box
**Box 1**

- **Said by** (`who1`) - record picker (list of records from another tab)
- **The words** (`line1`) - multi-line text box
**Box 2**

- **Said by** (`who2`) - record picker (list of records from another tab)
- **The words** (`line2`) - multi-line text box
**Box 3**

- **Said by** (`who3`) - record picker (list of records from another tab)
- **The words** (`line3`) - multi-line text box
**Box 4**

- **Said by** (`who4`) - record picker (list of records from another tab)
- **The words** (`line4`) - multi-line text box
**Box 5**

- **Said by** (`who5`) - record picker (list of records from another tab)
- **The words** (`line5`) - multi-line text box
**Box 6**

- **Said by** (`who6`) - record picker (list of records from another tab)
- **The words** (`line6`) - multi-line text box
**Ask a question**

- **End with a question** (`ask`) - checkbox
- **The question** (`question`) - multi-line text box - shown only when `ask` applies
- **Answer 1** (`ans1`) - text box - shown only when `ask` applies
- **Then do** (`act1`) - record picker (list of records from another tab) - shown only when `ask` applies
- **Answer 2** (`ans2`) - text box - shown only when `ask` applies
- **Then do** (`act2`) - record picker (list of records from another tab) - shown only when `ask` applies
- **Answer 3** (`ans3`) - text box - shown only when `ask` applies
- **Then do** (`act3`) - record picker (list of records from another tab) - shown only when `ask` applies
- **Designer notes** (`notes`) - multi-line text box

**Test coverage:** Data and export: `moonstudio_schema_roundtrip` (`--selftest`) saves and reloads every data table, including this one, and checks that keys are unique. `moonstudio_export_covers` (`--check-export-covers`) changes every field of every data tab and checks that the exported cart changes. Shared controls: `moonstudio_widgets_respond` (`ui_test`) drives the form widget types and the reference-list popup through synthetic mouse and key events. No test clicks this tab.

## Test coverage summary

All test names below exist in `moonstudio/CMakeLists.txt` or `CMakeLists.txt`.

| Area | Tests |
|------|-------|
| Shared widgets | `moonstudio_widgets_respond` (`ui_test`) |
| Every data table save/load and key rules | `moonstudio_schema_roundtrip` (`--selftest`) |
| Every data field reaches the exported cart | `moonstudio_export_covers` (`--check-export-covers`) |
| Game rules form fields reach the cart | `moonstudio_export_covers` (`--check-export-covers`) |
| ART import, saved art, palette picker, cart export | `moonstudio_import_rules`, `moonstudio_import`, `moonstudio_art_saved`, `moonstudio_palette_picker`, `moonstudio_export_cart` |
| TILES and MAP through real GUI clicks | `moonstudio_platformer_e2e` |
| GAME through real GUI clicks | `moonstudio_platformer_e2e` |
| MAP start marker | `moonstudio_play_from_here` |
| MAP and TILES edits through undo | `moonstudio_undo` |
| SOUNDS output and shapes | `moonstudio_sound_audible`, `moonstudio_sfx_shapes` |
| SOUNDS, MUSIC, TRIGGERS and other data tabs clicked as tabs | No test clicks them as tabs |

The GUI click test `moonstudio_platformer_e2e` covers three tabs only: GAME, TILES and MAP. 
For the other 19 data tabs, the schema, save/load and export paths are covered by the tests above, 
but no test opens the tab or clicks its form. The shared form widgets are tested on a test screen.

## Known gaps and disagreements

- Moon Studio has no separate start screen. It has the `brand_splash()` overlay only. This inventory reports what exists.
- The 23 screenshots were captured from the empty test project. They were not reviewed one by one by a person 
  for this document. They are not committed to the repository.
- `docs/API.md` and `docs/MANUAL.md` have two disagreements with the code. Both are logged in 
  `docs/BUILD_READINESS_OPEN.md` (Order 4) and are not repeated here.

