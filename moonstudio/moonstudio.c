/* Moon Studio's data tabs, on the new widget layer.
 *
 * Eight tabs, none of them written by hand: each one is a schema from gamedata.c, drawn by the same list
 * panel and the same property form. The project file is written straight from the schemas too, so a field
 * added there is saved, loaded and edited without another line anywhere.
 *
 *   moonstudio                 open the editor
 *   moonstudio game.moon       open a project
 *   moonstudio --selftest      save every table, load it back, check it survived
 */
#include "gamedata.h"
#include "sfxshape.h"
#include "mb_sound.h"
#include "mb_pack.h"
#ifndef _WIN32
#include <unistd.h>
#include <sys/types.h>
#endif
#include <ctype.h>         /* isalnum, isdigit - reading names back out of the cart */
#include <math.h>          /* the check that makes its own picture to import */
#include "world.h"
#include "sheets.h"
#include "cover.h"
#include "stb_image_write.h"
#include "brand.h"
#include "undo.h"
#include "sound.h"
#include "theme.h"
#include "mb_version.h"

int moonstudio_export(const char *dir, ui_table *T[], gameplay_t *g, char *report, int rcap);
int moonstudio_export_cover(const char *dir, const char *proj);
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Tabs are grouped, because a row of seventeen is its own obstacle. The group row picks a family; the
 * tab row shows that family. WORLD is where you build, RULES is how the game behaves, ACTORS is what
 * moves, THINGS is what they use, PLAY is what the player is doing it all for. */
#define NDATA 19
#define NTAB  (4 + NDATA)
#define FIRST_DATA 4
/* What each of these things is, in a sentence, for the moment a tab is empty.
 *
 * An empty tab used to be a black rectangle and the line "This tab is empty. Press + new on the
 * left to make one." That is every tab in a new project, so it was most of what the editor showed
 * somebody opening it for the first time - and it never said what the thing on this tab IS. If you
 * do not already know what a Status or a Faction is for, the editor would not tell you.
 *
 * One sentence on what it is, one on why you would want one, and the button right where you are
 * looking instead of in the corner. Written for somebody who has never used an editor like this. */
typedef struct { const char *what; const char *why; const char *make; } empty_t;
static const empty_t EMPTY[NTAB] = {
    {0},{0},{0},{0},                                    /* ART, TILES, MAP and GAME are never empty */
    { "A meter is a bar that goes up and down.",
      "Health, fuel, hunger, a boss's shield - anything the player watches.", "Add a meter" },
    { "A variable remembers one thing for you.",
      "Whether a door is open, how many coins, which ending the player earned.", "Add a variable" },
    { "An enemy is something that wants to hurt the player.",
      "How much it takes, how hard it hits, how it moves and when it notices you.", "Add an enemy" },
    { "An NPC is somebody who is not trying to kill you.",
      "They talk, sell things, follow you, or just stand there looking like they live here.", "Add an NPC" },
    { "A mount is something the player rides.",
      "A horse, a truck, a boat - faster than walking, and it can cross what you cannot.", "Add a mount" },
    { "A weapon is what the player attacks with.",
      "Its reach, its damage, how fast it swings, and what it sounds like.", "Add a weapon" },
    { "A projectile is anything that flies.",
      "Bullets, arrows, fireballs, a thrown rock. What it hits and what it does on the way.", "Add a projectile" },
    { "An item is anything the player can carry.",
      "Keys, food, ammunition, treasure, the thing a quest asked for.", "Add an item" },
    { "An effect is something you see or feel for a moment.",
      "An explosion, a screen shake, a flash of light, a puff of dust.", "Add an effect" },
    { "A status is something that sticks to you for a while.",
      "Poisoned, burning, slowed, shielded. It ticks away and then it is gone.", "Add a status" },
    { "A sound is one noise.",
      "A footstep, a gunshot, a door. Built from one instrument of the console's bank.", "Add a sound" },
    { "A song is patterns played in order.",
      "Four sounds at once, one to a lane. Write a few patterns and arrange them.", "Add a song" },
    { "A trigger is a patch of the map that makes something happen.",
      "Walk in and a door opens, a fight starts, somebody speaks.", "Add a trigger" },
    { "An action is one thing the game does.",
      "Give an item, play a sound, move the camera. Triggers and conversations run them in order.", "Add an action" },
    { "A quest is something the player is trying to finish.",
      "Fetch this, kill that, reach here, talk to them - and what they get for doing it.", "Add a quest" },
    { "A recipe turns things you have into something you do not.",
      "Two scraps and a rag make a bandage. Known from the start, or taught by an item.", "Add a recipe" },
    { "A crop is something the player plants and comes back for.",
      "A seed goes in the ground and grows over a few days into something worth picking.", "Add a crop" },
    { "A faction is a side.",
      "Bandits, villagers, the army. Who they fight, who they trade with, what they think of you.", "Add a faction" },
    { "A conversation is a thing somebody says.",
      "Up to six boxes of talking, and a question the player can answer.", "Add a conversation" },
};

static const char *const TABNAME[NTAB] = {
    "ART", "TILES", "MAP", "GAME",
    "METERS", "VARIABLES",
    "ENEMIES", "NPCs", "MOUNTS",
    "WEAPONS", "PROJECTILES", "ITEMS", "EFFECTS", "STATUSES",
    "SOUNDS", "MUSIC",
    "TRIGGERS", "ACTIONS",
    "QUESTS", "CRAFTING", "FARMING", "FACTIONS",
    "TALK" };

#define NGROUP 7
static const char *const GROUPNAME[NGROUP] = { "WORLD", "RULES", "ACTORS", "THINGS", "SOUND", "LOGIC", "PLAY" };
static const int GROUPTABS[NGROUP][8] = {
    { 0, 1, 2, -1 },                    /* art, tiles, map */
    { 3, 4, 5, -1 },                    /* game, meters, variables */
    { 6, 7, 8, -1 },                    /* enemies, npcs, mounts */
    { 9, 10, 11, 12, 13, -1 },          /* weapons, projectiles, items, effects, statuses */
    { 14, 15, -1 },                     /* sounds, music */
    { 16, 17, 22, -1 },                 /* triggers, actions, talk */
    { 18, 19, 20, 21, -1 },             /* quests, crafting, farming, factions */
};
static int group;
static int theme_sel = 6;            /* which console palette the editor wears, when it wears one */

/* Which of the director's icons belongs to which group. */
static const int GROUPICON[NGROUP] = { IC_WORLD, IC_RULES, IC_ACTORS, IC_THINGS, IC_SOUND, IC_LOGIC, IC_PLAY };

typedef struct { ui_table t; const ui_schema *s; } tab_t;

static tab_t T[NDATA];
static ui_table GAME;        /* exactly one record: the rules of the whole game */
static int cur;
static int spr_sheet_sel;

void tab_tileset(ui_rect area, SDL_Renderer *r);
void tab_map(ui_rect area, SDL_Renderer *r);
int  mapedit_take_goto(void);   /* a tab the map panel asked to jump to, or -1 */
int  mapedit_take_play(void);   /* the map panel asking for a test run from its marker */
static char proj[512] = "moon-of-the-dead.moon";
static char status[800] = "";
static cover_t COVER;
static ui_rect cover_drop_rect;

static void tables_init(void)
{
    const ui_schema *all[NDATA] = { &METER_S, &VAR_S,
                                    &ENEMY_S, &NPC_S, &MOUNT_S,
                                    &WEAPON_S, &PROJ_S, &ITEM_S, &EFFECT_S, &STATUS_S,
                                    &SOUND_S, &PATTERN_S, &TRIGGER_S, &ACTION_S,
                                    &QUEST_S, &RECIPE_S, &CROP_S, &FACTION_S, &TALK_S };
    tbl_registry_clear();
    /* called again on a new project and on a reload, and tbl_init memsets the table - so whatever the
       last project allocated has to go back first, or every reload quietly loses a few kilobytes */
    for (int i = 0; i < NDATA; i++) {
        T[i].s = all[i];
        tbl_free(&T[i].t);
        tbl_init(&T[i].t, all[i]);
        tbl_register(&T[i].t);
    }
    tbl_free(&GAME);
    tbl_init(&GAME, &GAMEPLAY_S);
    tbl_register(&GAME);
    tbl_add(&GAME);                      /* the one and only */
}

/* The platformer settings an older project may not have in its file at all. The engine treats a
 * missing setting as its playable default, so the editor shows that same value before exporting:
 * a project with no gravity_on line previews falling, exactly as it exports. */
static void gameplay_defaults(gameplay_t *g)
{
    if (!g) return;
    if (!(g->seen & GP_SEEN_FPS)) g->fps = 1;
    if (!(g->seen & GP_SEEN_GRAVITY_ON)) g->gravity_on = 1;
    if (!(g->seen & GP_SEEN_JUMP)) g->jump = 3.0f;
    if (!(g->seen & GP_SEEN_COYOTE)) g->coyote = 6;
    if (!(g->seen & GP_SEEN_VAR_JUMP)) g->var_jump = 1;
    if (g->gravity <= 0.0f) g->gravity = 0.35f;
    if (g->fall_max <= 0.0f) g->fall_max = 8.0f;
    if (g->jumps < 1) g->jumps = 1;
    if (!(g->seen & GP_SEEN_BTN_JUMP)) g->btn_jump = 4;
    if (!(g->seen & GP_SEEN_BTN_RUN)) g->btn_run = 5;
    if (!(g->seen & GP_SEEN_BTN_ACTION)) g->btn_action = g->view == 1 ? 2 : 4;
    if (!(g->seen & GP_SEEN_BTN_USE)) g->btn_use = 6;
    if (!(g->seen & GP_SEEN_BTN_SLOTS)) g->btn_slots = 7;
}

/* The rules a zombie action-RPG wants, so the tab is useful before it is touched. */
static void seed_gameplay(void)
{
    gameplay_t *g = tbl_sel(&GAME);
    if (!g) return;
    snprintf(g->title, sizeof g->title, "Moon of the Dead");
    g->genre = 0; g->view = 0; g->move_style = 0; g->diagonals = 1;
    g->walk = 0.9f; g->run = 1.6f; g->accel = 4; g->friction = 5;
    g->gravity_on = 1; g->gravity = 0.35f; g->jump = 3.0f; g->fall_max = 8.0f;
    g->jumps = 1; g->coyote = 6; g->var_jump = 1;
    g->screen = 0;                      /* 320 x 240, the panel's own resolution. It was 160 x 120 while
                                         * the ESP32-C6 board had to share 512 KB between the
                                         * framebuffer and the game; the S3 board has 8 MB of PSRAM. */
    g->camera = 1; g->deadzone = 24; g->shake = 1;
    g->hearts = 1; g->max_hp = 6; g->iframes = 60; g->knockback = 1;
    g->respawn = 1; g->permadeath = 0;
    g->aim = 1; g->shoot_moving = 1;
    g->hunger = 1; g->hunger_rate = 25; g->thirst = 1; g->thirst_rate = 18;
    g->stamina = 1; g->stamina_drain = 12;
    g->infection = 1; g->infect_time = 8;
    g->daynight = 1; g->day_len = 20;
    g->slots = 16; g->hotbar = 4; g->weight_on = 1; g->weight_max = 40; g->drop_on_death = 0;
    g->xp_on = 1; g->max_level = 20; g->xp_curve = 1;
    g->stealth = 1; g->crouch = 1; g->noise_walk = 3; g->noise_run = 8; g->noise_shot = 22;
    g->btn_jump = 4; g->btn_run = 5; g->btn_action = 4; g->btn_use = 6; g->btn_slots = 7;
    g->players_remap = 0;
    g->fps = 1; g->start_map = 0; g->text_speed = 1; g->transition = 1;
}

/* Bumped only when a reader needs to behave differently, never for adding a field - adding one is
 * already safe in both directions. */
#define MB_PROJECT_FORMAT 1
static int g_proj_format = MB_PROJECT_FORMAT;   /* what the open project was written by */

/* Export, then pack, then hand back where it went.
 *
 * The folder of loose files is what the exporter makes; a .mbc is what you can actually keep, send
 * to somebody, or drop on the emulator. Packing goes through the same mb_pack_dir the emulator's
 * --pack uses, rather than a second copy here - a second copy is how the cart once ended up carrying
 * sfx.txt where the console wanted sfx.bin, and it played silence for a week. */
static int export_and_pack(const char *proj, ui_table *tabs[], gameplay_t *g,
                           char *where, size_t wcap, char *why, size_t ycap)
{
    char dir[600], rep[2048];
    snprintf(dir, sizeof dir, "%.*s-cart", (int)(strlen(proj) > 500 ? 500 : strlen(proj)), proj);
    if (!moonstudio_export(dir, tabs, g, rep, sizeof rep)) {
        for (char *c = rep; *c; c++) if (*c == '\n') *c = ' ';
        snprintf(why, ycap, "%.700s", rep);
        return 0;
    }
    if (!moonstudio_export_cover(dir, proj)) { snprintf(why, ycap, "Could not copy cover.png into the cart folder"); return 0; }
    uint8_t *blob = NULL; size_t blen = 0; char msg[256] = "";
    if (mb_pack_dir(dir, &blob, &blen, msg, sizeof msg) != 0) {
        snprintf(why, ycap, "built the files but could not pack them: %.200s", msg);
        return 0;
    }
    /* <project>.mbc, beside the project, with any .moon taken off the end first */
    char mbc[600];
    size_t pl = strlen(proj);
    const char *dot = (pl > 5 && !strcmp(proj + pl - 5, ".moon")) ? proj + pl - 5 : proj + pl;
    snprintf(mbc, sizeof mbc, "%.*s.mbc", (int)(dot - proj), proj);
    FILE *f = fopen(mbc, "wb");
    if (!f) { free(blob); snprintf(why, ycap, "cannot write %s", mbc); return 0; }
    fwrite(blob, 1, blen, f);
    fclose(f);
    free(blob);
    snprintf(where, wcap, "%s", mbc);
    return 1;
}

/* Open the cart in the emulator sitting beside this editor. They ship in the same folder, so that is
 * where to look; if it is not there, say so rather than failing silently. */
static int launch_emulator(const char *mbc, char *why, size_t ycap)
{
    char *base = SDL_GetBasePath();
    if (!base) { snprintf(why, ycap, "cannot tell where Moon Studio is installed"); return 0; }
    char exe[700];
#ifdef _WIN32
    snprintf(exe, sizeof exe, "%smoonboy-emu.exe", base);
#else
    snprintf(exe, sizeof exe, "%smoonboy-emu", base);
#endif
    SDL_free(base);
    FILE *t = fopen(exe, "rb");
    if (!t) { snprintf(why, ycap, "no emulator next to Moon Studio (looked for %s)", exe); return 0; }
    fclose(t);
#ifdef _WIN32
    char cmd[1500];
    snprintf(cmd, sizeof cmd, "start \"Moonboy\" \"%s\" \"%s\"", exe, mbc);
    if (system(cmd) != 0) { snprintf(why, ycap, "could not start the emulator"); return 0; }
#else
    pid_t pid = fork();
    if (pid == 0) { execl(exe, exe, mbc, (char *)NULL); _exit(127); }
    if (pid < 0) { snprintf(why, ycap, "could not start the emulator"); return 0; }
#endif
    return 1;
}

#ifdef _WIN32
#  include <direct.h>
#  define MKDIR(p) _mkdir(p)
#else
#  include <sys/stat.h>
#  define MKDIR(p) mkdir((p), 0777)
#endif

/* What the project said its art was, filled in while the file is read and acted on once it has all
 * arrived: a sheet's fallback copy is written on the line after the sheet itself. */
static struct { char path[600], copy[700]; int cell, pal; } g_art_want[MAXSHEETS];
static int g_art_tileset = -1;

/* A project's artwork was not saved with it. You could import a sheet, paint a map with it, save,
 * reopen, and find a map full of tile numbers pointing into a sheet that was not there - the whole
 * project, unopenable, with no error to say why. The project now records which files its sheets came
 * from, and keeps a copy of each beside itself so the project still opens if the original is moved or
 * the art was handed over without it. */

static void art_dir_for(const char *proj, char *out, size_t n)
{
    size_t pl = strlen(proj);
    const char *dot = (pl > 5 && !strcmp(proj + pl - 5, ".moon")) ? proj + pl - 5 : proj + pl;
    snprintf(out, n, "%.*s-art", (int)(dot - proj), proj);
}

/* The copy kept beside the project is the author's own file, byte for byte. Re-encoding the pixels
 * into a new PNG was the first attempt and it crashed inside the encoder on Windows - and a copy of
 * the real file is the better thing to keep anyway: it is exactly what they drew, in whatever their
 * paint program wrote, rather than our idea of it. */
static int art_write_copy(int sh, const char *path)
{
    sheet_t *s = &SHEET[sh];
    if (!s->path[0]) return 0;
    FILE *in = fopen(s->path, "rb");
    if (!in) return 0;
    FILE *out = fopen(path, "wb");
    if (!out) { fclose(in); return 0; }
    char buf[8192];
    size_t n, total = 0;
    int ok = 1;
    while ((n = fread(buf, 1, sizeof buf, in)) > 0) {
        if (fwrite(buf, 1, n, out) != n) { ok = 0; break; }
        total += n;
    }
    fclose(in);
    if (fclose(out) != 0) ok = 0;
    if (!ok || total == 0) { remove(path); return 0; }
    return 1;
}

static void art_save(FILE *f, const char *proj)
{
    char dir[600];
    art_dir_for(proj, dir, sizeof dir);
    int made = 0;
    fputs("\n[art]\n", f);
    fprintf(f, "tileset = %d\n", W.tileset);
    for (int i = 0; i < NSHEET; i++) {
        if (!SHEET[i].shade) continue;
        if (!made) { MKDIR(dir); made = 1; }
        char copy[700];
        snprintf(copy, sizeof copy, "%s/%d.png", dir, i);
        int kept = art_write_copy(i, copy);
        /* cell size, palette, the file it came from, and the copy - in that order, one line a sheet */
        fprintf(f, "sheet %d = %d %d %s\n", i, SHEET[i].cell, SHEET[i].pal, SHEET[i].path);
        if (kept) fprintf(f, "copy %d = %s/%d.png\n", i, dir, i);
    }
}

/* Takes "sheet 3 = 16 0 /where/it/came/from.png" and gets that sheet back, from the original if it is
 * still there and from the copy beside the project if it is not. */
static void art_load_line(const char *line, const char *proj)
{
    int n = 0, cell = 0, pal = 0;
    char rest[600] = "";
    if (sscanf(line, "sheet %d = %d %d %599[^\n]", &n, &cell, &pal, rest) == 4) {
        if (n < 0 || n >= MAXSHEETS) return;
        g_art_want[n].cell = cell; g_art_want[n].pal = pal;
        snprintf(g_art_want[n].path, sizeof g_art_want[n].path, "%s", rest);
        return;
    }
    if (sscanf(line, "copy %d = %599[^\n]", &n, rest) == 2 && n >= 0 && n < MAXSHEETS)
        snprintf(g_art_want[n].copy, sizeof g_art_want[n].copy, "%s", rest);
    else if (!strncmp(line, "tileset = ", 10))
        g_art_tileset = atoi(line + 10);
    (void)proj;
}

/* Done after the whole file is read, because a sheet's copy line comes after its sheet line and both
 * are needed before anything is imported. Slots are filled in order so a map's tile numbers, which
 * carry the sheet in their top bits, still mean what they meant. */
static void art_apply(void)
{
    for (int i = 0; i < MAXSHEETS; i++) {
        if (!g_art_want[i].path[0] && !g_art_want[i].copy[0]) continue;
        int sh = -1;
        if (g_art_want[i].path[0]) sh = sheet_import(g_art_want[i].path, NULL);
        if (sh < 0 && g_art_want[i].copy[0]) sh = sheet_import(g_art_want[i].copy, NULL);
        if (sh < 0) {
            snprintf(status, sizeof status, "Could not find the art for sheet %d (%.300s)", i,
                     g_art_want[i].path[0] ? g_art_want[i].path : g_art_want[i].copy);
            continue;
        }
        if (g_art_want[i].cell > 0) sheet_set_cell(sh, g_art_want[i].cell);
        SHEET[sh].pal = g_art_want[i].pal;
    }
    if (g_art_tileset >= 0 && g_art_tileset < NSHEET) W.tileset = g_art_tileset;
    else if (W.tileset < 0 && NSHEET > 0) W.tileset = 0;
}

static int save_all(const char *path)
{
    FILE *f = fopen(path, "wb");
    if (!f) return 0;
    /* The format number is a promise, not decoration: a project you cannot open next month is worse
     * than no project at all. Readers skip sections and keys they do not know and default the ones
     * that are missing, so a file from an older Moon Studio opens here and a file from a newer one opens
     * minus whatever this build has never heard of. tests/project_v1.moon is a real saved project
     * frozen into the repository, and check_project_compat.sh fails the build if it stops loading. */
    fputs("# Moonboy project. Written by Moon Studio. Safe to read and to keep in version control.\n", f);
    fprintf(f, "# Opening this in a different Moon Studio is fine: unknown lines are skipped, missing ones default.\n");
    fprintf(f, "format = %d\n\n", MB_PROJECT_FORMAT);
    tbl_save(f, &GAME);
    for (int i = 0; i < NDATA; i++) tbl_save(f, &T[i].t);
    art_save(f, path);
    fclose(f);
    return 1;
}

static int load_all(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    for (int i = 0; i < NDATA; i++) { tbl_free(&T[i].t); tbl_init(&T[i].t, T[i].s); }
    tbl_free(&GAME); tbl_init(&GAME, &GAMEPLAY_S);
    sheets_clear();                 /* this project's art replaces whatever was open before */
    char line[1024];
    ui_table *into = NULL;
    int in_art = 0;
    memset(g_art_want, 0, sizeof g_art_want);
    g_art_tileset = -1;
    while (fgets(line, sizeof line, f)) {
        char *nl = strpbrk(line, "\r\n"); if (nl) *nl = 0;
        if (!into && !strncmp(line, "format = ", 9)) { g_proj_format = atoi(line + 9); continue; }
        if (line[0] == '[') {
            char kind[64] = "";
            sscanf(line, "[%63[^]^ ]", kind);
            in_art = !strcmp(kind, "art]") || !strcmp(kind, "art");
            into = in_art ? NULL : tbl_find(kind);
            if (into) tbl_load_line(into, line);
            continue;
        }
        if (in_art) art_load_line(line, path);
        else if (into) {
            if (into == &GAME) {
                gameplay_t *gp = tbl_sel(&GAME);
                if (gp) {
                    const char *q = line;
                    while (*q == ' ' || *q == '\t') q++;
                    if (!strncmp(q, "fps", 3) && (q[3] == ' ' || q[3] == '\t' || q[3] == '=')) gp->seen |= GP_SEEN_FPS;
                    else if (!strncmp(q, "gravity_on", 10) && (q[10] == ' ' || q[10] == '\t' || q[10] == '=')) gp->seen |= GP_SEEN_GRAVITY_ON;
                    else if (!strncmp(q, "coyote", 6) && (q[6] == ' ' || q[6] == '\t' || q[6] == '=')) gp->seen |= GP_SEEN_COYOTE;
                    else if (!strncmp(q, "var_jump", 8) && (q[8] == ' ' || q[8] == '\t' || q[8] == '=')) gp->seen |= GP_SEEN_VAR_JUMP;
                    else if (!strncmp(q, "jump", 4) && (q[4] == ' ' || q[4] == '\t' || q[4] == '=')) gp->seen |= GP_SEEN_JUMP;
                    else if (!strncmp(q, "btn_jump", 8) && (q[8] == ' ' || q[8] == '\t' || q[8] == '=')) gp->seen |= GP_SEEN_BTN_JUMP;
                    else if (!strncmp(q, "btn_run", 7) && (q[7] == ' ' || q[7] == '\t' || q[7] == '=')) gp->seen |= GP_SEEN_BTN_RUN;
                    else if (!strncmp(q, "btn_action", 10) && (q[10] == ' ' || q[10] == '\t' || q[10] == '=')) gp->seen |= GP_SEEN_BTN_ACTION;
                    else if (!strncmp(q, "btn_use", 7) && (q[7] == ' ' || q[7] == '\t' || q[7] == '=')) gp->seen |= GP_SEEN_BTN_USE;
                    else if (!strncmp(q, "btn_slots", 9) && (q[9] == ' ' || q[9] == '\t' || q[9] == '=')) gp->seen |= GP_SEEN_BTN_SLOTS;
                }
            }
            tbl_load_line(into, line);
        }
    }
    fclose(f);
    art_apply();
    for (int i = 0; i < NDATA; i++) T[i].t.sel = 0;
    if (!GAME.n) { tbl_add(&GAME); seed_gameplay(); }
    else gameplay_defaults(tbl_sel(&GAME));
    if (g_proj_format > MB_PROJECT_FORMAT)
        printf("note: this project was saved by a newer Moon Studio (format %d, this one knows %d). "
               "It opened, but anything that build added is not here.\n", g_proj_format, MB_PROJECT_FORMAT);
    undo_clear();
    return 1;
}

/* A little starter world, so the editor is never a blank page. */
static void seed(void)
{
    ui_table *e = &T[2].t, *w = &T[5].t, *it = &T[7].t, *fa = &T[17].t;
    struct { const char *n; int hp, dmg, spot, move, atk, boss; float sp, ch; } zs[] = {
        { "Shambler",  12, 2, 1, 1, 0, 0, 0.35f, 0.55f },
        { "Runner",     8, 3, 4, 1, 1, 0, 0.60f, 2.10f },
        { "Spitter",   10, 4, 1, 2, 3, 0, 0.40f, 0.80f },
        { "Bloater",   30, 6, 3, 1, 5, 0, 0.25f, 0.35f },
        { "Screamer",   6, 1, 4, 1, 6, 0, 0.50f, 1.20f },
        { "The Tank", 120,12, 5, 5, 2, 1, 0.45f, 1.00f },
    };
    for (unsigned i = 0; i < sizeof zs / sizeof *zs; i++) {
        int k = tbl_add(e); if (k < 0) break;
        enemy_t *z = tbl_at(e, k);
        snprintf(z->name, sizeof z->name, "%s", zs[i].n);
        z->hp = zs[i].hp; z->damage = zs[i].dmg; z->spot = zs[i].spot; z->move = zs[i].move;
        z->attack = zs[i].atk; z->boss = zs[i].boss; z->speed = zs[i].sp; z->chase_speed = zs[i].ch;
        z->scale = 1; z->frames = 4; z->sight = 7; z->lose = 180; z->cooldown = 45;
        z->reach = 1.0f; z->infects = 1; z->death = 1; z->drop_pct = 25; z->xp = 10 + 10 * (int)i;
        z->drop = -1;
        /* animation that reads as a shuffle rather than a flicker */
        z->n_move = 4;   z->spd_move = zs[i].sp > 0.5f ? 5 : 9;
        z->n_attack = 3; z->spd_attack = 6;
        z->n_hurt = 1;
        z->n_death = 5;  z->spd_death = 7;
        z->corpse_mode = 1; z->corpse_secs = 90; z->corpse_blocks = 0;
        z->spr_move = z->spr_attack = z->spr_hurt = z->spr_death = z->spr_corpse = SPR_NONE;
        z->sprite = SPR_NONE;
    }
    struct { const char *n; int kind, dmg, ammo, mag, rate, noise; } ws[] = {
        { "Pipe",         0,  4, 0,  0, 28, 1 },
        { "Fire Axe",     0,  9, 0,  0, 44, 1 },
        { "Revolver",     1,  7, 1,  6, 30, 3 },
        { "Pump Shotgun", 2,  5, 2,  5, 60, 4 },
        { "Hunting Rifle",3, 14, 3,  4, 75, 4 },
        { "Molotov",      5, 10, 0,  0, 90, 2 },
    };
    for (unsigned i = 0; i < sizeof ws / sizeof *ws; i++) {
        int k = tbl_add(w); if (k < 0) break;
        weapon_t *g = tbl_at(w, k);
        snprintf(g->name, sizeof g->name, "%s", ws[i].n);
        g->kind = ws[i].kind; g->damage = ws[i].dmg; g->ammo = ws[i].ammo; g->mag = ws[i].mag;
        g->rate = ws[i].rate; g->noise = ws[i].noise; g->pellets = ws[i].kind == 2 ? 6 : 1;
        g->spread = ws[i].kind == 2 ? 14.0f : 0.0f;
        g->range = ws[i].kind == 0 ? 1.2f : 10.0f;
        g->durability = ws[i].kind == 0 ? 60 : 0; g->repair = -1;
    }
    const char *is[] = { "Scrap Metal", "Cloth Rag", "Canned Beans", "Clean Water", "Bandage",
                         "Antibiotics", "Pistol Rounds", "Shotgun Shells", "Duct Tape", "Tomato Seeds" };
    int kinds[]      = { 4, 4, 1, 1, 2, 2, 3, 3, 4, 7 };
    for (unsigned i = 0; i < sizeof is / sizeof *is; i++) {
        int k = tbl_add(it); if (k < 0) break;
        item_t *o = tbl_at(it, k);
        snprintf(o->name, sizeof o->name, "%s", is[i]);
        o->kind = kinds[i]; o->stack = 20; o->weight = 0.5f; o->value = 2 + (int)i;
        o->use = kinds[i] == 1 ? 1 : (kinds[i] == 2 ? 2 : 0);
        o->amount = kinds[i] == 1 ? 2 : (kinds[i] == 2 ? 3 : 0);
        o->consumed = o->use != 0;
    }
    const char *fs[] = { "Survivors", "The Chapel", "Raiders" };
    int st[] = { 3, 2, 0 };
    for (unsigned i = 0; i < 3; i++) {
        int k = tbl_add(fa); if (k < 0) break;
        faction_t *g = tbl_at(fa, k);
        snprintf(g->name, sizeof g->name, "%s", fs[i]);
        g->start = st[i]; g->standing = (st[i] - 2) * 25; g->attacks = -40; g->trades = 10;
        g->enemy_of = -1; g->spill = 50;
    }
    /* a couple of people and something to ride, so no tab opens blank */
    ui_table *np = &T[3].t, *mo = &T[4].t;
    struct { const char *n; int role, mood; } ppl[] = {
        { "Marcy at the Gate", 1, 3 }, { "Doc Yusuf",      6, 0 },
        { "Hollis",            4, 1 }, { "Sister Agatha", 3, 0 },
    };
    for (unsigned i = 0; i < sizeof ppl / sizeof *ppl; i++) {
        int k = tbl_add(np); if (k < 0) break;
        npc_t *c = tbl_at(np, k);
        snprintf(c->name, sizeof c->name, "%s", ppl[i].n);
        c->role = ppl[i].role; c->mood = ppl[i].mood; c->hp = 20; c->scale = 1;
        c->n_idle = 2; c->spd_idle = 20; c->n_move = 4; c->spd_move = 8; c->n_talk = 2;
        c->n_hurt = 1; c->n_death = 4; c->spd_death = 8; c->corpse_mode = 1; c->corpse_secs = 60;
        c->markup = 140; c->restock = 3; c->buys_kind = 1; c->loyalty = -20;
        c->ally_style = 0; c->schedule = 2; c->damage = 2;
        c->sells1 = c->sells2 = c->sells3 = c->sells4 = -1;
        c->hire_item = c->ally_weapon = c->weapon = c->gives = c->faction = -1;
    }
    struct { const char *n; int kind, noise; float sp; } rides[] = {
        { "Rusty Bicycle", 1, 1, 1.8f }, { "Dirt Bike", 2, 4, 3.2f }, { "Box Truck", 4, 4, 2.6f },
    };
    for (unsigned i = 0; i < sizeof rides / sizeof *rides; i++) {
        int k = tbl_add(mo); if (k < 0) break;
        mount_t *v = tbl_at(mo, k);
        snprintf(v->name, sizeof v->name, "%s", rides[i].n);
        v->kind = rides[i].kind; v->noise = rides[i].noise; v->speed = rides[i].sp;
        v->accel = rides[i].kind >= 4 ? 40 : 12; v->turn = rides[i].kind >= 4 ? 3 : 7;
        v->hp = rides[i].kind >= 4 ? 120 : 40; v->can_break = 1; v->seats = rides[i].kind >= 4 ? 3 : 1;
        v->cargo = rides[i].kind >= 4 ? 24 : 4; v->scale = 1; v->n_idle = 1; v->n_move = 4; v->spd_move = 6;
        v->fuel_on = rides[i].kind >= 2; v->fuel_max = 60; v->fuel_burn = 20;
        v->stamina_on = rides[i].kind == 1; v->stamina_max = 30; v->rest_rate = 20;
        v->draws_horde = rides[i].noise >= 3; v->run_over = rides[i].kind >= 2;
        v->run_over_damage = rides[i].kind >= 4 ? 40 : 10; v->shoot_riding = rides[i].kind != 1;
        v->stays_put = 1; v->mount_time = rides[i].kind >= 4 ? 45 : 20;
        v->fuel_item = v->repair_item = -1;
    }
    /* Three meters that behave nothing alike, built from the same fields. That is the whole point:
     * mana, oxygen, sanity, fuel and radiation are this object too. */
    ui_table *me = &T[0].t, *stt = &T[9].t, *pr = &T[6].t, *ef = &T[8].t, *so = &T[10].t;
    struct { const char *n; int units, mx, drain, run, atk, regen, empty, dps, block; } mt[] = {
        { "Health",  1,  6, 0,  0, 0,  0, 1, 0, 0 },
        { "Hunger",  0, 20, 4,  0, 0,  0, 2, 1, 0 },
        { "Stamina", 2, 10, 0, 90, 0, 60, 0, 0, 1 },
    };
    for (unsigned i = 0; i < sizeof mt / sizeof *mt; i++) {
        int k = tbl_add(me); if (k < 0) break;
        meter_t *g = tbl_at(me, k);
        snprintf(g->name, sizeof g->name, "%s", mt[i].n);
        g->units = mt[i].units; g->maximum = mt[i].mx; g->start = mt[i].mx;
        g->drain_per_min = mt[i].drain; g->drain_running = mt[i].run;
        g->drain_attacking = mt[i].atk; g->regen_per_min = mt[i].regen;
        g->empty_does = mt[i].empty; g->empty_dps = mt[i].dps;
        g->blocks_running = mt[i].block; g->hud = 1; g->hud_slot = (int)i % 4;
        g->colour_shade = 4; g->low_at = mt[i].mx / 4; g->regen_delay = 5;
        g->icon = SPR_NONE; g->empty_status = g->empty_meter = g->full_status = g->snd_low = -1;
        g->refill_kind = i == 2 ? 4 : 0;
    }
    /* "Infection" is no longer a switch in the engine - it is a status somebody authored. */
    {
        int k = tbl_add(stt);
        if (k >= 0) {
            status_t *g = tbl_at(stt, k);
            snprintf(g->name, sizeof g->name, "Infected");
            g->seconds = 480; g->dps = 0; g->speed_pct = 100; g->damage_pct = 100; g->defence_pct = 100;
            g->on_end = 1; g->cure_chance = 100; g->flashes = 1; g->icon = SPR_NONE;
            g->effect = g->snd_start = g->snd_end = g->cured_by = g->becomes = -1;
        }
        k = tbl_add(stt);
        if (k >= 0) {
            status_t *g = tbl_at(stt, k);
            snprintf(g->name, sizeof g->name, "Burning");
            g->seconds = 6; g->dps = 2; g->speed_pct = 120; g->damage_pct = 100; g->defence_pct = 100;
            g->stacks = 1; g->max_stacks = 3; g->flashes = 1; g->cure_chance = 100; g->icon = SPR_NONE;
            g->effect = g->snd_start = g->snd_end = g->cured_by = g->becomes = -1;
        }
    }
    { int k = tbl_add(pr);
      if (k >= 0) { proj_t *g = tbl_at(pr, k);
        snprintf(g->name, sizeof g->name, "Pistol Bullet");
        g->sprite = SPR_NONE; g->frames = 1; g->spd_frame = 4; g->speed = 6.0f; g->range = 12.0f;
        g->damage = 7; g->size = 0; g->stopped_by = 1;
        g->trail = g->hit_effect = g->miss_effect = -1;
        g->snd_fire = g->snd_fly = g->snd_hit = g->snd_miss = g->snd_bounce = g->applies = -1; } }
    { int k = tbl_add(ef);
      if (k >= 0) { effect_t *g = tbl_at(ef, k);
        snprintf(g->name, sizeof g->name, "Dust Puff");
        g->sprite = SPR_NONE; g->frames = 4; g->spd_frame = 4; g->loops = 1; g->sound = g->applies = -1; } }
    /* Two sounds to start with, and they are deliberately different kinds. One is driven by the
       sliders, so the first thing anyone opens shows what the shape controls do; the other is
       hand-placed, so the other way of working is visible too and does not have to be discovered. */
    { int k = tbl_add(so);
      if (k >= 0) { sound_t *g = tbl_at(so, k);
        sfx_shape_preset(g, SFAM_LASER);
        snprintf(g->name, sizeof g->name, "Laser"); } }
    { int k = tbl_add(so);
      if (k >= 0) { sound_t *g = tbl_at(so, k);
        snprintf(g->name, sizeof g->name, "Pistol Shot");
        g->inst = 0; g->speed = 3; g->shape = 0;
        snprintf(g->steps, sizeof g->steps, "C5:15 G4:10:drop E4:6:drop -"); } }

    /* One worked example of a trigger, so the idea is visible rather than described: step on the mat,
     * a line of words, a sound, a door to another map. */
    {
        ui_table *ac = &T[13].t, *tg = &T[12].t, *pa = &T[11].t;
        int a1 = tbl_add(ac), a2 = tbl_add(ac), a3 = tbl_add(ac);
        if (a1 >= 0) { action_t *a = tbl_at(ac, a1);
            snprintf(a->name, sizeof a->name, "Say who is there");
            a->what = 1; snprintf(a->text, sizeof a->text, "The door is unlocked.\nSomeone has been here.");
            a->npc = a->item = a->meter = a->status = a->var = -1;
            a->sound = a->music = a->effect = a->enemy = a->quest = a->who = -1; }
        if (a2 >= 0) { action_t *a = tbl_at(ac, a2);
            snprintf(a->name, sizeof a->name, "Creak");
            a->what = 9; a->sound = 0;
            a->npc = a->item = a->meter = a->status = a->var = -1;
            a->music = a->effect = a->enemy = a->quest = a->who = -1; }
        if (a3 >= 0) { action_t *a = tbl_at(ac, a3);
            snprintf(a->name, sizeof a->name, "Go inside");
            a->what = 16; a->target_map = 0; a->tx = 4; a->ty = 4; a->transition = 1; a->count = 1;
            a->npc = a->item = a->meter = a->status = a->var = -1;
            a->sound = a->music = a->effect = a->enemy = a->quest = a->who = -1; }
        int k = tbl_add(tg);
        if (k >= 0) { trigger_t *t = tbl_at(tg, k);
            snprintf(t->name, sizeof t->name, "Front door");
            t->when = 0; t->repeat = 2; t->map = 0; t->x = 6; t->y = 6; t->w = 3; t->h = 2;
            t->show_on_map = 1; t->by_who = 0;
            t->needs_item = t->needs_var = -1; t->needs_var_op = 0;
            t->act1 = a1; t->act2 = a2; t->act3 = a3;
            t->act4 = t->act5 = t->act6 = t->act7 = t->act8 = -1; }
        k = tbl_add(pa);
        if (k >= 0) { pattern_t *q = tbl_at(pa, k);
            snprintf(q->name, sizeof q->name, "Opening");
            q->lane1 = 0; q->lane2 = q->lane3 = q->lane4 = -1; q->order = 0; q->flag = 1; }
    }
    for (int i = 0; i < NDATA; i++) T[i].t.sel = 0;
    seed_gameplay();
}

/* Build the whole project's sound and music in the console's own text formats. The SOUNDS and MUSIC
 * tabs play through this, and the exporter will write exactly the same two files into the cart. */
static void build_sound_text(char *sfxout, int scap, char *musout, int mcap)
{
    ui_table *so = &T[10].t, *pa = &T[11].t;
    int k = snprintf(sfxout, (size_t)scap, "; written by Moon Studio\n");
    for (int i = 0; i < so->n && k < scap - 512; i++) {
        sound_t *s = tbl_at(so, i);
        k += snprintf(sfxout + k, (size_t)(scap - k), "sfx %d inst=%d speed=%d", i, s->inst,
                      s->speed > 0 ? s->speed : 6);
        if (s->loop_b > s->loop_a)
            k += snprintf(sfxout + k, (size_t)(scap - k), " loop=%d-%d", s->loop_a, s->loop_b);
        k += snprintf(sfxout + k, (size_t)(scap - k), "\n  %s\n", s->steps[0] ? s->steps : "-");
    }
    /* patterns in the order the author gave them */
    int order[64], n = 0;
    for (int pass = 0; pass < 64 && n < 64; pass++)
        for (int i = 0; i < pa->n && n < 64; i++) {
            pattern_t *q = tbl_at(pa, i);
            if (q->order == pass) order[n++] = i;
        }
    for (int i = 0; i < pa->n && n < 64; i++) {            /* anything with a duplicate order */
        int seen = 0;
        for (int j = 0; j < n; j++) if (order[j] == i) seen = 1;
        if (!seen) order[n++] = i;
    }
    int m = snprintf(musout, (size_t)mcap, "; written by Moon Studio\n");
    for (int i = 0; i < n && m < mcap - 128; i++) {
        pattern_t *q = tbl_at(pa, order[i]);
        int lane[4] = { q->lane1, q->lane2, q->lane3, q->lane4 };
        m += snprintf(musout + m, (size_t)(mcap - m), "pattern %d:", i);
        for (int l = 0; l < 4; l++)
            m += snprintf(musout + m, (size_t)(mcap - m), lane[l] >= 0 ? " %d" : " -", lane[l]);
        if (q->flag == 1) m += snprintf(musout + m, (size_t)(mcap - m), " loopstart");
        if (q->flag == 2) m += snprintf(musout + m, (size_t)(mcap - m), " loopend");
        if (q->flag == 3) m += snprintf(musout + m, (size_t)(mcap - m), " stop");
        m += snprintf(musout + m, (size_t)(mcap - m), "\n");
    }
}

/* The shape controls, above the form on the SOUNDS tab.
 *
 * Randomize and Mutate are the whole point of the thing: nobody finds a good explosion by reasoning
 * about semitones, they find it by rolling and then nudging. The starting points are there so the
 * first roll is never from nothing. */
static void shape_bar(ui_rect r, sound_t *sd)
{
    if (!sd) return;
    static unsigned roll = 1;
    ui_rect rb = ui_r(r.x, r.y, 104, 26);
    ui_rect mb = ui_r(r.x + 110, r.y, 92, 26);
    ui_line_rect(rb, UI_MINT);
    ui_draw_text_c(rb, "randomize", ui_hover(rb) ? UI_PALE : UI_MINT);
    ui_line_rect(mb, sd->shape ? UI_MINT : UI_MINT_DIM);
    ui_draw_text_c(mb, "mutate", ui_hover(mb) ? UI_PALE : (sd->shape ? UI_MINT : UI_MINT_DIM));
    if (ui_hover(rb)) ui_tip_at(rb.x, rb.y + rb.h + 4, "A whole new sound: a family at random, then its numbers pushed about.");
    if (ui_hover(mb)) ui_tip_at(mb.x, mb.y + mb.h + 4, "Nudge what is already here, so you can walk towards the sound you want.");
    if (ui_click(rb)) { sfx_shape_randomize(sd, ++roll * 2654435761u); sound_play(sd, 0); }
    if (ui_click(mb) && sd->shape) { sfx_shape_mutate(sd, ++roll * 40503u); sound_play(sd, 0); }

    char d[160]; sfx_shape_describe(sd, d, sizeof d);
    ui_draw_text(r.x + 210, r.y + 8, d, UI_MINT_DIM);

    /* the starting points, as chips below - wrapped, because dropping the last one off the end of the
       row is how a window gets narrower and a feature quietly disappears */
    int x = r.x, y = r.y + 30;
    for (int i = 1; SFX_FAMILY[i]; i++) {
        int w = ui_text_w(SFX_FAMILY[i]) + 16;
        if (x > r.x && x + w > r.x + r.w) { x = r.x; y += 26; }
        ui_rect c = ui_r(x, y, w, 22);
        int on = sd->shape && sd->family == i;
        ui_line_rect(c, on ? UI_MINT : UI_MINT_DIM);
        ui_draw_text_c(c, SFX_FAMILY[i], on || ui_hover(c) ? UI_PALE : UI_MINT_DIM);
        if (ui_click(c)) { sfx_shape_preset(sd, i); sound_play(sd, 0); }
        x += w + 5;
    }
}

/* The piano roll: the sound's 32 steps as a grid, pitch up the side.
 *
 * This is the hand-placing counterpart to the shape sliders. The sliders are for finding a sound;
 * the roll is for writing a tune, which is the same data seen the other way round. It reads the
 * record's own step text every frame and writes it straight back, so the roll, the sliders and
 * anything typed by hand cannot drift apart - there is only ever one copy of the notes. */
static int roll_scroll = 24;                  /* the lowest pitch row on screen */

static void piano_roll(ui_rect r, sound_t *sd)
{
    if (!sd) return;
    enum { GUT = 46, CELLH = 13 };
    int pitch[SFX_STEPS], vol[SFX_STEPS];
    sfx_steps_read(sd, pitch, vol);

    int rows = (r.h - 16) / CELLH; if (rows < 4) rows = 4;
    /* Open a sound and look at its notes, not at empty lanes: when the selection changes, scroll to
     * whatever is actually written in it. */
    static const void *was;
    if (was != sd) {
        was = sd;
        int lo = 99, hi = -1;
        for (int i = 0; i < SFX_STEPS; i++) if (pitch[i] >= 0) { if (pitch[i] < lo) lo = pitch[i]; if (pitch[i] > hi) hi = pitch[i]; }
        int mid = (hi >= 0) ? (lo + hi) / 2 : 36;
        roll_scroll = mid - rows / 2;
        if (roll_scroll > 64 - rows) roll_scroll = 64 - rows;
        if (roll_scroll < 0) roll_scroll = 0;
    }
    float cw = (r.w - GUT) / (float)SFX_STEPS;
    if (ui_hover(r)) {
        roll_scroll -= ui_scroll_y() * 3;
        if (roll_scroll > 64 - rows) roll_scroll = 64 - rows;
        if (roll_scroll < 0) roll_scroll = 0;
    }

    /* the keyboard down the side, so a pitch is a key you can see rather than a number */
    static const int BLACK[12] = { 0,1,0,1,0,0,1,0,1,0,1,0 };
    for (int i = 0; i < rows; i++) {
        int p = roll_scroll + rows - 1 - i;
        if (p < 0 || p > 63) continue;
        ui_rect k = ui_r(r.x, r.y + i * CELLH, GUT - 2, CELLH - 1);
        int black = BLACK[p % 12];
        ui_fill(k, black ? (ui_col){ 18, 22, 26, 255 } : (ui_col){ 206, 240, 226, 255 });
        if (p % 12 == 0) {
            const char *nm = mb_pitch_name(p);
            if (nm) ui_draw_text(k.x + 3, k.y + 1, nm, (ui_col){ 24, 31, 36, 255 });
        }
        /* the lane this key runs along */
        ui_rect lane = ui_r(r.x + GUT, r.y + i * CELLH, r.w - GUT, CELLH - 1);
        ui_fill(lane, black ? (ui_col){ 20, 26, 30, 255 } : (ui_col){ 26, 34, 39, 255 });
    }
    /* a line every four steps, so a bar is countable */
    for (int st = 0; st <= SFX_STEPS; st += 4)
        ui_fill(ui_r(r.x + GUT + (int)(st * cw), r.y, 1, rows * CELLH),
                st % 16 == 0 ? (ui_col){ 126, 232, 186, 90 } : (ui_col){ 46, 60, 66, 160 });

    /* the notes */
    for (int st = 0; st < SFX_STEPS; st++) {
        if (pitch[st] < 0 || vol[st] <= 0) continue;
        int row = roll_scroll + rows - 1 - pitch[st];
        if (row < 0 || row >= rows) continue;
        int a = 90 + vol[st] * 11; if (a > 255) a = 255;
        ui_rect n = ui_r(r.x + GUT + (int)(st * cw) + 1, r.y + row * CELLH, (int)cw - 1, CELLH - 2);
        ui_fill(n, (ui_col){ 126, 232, 186, (unsigned char)a });
        ui_line_rect(n, UI_PALE);
    }

    /* drawing them in */
    int mx, my; ui_mouse(&mx, &my);
    if (ui_hover(r) && mx >= r.x + GUT && my >= r.y && my < r.y + rows * CELLH) {
        int st = (int)((mx - r.x - GUT) / cw);
        int row = (my - r.y) / CELLH;
        int p = roll_scroll + rows - 1 - row;
        if (st >= 0 && st < SFX_STEPS && p >= 0 && p <= 63) {
            ui_line_rect(ui_r(r.x + GUT + (int)(st * cw) + 1, r.y + row * CELLH, (int)cw - 1, CELLH - 2), UI_MINT);
            static int painting, erasing, last_st = -1;
            if (ui_down()) {
                if (!painting) {   /* what the first cell was decides whether this drag draws or erases */
                    painting = 1;
                    erasing = (pitch[st] == p && vol[st] > 0);
                }
                if (st != last_st || !painting) last_st = st;
                int level = sd->level > 0 ? sd->level : 12;
                if (erasing) { pitch[st] = -1; vol[st] = 0; }
                else { pitch[st] = p; vol[st] = level; }
                /* Drawing a note by hand means these notes are yours, so the sliders stop writing
                   over them. Saying so beats silently losing what someone just drew. */
                sd->shape = 0;      /* drawing a note by hand means these notes are yours, so the
                                       sliders stop writing over them */
                sfx_steps_write(sd, pitch, vol, SFX_STEPS);
            } else { painting = 0; last_st = -1; }
        }
    }
    ui_line_rect(ui_r(r.x, r.y, r.w, rows * CELLH), UI_EDGE);
    {   /* this ran off the right edge and ended at "Wheel to move up and" */
        const char *a = "Click to write a note, drag to draw a run, click one again to take it out.";
        const char *b = "Wheel moves up and down.";
        int y = r.y + rows * CELLH + 2;
        if (ui_text_w(a) + 12 + ui_text_w(b) <= r.w) {
            ui_draw_text(r.x, y, a, UI_MINT_DIM);
            ui_draw_text(r.x + ui_text_w(a) + 12, y, b, UI_MINT_DIM);
        } else {
            ui_draw_text(r.x, y, a, UI_MINT_DIM);
            ui_draw_text(r.x, y + ui_line_h(), b, UI_MINT_DIM);
        }
    }
}

/* Has any slider moved since the last frame? Cheaper and far less error-prone than hooking every
 * widget, and it means a shape written by undo or by a load is re-rendered too. */
static unsigned shape_sig(const sound_t *s)
{
    const int v[] = { s->shape, s->family, s->note, s->len, s->slide, s->curve, s->arp, s->arp_every,
                      s->vib, s->vib_rate, s->attack, s->release, s->level, s->scatter, s->seed, s->scale };
    unsigned h = 2166136261u;
    for (size_t i = 0; i < sizeof v / sizeof v[0]; i++) { h ^= (unsigned)v[i]; h *= 16777619u; }
    return h;
}

/* A bar above the form on the SOUNDS and MUSIC tabs: hear it without leaving the field you are editing. */
static void transport_bar(ui_rect r, int is_music)
{
    int playing = sound_playing(), looping = sound_looping();
    ui_rect pb = ui_r(r.x, r.y, 86, 26);
    ui_rect lb = ui_r(r.x + 92, r.y, 86, 26);
    ui_rect sb = ui_r(r.x + 184, r.y, 70, 26);
    ui_line_rect(pb, UI_MINT);
    ui_draw_text_c(pb, is_music ? "> play song" : "> play", ui_hover(pb) ? UI_PALE : UI_MINT);
    ui_line_rect(lb, looping ? UI_MINT : UI_MINT_DIM);
    ui_draw_text_c(lb, "oo loop", looping ? UI_PALE : UI_MINT_DIM);
    ui_line_rect(sb, playing ? UI_WARN : UI_EDGE);
    ui_draw_text_c(sb, "stop", playing ? (ui_hover(sb) ? UI_PALE : UI_WARN) : UI_EDGE);

    static char sfxtxt[65536], mustxt[8192];
    if (ui_click(pb)) {
        if (is_music) { build_sound_text(sfxtxt, sizeof sfxtxt, mustxt, sizeof mustxt);
                        sound_play_song(sfxtxt, mustxt, 0); }
        else { sound_t *s = tbl_sel(&T[10].t); if (s) sound_play(s, 0); }
    }
    if (ui_click(lb)) {
        if (looping) sound_stop();
        else if (!is_music) { sound_t *s = tbl_sel(&T[10].t); if (s) sound_play(s, 1); }
        else { build_sound_text(sfxtxt, sizeof sfxtxt, mustxt, sizeof mustxt);
               sound_play_song(sfxtxt, mustxt, 1); }
    }
    if (ui_click(sb)) sound_stop();
}

/* The art library. Everything else in the editor points at a picture in here. */
static void tab_art(ui_rect area, SDL_Renderer *r)
{
    ui_panel(ui_r(area.x, area.y, 330, area.h), "IMPORTED ART");
    {
        ui_row1(24); ui_label("Drag a PNG onto this window.");
        ui_row1(22); ui_label_dim("That is the whole import.");
        ui_row1(22); ui_label_dim("Drop it again after editing");
        ui_row1(22); ui_label_dim("and it refreshes in place.");
        ui_sep();
        if (!NSHEET) {
            ui_row1(24); ui_label_dim("Nothing imported yet.");
        } else {
            static const char *names[MAXSHEETS];
            for (int i = 0; i < NSHEET; i++) names[i] = SHEET[i].name;
            ui_list("sheets", names, NSHEET, &spr_sheet_sel, 150);
            if (spr_sheet_sel >= NSHEET) spr_sheet_sel = NSHEET - 1;
            sheet_t *sh = &SHEET[spr_sheet_sel];
            ui_row1(20); ui_label_dim("%d x %d pixels", sh->w, sh->h);
            ui_row1(22); ui_label("Cut into squares of:");
            {
                int cells[] = { 8, 16, 32, 64 };
                int ws[] = { 0, 0, 0, 0 };
                ui_row(4, ws, 26);
                for (int i = 0; i < 4; i++) {
                    char t[8]; snprintf(t, sizeof t, "%d", cells[i]);
                    int on = sh->cell == cells[i];
                    if (ui_toggle(t, &on)) sheet_set_cell(spr_sheet_sel, cells[i]);
                }
            }
            ui_row1(20); ui_label_dim("%d pictures  (%d across, %d down)",
                                      sheet_cells(spr_sheet_sel), sh->cols, sh->rows);
            ui_row1(26); ui_palette_field("Show in", &sh->pal);

            /* How art that is not already in the console's colours should be read. Until now there
               was no choice: anything else was snapped to whichever of five fixed greys each pixel
               sat nearest, which sends most of a normally-lit drawing into one or two shades and
               flattens it. */
            if (sh->verdict == IMP_DIRTY) {
                /* Short names: this panel is narrow and a clipped option is worse than a terse
                   one. The sentence that explains each is in the help beside it. */
                static const char *const REDUCE[] = { "Nearest shade", "Spread", "Silhouette" };
                static const char *const BGS[] = { "See-through", "Top-left pixel",
                                                   "Darkest colour", "Lightest colour" };
                ui_sep();
                ui_row1(24); ui_title("Reading the colours");
                int before_r = sh->reduce, before_b = sh->bg, before_l = sh->levels;
                const int rw[2] = { -1, 26 };
                ui_row(2, rw, 26); ui_dropdown("Shades", &sh->reduce, REDUCE, 3);
                ui_help("Spread stretches the art's own darkest and lightest across the five "
                        "shades, which keeps a drawing readable. Nearest shade sends each pixel "
                        "to whichever of the five it already sits closest to, which suits art "
                        "drawn in the console's colours and flattens anything else. Silhouette "
                        "makes every solid pixel one shade.");
                ui_row(2, rw, 26); ui_dropdown("Nothing is", &sh->bg, BGS, 4);
                ui_help("What counts as empty. Use see-through for art with real transparency; "
                        "the others are for art drawn on a backdrop.");
                if (sh->reduce == RED_SPREAD) {
                    ui_row(2, rw, 26); ui_int("Levels", &sh->levels, -4, 4);
                    ui_help("Shifts the whole picture lighter or darker before it is cut into "
                            "the five shades.");
                    ui_row1(18); ui_label_dim("Uses %d to %d of 255", sh->lum_lo, sh->lum_hi);
                }
                if (sh->reduce != before_r || sh->bg != before_b || sh->levels != before_l) {
                    /* Re-read the same file with the new answers; the sheet keeps them. */
                    char again[512];
                    snprintf(again, sizeof again, "%s", sh->path);
                    sheet_import(again, NULL);
                }
            }
            {
                char rep[256];
                sheet_report(spr_sheet_sel, rep, sizeof rep);
                ui_row1(84);
                ui_rect b = ui_next();
                ui_fill(b, UI_SUNK);
                ui_line_rect(b, sh->verdict == IMP_DIRTY ? UI_WARN : UI_MINT_DIM);
                ui_clip(b);
                const char *t = rep; int y = b.y + 3;
                while (*t && y < b.y + b.h - 2) {
                    char line[64]; int n = 0;
                    while (t[n] && n < 36) n++;
                    if (t[n]) { int k = n; while (k > 0 && t[k] != ' ') k--; if (k > 10) n = k; }
                    snprintf(line, sizeof line, "%.*s", n, t);
                    ui_draw_text(b.x + 4, y, line, sh->verdict == IMP_DIRTY ? UI_WARN : UI_MINT_DIM);
                    t += n; while (*t == ' ') t++;
                    y += ui_line_h() - 2;
                }
                ui_clip_off();
            }
            ui_space(4);
            ui_row1(26);
            if (ui_button("Use as the map tileset")) W.tileset = spr_sheet_sel;
            ui_row1(26);
            if (ui_button_col("Remove this sheet", UI_WARN)) {
                sheet_remove(spr_sheet_sel);
                if (W.tileset >= NSHEET) W.tileset = NSHEET ? 0 : -1;
            }
        }
    }
    ui_panel_end();

    int cover_w = 330;
    int right_w = area.w - 338 - cover_w - 8;
    if (right_w < 160) { cover_w = 250; right_w = area.w - 338 - cover_w - 8; }
    if (right_w < 120) { right_w = area.w > 338 + 120 ? area.w - 338 : 120; cover_w = area.w - 338 - right_w - 8; }
    ui_panel(ui_r(area.x + 338, area.y, right_w, area.h), "WHAT IS IN IT");
    {
        ui_rect in = ui_panel_rect();
        if (!NSHEET) {
            ui_clip_off();
            int cx = in.x + in.w / 2, cy = in.y + in.h / 2;
            const char *a = "Drop a PNG anywhere on this window";
            const char *b = "tiles, zombies, guns, anything";
            ui_draw_text(cx - ui_text_w(a) / 2, cy - ui_line_h(), a, UI_MINT);
            ui_draw_text(cx - ui_text_w(b) / 2, cy + 4, b, UI_MINT_DIM);
            ui_rect box = ui_r(in.x + 30, in.y + 30, in.w - 60, in.h - 60);
            ui_line_rect(box, UI_MINT_DIM);
        } else {
            sheet_t *sh = &SHEET[spr_sheet_sel];
            int z = sh->cell >= 48 ? sh->cell : (sh->cell >= 24 ? sh->cell * 2 : sh->cell * 3);
            int per = in.w / (z + 4); if (per < 1) per = 1;
            int n = sheet_cells(spr_sheet_sel);
            static int sc;
            ui_fill(in, UI_SUNK);
            if (ui_hover(in)) sc -= ui_scroll_y() * 48;
            int rows = (n + per - 1) / per, maxs = rows * (z + 4) - in.h;
            if (maxs < 0) maxs = 0;
            if (sc > maxs) sc = maxs;
            if (sc < 0) sc = 0;
            ui_clip(in);
            for (int i = 0; i < n; i++) {
                int px = in.x + (i % per) * (z + 4) + 2;
                int py = in.y + (i / per) * (z + 4) + 2 - sc;
                if (py + z < in.y || py > in.y + in.h) continue;
                ui_rect d = ui_r(px, py, z, z);
                ui_fill(d, (ui_col){ 18, 22, 26, 255 });
                spr_draw(r, spr_encode(spr_sheet_sel, i), d, 255, -1);
                if (ui_hover(d) && ui_hover(in)) ui_line_rect(d, UI_MINT);
            }
            ui_clip_off();
            ui_line_rect(in, UI_EDGE);
        }
    }
    ui_panel_end();

    if (cover_w >= 120) {
        ui_panel(ui_r(area.x + area.w - cover_w, area.y, cover_w, area.h), "PROJECT COVER");
        ui_rect in = ui_panel_rect();
        ui_row1(20); ui_label("Launcher cover");
        ui_row1(18); ui_label_dim("PNG, 64 x 96 max");
        int bw = 128, bh = 192;
        if (bw > in.w - 8) { bw = in.w - 8; bh = bw * 3 / 2; }
        if (bw < 32) bw = 32;
        if (bh < 48) bh = 48;
        ui_space(4);
        ui_row1(bh + 8);
        ui_rect cell = ui_next();
        cover_drop_rect = ui_r(cell.x + (cell.w - bw) / 2, cell.y, bw, bh);
        if (ui_hover(cover_drop_rect)) ui_tip_at(cover_drop_rect.x, cover_drop_rect.y + cover_drop_rect.h + 4,
            "Drop a PNG on this box to set cover.png beside the project. Drop it again to refresh it.");
        cover_draw(&COVER, cover_drop_rect);
        ui_line_rect(cover_drop_rect, ui_hover(cover_drop_rect) ? UI_MINT : UI_EDGE);
        ui_space(4);
        int mh = COVER.warn ? 84 : 46;
        ui_row1(mh);
        ui_rect mb = ui_next();
        ui_fill(mb, UI_SUNK);
        ui_line_rect(mb, COVER.warn == 2 ? UI_WARN : (COVER.warn == 1 ? UI_WARN : UI_MINT_DIM));
        ui_clip(mb);
        const char *t = COVER.msg; int y = mb.y + 3;
        while (*t && y < mb.y + mb.h - 2) {
            char line[64]; int n = 0;
            while (t[n] && n < 62) {
                char probe[64]; snprintf(probe, sizeof probe, "%.*s", n + 1, t);
                if (ui_text_w(probe) > mb.w - 8) break;
                n++;
            }
            if (n == 0) n = 1;
            if (t[n]) { int k = n; while (k > 0 && t[k] != ' ') k--; if (k > 6) n = k; }
            snprintf(line, sizeof line, "%.*s", n, t);
            ui_draw_text(mb.x + 4, y, line, COVER.warn ? UI_WARN : UI_MINT_DIM);
            t += n; while (*t == ' ') t++;
            y += ui_line_h() - 2;
        }
        ui_clip_off();
        if (COVER.loaded) {
            ui_row1(18); ui_label_dim("%d x %d, re-drop to refresh", COVER.w, COVER.h);
        }
        ui_row1(18); ui_label_dim("Exports as cover.png");
    }
}

/* ------------------------------------------------------------------ self test */

/* Every shape the sliders can reach must make a sound the console will actually play.
 *
 * This is the test that matters for this feature. A screenshot of the sliders proves they are drawn;
 * it says nothing about whether rolling the dice gives a sound, silence, or notation the compiler
 * rejects. So every starting point, three hundred random rolls and a long chain of mutations are each
 * compiled and rendered through the console's own mixer, then checked for being audible. */
static int check_shapes(void)
{
    sheets_init(); sound_init(); tables_init(); world_init();
    int bad = 0, quiet = 0;
    sound_t s;

    for (int f = SFAM_BLIP; f < SFAM_N; f++) {
        memset(&s, 0, sizeof s); s.seed = 1;
        sfx_shape_preset(&s, f);
        if (!s.steps[0]) { printf("  FAIL %-10s wrote no steps\n", SFX_FAMILY[f]); bad++; continue; }
        int peak = 0, loud = 0, total = 0;
        if (!sound_render_test(&s, &peak, &loud, &total)) {
            printf("  FAIL %-10s the console would not play it\n", SFX_FAMILY[f]); bad++; continue;
        }
        if (peak < 200) { printf("  FAIL %-10s is silent (peak %d)\n", SFX_FAMILY[f], peak); bad++; continue; }
        printf("  ok   %-10s peak %5d, %d of %d samples sounding\n", SFX_FAMILY[f], peak, loud, total);
    }

    for (int i = 0; i < 300; i++) {
        memset(&s, 0, sizeof s);
        sfx_shape_randomize(&s, (unsigned)i * 2654435761u + 7u);
        int peak = 0, loud = 0, total = 0;
        if (!sound_render_test(&s, &peak, &loud, &total)) {
            printf("  FAIL roll %d (%s) will not compile: %s\n", i, SFX_FAMILY[s.family], s.steps);
            if (++bad > 6) break;
            continue;
        }
        if (peak < 200) { quiet++; if (quiet < 4) printf("  FAIL roll %d (%s) is silent\n", i, SFX_FAMILY[s.family]); }
    }
    if (quiet) { printf("  FAIL %d of 300 random rolls were silent\n", quiet); bad++; }
    else printf("  ok   300 random rolls all compiled and all made a sound\n");

    memset(&s, 0, sizeof s);
    sfx_shape_preset(&s, SFAM_LASER);
    int mut_ok = 1;
    for (int i = 0; i < 200; i++) {
        sfx_shape_mutate(&s, (unsigned)i * 40503u + 11u);
        int peak = 0, loud = 0, total = 0;
        if (!sound_render_test(&s, &peak, &loud, &total) || peak < 200) {
            printf("  FAIL mutation %d left it unplayable or silent: %s\n", i, s.steps);
            bad++; mut_ok = 0; break;
        }
    }
    if (mut_ok) printf("  ok   200 mutations in a row stayed playable\n");

    /* The piano roll reads the notes out of the text and writes them straight back, so a note drawn
       in has to survive that trip exactly - a roll that quietly rounds someone's tune is worse than
       no roll. */
    {
        memset(&s, 0, sizeof s);
        sfx_shape_preset(&s, SFAM_JUMP);
        s.shape = 0;
        int p1[SFX_STEPS], v1[SFX_STEPS];
        for (int i = 0; i < SFX_STEPS; i++) { p1[i] = -1; v1[i] = 0; }
        const int TUNE[8] = { 24, 28, 31, 36, 43, 50, 57, 63 };     /* low to the top of the range */
        for (int i = 0; i < 8; i++) { p1[i * 2] = TUNE[i]; v1[i * 2] = 3 + i; }
        sfx_steps_write(&s, p1, v1, SFX_STEPS);
        int p2[SFX_STEPS], v2[SFX_STEPS];
        sfx_steps_read(&s, p2, v2);
        int same = 1;
        for (int i = 0; i < 16; i++) if (p1[i] != p2[i] || v1[i] != v2[i]) same = 0;
        if (!same) {
            printf("  FAIL a tune drawn in the roll did not come back the same: %s\n", s.steps); bad++;
        } else {
            int peak = 0, loud = 0, total = 0;
            if (!sound_render_test(&s, &peak, &loud, &total) || peak < 200) {
                printf("  FAIL a tune drawn in the roll will not play: %s\n", s.steps); bad++;
            } else printf("  ok   a tune drawn in the roll survives the round trip and plays\n");
        }
    }

    /* with the shape switched off it must not touch what the user typed */
    memset(&s, 0, sizeof s);
    sfx_shape_preset(&s, SFAM_COIN);
    s.shape = 0;
    snprintf(s.steps, sizeof s.steps, "C4:12 E4:12 G4:12");
    s.note = 9; s.slide = 20;
    sfx_shape_write(&s);
    if (strcmp(s.steps, "C4:12 E4:12 G4:12") != 0) {
        printf("  FAIL the shape overwrote hand-placed steps while switched off\n"); bad++;
    } else printf("  ok   hand-placed steps are left alone when the shape is off\n");

    printf(bad ? "%d problem(s) with the shapes\n" : "ok   every shape the sliders can reach makes a sound\n", bad);
    return bad ? 1 : 0;
}

/* The demo room: a wall round the edge, a few props, and one actor of every behaviour standing in
 * it. Used by the export test, and by --shot, so a picture of the map tab shows the thing it is about
 * rather than an empty grid. */
static void paint_demo_room(void)
{
        /* a room with a wall round it, so the export test has something real to carry */
        map_t *m = world_map();
        for (int y = 0; y < m->h; y++)
            for (int x = 0; x < m->w; x++) {
                int edge = (x == 0 || y == 0 || x == m->w - 1 || y == m->h - 1);
                world_paint(m, 0, x, y, edge ? 6 : ((x + y) % 2), 6);
            }
        for (int x = 4; x < 10; x++) world_paint(m, 1, x, 5, 3, 6);
        for (int x = 6; x < 9; x++) world_paint(m, 3, x, 8, 4, 6);
        W.flag[6].type = TT_SOLID;
        gameplay_t *gp = tbl_sel(&GAME);
        if (gp) { gp->player_spr = spr_encode(1, 0); gp->start_x = 3; gp->start_y = 3; gp->player_size = 1; }

        /* One of every behaviour, standing in the room. Without these the exporter's actor loop
         * and the engine's actor code both run zero times, so the test would pass while neither
         * of them worked - which is exactly what happened the first time. */
        for (int b = 0; b < AB_COUNT && b < 6; b++) {
            int k = world_act_add(m, b % ACT_KINDS, 0, 5 + b * 3, 12);
            if (k < 0) continue;
            actor_t *a = &m->act[k];
            a->behave = (unsigned char)b;
            a->facing = (unsigned char)(b & 3);
            a->range  = (short)(2 + b);
            snprintf(a->tag, sizeof a->tag, "test%d", b);
        }
        W.actmode = 1; W.act_sel = 0;     /* so a screenshot of this shows the thing it is about */
        /* and the same for the trigger tools, so both modes can be photographed */
        if (getenv("MOONSTUDIO_TRIGMODE")) { W.actmode = 0; W.trigmode = 1; W.trig_sel = 0; }
}

/* Write a project, and read one back and check it. Together these are the promise that a project
 * saved today still opens later: tests/project_v1.moon is the output of the first, frozen into the
 * repository, and the second is run against it by every build. An intention cannot rot; a test can
 * only fail loudly. */
static int write_demo_project(const char *path)
{
    sheets_init(); sound_init(); tables_init(); world_init();
    seed();
    paint_demo_room();
    { ui_table *so = tbl_find("sound");        /* by name: T[] is indexed by data tab, not by tab number */
      int k = so ? tbl_add(so) : -1;
      if (k >= 0) { sound_t *sd = tbl_at(so, k);
          sfx_shape_preset(sd, SFAM_BOOM);
          snprintf(sd->name, sizeof sd->name, "Compat Boom"); } }
    char wp[600];
    snprintf(wp, sizeof wp, "%.*s.world", (int)(strlen(path) > 500 ? 500 : strlen(path)), path);
    if (!save_all(path) || !world_save(wp)) { fprintf(stderr, "could not write %s\n", path); return 1; }
    printf("wrote %s and %s\n", path, wp);
    return 0;
}

/* legacy compat: pre-rename ".apollo" projects (Round 27): load the sidecar beside the project,
 * trying both the new and the pre-rename extension when the canonical one is not there. */
static void world_path_for(char *out, size_t cap, const char *proj)
{
    size_t l = strlen(proj), keep = l > 500 ? 500 : l;
    snprintf(out, cap, "%.*s.world", (int)keep, proj);
    FILE *f = fopen(out, "rb");
    if (f) { fclose(f); return; }
    /* legacy compat: pre-rename ".apollo" projects (Round 27) */
    if (l > 11 && !strcmp(proj + l - 11, ".moonstudio"))
        snprintf(out, cap, "%.*s.apollo.world", (int)(keep > 11 ? keep - 11 : 0), proj);
    /* legacy compat: pre-rename ".apollo" projects (Round 27) */
    else if (l > 7 && !strcmp(proj + l - 7, ".apollo"))
        snprintf(out, cap, "%.*s.moonstudio.world", (int)(keep > 7 ? keep - 7 : 0), proj);
}

static int check_compat(const char *path)
{
    sheets_init(); sound_init(); tables_init(); world_init();
    if (!load_all(path)) { printf("  FAIL cannot open %s at all\n", path); return 1; }
    char wp[600];
    world_path_for(wp, sizeof wp, path);
    if (!world_load(wp)) { printf("  FAIL cannot open %s\n", wp); return 1; }

    int bad = 0;
    #define WANT(cond, ...) do { if (!(cond)) { printf("  FAIL "); printf(__VA_ARGS__); printf("\n"); bad++; } } while (0)

    WANT(W.nmaps >= 1, "the project has no maps");
    map_t *m = W.nmaps ? &W.map[0] : NULL;
    WANT(m && m->w == 30 && m->h == 24, "map 0 is %dx%d, expected 30x24", m ? m->w : -1, m ? m->h : -1);
    WANT(m && m->nact == 6, "map 0 holds %d actors, expected 6", m ? m->nact : -1);
    if (m && m->nact == 6) {
        for (int i = 0; i < 6; i++) {
            actor_t *a = &m->act[i];
            char tag[24]; snprintf(tag, sizeof tag, "test%d", i);
            WANT(a->behave == i, "actor %d does what %d, expected %d", i, a->behave, i);
            WANT(a->range == 2 + i, "actor %d ranges %d, expected %d", i, a->range, 2 + i);
            WANT(!strcmp(a->tag, tag), "actor %d is tagged \"%s\", expected \"%s\"", i, a->tag, tag);
        }
    }
    ui_table *so = tbl_find("sound");
    int found = 0;
    for (int i = 0; so && i < so->n; i++) {
        sound_t *sd = tbl_at(so, i);
        if (strcmp(sd->name, "Compat Boom")) continue;
        found = 1;
        WANT(sd->shape == 1, "the shape-driven sound came back with its sliders off");
        WANT(sd->family == SFAM_BOOM, "its family is %d, expected %d", sd->family, SFAM_BOOM);
        WANT(sd->steps[0], "its steps came back empty");
    }
    WANT(found, "the sound called \"Compat Boom\" is not in the project any more");
    ui_table *en = tbl_find("enemy");
    WANT(en && en->n >= 1, "the project has no enemies");
    #undef WANT

    printf(bad ? "%d thing(s) did not survive the round trip\n"
               : "ok   a project saved by an older Moon Studio still opens, with everything in it\n", bad);
    return bad ? 1 : 0;
}

static int engine_mentions_name(const char *key);
static const char *name_unread_reason(const char *k);

static int selftest(void)
{
    tables_init();
    seed();
    enemy_t *a = tbl_sel(&T[2].t);
    snprintf(a->notes, sizeof a->notes, "two\nlines \\ here");
    a->speed = 1.2345f;
    int counts[NDATA];
    for (int i = 0; i < NDATA; i++) counts[i] = T[i].t.n;

    /* A plain relative name, not /tmp: a Windows binary has no /tmp, which is why this test had been
       failing there and only there. ctest runs with the build directory as its working directory. */
    const char *rt = "_moonstudio_roundtrip.moon";
    if (!save_all(rt)) { puts("FAIL: save"); return 1; }
    if (!load_all(rt)) { puts("FAIL: load"); return 1; }

    int bad = 0;
    for (int i = 0; i < NDATA; i++)
        if (T[i].t.n != counts[i]) { printf("FAIL: %s %d -> %d\n", TABNAME[i], counts[i], T[i].t.n); bad = 1; }
    enemy_t *b = tbl_at(&T[2].t, 0);
    if (!b || strcmp(b->name, "Shambler")) { puts("FAIL: name"); bad = 1; }
    else if (strcmp(b->notes, "two\nlines \\ here")) { printf("FAIL: notes [%s]\n", b->notes); bad = 1; }
    else if (b->speed < 1.2f || b->speed > 1.27f) { printf("FAIL: speed %f\n", (double)b->speed); bad = 1; }
    else if (b->boss != 0 || tbl_at(&T[2].t, 5) == NULL ||
             ((enemy_t *)tbl_at(&T[2].t, 5))->boss != 1) { puts("FAIL: boss flag"); bad = 1; }

    /* every field must have a key, and keys must be unique within a schema */
    const ui_schema *all[NDATA] = { &METER_S, &VAR_S,
                                    &ENEMY_S, &NPC_S, &MOUNT_S,
                                    &WEAPON_S, &PROJ_S, &ITEM_S, &EFFECT_S, &STATUS_S,
                                    &SOUND_S, &PATTERN_S, &TRIGGER_S, &ACTION_S,
                                    &QUEST_S, &RECIPE_S, &CROP_S, &FACTION_S, &TALK_S };
    for (int s = 0; s < NDATA; s++)
        for (int i = 0; i < all[s]->nf; i++) {
            const ui_field *f = &all[s]->f[i];
            if (f->type == F_TITLE || f->type == F_ANIM) continue;   /* these show, they do not store */
            if (!f->key || !*f->key) { printf("FAIL: %s field %d has no key\n", all[s]->kind, i); bad = 1; continue; }
            for (int j = i + 1; j < all[s]->nf; j++)
                if (all[s]->f[j].type != F_TITLE && all[s]->f[j].type != F_ANIM &&
                    all[s]->f[j].key && !strcmp(all[s]->f[j].key, f->key)) {
                    printf("FAIL: %s key '%s' used twice\n", all[s]->kind, f->key); bad = 1;
                }
        }
    /* Cover import: valid 64 x 96 PNG, re-drop in place, reject > 64 x 96, warn on non-guide greys,
       and the cover survives as cover.png beside the project. */
    {
        const char *cdir = "_cover_test";
        MKDIR(cdir);
        char cp[64]; snprintf(cp, sizeof cp, "%s/test.moon", cdir);
        char good[64], big[64], dirty[64], cpath[64];
        snprintf(good, sizeof good, "%s/good.png", cdir);
        snprintf(big, sizeof big, "%s/big.png", cdir);
        snprintf(dirty, sizeof dirty, "%s/dirty.png", cdir);
        cover_path_for(cp, cpath, sizeof cpath);
        static const unsigned char G[5] = { 0, 64, 128, 191, 255 };
        unsigned char px[65 * 96 * 4];
        for (int y = 0; y < 96; y++) for (int x = 0; x < 64; x++) {
            unsigned char v = G[(x + y) % 5];
            unsigned char *p = px + (y * 64 + x) * 4;
            p[0] = p[1] = p[2] = v; p[3] = 255;
        }
        if (!stbi_write_png(good, 64, 96, 4, px, 64 * 4)) { puts("FAIL: cover test PNG"); bad = 1; }
        cover_init(&COVER);
        if (!cover_import(&COVER, good, cp, NULL) || !COVER.loaded || COVER.w != 64 || COVER.h != 96 ||
            COVER.warn != 0) { puts("FAIL: cover import of a clean 64x96 PNG"); bad = 1; }
        FILE *cf = fopen(cpath, "rb");
        if (!cf) { puts("FAIL: cover.png was not written beside the project"); bad = 1; }
        else fclose(cf);

        /* re-drop the edited image: refresh in place, no duplicate state */
        for (int i = 0; i < 64 * 96; i++) { px[i * 4] = px[i * 4 + 1] = px[i * 4 + 2] = 255; }
        if (!stbi_write_png(good, 64, 96, 4, px, 64 * 4)) { puts("FAIL: cover re-drop PNG"); bad = 1; }
        if (!cover_import(&COVER, good, cp, NULL) || !COVER.loaded || COVER.shade[0] != 5)
        { puts("FAIL: cover re-drop did not refresh in place"); bad = 1; }

        /* bigger than 64 x 96: refused, old cover kept, message names both sizes */
        for (int y = 0; y < 96; y++) for (int x = 0; x < 65; x++) {
            unsigned char *p = px + (y * 65 + x) * 4;
            p[0] = p[1] = p[2] = 128; p[3] = 255;
        }
        if (!stbi_write_png(big, 65, 96, 4, px, 65 * 4)) { puts("FAIL: cover big PNG"); bad = 1; }
        if (cover_import(&COVER, big, cp, NULL) || COVER.warn != 2 ||
            !strstr(COVER.msg, "65x96") || !strstr(COVER.msg, "64x96") || COVER.w != 64)
        { printf("FAIL: oversized cover acceptance or message [%s]\n", COVER.msg); bad = 1; }

        /* off-palette colour: allowed, with the ART-style warning naming the colour */
        for (int y = 0; y < 96; y++) for (int x = 0; x < 64; x++) {
            unsigned char *p = px + (y * 64 + x) * 4;
            p[0] = 10; p[1] = 20; p[2] = 30; p[3] = 255;
        }
        if (!stbi_write_png(dirty, 64, 96, 4, px, 64 * 4)) { puts("FAIL: cover dirty PNG"); bad = 1; }
        if (!cover_import(&COVER, dirty, cp, NULL) || COVER.warn != 1 ||
            !strstr(COVER.msg, "not console colours"))
        { printf("FAIL: non-guide cover warning [%s]\n", COVER.msg); bad = 1; }

        /* reopening the project finds cover.png beside it */
        cover_free(&COVER); cover_init(&COVER);
        if (!cover_load_project(&COVER, cp, NULL) || !COVER.loaded || COVER.w != 64 || COVER.h != 96)
        { puts("FAIL: cover.png did not come back with the project"); bad = 1; }
        cover_free(&COVER);
        remove(good); remove(big); remove(dirty); remove(cpath); remove(cp);
#ifndef _WIN32
        rmdir(cdir);
#else
        _rmdir(cdir);
#endif
    }
    /* The unread-name guard matches whole identifiers and the platformer settings are genuinely read;
       gravity_on is named explicitly so a zero seed cannot hide it again. */
    {
        const char *must[] = { "gravity_on", "gravity", "jump", "jumps", "fall_max", "coyote", "var_jump" };
        for (unsigned i = 0; i < sizeof must / sizeof *must; i++)
            if (!engine_mentions_name(must[i])) {
                printf("FAIL: the engine does not read %s\n", must[i]); bad = 1;
            }
        if (engine_mentions_name("gravity_o") || engine_mentions_name("jum")) {
            puts("FAIL: the name guard matches substrings, not whole names"); bad = 1;
        }
        if (name_unread_reason("jump") || name_unread_reason("jumps") || name_unread_reason("fall_max") ||
            name_unread_reason("coyote") || name_unread_reason("var_jump")) {
            puts("FAIL: a platformer setting the engine reads is still on the unread list"); bad = 1;
        }
    }

    if (!bad) {
        int tot = 0;
        for (int i = 0; i < NDATA; i++) tot += counts[i];
        printf("ok: %d tables, %d records, round trip clean, cover import clean\n", NDATA, tot);
    }
    remove(rt);                      /* do not leave it in the build directory */
    return bad;
}

/* The colour rules, checked without a window: the console has 50 palettes of five shades and nothing
 * else, so art that is not in the guide greys or in one palette's own colours must be reported, not
 * quietly accepted. Expects: a guide-grey sheet, a sheet painted in palette 6, an off-palette sheet. */
static int check_art(int n, char **paths)
{
    sheets_init();
    int bad = 0;
    const int want[3] = { IMP_GREYS, IMP_PALETTE, IMP_DIRTY };
    const char *wname[3] = { "guide greys", "one palette's colours", "off-palette" };
    for (int i = 0; i < n && i < 3; i++) {
        int sh = sheet_import(paths[i], NULL);
        if (sh < 0) { printf("FAIL: could not read %s\n", paths[i]); bad = 1; continue; }
        char rep[256];
        sheet_report(sh, rep, sizeof rep);
        if (SHEET[sh].verdict != want[i]) {
            printf("FAIL: %s read as verdict %d, wanted %s\n", paths[i], SHEET[sh].verdict, wname[i]);
            bad = 1;
        }
        if (want[i] == IMP_DIRTY && (SHEET[sh].bad_px <= 0 || SHEET[sh].nbad == 0)) {
            printf("FAIL: off-palette art did not name any offending colour\n"); bad = 1;
        }
        if (want[i] == IMP_PALETTE && SHEET[sh].matched_pal < 0) {
            printf("FAIL: palette art did not say which palette\n"); bad = 1;
        }
        /* whatever came in, every pixel must end up a legal shade 0..5 */
        for (long k = 0; k < (long)SHEET[sh].w * SHEET[sh].h; k++)
            if (SHEET[sh].shade[k] > 5) { printf("FAIL: %s has shade %d\n", paths[i], SHEET[sh].shade[k]); bad = 1; break; }
        printf("  %-22s -> %s\n", SHEET[sh].name, rep);
    }
    if (!bad) puts("ok: clean art passes, off-palette art is reported with its colours");
    return bad;
}

/* "I cannot hear anything" has to be answerable without a speaker. This renders what the SOUNDS tab's
 * play button would render, straight out of the console's mixer, and measures it. */
/* Everything the editor can author has to reach the console. The exporter used to hand-write the game
   settings and the actions, and carried 8 of 69 settings and 10 of 23 action fields: the editor offered
   an inventory, a weight limit, a respawn rule and twenty-odd actions that produced data nobody wrote
   down. This fills every field with a value, exports, and fails if a key is missing from data.lua. */
static int covers_check(const ui_schema *sc, void *rec, const char *lua, const char *data, const char *what)
{
    int bad = 0;
    for (int i = 0; i < sc->nf; i++) {
        const ui_field *f = &sc->f[i];
        if (!f->key || !f->key[0] || f->type == F_TITLE || f->type == F_ANIM) continue;
        if (!strcmp(f->key, "notes")) continue;                 /* for the author, not the console */
        if (f->type == F_TEXT || f->type == F_NOTE || f->type == F_SPRITE) continue;
        char want[96];
        snprintf(want, sizeof want, "%s=", f->key);
        if (!strstr(data, want)) {
            printf("FAIL: the %s field \"%s\" never reaches the cart\n", what, f->key);
            bad = 1;
        }
    }
    (void)rec; (void)lua;
    return bad;
}

/* Import a sheet, save, throw everything away, open it again, and check the art came back. Without
 * this, a project could be saved and reopened as a map full of tile numbers with no sheet behind them,
 * and nothing in the build would have noticed. */
#define STEP(...) do { printf("     "); printf(__VA_ARGS__); printf("\n"); fflush(stdout); } while (0)

static int check_art_saved(const char *png)
{
    STEP("start, art is %s", png);
    sheets_init(); sound_init(); tables_init(); world_init();
    int sh = sheet_import(png, NULL);
    if (sh < 0) { printf("FAIL: could not import %s\n", png); return 1; }
    sheet_set_cell(sh, 16);
    SHEET[sh].pal = 3;
    W.tileset = sh;
    int w = SHEET[sh].w, h = SHEET[sh].h, cells = sheet_cells(sh);
    long sum = 0;
    for (long k = 0; k < (long)w * h; k++) sum += SHEET[sh].shade[k];

    char proj[] = "art-saved-tmp.moon";
    char wp[] = "art-saved-tmp.moon.world";
    STEP("imported %dx%d, saving", w, h);
    if (!save_all(proj) || !world_save(wp)) { puts("FAIL: could not save the project"); return 1; }

    /* everything forgotten, the way a fresh Moon Studio starts */
    sheets_init(); sound_init(); tables_init(); world_init();
    STEP("saved, clearing");
    sheets_clear();
    STEP("cleared");
    if (NSHEET != 0) { printf("FAIL: %d sheet(s) survived the reset, so this proves nothing\n", NSHEET); return 1; }
    if (!load_all(proj)) { puts("FAIL: cannot reopen the project"); return 1; }
    STEP("reopened, %d sheet(s)", NSHEET);
    world_load(wp);
    STEP("world back");

    int bad = 0;
    if (NSHEET < 1) { puts("FAIL: the art did not come back with the project"); return 1; }
    if (SHEET[0].w != w || SHEET[0].h != h)
        { printf("FAIL: it came back %dx%d, was %dx%d\n", SHEET[0].w, SHEET[0].h, w, h); bad = 1; }
    if (sheet_cells(0) != cells)
        { printf("FAIL: cell size lost: %d cells, was %d\n", sheet_cells(0), cells); bad = 1; }
    if (SHEET[0].pal != 3) { printf("FAIL: the palette it was shown in was lost (%d)\n", SHEET[0].pal); bad = 1; }
    if (W.tileset != 0) { printf("FAIL: which sheet the maps are drawn with was lost (%d)\n", W.tileset); bad = 1; }
    if (!bad) {
        long sum2 = 0;
        for (long k = 0; k < (long)SHEET[0].w * SHEET[0].h; k++) sum2 += SHEET[0].shade[k];
        if (sum2 != sum) { printf("FAIL: the pixels changed (%ld, was %ld)\n", sum2, sum); bad = 1; }
    }

    /* and again with the file it was imported from taken away, which is what happens when someone
       hands the project to somebody else, or tidies their Downloads folder */
    char copy[600];
    snprintf(copy, sizeof copy, "%s", SHEET[0].path);
    sheets_init(); sound_init(); tables_init(); world_init();
    char moved[700];
    snprintf(moved, sizeof moved, "%s.moved", png);
    STEP("checked the pixels; hiding the original");
    if (rename(png, moved) != 0) {
        /* Windows will not rename over an existing file, and a leftover from a previous run is
           enough to stop it. Nothing is proved either way, so say so rather than fail. */
        STEP("could not move it aside, skipping the missing-original check");
    } else {
        int ok2 = load_all(proj) && NSHEET >= 1 && SHEET[0].shade != NULL;
        rename(moved, png);
        if (!ok2) { puts("FAIL: with the original art moved away, the copy beside the project did not load"); bad = 1; }
        STEP("opened it again without the original");
    }

    remove(proj); remove(wp);
    char art[600];
    art_dir_for(proj, art, sizeof art);
    char f0[700];
    snprintf(f0, sizeof f0, "%s/0.png", art); remove(f0);
    rmdir(art);
    (void)copy;
    if (!bad) puts("ok   a project keeps its artwork, and opens without the original file");
    return bad;
}


/* Every byte the export produced, rolled into one number. Not a checksum anyone else has to agree
 * with - it only has to differ when the cart differs. */
static unsigned long long cart_hash(const char *dir)
{
    static const char *fixed[] = { "data.lua", "main.lua", "meta.txt", "sfx.txt", "music.txt", "sheet.png" };
    /* unsigned long is 32 bits on Windows, which truncated this constant. */
    unsigned long long h = 1469598103934665603ULL;
    char path[600];
    for (int i = 0; i < (int)(sizeof fixed / sizeof *fixed) + 64; i++) {
        if (i < (int)(sizeof fixed / sizeof *fixed))
            snprintf(path, sizeof path, "%s/%s", dir, fixed[i]);
        else
            snprintf(path, sizeof path, "%s/map%d.lua", dir, i - (int)(sizeof fixed / sizeof *fixed));
        FILE *f = fopen(path, "rb");
        if (!f) continue;
        int c;
        while ((c = fgetc(f)) != EOF) { h ^= (unsigned char)c; h *= 1099511628211ULL; }
        fclose(f);
    }
    return h;
}

/* Set a field to something other than what it holds, inside its own range. Returns 0 if the field
 * is not one this check can move. */
static int field_nudge(const ui_field *f, void *rec, double *old)
{
    if (f->type == F_INT || f->type == F_BOOL || f->type == F_ENUM || f->type == F_REF ||
        f->type == F_PALETTE || f->type == F_SPRITE) {
        int *v = (int *)((char *)rec + f->off);
        *old = *v;
        if (f->type == F_BOOL) { *v = !*v; return 1; }
        int lo = (int)f->lo, hi = (int)f->hi;
        if (f->type == F_REF || f->type == F_SPRITE) { lo = -1; hi = 0; }
        if (hi <= lo) return 0;
        *v = (*v == lo) ? lo + 1 : lo;
        return 1;
    }
    if (f->type == F_FLOAT || f->type == F_SLIDER) {
        float *v = (float *)((char *)rec + f->off);
        *old = *v;
        if (f->hi <= f->lo) return 0;
        *v = (*v == f->lo) ? (float)f->lo + (float)(f->hi - f->lo) / 2.0f : (float)f->lo;
        return 1;
    }
    return 0;
}

static void field_put(const ui_field *f, void *rec, double old)
{
    if (f->type == F_FLOAT || f->type == F_SLIDER) *(float *)((char *)rec + f->off) = (float)old;
    else                                           *(int   *)((char *)rec + f->off) = (int)old;
}

extern const unsigned char moonstudio_engine2_lua[];
extern const unsigned int  moonstudio_engine2_lua_len;

/* The platformer settings the engine must read. Listed explicitly so a guard regression cannot hide
 * one of them behind a missing seed or a substring of another name. */
static const char *const ENGINE_MUST_READ[] = {
    "gravity_on", "gravity", "jump", "jumps", "fall_max", "coyote", "var_jump", NULL
};

/* A quoted key inside a lookup call like st_mul(player, "damage_pct") is a real field read, but an
 * ordinary string such as the quest event "move" is not. Only the two dynamic-lookup helpers get
 * their string arguments counted. */
static int quoted_arg_is(const char *s, const char *key)
{
    int depth = 0;
    size_t kl = strlen(key);
    for (; *s && *s != '\n'; s++) {
        if (*s == '(') depth++;
        else if (*s == ')') { if (depth <= 1) return 0; depth--; }
        else if (*s == '"') {
            const char *b = ++s;
            while (*s && *s != '"' && *s != '\n') { if (*s == '\\' && s[1]) s++; s++; }
            if (*s != '"') return 0;
            if ((size_t)(s - b) == kl && !strncmp(b, key, kl)) return 1;
        }
    }
    return 0;
}

/* Whole-name match against the engine source, ignoring comments and ordinary strings. The old
 * substring test let one field pass on the back of a longer identifier or a comment; a field is
 * read only when its own name appears as a whole identifier in code, or as a key string passed
 * to one of the engine's two dynamic lookup helpers. */
static int engine_mentions(const char *s, const char *key)
{
    size_t kl = strlen(key);
    while (*s) {
        if (s[0] == '-' && s[1] == '-') {
            if (s[2] == '[' && s[3] == '[') {
                s += 4; while (*s && !(s[0] == ']' && s[1] == ']')) s++;
                if (*s) s += 2;
            } else while (*s && *s != '\n') s++;
            continue;
        }
        if (*s == '"' || *s == '\'') {
            char q = *s++;
            while (*s && *s != q) { if (*s == '\\' && s[1]) s++; s++; }
            if (*s) s++;
            continue;
        }
        if (isalpha((unsigned char)*s) || *s == '_') {
            const char *b = s;
            while (isalnum((unsigned char)*s) || *s == '_') s++;
            if ((size_t)(s - b) == kl && !strncmp(b, key, kl)) return 1;
            int is_st = (s - b == 6 && !strncmp(b, "st_mul", 6));
            int is_mb = (s - b == 12 && !strncmp(b, "meter_blocks", 12));
            if ((is_st || is_mb) && quoted_arg_is(s, key)) return 1;
        } else s++;
    }
    return 0;
}

extern const unsigned char moonstudio_engine2_lua[];
extern const unsigned int  moonstudio_engine2_lua_len;
static int engine_mentions_name(const char *key)
{
    char *eng = malloc(moonstudio_engine2_lua_len + 1);
    if (!eng) return 0;
    memcpy(eng, moonstudio_engine2_lua, moonstudio_engine2_lua_len);
    eng[moonstudio_engine2_lua_len] = 0;
    int ok = engine_mentions(eng, key);
    free(eng);
    return ok;
}

/* The authorable fields the engine does not read yet, each with the reason it is on this list. A
 * name that is not here and not in the engine fails the build, so the list can shrink and cannot
 * quietly grow: wiring one up means deleting its line. */
static const char *name_unread_reason(const char *k)
{
    struct { const char *k, *why; } L[] = {
      /* Written twice over, and read under the other name. */
      { "player_size", "the engine reads this as D.psize, written beside D.game" },
      /* Still to wire, including two names the stricter whole-name guard has now exposed. */
      { "title",       "the console menu shows the title from meta.txt, not the engine" },
      { "move",        "enemies move by their actor's Does setting; this field is not wired yet" },
      { "boss",        "a boss is still just an enemy with more health" },
      { "n_hurt",      "no hurt animation yet" },
      { "n_talk",      "no talking animation yet" },
      { "n_idle",      "no idle animation yet" },
      { "spd_idle",    "no idle animation yet" },
      { "durability",  "weapons do not wear out yet" },
      { "attacks",     "factions do not pick fights with each other yet" },
      { "spill",       "a faction's quarrel does not spread yet" },
      { "buys_kind",   "a shop buys anything, whatever it is told" },
      { "restock",     "a shop never runs out, so it never restocks" },
      { "mount_time",  "a mount is ridden until you get off" },
      { "can_break",   "a mount cannot be lost" },
      { "seats",       "one rider only" },
      { "cargo",       "a mount carries nothing of its own" },
      { "stays_put",   "a mount wanders off like any other" },
      { "draws_horde", "noise does not call anything in yet" },
      { "shoot_moving","firing while walking is always allowed" },
    };
    for (size_t i = 0; i < sizeof L / sizeof *L; i++) if (!strcmp(L[i].k, k)) return L[i].why;
    return NULL;
}

/* Every name the cart writes down has to be a name the engine looks up. Proving a field changes the
 * cart proves only that it was written; written under a name nothing reads, it is still thrown away
 * at the other end - which is the shape of the bug that lost every variable and every projectile.
 * So read back what was written and check the engine says each name somewhere. */
static int check_names_known(const char *dir)
{
    char path[600];
    snprintf(path, sizeof path, "%s/data.lua", dir);
    FILE *f = fopen(path, "rb");
    if (!f) { puts("FAIL: no data.lua to read back"); return 1; }
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    char *buf = malloc((size_t)n + 1);
    if (!buf || fread(buf, 1, (size_t)n, f) != (size_t)n) { free(buf); fclose(f); return 1; }
    buf[n] = 0; fclose(f);

    /* The engine source, as it is shipped inside the cart. */
    char *eng = malloc(moonstudio_engine2_lua_len + 1);
    if (!eng) { free(buf); return 1; }
    memcpy(eng, moonstudio_engine2_lua, moonstudio_engine2_lua_len);
    eng[moonstudio_engine2_lua_len] = 0;

    int bad = 0, unread = 0;
    char seen[256][48]; int nseen = 0;
    for (char *p = buf; *p; p++) {
        if (*p != '=' || p[1] == '=' || (p > buf && (p[-1] == '=' || p[-1] == '<' || p[-1] == '>' || p[-1] == '~')))
            continue;
        char *e = p; const char *st = p;
        while (st > buf && (isalnum((unsigned char)st[-1]) || st[-1] == '_')) st--;
        if (st == e) continue;
        int len = (int)(e - st);
        if (len <= 0 || len >= 48) continue;
        char key[48];
        memcpy(key, st, (size_t)len); key[len] = 0;
        if (isdigit((unsigned char)key[0])) continue;
        int dup = 0;
        for (int i = 0; i < nseen; i++) if (!strcmp(seen[i], key)) { dup = 1; break; }
        if (dup || nseen >= 256) continue;
        snprintf(seen[nseen++], 48, "%s", key);
        if (!engine_mentions(eng, key)) {
            const char *why = name_unread_reason(key);
            if (why) { printf("     not read yet: %-13s %s\n", key, why); unread++; }
            else {
                printf("FAIL: the cart writes \"%s=\", and the engine never mentions %s\n", key, key);
                bad = 1;
            }
        }
    }
    for (int i = 0; ENGINE_MUST_READ[i]; i++)
        if (!engine_mentions(eng, ENGINE_MUST_READ[i])) {
            printf("FAIL: the engine does not read \"%s\" (listed as required)\n", ENGINE_MUST_READ[i]);
            bad = 1;
        }
    free(eng); free(buf);
    if (!bad) printf("     %d names written, %d read by the engine, %d listed above\n",
                     nseen, nseen - unread, unread);
    return bad;
}

/* A field can be switched off by another one: "Jump every" does nothing unless there is an arpeggio
 * to jump. The schema already says so, because the form hides such a field until its parent allows
 * it - so read the same declaration and turn the parent on before asking whether the child matters.
 * Returns the parent's old value through `old`, or 0 if there was nothing to turn on. */
static int dep_satisfy(const ui_schema *sc, const ui_field *f, void *rec, const ui_field **par, double *old)
{
    *par = NULL;
    if (!f->when || !f->when_mask) return 0;
    for (int i = 0; i < sc->nf; i++) {
        if (!sc->f[i].key || strcmp(sc->f[i].key, f->when)) continue;
        const ui_field *d = &sc->f[i];
        if (d->type != F_INT && d->type != F_BOOL && d->type != F_ENUM) return 0;
        int *v = (int *)((char *)rec + d->off);
        if (f->when_mask & (1u << (*v & 31))) return 0;   /* already allowed */
        for (int b = 0; b < 32; b++)
            if (f->when_mask & (1u << b)) { *old = *v; *v = b; *par = d; return 1; }
        return 0;
    }
    return 0;
}

/* Fields that cannot move the cart on their own, and are right not to. Each one needs a reason, so
 * that this list stays a short record of understood cases rather than a drawer for failures. */
static int field_exempt(const char *kind, const char *key)
{
    /* "Drive it with sliders", turned off, says "the notes are mine now" - it changes nothing by
       itself, and only stops the sliders below from changing anything. */
    if (!strcmp(kind, "sound") && !strcmp(key, "shape")) return 1;
    /* The roll decides which random scatter you got, so with no scatter there is nothing to pick. */
    if (!strcmp(kind, "sound") && !strcmp(key, "seed")) return 1;
    /* A loop needs both ends; from-step alone, with no to-step, is no loop. */
    if (!strcmp(kind, "sound") && !strcmp(key, "loop_a")) return 1;
    /* One step of fade-in on a sound already at full volume rounds to the same note. */
    if (!strcmp(kind, "sound") && !strcmp(key, "attack")) return 1;
    /* Where a pattern sits in the song, when the song is one pattern long. */
    if (!strcmp(kind, "pattern") && !strcmp(key, "order")) return 1;
    /* "Draw it on the Map tab" is a thing about the editor, not about the game. It has no business
       in the cart and is not written there. */
    if (!strcmp(kind, "trigger") && !strcmp(key, "show_on_map")) return 1;
    return 0;
}

static int check_fields_live(const char *dir, ui_table *tabs[], gameplay_t *g)
{
    char rep[2048];
    int bad = 0;
    seed();                      /* real records rather than fresh blank ones */
    paint_demo_room();
    for (int ti = 0; ti < NDATA; ti++) {
        const ui_schema *sc = T[ti].s;
        if (!sc || !sc->nf) continue;
        ui_table *t = &T[ti].t;
        if (!t->n && tbl_add(t) < 0) continue;
        /* The seeded world, not a fresh blank record. A sound with no notes in it writes nothing
           whatever its shape is set to, and a sprite field pointing into art that was never imported
           writes nothing either - both would be reported as dead when they are merely unused. */
        void *rec = tbl_at(t, 0);
        if (!rec) continue;
        if (!moonstudio_export(dir, tabs, g, rep, sizeof rep)) {
            printf("FAIL: %s - the export refused before the check could start: %s\n",
                   TABNAME[FIRST_DATA + ti], rep);
            bad = 1; continue;
        }
        unsigned long long base = cart_hash(dir);
        for (int fi = 0; fi < sc->nf; fi++) {
            const ui_field *f = &sc->f[fi];
            if (!f->key || !f->key[0] || f->type == F_TITLE || f->type == F_ANIM) continue;
            if (!strcmp(f->key, "notes")) continue;          /* for the author, not the console */
            /* No art is imported here, so every sprite field points at nothing and writes nothing.
               That the exporter handles sprites properly, set and unset, is what the first-export
               case in tools/check_export.sh is for. */
            if (f->type == F_SPRITE) continue;
            if (field_exempt(sc->kind, f->key)) continue;

            const ui_field *par; double pold;
            int put_back = dep_satisfy(sc, f, rec, &par, &pold);
            /* With the parent switched on the cart has already moved, so the line to measure from
               is the one with it on - otherwise the parent's own change would be read as the
               child's and a dead field would pass. */
            unsigned long long from = base;
            if (put_back) {
                if (!strcmp(sc->kind, "sound") && ((sound_t *)rec)->shape) sfx_shape_write((sound_t *)rec);
                if (moonstudio_export(dir, tabs, g, rep, sizeof rep)) from = cart_hash(dir);
            }

            double old;
            if (!field_nudge(f, rec, &old)) {
                if (put_back && par) *(int *)((char *)rec + par->off) = (int)pold;
                continue;
            }
            /* A sound's shape is not carried in the cart under its own name - it is baked into the
               notes the moment the author moves the slider, and the notes are what ships. So bake
               it here too, exactly as the SOUNDS tab does, or every shape field reads as dead. */
            if (!strcmp(sc->kind, "sound") && ((sound_t *)rec)->shape) sfx_shape_write((sound_t *)rec);
            int ok = moonstudio_export(dir, tabs, g, rep, sizeof rep);
            unsigned long long now = ok ? cart_hash(dir) : from + 1;   /* a refusal is not "no change" */

            field_put(f, rec, old);
            if (put_back && par) *(int *)((char *)rec + par->off) = (int)pold;
            if (!strcmp(sc->kind, "sound") && ((sound_t *)rec)->shape) sfx_shape_write((sound_t *)rec);

            if (ok && now == from) {
                printf("FAIL: %s \"%s\" can be set to anything and the cart does not change\n",
                       TABNAME[FIRST_DATA + ti], f->key);
                bad = 1;
            }
        }
        moonstudio_export(dir, tabs, g, rep, sizeof rep);        /* leave the files as they were found */
    }
    return bad;
}

/* Art that is not in the console's colours has to come out of the importer still looking like the
 * drawing. Snapping each pixel to whichever of five fixed greys it sits nearest does not: a
 * normally-lit drawing lives in the middle of the range and lands almost entirely on one or two
 * shades. This takes a picture drawn the way a picture is actually drawn and counts how many of the
 * five shades survive each way of reading it. */
int  png_write_rgba(const char *path, int w, int h, const unsigned char *rgba);

/* A drawing the way a drawing is actually made: colour, lit from one side, living in the middle of
 * the range rather than running black to white. This is the case the old importer handled worst. */
static int make_test_art(const char *path)
{
    enum { S = 64 };
    unsigned char *px = calloc(S * S * 4, 1);
    if (!px) return 0;
    for (int y = 0; y < S; y++) for (int x = 0; x < S; x++) {
        double dx = x - S / 2.0, dy = y - S / 2.0, r = sqrt(dx * dx + dy * dy);
        if (r > S / 2.0 - 4) continue;
        double sh = 0.55 + 0.25 * cos(atan2(dy, dx) - 2.2) * (r / (S / 2.0 - 4));
        unsigned char *p = px + (y * S + x) * 4;
        p[0] = (unsigned char)(150 * sh); p[1] = (unsigned char)(120 * sh);
        p[2] = (unsigned char)(90 * sh);  p[3] = 255;
    }
    int ok = png_write_rgba(path, S, S, px);
    free(px);
    return ok;
}

static int check_import(const char *png)
{
    sheets_init(); tables_init(); world_init();
    char own[600] = "";
    if (!png) {
        snprintf(own, sizeof own, "moonstudio-import-test.png");
        if (!make_test_art(own)) { puts("FAIL: could not make a picture to read"); return 1; }
        png = own;
    }
    if (sheet_import(png, NULL) < 0) { printf("FAIL: could not read %s\n", png); return 1; }
    sheet_t *sh = &SHEET[0];
    if (sh->verdict != IMP_DIRTY) {
        puts("FAIL: that art is already in the console's colours, so it proves nothing here");
        return 1;
    }
    int bad = 0, counts[3][6];
    const int modes[3] = { RED_NEAREST, RED_SPREAD, RED_FLAT };
    const char *names[3] = { "snap", "spread", "flat" };
    for (int m = 0; m < 3; m++) {
        SHEET[0].reduce = modes[m];
        char again[512]; snprintf(again, sizeof again, "%s", SHEET[0].path);
        if (sheet_import(again, NULL) < 0) { puts("FAIL: re-reading it failed"); return 1; }
        memset(counts[m], 0, sizeof counts[m]);
        for (long i = 0; i < (long)SHEET[0].w * SHEET[0].h; i++) counts[m][SHEET[0].shade[i]]++;
    }
    for (int m = 0; m < 3; m++) {
        int used = 0;
        for (int k = 1; k <= 5; k++) if (counts[m][k]) used++;
        printf("     %-7s uses %d of the five shades\n", names[m], used);
        if (modes[m] == RED_SPREAD && used < 5) {
            puts("FAIL: spreading the art's own range should reach all five shades");
            bad = 1;
        }
        if (modes[m] == RED_FLAT && used != 1) {
            puts("FAIL: a silhouette is one shade");
            bad = 1;
        }
    }
    {   /* and the thing the option exists for: spreading must not be worse than snapping */
        int a = 0, b = 0;
        for (int k = 1; k <= 5; k++) { if (counts[0][k]) a++; if (counts[1][k]) b++; }
        if (b < a) { puts("FAIL: spreading used fewer shades than snapping"); bad = 1; }
    }
    if (own[0]) remove(own);
    if (!bad) puts("ok   art that is not in the console's colours can be read three ways");
    return bad;
}

/* A test run has to actually begin where the marker is. The three numbers are written by the
 * ordinary export path, so the thing worth proving is that an override reaches the cart at all -
 * including a zero, which the exporter leaves out and the engine used to read as two. */
static int check_play(void)
{
    sheets_init(); tables_init(); world_init();
    seed();
    ui_table *tabs[NDATA];
    for (int i = 0; i < NDATA; i++) tabs[i] = &T[i].t;

    const struct { int map, x, y; } want[] = { { 0, 0, 0 }, { 0, 7, 3 }, { 1, 12, 9 } };
    int bad = 0;
    char dir[] = "moonstudio-play-tmp", rep[2048];
    for (unsigned k = 0; k < sizeof want / sizeof *want; k++) {
        gameplay_t g = *(gameplay_t *)tbl_sel(&GAME);
        g.start_map = want[k].map; g.start_x = want[k].x; g.start_y = want[k].y;
        if (!moonstudio_export(dir, tabs, &g, rep, sizeof rep)) {
            printf("FAIL: export refused: %s\n", rep); bad = 1; continue;
        }
        char path[600]; snprintf(path, sizeof path, "%s/data.lua", dir);
        FILE *f = fopen(path, "rb");
        if (!f) { puts("FAIL: no data.lua"); bad = 1; continue; }
        fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
        char *b = malloc((size_t)n + 1);
        if (!b || fread(b, 1, (size_t)n, f) != (size_t)n) { free(b); fclose(f); bad = 1; continue; }
        b[n] = 0; fclose(f);

        /* The exporter leaves a zero out on purpose, so a zero is proved by its absence - and by
           the engine reading a missing one as zero, which is what the fallback change above is. */
        /* Tile positions are written in the console's own units, so read the factor out of the
           cart rather than repeating the exporter's arithmetic here and agreeing with its bugs. */
        int sub = 0;
        { const char *w = strstr(b, "D.sub=");
          if (!w) w = strstr(b, "sub=");
          if (w) sub = atoi(strchr(w, '=') + 1); }
        if (sub < 1) sub = world_ts() / 8;
        if (sub < 1) sub = 1;

        char look[64]; int ok = 1;
        snprintf(look, sizeof look, "start_map=%d,", want[k].map);
        if (want[k].map && !strstr(b, look)) ok = 0;
        snprintf(look, sizeof look, "start_x=%d,", want[k].x * sub);
        if (want[k].x && !strstr(b, look)) ok = 0;
        snprintf(look, sizeof look, "start_y=%d,", want[k].y * sub);
        if (want[k].y && !strstr(b, look)) ok = 0;
        if (!want[k].x && strstr(b, "start_x=")) ok = 0;   /* zero must not be written as anything */
        if (!ok) { printf("FAIL: a test run from map %d at %d,%d did not reach the cart\n",
                          want[k].map, want[k].x, want[k].y); bad = 1; }
        free(b);
    }
    if (!bad) puts("ok   a test run starts where the marker is, zero included");
    return bad;
}

static int check_export_covers(void)
{
    sheets_init(); tables_init(); world_init();
    gameplay_t *g = tbl_sel(&GAME);
    /* 1 everywhere: the exporter leaves a zero out on purpose, so a zero would prove nothing */
    for (int i = 0; i < GAMEPLAY_S.nf; i++) {
        const ui_field *f = &GAMEPLAY_S.f[i];
        if (f->type == F_INT || f->type == F_BOOL || f->type == F_ENUM || f->type == F_REF ||
            f->type == F_PALETTE) *(int *)((char *)g + f->off) = 1;
        else if (f->type == F_FLOAT || f->type == F_SLIDER) *(float *)((char *)g + f->off) = 1.0f;
    }
    ui_table *act = tbl_find("action");
    tbl_add(act);
    void *a = tbl_at(act, 0);
    for (int i = 0; i < ACTION_S.nf; i++) {
        const ui_field *f = &ACTION_S.f[i];
        if (f->type == F_INT || f->type == F_BOOL || f->type == F_ENUM || f->type == F_REF ||
            f->type == F_PALETTE) *(int *)((char *)a + f->off) = 1;
        else if (f->type == F_FLOAT || f->type == F_SLIDER) *(float *)((char *)a + f->off) = 1.0f;
    }

    /* Beside wherever the test is run from. A hardcoded /tmp is not a directory on Windows, which is
       the second time a /tmp path in a test has gone red there. */
    char dir[] = "moonstudio-covers-tmp";
    ui_table *tabs[NDATA];
    for (int i = 0; i < NDATA; i++) tabs[i] = &T[i].t;
    char rep[2048];
    if (!moonstudio_export(dir, tabs, g, rep, sizeof rep)) { printf("FAIL: the export refused: %s\n", rep); return 1; }

    char path[600];
    snprintf(path, sizeof path, "%s/data.lua", dir);
    FILE *f = fopen(path, "rb");
    if (!f) { puts("FAIL: the export wrote no data.lua"); return 1; }
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    char *buf = malloc((size_t)n + 1);
    if (fread(buf, 1, (size_t)n, f) != (size_t)n) { fclose(f); free(buf); puts("FAIL: cannot read data.lua"); return 1; }
    buf[n] = 0;
    fclose(f);

    int bad = covers_check(&GAMEPLAY_S, g, "game", buf, "game setting");
    bad |= covers_check(&ACTION_S, a, "actions", buf, "action");
    free(buf);

    /* Looking for "key=" in data.lua was the wrong question twice over. It missed the trigger's
       whole "Only if" half, because triggers are written by hand and nobody noticed the hand-written
       list had stopped matching the form. And it would have called every sound field dead, because a
       sound is baked into notes at export: its shape never appears in the cart under its own name,
       but it decides every byte of what does.
       So ask the question that actually matters: change the field, export again, and see whether one
       byte of the cart moved. A field that cannot change the cart cannot change the game, whatever it
       is called and wherever it is written. */
    bad |= check_fields_live(dir, tabs, g);
    bad |= check_names_known(dir);
    if (!bad) puts("ok   every authorable field changes the cart, under a name the engine reads");
    remove(path);
    snprintf(path, sizeof path, "%s/main.lua", dir);  remove(path);
    snprintf(path, sizeof path, "%s/sheet.png", dir); remove(path);
    snprintf(path, sizeof path, "%s/meta.txt", dir);  remove(path);
    snprintf(path, sizeof path, "%s/sfx.txt", dir);   remove(path);
    snprintf(path, sizeof path, "%s/music.txt", dir); remove(path);
    rmdir(dir);
    return bad;
}

/* The editor's palette picker and map editing must carry the console's full 50-palette roster
 * (indices 0..49). Used to stop at 44, which clamped palette 49 to 0. */
static int check_palettes(void)
{
    sheets_init(); sound_init(); tables_init(); world_init();
    seed();
    int bad = 0;
    const ui_schema *all[NDATA] = { &METER_S, &VAR_S,
                                    &ENEMY_S, &NPC_S, &MOUNT_S,
                                    &WEAPON_S, &PROJ_S, &ITEM_S, &EFFECT_S, &STATUS_S,
                                    &SOUND_S, &PATTERN_S, &TRIGGER_S, &ACTION_S,
                                    &QUEST_S, &RECIPE_S, &CROP_S, &FACTION_S, &TALK_S };
    for (int s = 0; s < NDATA; s++)
        for (int i = 0; i < all[s]->nf; i++) {
            const ui_field *f = &all[s]->f[i];
            if (f->type != F_PALETTE) continue;
            if ((int)f->lo != 0 || (int)f->hi != MB_NUM_PALETTES - 1) {
                printf("FAIL: %s field '%s' palette range is %d..%d, wanted 0..%d\n",
                       all[s]->kind, f->key, (int)f->lo, (int)f->hi, MB_NUM_PALETTES - 1);
                bad = 1;
            }
        }
    for (int i = 0; i < GAMEPLAY_S.nf; i++) {
        const ui_field *f = &GAMEPLAY_S.f[i];
        if (f->type != F_PALETTE) continue;
        if ((int)f->lo != 0 || (int)f->hi != MB_NUM_PALETTES - 1) {
            printf("FAIL: gameplay field '%s' palette range is %d..%d, wanted 0..%d\n",
                   f->key, (int)f->lo, (int)f->hi, MB_NUM_PALETTES - 1);
            bad = 1;
        }
    }

    map_t *m = world_map();
    world_paint(m, 0, 0, 0, 1, MB_NUM_PALETTES - 1);
    if (world_cell_pal(m, 0, 0, 0) != MB_NUM_PALETTES - 1) {
        printf("FAIL: painting palette %d stored %d\n",
               MB_NUM_PALETTES - 1, world_cell_pal(m, 0, 0, 0));
        bad = 1;
    }
    int fi = world_add_map("FillTest", 8, 8);
    if (fi < 0) { puts("FAIL: could not add the fill test map"); bad = 1; }
    else {
        map_t *fm = &W.map[fi];
        world_fill(fm, 0, 1, 1, 1, MB_NUM_PALETTES - 1);
        if (world_cell_pal(fm, 0, 1, 1) != MB_NUM_PALETTES - 1 ||
            world_cell_pal(fm, 0, 7, 7) != MB_NUM_PALETTES - 1) {
            printf("FAIL: filling palette %d stored %d\n",
                   MB_NUM_PALETTES - 1, world_cell_pal(fm, 0, 1, 1));
            bad = 1;
        }
    }

    /* A fixture project that selects palette 49 on an enemy and an actor on the map; export it
       and check the cart carries 49 on the record, the actor and the ground cell. */
    enemy_t *z = tbl_sel(&T[2].t);
    if (!z) { puts("FAIL: no seeded enemy for the palette fixture"); return 1; }
    z->pal = MB_NUM_PALETTES - 1;
    int ai = world_act_add(m, ACT_ENEMY, 0, 2, 2);
    if (ai < 0) { puts("FAIL: could not place the palette fixture actor"); bad = 1; }
    else m->act[ai].pal = -1;

    char dir[] = "moonstudio-palette-tmp";
    ui_table *tabs[NDATA];
    for (int i = 0; i < NDATA; i++) tabs[i] = &T[i].t;
    char rep[2048];
    if (!moonstudio_export(dir, tabs, tbl_sel(&GAME), rep, sizeof rep)) {
        printf("FAIL: palette fixture export refused: %s\n", rep);
        return 1;
    }
    char path[600];
    char *data = NULL;
    snprintf(path, sizeof path, "%s/data.lua", dir);
    { FILE *f = fopen(path, "rb");
      if (f) { fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
               data = malloc((size_t)n + 1);
               if (data && fread(data, 1, (size_t)n, f) == (size_t)n) data[n] = 0;
               else { free(data); data = NULL; }
               fclose(f); } }
    if (!data || !strstr(data, "pal=49")) {
        puts("FAIL: exported data.lua does not carry palette 49 for the enemy");
        bad = 1;
    }
    free(data);

    char *map = NULL;
    snprintf(path, sizeof path, "%s/map0.lua", dir);
    { FILE *f = fopen(path, "rb");
      if (f) { fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
               map = malloc((size_t)n + 1);
               if (map && fread(map, 1, (size_t)n, f) == (size_t)n) map[n] = 0;
               else { free(map); map = NULL; }
               fclose(f); } }
    if (!map) { puts("FAIL: exported map0.lua is missing"); bad = 1; }
    else {
        if (!strstr(map, "pal=49")) {
            puts("FAIL: exported map0.lua does not carry palette 49 for the actor");
            bad = 1;
        }
        const char *gp = strstr(map, "gp=\"");
        int got0 = -1, got1 = -1, gotrow = -1, got2 = -1;
        int cw = m->w * 2;                 /* no sheet: 16px tiles expand 2 x 2 into 8x8 cells */
        if (gp) {
            const unsigned char *p = (const unsigned char *)gp + 4;
            int idx = 0;
            while (*p && *p != '"') {
                if (*p != '\\') { p++; continue; }
                p++;
                int v = 0, k = 0;
                while (*p >= '0' && *p <= '9' && k < 3) { v = v * 10 + (*p - '0'); p++; k++; }
                if (idx == 0) got0 = v;
                else if (idx == 1) got1 = v;
                else if (idx == 2) got2 = v;
                else if (idx == cw) gotrow = v;
                idx++;
            }
        }
        if (got0 != 49 || got1 != 49 || gotrow != 49 || got2 != 0) {
            printf("FAIL: exported map0.lua ground palette bytes are (%d,%d,%d,row+%d), wanted 49 at the painted cell\n",
                   got0, got1, got2, gotrow);
            bad = 1;
        }
    }
    free(map);

    { static const char *const fixed[] = { "data.lua", "main.lua", "meta.txt", "sfx.txt", "music.txt", "sheet.png" };
      for (unsigned i = 0; i < sizeof fixed / sizeof *fixed; i++) {
          snprintf(path, sizeof path, "%s/%s", dir, fixed[i]); remove(path);
      } }
    { int mi = 0; for (;;) { snprintf(path, sizeof path, "%s/map%d.lua", dir, mi); if (remove(path) != 0) break; mi++; } }
    rmdir(dir);

    if (!bad) puts("ok: palette fields cover 0..49, map paint keeps 49, and palette 49 survives export");
    return bad;
}

static int check_sound(void)
{
    sheets_init(); sound_init(); tables_init(); world_init();
    seed();
    int bad = 0;
    sound_t *s = tbl_at(&T[10].t, 0);
    if (!s) { puts("FAIL: no seeded sound"); return 1; }

    int peak = 0, loud = 0, n = 0;
    if (!sound_render_test(s, &peak, &loud, &n)) { puts("FAIL: could not build the audition cart"); return 1; }
    printf("  %-16s %d samples, peak %d, %d above noise\n", s->name, n, peak, loud);
    if (peak < 1000) { printf("FAIL: the play button renders near silence (peak %d)\n", peak); bad = 1; }
    if (loud * 20 < n)  { printf("FAIL: only %d of %d samples carry anything\n", loud, n); bad = 1; }

    /* a sound with no steps is silent, which is correct - but the editor must not pretend otherwise */
    sound_t empty;
    memset(&empty, 0, sizeof empty);
    empty.inst = 0; empty.speed = 6;
    int p2 = 0, l2 = 0, n2 = 0;
    sound_render_test(&empty, &p2, &l2, &n2);
    if (p2 > 500) { printf("FAIL: a sound with no notes made noise (peak %d)\n", p2); bad = 1; }
    else printf("  %-16s silent, as it should be\n", "(no notes)");

    if (!bad) puts("ok: the play button really does produce the console's sound");
    return bad;
}

/* Undo has to be proved, not assumed: a half-working undo is worse than none, because you trust it. */
static int check_undo(void)
{
    sheets_init(); tables_init(); world_init(); undo_init();
    int bad = 0;
    map_t *m = world_map();

    /* a stroke of three cells comes back */
    undo_stroke_begin("paint");
    world_paint(m, 0, 1, 1, 5, 3);
    world_paint(m, 0, 2, 1, 5, 3);
    world_paint(m, 0, 3, 1, 5, 3);
    undo_stroke_end();
    if (*world_cell(m, 0, 2, 1) != 6) { puts("FAIL: paint did not land"); bad = 1; }
    undo_do();
    for (int x = 1; x <= 3; x++)
        if (*world_cell(m, 0, x, 1) != 0) { printf("FAIL: undo left cell %d\n", x); bad = 1; }
    undo_redo();
    if (*world_cell(m, 0, 2, 1) != 6 || world_cell_pal(m, 0, 2, 1) != 3) { puts("FAIL: redo"); bad = 1; }

    /* painting the same cell twice in one stroke still undoes to the ORIGINAL */
    undo_stroke_begin("paint");
    world_paint(m, 0, 9, 9, 1, 0);
    world_paint(m, 0, 9, 9, 2, 0);
    world_paint(m, 0, 9, 9, 7, 0);
    undo_stroke_end();
    undo_do();
    if (*world_cell(m, 0, 9, 9) != 0) { puts("FAIL: repainted cell did not return to empty"); bad = 1; }

    /* a fill is one step */
    undo_stroke_begin("fill");
    world_fill(m, 1, 0, 0, 4, 2);
    undo_stroke_end();
    long filled = 0;
    for (int y = 0; y < m->h; y++) for (int x = 0; x < m->w; x++) if (*world_cell(m, 1, x, y)) filled++;
    if (filled != (long)m->w * m->h) { printf("FAIL: fill covered %ld cells\n", filled); bad = 1; }
    undo_do();
    filled = 0;
    for (int y = 0; y < m->h; y++) for (int x = 0; x < m->w; x++) if (*world_cell(m, 1, x, y)) filled++;
    if (filled) { printf("FAIL: one undo left %ld filled cells\n", filled); bad = 1; }

    /* a table edit */
    seed();
    undo_watch(&T[2].t, "enemy");
    enemy_t *e = tbl_sel(&T[2].t);
    int was = e->hp;
    e->hp = was + 40;
    undo_changed();
    undo_do();
    e = tbl_sel(&T[2].t);
    if (!e || e->hp != was) { printf("FAIL: undo of a field gave %d, wanted %d\n", e ? e->hp : -1, was); bad = 1; }
    undo_redo();
    e = tbl_sel(&T[2].t);
    if (!e || e->hp != was + 40) { puts("FAIL: redo of a field"); bad = 1; }

    /* adding a record */
    int n0 = T[2].t.n;
    undo_watch(&T[2].t, "enemy");
    tbl_add(&T[2].t);
    undo_changed();
    if (T[2].t.n != n0 + 1) { puts("FAIL: add"); bad = 1; }
    undo_do();
    if (T[2].t.n != n0) { printf("FAIL: undo of add left %d, wanted %d\n", T[2].t.n, n0); bad = 1; }

    /* deleting one */
    undo_watch(&T[2].t, "enemy");
    tbl_del(&T[2].t, 0);
    undo_changed();
    if (T[2].t.n != n0 - 1) { puts("FAIL: delete"); bad = 1; }
    undo_do();
    if (T[2].t.n != n0) { puts("FAIL: undo of delete"); bad = 1; }
    enemy_t *back = tbl_at(&T[2].t, 0);
    if (!back || strcmp(back->name, "Shambler")) { puts("FAIL: the deleted record came back wrong"); bad = 1; }

    /* a new edit throws away the redo future */
    undo_watch(&T[2].t, "enemy");
    ((enemy_t *)tbl_sel(&T[2].t))->hp = 99;
    undo_changed();
    if (redo_can()) { puts("FAIL: redo survived a new edit"); bad = 1; }

    /* the history is bounded and never runs away */
    for (int i = 0; i < UNDO_DEPTH * 3; i++) {
        undo_stroke_begin("paint");
        world_paint(m, 2, i % m->w, (i / m->w) % m->h, i % 8, 0);
        undo_stroke_end();
    }
    int steps = 0;
    while (undo_can() && steps < UNDO_DEPTH * 4) { undo_do(); steps++; }
    if (steps > UNDO_DEPTH) { printf("FAIL: history grew to %d steps\n", steps); bad = 1; }

    if (!bad) printf("ok: strokes, fills, fields, adds and deletes all undo and redo (depth %d)\n", UNDO_DEPTH);
    return bad;
}

/* ---- editor-authored platformer acceptance test ----------------------------------------------------
 * A stranger picks up the editor and makes a platformer without opening a script: clicks Genre =
 * Platformer, Camera angle = Side-on, gives tile 0 Solid and tile 1 Ledge, paints a floor and a
 * ledge, sets the start, presses export. Every click goes through editor_frame, the same widgets
 * and layout the window uses. Then the exported cart is run headless by tools/check_platformer_e2e.py. */

static void editor_frame(SDL_Renderer *r, SDL_Window *win, const char *wpath);

static void e2e_mouse(Uint32 type, int x, int y)
{
    SDL_Event e; memset(&e, 0, sizeof e);
    if (type == SDL_MOUSEMOTION) { e.type = type; e.motion.x = x; e.motion.y = y; }
    else { e.type = type; e.button.button = SDL_BUTTON_LEFT; e.button.x = x; e.button.y = y; }
    ui_event(&e);
}

static void e2e_click(SDL_Renderer *r, SDL_Window *win, const char *wp, int x, int y)
{
    e2e_mouse(SDL_MOUSEMOTION, x, y);   editor_frame(r, win, wp);
    e2e_mouse(SDL_MOUSEBUTTONDOWN, x, y); editor_frame(r, win, wp);
    e2e_mouse(SDL_MOUSEBUTTONUP, x, y);   editor_frame(r, win, wp);
    editor_frame(r, win, wp);
}

static void e2e_text(SDL_Renderer *r, SDL_Window *win, const char *wp, const char *text)
{
    SDL_Event e; memset(&e, 0, sizeof e);
    e.type = SDL_TEXTINPUT; snprintf(e.text.text, sizeof e.text.text, "%s", text);
    ui_event(&e); editor_frame(r, win, wp);
    memset(&e, 0, sizeof e);
    e.type = SDL_KEYDOWN; e.key.keysym.sym = SDLK_RETURN;
    e.key.keysym.scancode = SDL_SCANCODE_RETURN;
    ui_event(&e); editor_frame(r, win, wp);
}

static int e2e_group_x(int want, int *out_w)
{
    int x = brand_corner_w() + 6;
    int icon = theme_icons_ready() ? 22 : 0;
    for (int g = 0; g < NGROUP; g++) {
        int w = ui_text_w(GROUPNAME[g]) + 20 + icon;
        if (g == want) { *out_w = w; return x; }
        x += w + 4;
    }
    return -1;
}

static int e2e_tab_x(int group_want, int tab, int *out_w)
{
    int x = brand_corner_w() + 6;
    for (int k = 0; GROUPTABS[group_want][k] >= 0; k++) {
        int i = GROUPTABS[group_want][k];
        int ic = (i == 16) ? IC_TRIGGERS : (i == 17) ? IC_ACTIONS : -1;
        int iw = (ic >= 0 && theme_icons_ready()) ? 22 : 0;
        int w = ui_text_w(TABNAME[i]) + 18 + iw;
        if (i == tab) { *out_w = w; return x; }
        x += w + 3;
    }
    return -1;
}

static int e2e_dropdown(SDL_Renderer *r, SDL_Window *win, const char *wp,
                        int cx, int cy, int cw, int ch, int n, int pick)
{
    e2e_click(r, win, wp, cx + cw / 2, cy + ch / 2);
    if (!ui_popup_open()) return 0;
    int row = ui_line_h() + 4;
    int py = cy + ch;
    int ph = n * row + 4;
    if (py + ph > 800 - 4) py = cy - ph;
    e2e_click(r, win, wp, cx + 20, py + 2 + pick * row + row / 2);
    return !ui_popup_open();
}

/* Mirrors the row arithmetic of ui_form so the test can aim a click at a named field. */
static int e2e_form_row(const ui_schema *sc, void *rec, const char *key,
                        int fx, int fy, int fw, int *out_x, int *out_w)
{
    int cy = fy;
    for (int i = 0; i < sc->nf; i++) {
        const ui_field *f = &sc->f[i];
        if (f->when) {
            int shown = 1;
            for (int k = 0; k < sc->nf; k++)
                if (sc->f[k].key && !strcmp(sc->f[k].key, f->when)) {
                    int v = *(int *)((unsigned char *)rec + sc->f[k].off);
                    shown = (v >= 0 && v < 32) ? ((f->when_mask >> v) & 1u) : 0;
                    break;
                }
            if (!shown) continue;
        }
        if (f->key && !strcmp(f->key, key) && f->type != F_TITLE && f->type != F_ANIM && f->type != F_NOTE) {
            int rw = fw - 25;                    /* ui_row(2, {-1, 20}) leaves a 20px gutter and 5px gap */
            int lw = rw * 46 / 100;
            if (lw > 300) lw = 300;
            if (lw < 54) lw = 54;
            if (lw > rw - 40) lw = rw - 40;
            *out_x = fx + lw; *out_w = rw - lw;
            return cy;
        }
        if (f->type == F_TITLE) cy += 3 + 24 + 4;
        else if (f->type == F_ANIM) cy += 104 + 4;
        else if (f->type == F_NOTE) cy += ui_line_h() + 2 + (f->lines ? f->lines : 3) * ui_line_h() + 8 + 5;
        else if (f->type == F_SPRITE) cy += 42 + 4;
        else cy += 26 + 4;
    }
    return -1;
}

static int e2e_copy(const char *from, const char *to)
{
    FILE *a = fopen(from, "rb"), *b = fopen(to, "wb");
    if (!a || !b) { if (a) fclose(a); if (b) fclose(b); return 0; }
    char buf[4096]; size_t n; int ok = 1;
    while ((n = fread(buf, 1, sizeof buf, a)) > 0)
        if (fwrite(buf, 1, n, b) != n) { ok = 0; break; }
    fclose(a); if (fclose(b) != 0) ok = 0;
    return ok;
}

static char *e2e_read(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    char *b = malloc((size_t)n + 1);
    if (!b || fread(b, 1, (size_t)n, f) != (size_t)n) { free(b); fclose(f); return NULL; }
    b[n] = 0; fclose(f);
    return b;
}

static int check_platformer_e2e(const char *png, const char *work)
{
    int bad = 0;
    #define E2E(cond, ...) do { if (!(cond)) { printf("FAIL: "); printf(__VA_ARGS__); printf("\n"); bad = 1; } } while (0)

    char ppath[700], pwpath[720], opath[700], owpath[720];
    snprintf(ppath,  sizeof ppath,  "%s/project.moon", work);
    snprintf(pwpath, sizeof pwpath, "%s.world", ppath);
    snprintf(opath,  sizeof opath,  "%s/old.moon", work);
    snprintf(owpath, sizeof owpath, "%s.world", opath);
    snprintf(proj, sizeof proj, "%.*s", (int)(sizeof proj - 1), ppath);

    sheets_init(); sound_init(); tables_init(); world_init();
    if (!load_all(proj)) { seed(); snprintf(status, sizeof status, "New project. Save it when you like it."); }
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "0");
    if (SDL_Init(SDL_INIT_VIDEO) != 0) { printf("SKIP: no video (%s)\n", SDL_GetError()); return 0; }
    SDL_Window *win = SDL_CreateWindow("e2e", 0, 0, 1280, 800, SDL_WINDOW_HIDDEN);
    SDL_Renderer *r = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE);
    if (!r || !ui_init(r)) { puts("SKIP: no renderer"); return 0; }
    brand_init(r, win);
    theme_set(THEME_OWN, r);
    undo_init();
    brand_splash_skip();

    int sh = sheet_import(png, r);
    E2E(sh >= 0, "could not import the test art %s", png);
    if (sh >= 0) { spr_sheet_sel = sh; if (W.tileset < 0) W.tileset = sh; }
    world_load(pwpath);
    editor_frame(r, win, pwpath);

    int ww = 1280, wh = 800, lh = ui_line_h();
    int area_x = 10, area_y = 6 + 2 * 32 + 8, area_w = ww - 20, area_h = (wh - 30) - area_y;

    /* 1. RULES group -> GAME tab. */
    int gw = 0; int gx = e2e_group_x(1, &gw);
    e2e_click(r, win, pwpath, gx + gw / 2, 3 + 13);
    E2E(cur == 3, "clicking RULES did not open GAME (cur=%d)", cur);

    /* panel padding 6, scroll box padding 6, title row 22, label row 22: the form origin */
    int fx = area_x + 6 + 6;
    int fy = area_y + lh + 5 + 6 + 26 + 6;
    int fw = area_w - 32;
    gameplay_t *gp = tbl_sel(&GAME);
    E2E(gp != NULL, "no gameplay record");
    if (gp) {
        int x, w, y = e2e_form_row(&GAMEPLAY_S, gp, "genre", fx, fy, fw, &x, &w);
        E2E(y >= 0 && e2e_dropdown(r, win, pwpath, x, y, w, 26, 6, 1), "Genre dropdown did not take Platformer");
        E2E(gp->genre == 1, "Genre is %d, expected Platformer", gp->genre);
        y = e2e_form_row(&GAMEPLAY_S, gp, "view", fx, fy, fw, &x, &w);
        E2E(y >= 0 && e2e_dropdown(r, win, pwpath, x, y, w, 26, 2, 1), "Camera angle dropdown did not take Side-on");
        E2E(gp->view == 1, "Camera angle is %d, expected Side-on", gp->view);
        E2E(gp->gravity_on == 1 && gp->jump > 2.9f && gp->jump < 3.1f,
            "seeded side-on defaults wrong: gravity_on=%d jump=%.2f", gp->gravity_on, (double)gp->jump);
        E2E(gp->btn_action == 2 && gp->btn_jump == 4,
            "seeded buttons wrong: action=%d jump=%d", gp->btn_action, gp->btn_jump);

        /* Place the start through the GAME form: click the number box and type. */
        y = e2e_form_row(&GAMEPLAY_S, gp, "start_x", fx, fy, fw, &x, &w);
        if (y < 0) { puts("FAIL: no start_x row"); bad = 1; }
        else { e2e_click(r, win, pwpath, x + w / 2, y + 13); e2e_text(r, win, pwpath, "3"); }
        y = e2e_form_row(&GAMEPLAY_S, gp, "start_y", fx, fy, fw, &x, &w);
        if (y < 0) { puts("FAIL: no start_y row"); bad = 1; }
        else { e2e_click(r, win, pwpath, x + w / 2, y + 13); e2e_text(r, win, pwpath, "17"); }
        E2E(gp->start_x == 3 && gp->start_y == 17, "start is %d,%d, expected 3,17", gp->start_x, gp->start_y);
    }

    /* 2. WORLD group -> TILES tab: tile 0 = Solid, tile 1 = Ledge. */
    gx = e2e_group_x(0, &gw);
    e2e_click(r, win, pwpath, gx + gw / 2, 3 + 13);
    int tw = 0; int tx = e2e_tab_x(0, 1, &tw);
    e2e_click(r, win, pwpath, tx + tw / 2, 34 + 14);
    E2E(cur == 1, "TILES tab did not open (cur=%d)", cur);
    E2E(world_has_sheet() && world_ts() > 0, "no tileset after import");
    if (world_has_sheet() && world_ts() > 0) {
        int sidew = 330;
        int pin_x = area_x + 6, pin_y = area_y + lh + 5 + 6, pin_w = sidew - 12;
        int cy = pin_y;
        cy += 26;
        cy += 28 * NSHEET;
        cy += 26; cy += 30; cy += 24; cy += 30; cy += 4; cy += 88; cy += 9; cy += 28; cy += 56;
        int blw = pin_w * 46 / 100;
        if (blw > 300) blw = 300;
        if (blw < 54) blw = 54;
        if (blw > pin_w - 40) blw = pin_w - 40;
        int bcx = pin_x + blw, bcw = pin_w - blw;

        int sx = area_x + sidew + 8 + 6, sy = area_y + lh + 5 + 6;
        int z = (int)(world_ts() * 3.0f); if (z < 1) z = 1;
        E2E(world_tile_count() >= 2, "sheet has fewer than 2 tiles");

        e2e_click(r, win, pwpath, sx + z / 2, sy + z / 2);
        E2E(W.sel_tile == 0, "clicking sheet tile 0 selected %d", W.sel_tile);
        E2E(e2e_dropdown(r, win, pwpath, bcx, cy, bcw, 26, TT_COUNT, TT_SOLID),
            "tile 0 Behaviour dropdown did not take Solid");
        E2E(W.flag[0].type == TT_SOLID, "tile 0 is %d, expected Solid", W.flag[0].type);

        e2e_click(r, win, pwpath, sx + z + z / 2, sy + z / 2);
        E2E(W.sel_tile == 1, "clicking sheet tile 1 selected %d", W.sel_tile);
        E2E(e2e_dropdown(r, win, pwpath, bcx, cy, bcw, 26, TT_COUNT, TT_LEDGE),
            "tile 1 Behaviour dropdown did not take Ledge");
        E2E(W.flag[1].type == TT_LEDGE, "tile 1 is %d, expected Ledge", W.flag[1].type);
    }

    /* 3. MAP tab: paint the Ledge platform (tile 1), then floor (tile 0). */
    tx = e2e_tab_x(0, 2, &tw);
    e2e_click(r, win, pwpath, tx + tw / 2, 34 + 14);
    E2E(cur == 2, "MAP tab did not open (cur=%d)", cur);
    {
        int mid_x = area_x + 300 + 8;
        int in_x = mid_x + 6, in_y = area_y + lh + 5 + 6, in_h = area_h - (lh + 5) - 12;
        int cv_x = in_x, cv_y = in_y + 34;
        int z = (int)(world_ts() * 2.0f); if (z < 1) z = 1;
        E2E(cv_y + 18 * z + z <= in_y + in_h, "floor row is off the visible map");
        for (int x = 8; x <= 11; x++)
            e2e_click(r, win, pwpath, cv_x + x * z + z / 2, cv_y + 14 * z + z / 2);
        E2E(W.sel_tile == 1, "ledge painting tile is %d, expected 1", W.sel_tile);

        tx = e2e_tab_x(0, 1, &tw);
        e2e_click(r, win, pwpath, tx + tw / 2, 34 + 14);
        int sidew = 330;
        int sx = area_x + sidew + 8 + 6, sy = area_y + lh + 5 + 6;
        int sz = (int)(world_ts() * 3.0f); if (sz < 1) sz = 1;
        e2e_click(r, win, pwpath, sx + sz / 2, sy + sz / 2);
        E2E(W.sel_tile == 0, "reselecting tile 0 selected %d", W.sel_tile);
        tx = e2e_tab_x(0, 2, &tw);
        e2e_click(r, win, pwpath, tx + tw / 2, 34 + 14);
        for (int x = 0; x <= 19; x++)
            e2e_click(r, win, pwpath, cv_x + x * z + z / 2, cv_y + 18 * z + z / 2);
        E2E(W.sel_tile == 0, "floor painting tile is %d, expected 0", W.sel_tile);
        map_t *m = world_map();
        E2E(m && *world_cell(m, 0, 0, 18) == 1 && *world_cell(m, 0, 19, 18) == 1,
            "solid floor was not painted across row 18");
        E2E(m && *world_cell(m, 0, 8, 14) == 2 && *world_cell(m, 0, 11, 14) == 2,
            "ledge platform was not painted on row 14");
    }

    /* 4. Export from the top bar, then save the project. */
    e2e_click(r, win, pwpath, ww - 492 + 74 / 2, 4 + 13);
    E2E(!strncmp(status, "Built ", 6), "export button did not build the cart: %s", status);
    char datapath[760], mb[760];
    snprintf(datapath, sizeof datapath, "%s-cart/data.lua", ppath);
    snprintf(mb, sizeof mb, "%s", ppath);
    { size_t l = strlen(mb); if (l > 5 && !strcmp(mb + l - 5, ".moon")) mb[l - 5] = 0; strcat(mb, ".mbc"); }
    char *data = e2e_read(datapath);
    E2E(data != NULL, "export wrote no %s", datapath);
    if (data) {
        E2E(strstr(data, "view=1,") != NULL, "data.lua does not show view=1");
        E2E(strstr(data, "gravity_on=1,") != NULL, "data.lua does not show gravity_on=1");
        E2E(strstr(data, "jump=3") != NULL, "data.lua does not show jump=3");
        E2E(strstr(data, "btn_action=2,") != NULL, "data.lua does not show btn_action=2");
        E2E(strstr(data, "btn_jump=4,") != NULL, "data.lua does not show btn_jump=4");
        E2E(strstr(data, "start_x=6,") != NULL && strstr(data, "start_y=34,") != NULL,
            "data.lua does not show the placed start");
        free(data);
    }
    {
        char mappath[760];
        snprintf(mappath, sizeof mappath, "%s-cart/map0.lua", ppath);
        char *mp = e2e_read(mappath);
        E2E(mp && strstr(mp, "kf=") != NULL, "map0.lua does not carry map kinds");
        free(mp);
    }
    { char *mbytes = e2e_read(mb); E2E(mbytes != NULL, "export button wrote no %s", mb); free(mbytes); }

    e2e_click(r, win, pwpath, ww - 196 + 68 / 2, 4 + 13);
    E2E(!strncmp(status, "Saved ", 6), "save button failed: %s", status);

    /* 4b. Reload reads the map file too, not only the project file. Change a cell on disk, press
       reload, and the map in memory must match what is on disk - it used to keep the old map and
       still say "Reloaded". */
    {
        char wfile[760];
        snprintf(wfile, sizeof wfile, "%s.world", ppath);
        char *wt = e2e_read(wfile);
        E2E(wt != NULL, "the saved world file is missing");
        if (wt) {
            char *p = strstr(wt, "layer 0\n");
            E2E(p != NULL, "the saved world has no ground layer");
            char *comma = p ? strchr(p + 8, ',') : NULL;
            E2E(comma != NULL, "the saved ground layer is malformed");
            if (comma) {
                FILE *of = fopen(wfile, "wb");
                E2E(of != NULL, "cannot rewrite the world file");
                if (of) {
                    fwrite(wt, 1, (size_t)(p + 8 - wt), of);
                    fputs("8:0", of);                       /* tile 7, palette 0: not what the map held */
                    fwrite(comma, 1, strlen(comma), of);
                    fclose(of);
                }
            }
            free(wt);
        }
        e2e_click(r, win, pwpath, ww - 122 + 68 / 2, 4 + 13);
        E2E(!strncmp(status, "Reloaded ", 9), "reload button failed: %s", status);
        map_t *m0 = world_map();
        E2E(m0 && *world_cell(m0, 0, 0, 0) == 8, "reload kept the old map cell (%d, expected 8)",
            m0 ? (int)*world_cell(m0, 0, 0, 0) : -1);
    }

    /* 5. An old project with no gravity_on line must preview as it exports: falling. */
    char *ptext = e2e_read(ppath);
    E2E(ptext != NULL, "saved project missing");
    if (ptext) {
        FILE *of = fopen(opath, "wb");
        E2E(of != NULL, "cannot write old project");
        if (of) {
            int removed = 0;
            for (const char *line = ptext; *line; ) {
                const char *nl = strchr(line, '\n');
                size_t n = nl ? (size_t)(nl - line + 1) : strlen(line);
                if (!strncmp(line, "gravity_on", 10)) removed++;
                else fwrite(line, 1, n, of);
                if (!nl) break;
                line = nl + 1;
            }
            fclose(of);
            E2E(removed >= 1, "project had no gravity_on line to remove");
        }
        free(ptext);
    }
    char world_src[760], world_dst[760];
    snprintf(world_src, sizeof world_src, "%s.world", ppath);
    snprintf(world_dst, sizeof world_dst, "%s.world", opath);
    E2E(e2e_copy(world_src, world_dst), "could not copy the world beside the old project");
    if (!load_all(opath)) { puts("FAIL: could not reopen the old project"); bad = 1; }
    world_load(world_dst);
    gp = tbl_sel(&GAME);
    E2E(gp && gp->gravity_on == 1, "old project without gravity_on previews gravity_on=%d, expected 1", gp ? gp->gravity_on : -1);
    E2E(gp && gp->view == 1 && gp->jump > 2.9f && gp->btn_action == 2,
        "old project preview lost its side-on defaults");
    snprintf(proj, sizeof proj, "%.*s", (int)(sizeof proj - 1), opath);
    e2e_click(r, win, owpath, ww - 492 + 74 / 2, 4 + 13);
    E2E(!strncmp(status, "Built ", 6), "exporting the old project failed: %s", status);
    char olddata[760];
    snprintf(olddata, sizeof olddata, "%s-cart/data.lua", opath);
    char *od = e2e_read(olddata);
    E2E(od != NULL, "old project export wrote no data.lua");
    if (od) {
        E2E(strstr(od, "gravity_on=1,") != NULL, "old project export did not carry the falling default");
        E2E(strstr(od, "view=1,") != NULL, "old project export did not carry view=1");
        free(od);
    }
    char oldmb[760];
    snprintf(oldmb, sizeof oldmb, "%s", opath);
    { size_t l = strlen(oldmb); if (l > 5 && !strcmp(oldmb + l - 5, ".moon")) oldmb[l - 5] = 0; strcat(oldmb, ".mbc"); }
    { char *obytes = e2e_read(oldmb); E2E(obytes != NULL, "old project export wrote no cart %s", oldmb); free(obytes); }

    brand_shutdown();
    ui_shutdown();
    SDL_DestroyRenderer(r); SDL_DestroyWindow(win); SDL_Quit();
    if (!bad) {
        printf("ok   synthetic clicks authored a side-on platformer; export cart %s\n", mb);
        printf("     old project without gravity_on previewed gravity_on=1 and exported %s\n", oldmb);
    }
    #undef E2E
    return bad ? 1 : 0;
}

/* ------------------------------------------------------------------ main */

/* One frame of the editor shell, shared by the real window loop and the synthetic-click
 * acceptance test so the test drives exactly the widgets a creator uses. */
static int show_roll = 1;         /* the roll is what most people came to the SOUNDS tab for */
static void editor_frame(SDL_Renderer *r, SDL_Window *win, const char *wpath)
{
        int ww, wh; SDL_GetWindowSize(win, &ww, &wh);
        if (cur < 0 || cur >= NTAB) cur = 0;
        ui_begin(ww, wh);

        if (!ui_want_text()) {
            if (ui_ctrl() && ui_key(SDL_SCANCODE_Z)) {
                if (ui_shift()) { if (redo_can()) { snprintf(status, sizeof status, "Redid %s", redo_label()); undo_redo(); } else snprintf(status, sizeof status, "Nothing to redo"); }
                else            { if (undo_can()) { snprintf(status, sizeof status, "Undid %s", undo_label()); undo_do();  } else snprintf(status, sizeof status, "Nothing to undo"); }
            }
            if (ui_ctrl() && ui_key(SDL_SCANCODE_Y)) {
                if (redo_can()) { snprintf(status, sizeof status, "Redid %s", redo_label()); undo_redo(); }
                else snprintf(status, sizeof status, "Nothing to redo");
            }
            if (ui_ctrl() && ui_key(SDL_SCANCODE_S)) {
                { int okw = world_save(wpath); snprintf(status, sizeof status, save_all(proj) && okw ? "Saved %s" : "COULD NOT SAVE %s", proj); }
            }
            /* 1-9 pick a tab inside the group you are in; ctrl+tab steps between groups */
            for (int i = 0; i < 9; i++)
                if (ui_key((SDL_Scancode)(SDL_SCANCODE_1 + i))) {
                    int c = 0;
                    while (GROUPTABS[group][c] >= 0) c++;
                    if (i < c) cur = GROUPTABS[group][i];
                }
            if (ui_key(SDL_SCANCODE_TAB)) {
                group = (group + (ui_shift() ? NGROUP - 1 : 1)) % NGROUP;
                cur = GROUPTABS[group][0];
            }
        }

        /* ---- top bar: a group row, then that group's tabs ---- */
        int bar = 6 + 2 * 32;
        ui_fill(ui_r(0, 0, ww, bar), UI_PANEL);
        ui_hline(0, bar, ww, UI_MINT_DIM);
        brand_corner(r, ww);

        /* keep the group in step with the tab, however the tab was chosen */
        for (int g = 0; g < NGROUP; g++)
            for (int k = 0; GROUPTABS[g][k] >= 0; k++)
                if (GROUPTABS[g][k] == cur) group = g;

        int left = brand_corner_w() + 6;
        int gx = left, icon = theme_icons_ready() ? 22 : 0;
        for (int g = 0; g < NGROUP; g++) {
            int w = ui_text_w(GROUPNAME[g]) + 20 + icon;
            ui_rect t = ui_r(gx, 3, w, 27);
            int hov = ui_hover(t), on = (g == group);
            if (on) ui_fill(t, UI_MINT_DIM);
            else if (hov) ui_fill(t, UI_EDGE);
            if (icon) theme_icon(GROUPICON[g], ui_r(t.x + 5, t.y + 5, 18, 18), on || hov ? 255 : 170);
            ui_draw_text(t.x + 6 + icon, t.y + 5, GROUPNAME[g], on || hov ? UI_PALE : UI_MINT_DIM);
            if (ui_click(t) && !on) { group = g; cur = GROUPTABS[g][0]; }
            gx += w + 4;
        }
        {
            /* the editor's own skin, chosen from the console's 50 */
            {
                ui_rect th = ui_r(left, 34 + 0, 0, 0);
                (void)th;
            }
            ui_rect un = ui_r(ww - 338, 4, 64, 26), rd = ui_r(ww - 270, 4, 64, 26);
            int uc = undo_can(), rc = redo_can();
            ui_line_rect(un, uc ? UI_MINT : UI_EDGE);
            ui_draw_text_c(un, "undo", uc ? (ui_hover(un) ? UI_PALE : UI_MINT) : UI_EDGE);
            ui_line_rect(rd, rc ? UI_MINT : UI_EDGE);
            ui_draw_text_c(rd, "redo", rc ? (ui_hover(rd) ? UI_PALE : UI_MINT) : UI_EDGE);
            if (uc && ui_hover(un)) ui_tip_at(un.x, un.y + 30, undo_label());
            if (rc && ui_hover(rd)) ui_tip_at(rd.x, rd.y + 30, redo_label());
            if (uc && ui_click(un)) { snprintf(status, sizeof status, "Undid %s", undo_label()); undo_do(); }
            if (rc && ui_click(rd)) { snprintf(status, sizeof status, "Redid %s", redo_label()); undo_redo(); }
            ui_rect ex = ui_r(ww - 492, 4, 74, 26), pl = ui_r(ww - 412, 4, 68, 26);
            ui_line_rect(ex, UI_GOLD);
            ui_draw_text_c(ex, "export", ui_hover(ex) ? UI_PALE : UI_GOLD);
            if (ui_hover(ex)) ui_tip_at(ex.x, ex.y + 30, "Build a cart: a .mbc beside your project, ready for the emulator");
            ui_line_rect(pl, UI_GOLD);
            ui_draw_text_c(pl, "> play", ui_hover(pl) ? UI_PALE : UI_GOLD);
            if (ui_hover(pl)) ui_tip_at(pl.x, pl.y + 30, "Build it and open it in the emulator next door");
            if (ui_click(ex) || ui_click(pl)) {
                int want_play = ui_click(pl);
                ui_table *tabs[NDATA];
                for (int i = 0; i < NDATA; i++) tabs[i] = &T[i].t;
                char where[600] = "", why[800] = "";
                if (!export_and_pack(proj, tabs, tbl_sel(&GAME), where, sizeof where, why, sizeof why))
                    snprintf(status, sizeof status, "CANNOT EXPORT: %.700s", why);
                else if (!want_play)
                    snprintf(status, sizeof status, "Built %s - open it with the emulator, or press play", where);
                else if (!launch_emulator(where, why, sizeof why))
                    snprintf(status, sizeof status, "Built %s, but %.400s", where, why);
                else
                    snprintf(status, sizeof status, "Playing %s", where);
            }

            ui_rect sv = ui_r(ww - 196, 4, 68, 26), ld = ui_r(ww - 122, 4, 68, 26);
            ui_line_rect(sv, UI_MINT); ui_draw_text_c(sv, "save", ui_hover(sv) ? UI_PALE : UI_MINT);
            ui_line_rect(ld, UI_MINT); ui_draw_text_c(ld, "reload", ui_hover(ld) ? UI_PALE : UI_MINT);
            if (ui_click(sv)) { int okw = world_save(wpath); snprintf(status, sizeof status, save_all(proj) && okw ? "Saved %s" : "COULD NOT SAVE %s", proj); }
            if (ui_click(ld)) {
                /* Reload means every file the project is made of, not only the project file. It used
                   to leave the old map, its actors and the old cover on screen while saying
                   "Reloaded", so the map you saw was not the map on disk. */
                int okp = load_all(proj);
                if (okp) {
                    world_load(wpath);
                    cover_free(&COVER); cover_init(&COVER);
                    cover_load_project(&COVER, proj, r);
                    if (spr_sheet_sel >= NSHEET) spr_sheet_sel = NSHEET ? NSHEET - 1 : 0;
                }
                snprintf(status, sizeof status, okp ? "Reloaded %s" : "No file %s", proj);
            }
        }

        /* the skin picker sits at the right of the tab row */
        {
            char lbl[96];
            snprintf(lbl, sizeof lbl, "skin:  %s", theme_label());
            int w = ui_text_w(lbl) + 18;
            ui_rect t = ui_r(ww - w - 10, 34, w, 29);
            int hov = ui_hover(t);
            ui_line_rect(t, hov ? UI_MINT : UI_EDGE);
            ui_draw_text_c(t, lbl, hov ? UI_PALE : UI_MINT_DIM);
            if (ui_hover(t)) ui_tip_at(t.x, t.y + 42, "Wear one of the console's 50 palettes. Right-click for Moon Studio's own.");
            if (ui_click(t)) pal_pick_open(&theme_sel);
            if (ui_rclick(t)) theme_set(theme_get() == THEME_OWN ? theme_sel : THEME_OWN, NULL);
        }
        if (theme_get() != THEME_OWN && theme_get() != theme_sel) theme_set(theme_sel, NULL);
        if (theme_get() == THEME_OWN && pal_pick_active()) theme_set(theme_sel, NULL);

        int tx = left;
        for (int k = 0; GROUPTABS[group][k] >= 0; k++) {
            int i = GROUPTABS[group][k];
            int ic = (i == 16) ? IC_TRIGGERS : (i == 17) ? IC_ACTIONS : -1;
            int iw = (ic >= 0 && theme_icons_ready()) ? 22 : 0;
            int w = ui_text_w(TABNAME[i]) + 18 + iw;
            ui_rect t = ui_r(tx, 34, w, 29);
            int hov = ui_hover(t), on = (i == cur);
            if (on) { ui_fill(t, UI_MINT_DIM); ui_fill(ui_r(t.x, t.y + t.h - 3, t.w, 3), UI_MINT); }
            else if (hov) ui_fill(t, UI_EDGE);
            if (iw) theme_icon(ic, ui_r(t.x + 5, t.y + 6, 18, 18), on || hov ? 255 : 170);
            ui_draw_text(t.x + 9 + iw, t.y + 6, TABNAME[i], on || hov ? UI_PALE : UI_MINT);
            if (ui_click(t)) cur = i;
            tx += w + 3;
        }

        /* ---- the tab itself ---- */
        int top = bar + 8, bot = wh - 30;
        ui_rect area = ui_r(10, top, ww - 20, bot - top);
        if (cur == 0) tab_art(area, r);
        else if (cur == 1) tab_tileset(area, r);
        else if (cur == 2) {
            undo_watch_actors();              /* placing and dragging actors is undoable like anything else */
            tab_map(area, r);
            if (mapedit_take_play()) {
                /* A test run starts where the marker is. The project is not touched: the start
                   is overridden on a copy, so the game still begins where the author put it. */
                ui_table *tabs[NDATA];
                for (int i = 0; i < NDATA; i++) tabs[i] = &T[i].t;
                gameplay_t g = *(gameplay_t *)tbl_sel(&GAME);
                g.start_map = W.test_map;
                g.start_x   = W.test_x;
                g.start_y   = W.test_y;
                char where[600] = "", why[800] = "";
                if (!export_and_pack(proj, tabs, &g, where, sizeof where, why, sizeof why))
                    snprintf(status, sizeof status, "CANNOT PLAY: %.700s", why);
                else if (!launch_emulator(where, why, sizeof why))
                    snprintf(status, sizeof status, "Built it, but %.400s", why);
                else
                    snprintf(status, sizeof status, "Testing from %d,%d on map %d",
                             W.test_x, W.test_y, W.test_map + 1);
            }
            {   /* the map panel can ask to be taken to the tab that fixes what it is missing */
                int want = mapedit_take_goto();
                if (want >= 0) {
                    cur = want;
                    for (int g = 0; g < NGROUP; g++)
                        for (int i = 0; GROUPTABS[g][i] >= 0; i++)
                            if (GROUPTABS[g][i] == want) group = g;
                }
            }
            undo_actors_changed();
        }
        else if (cur == 3) {
            undo_watch(&GAME, "a game rule");
            ui_panel(ui_r(area.x, area.y, area.w, area.h), "THE RULES OF YOUR GAME");
            {
                ui_rect in = ui_panel_rect();
                ui_row1(22);
                ui_label_dim("These apply to the whole game. Fields that do not apply stay hidden.");
                ui_scroll_begin("gameform", in.h - 30);
                {
                    gameplay_t *gp = tbl_sel(&GAME);
                    ui_form(&GAMEPLAY_S, gp);
                    if (gp) {
                        /* Dropdown choices land in the record at ui_end, after the widget returns,
                           so watch values across frames instead of one frame's return flag. */
                        static int primed, prev_view, prev_action;
                        if (!primed) { prev_view = gp->view; prev_action = gp->btn_action; primed = 1; }
                        if (gp->btn_action != prev_action) {
                            gp->seen |= GP_SEEN_BTN_ACTION;
                            prev_action = gp->btn_action;
                        }
                        if (gp->view != prev_view) {
                            /* A game's action button is chosen by its author. Switching to side-on
                               must not leave talk/attack on the jump button: move the seeded action
                               to Up unless the author has picked one. */
                            if (!(gp->seen & GP_SEEN_BTN_ACTION)) {
                                if (gp->view == 1 && gp->btn_action == gp->btn_jump) gp->btn_action = 2;
                                else if (gp->view == 0 && gp->btn_action == 2) gp->btn_action = 4;
                                prev_action = gp->btn_action;
                            }
                            prev_view = gp->view;
                        }
                        /* After loading, an absent keep-zero key has been filled with its non-zero
                           default, so a zero here can only be an author's explicit choice. */
                        if (gp->fps == 0) gp->seen |= GP_SEEN_FPS;
                        if (gp->gravity_on == 0) gp->seen |= GP_SEEN_GRAVITY_ON;
                        if (gp->coyote == 0) gp->seen |= GP_SEEN_COYOTE;
                        if (gp->var_jump == 0) gp->seen |= GP_SEEN_VAR_JUMP;
                        if (gp->jump <= 0.0f) gp->seen |= GP_SEEN_JUMP;
                        if (gp->btn_jump == 0) gp->seen |= GP_SEEN_BTN_JUMP;
                        if (gp->btn_run == 0) gp->seen |= GP_SEEN_BTN_RUN;
                        if (gp->btn_action == 0) gp->seen |= GP_SEEN_BTN_ACTION;
                        if (gp->btn_use == 0) gp->seen |= GP_SEEN_BTN_USE;
                        if (gp->btn_slots == 0) gp->seen |= GP_SEEN_BTN_SLOTS;
                    }
                }
                ui_scroll_end();
            }
            ui_panel_end();
        }
        else {
            int d = cur - FIRST_DATA;
            undo_watch(&T[d].t, T[d].s->one);
            if (tbl_list_panel(&T[d].t, ui_r(10, top, 300, bot - top))) { }
            char title[96];
            snprintf(title, sizeof title, "%s  -  %s", T[d].s->title,
                     T[d].t.n ? tbl_name(&T[d].t, T[d].t.sel) : "nothing yet");
            ui_panel(ui_r(320, top, ww - 330, bot - top), title);
            {
                ui_rect in = ui_panel_rect();
                if (cur == 14 || cur == 15) {
                    ui_row1(26);
                    transport_bar(ui_next(), cur == 15);
                    int eat = 56;
                    if (cur == 14) {
                        ui_row1(84);
                        shape_bar(ui_next(), (sound_t *)tbl_sel(&T[d].t));
                        eat += 88;
                    }
                    if (cur == 14) {
                        ui_row1(22); ui_checkbox("Show the piano roll", &show_roll);
                        if (show_roll) {
                            /* The roll draws its own help underneath itself, so the space booked
                               here has to cover both. It covered one line of help; the help needs
                               two when the panel is narrow, and the second landed on top of the
                               line below. Book the roll plus two lines and let it breathe. */
                            int help_h = 2 * ui_line_h() + 6;
                            ui_row1(268);
                            piano_roll(ui_next(), (sound_t *)tbl_sel(&T[d].t));
                            ui_space(help_h);
                            eat += 268 + help_h + 8;
                        }
                        eat += 26;
                    }
                    ui_label_wrap("%s", cur == 15
                        ? "Four sounds play at once, one per lane. The song is the patterns in order."
                        : "One instrument of the console's bank, playing notes. Move a slider and the "
                          "notes rewrite themselves; draw one in and they are yours.");
                    in = ui_panel_rect();
                    in.h -= eat; in.y += eat;
                }
                if (!T[d].t.n) {
                    const empty_t *e = &EMPTY[cur];
                    ui_space(8);
                    if (e->what) {
                        ui_row1(26); ui_label(e->what);
                        ui_label_wrap("%s", e->why);
                        ui_space(10);
                        ui_row(3, (const int[]){ 200, -1, 1 }, 30);
                        if (ui_button(e->make)) tbl_add(&T[d].t);
                        ui_next(); ui_next();
                        ui_space(6);
                        ui_row1(22);
                        ui_label_dim("You can also press \"+ new\" on the left, or copy one you already have.");
                    } else {
                        ui_row1(26);
                        ui_label("This tab is empty. Press \"+ new\" on the left to make one.");
                    }
                } else {
                    ui_scroll_begin("form", in.h);
                    ui_form(T[d].s, tbl_sel(&T[d].t));
                    ui_scroll_end();
                    if (cur == 14) {
                        /* a slider moved, so the steps are stale: rewrite them before anything reads them */
                        sound_t *sd = (sound_t *)tbl_sel(&T[d].t);
                        static unsigned was; static const void *who;
                        if (sd) {
                            unsigned sig = shape_sig(sd);
                            if (sd->shape && (sig != was || who != sd)) sfx_shape_write(sd);
                            was = sig; who = sd;
                        }
                    }
                }
            }
            ui_panel_end();
        }

        {
            const char *note = ui_notice_take();
            if (note) snprintf(status, sizeof status, "%s", note);
        }

        /* ---- status line ---- */
        ui_fill(ui_r(0, wh - 26, ww, 26), UI_PANEL);
        ui_hline(0, wh - 26, ww, UI_EDGE);
        /* Three things share this line and they used to fight over it: the build string and the key
           hints were both drawn right-aligned at the same spot, one printed over the other, which
           is why the bottom right corner read like a ransom note. Lay them out instead, and drop
           the hints when the window is too narrow to hold everything. */
        ui_draw_text(12, wh - 20, status, UI_MINT_DIM);
        {
            char v[64];
            /* which build this is, bottom right, always - so a zip on the desktop is never a mystery */
            snprintf(v, sizeof v, "Moon Studio %s  -  %s", MB_VERSION, MB_BUILD_DATE);
            int vw = ui_text_w(v);
            ui_draw_text(ww - vw - 12, wh - 20, v, UI_MINT_DIM);

            const char *hint = "tab switches group   1-9 pick a tab   ctrl+Z undo   ctrl+S save";
            int hx = ww - vw - 24 - ui_text_w(hint);
            if (hx > 12 + ui_text_w(status) + 24) ui_draw_text(hx, wh - 20, hint, UI_MINT_DIM);
        }

        spr_pick_draw(r, ww, wh);
        pal_pick_draw(r, ww, wh);
        brand_splash(r, ww, wh);

        sound_tick();
        undo_changed();

        ui_end();
        SDL_RenderPresent(r);
}

int main(int argc, char **argv)
{
    const char *shot = NULL; int frames = 0;
    static char import_me[8][512]; int nimport = 0; int want_skin = 0;
    static char export_to[512] = "";
    int paint_demo = 0;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--selftest")) return selftest();
        if (!strcmp(argv[i], "--check-shapes")) return check_shapes();
        if (!strcmp(argv[i], "--write-demo") && i + 1 < argc) return write_demo_project(argv[i + 1]);
        if (!strcmp(argv[i], "--check-compat") && i + 1 < argc) return check_compat(argv[i + 1]);
        if (!strcmp(argv[i], "--shape-sfx") && i + 1 < argc) {
            /* every starting point as the console's own sfx.txt, so they can be packed and heard */
            FILE *f = fopen(argv[i + 1], "wb");
            if (!f) { fprintf(stderr, "cannot write %s\n", argv[i + 1]); return 1; }
            fprintf(f, "; Moon Studio's starting points, written by the shape sliders\n");
            for (int k = SFAM_BLIP; k < SFAM_N; k++) {
                sound_t sd; memset(&sd, 0, sizeof sd); sd.seed = 1;
                sfx_shape_preset(&sd, k);
                fprintf(f, "\nsfx %d inst=%d speed=%d", k - 1, sd.inst, sd.speed);
                if (sd.loop_b > sd.loop_a) fprintf(f, " loop=%d-%d", sd.loop_a, sd.loop_b);
                fprintf(f, "\n; %s\n%s\n", SFX_FAMILY[k], sd.steps);
            }
            fclose(f);
            printf("wrote %s with %d sounds\n", argv[i + 1], SFAM_N - 1);
            return 0;
        }
        else if (!strcmp(argv[i], "--check-art")) return check_art(argc - i - 1, argv + i + 1);
        else if (!strcmp(argv[i], "--check-undo")) return check_undo();
        else if (!strcmp(argv[i], "--check-palettes")) return check_palettes();
        else if (!strcmp(argv[i], "--check-sound")) return check_sound();
        else if (!strcmp(argv[i], "--check-export-covers")) return check_export_covers();
        else if (!strcmp(argv[i], "--check-art-saved") && i + 1 < argc) return check_art_saved(argv[i + 1]);
        else if (!strcmp(argv[i], "--export") && i + 1 < argc) { snprintf(export_to, sizeof export_to, "%s", argv[++i]); }
        else if (!strcmp(argv[i], "--paint")) paint_demo = 1;
        else if (!strcmp(argv[i], "--check-play")) return check_play();
        else if (!strcmp(argv[i], "--check-platformer-e2e") && i + 2 < argc) {
            const char *png = argv[++i];
            const char *work = argv[++i];
            return check_platformer_e2e(png, work);
        }
        else if (!strcmp(argv[i], "--check-import"))
            return check_import(i + 1 < argc ? argv[i + 1] : NULL);
        else if (!strcmp(argv[i], "--shot") && i + 1 < argc) shot = argv[++i];
        else if (!strcmp(argv[i], "--frames") && i + 1 < argc) frames = atoi(argv[++i]);
        /* clamped, because a tab or skin number outside the real range indexed past the arrays
           behind them and took the editor down before its first frame (--tab 999 / --tab -3) */
        else if (!strcmp(argv[i], "--tab") && i + 1 < argc) {
            cur = atoi(argv[++i]);
            if (cur < 0 || cur >= NTAB) cur = 0;
        }
        else if (!strcmp(argv[i], "--skin") && i + 1 < argc) {
            theme_sel = atoi(argv[++i]);
            if (theme_sel < THEME_OWN || theme_sel >= NPAL) theme_sel = THEME_OWN;
            want_skin = 1;
        }
        else if (!strcmp(argv[i], "--import") && i + 1 < argc) {
            if (nimport < 8) snprintf(import_me[nimport++], 512, "%s", argv[++i]); else i++;
        }
        else if (argv[i][0] == '-') {
            fprintf(stderr, "unknown or incomplete option: %s\n", argv[i]);
            return 2;
        }
        else snprintf(proj, sizeof proj, "%s", argv[i]);
    }
    if (frames < 0) frames = 0;          /* a negative frame count never reached the quit test */
    if (shot && !frames) frames = 3;

    sheets_init();
    sound_init();
    tables_init();
    world_init();
    if (!load_all(proj)) { seed(); snprintf(status, sizeof status, "New project. Save it when you like it."); }
    else snprintf(status, sizeof status, "Opened %s", proj);
    printf("Moon Studio %s  (%s)\n", MB_VERSION, MB_BUILD_DATE);

    if (paint_demo && !export_to[0]) paint_demo_room();   /* so --shot can show a map with things in it */

    if (export_to[0]) {
        sheets_init(); sound_init(); tables_init(); world_init();
        if (!load_all(proj)) seed();
        for (int i = 0; i < nimport; i++) {
            int sh = sheet_import(import_me[i], NULL);
            if (sh >= 0 && W.tileset < 0) W.tileset = sh;
        }
        if (paint_demo) paint_demo_room();
        char wpath0[600];
        world_path_for(wpath0, sizeof wpath0, proj);
        world_load(wpath0);
        ui_table *tabs[NDATA];
        for (int i = 0; i < NDATA; i++) tabs[i] = &T[i].t;
        char rep[2048];
        int ok = moonstudio_export(export_to, tabs, tbl_sel(&GAME), rep, sizeof rep);
        if (ok && !moonstudio_export_cover(export_to, proj)) { ok = 0; snprintf(rep, sizeof rep, "Could not copy cover.png into the cart folder"); }
        fputs(rep, ok ? stdout : stderr);
        fputc('\n', ok ? stdout : stderr);
        if (ok) {
            /* and the cart itself, the same as the export button makes, so the command line and the
               button cannot come to mean different things */
            uint8_t *blob = NULL; size_t blen = 0; char msg[256] = "";
            char mbc[700];
            snprintf(mbc, sizeof mbc, "%.*s.mbc", (int)(strlen(export_to) > 600 ? 600 : strlen(export_to)), export_to);
            if (mb_pack_dir(export_to, &blob, &blen, msg, sizeof msg) != 0) {
                fprintf(stderr, "built the files but could not pack them: %s\n", msg);
                return 1;
            }
            FILE *cf = fopen(mbc, "wb");
            if (!cf) { fprintf(stderr, "cannot write %s\n", mbc); free(blob); return 1; }
            fwrite(blob, 1, blen, cf); fclose(cf); free(blob);
            printf("packed %s (%zu bytes)\n", mbc, blen);
        }
        /* Everything is written. Leave without running the C runtime's teardown.
         *
         * The Windows build segfaults on the way out of this function - after the cart is written,
         * packed and reported, with nothing left to do. What is known:
         *
         *   - The export itself is sound. The files are correct, the cart plays, and the same code
         *     on Linux is clean under both the address and undefined-behaviour sanitizers.
         *   - The output is complete. Flushing and printing a marker on stderr before returning
         *     showed the whole report and the marker, then the fault.
         *   - It is not the inputs. Four runs differing only in what was imported and whether the
         *     demo room was painted crashed in an alternating pattern, which no input explains.
         *   - It is not the old msvcrt: moving the build from MINGW64 to UCRT64 did not stop it.
         *
         * What is left is the runtime's own shutdown, and the honest position is that the cause is
         * not known. For a batch command that has flushed everything it wrote, _Exit is the right
         * way to leave anyway: nothing after this point has work to do. This does not apply to the
         * editor's own exit path below, which still returns normally.
         *
         * If this ever matters again, the next thing to try is writing sheet.png without stb's PNG
         * encoder, which is already known to be unsafe on Windows in this project - art_write_copy
         * stopped using it for exactly that reason. */
        fflush(NULL);
        _Exit(ok ? 0 : 1);
    }

    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "0");
    /* Audio was never started. Every sound the editor made went to a device that had been refused
       at birth, and because nobody read the result of opening it, the editor said nothing: the
       play buttons worked, the meters moved, and the room stayed quiet. */
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO) != 0) {
        /* Sound is not worth refusing to start over - a machine with no sound card can still be
           used to make a game - so fall back to video alone and say so, loudly, later. */
        if (SDL_Init(SDL_INIT_VIDEO) != 0) { fprintf(stderr, "SDL: %s\n", SDL_GetError()); return 1; }
    }
    char wtitle[96];
    snprintf(wtitle, sizeof wtitle, "Moon Studio  %s   (%s)", MB_VERSION, MB_BUILD_DATE);
    SDL_Window *win = SDL_CreateWindow(wtitle, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                                       1280, 800, SDL_WINDOW_SHOWN | SDL_WINDOW_RESIZABLE);
    SDL_Renderer *r = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (!r) r = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE);
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    if (!ui_init(r)) { fprintf(stderr, "ui_init failed\n"); return 1; }
    brand_init(r, win);
    theme_set(want_skin ? theme_sel : THEME_OWN, r);
    undo_init();
    sound_audio_init();
    SDL_EventState(SDL_DROPFILE, SDL_ENABLE);
    for (int i = 0; i < nimport; i++) {
        int sh = sheet_import(import_me[i], r);
        if (sh >= 0 && W.tileset < 0) W.tileset = sh;
        if (sh >= 0) spr_sheet_sel = sh;
        /* --import is the testing path, so point the first actor at it to exercise the previews */
        if (sh > 0 && T[2].t.n) {
            enemy_t *z = tbl_at(&T[2].t, 0);
            z->sprite = z->spr_move = spr_encode(sh, 0);
            z->spr_attack = spr_encode(sh, 4);
            z->spr_death  = spr_encode(sh, 8);
            z->spr_hurt   = spr_encode(sh, 6);
            z->n_move = 4; z->n_attack = 3; z->n_death = 5;
        }
    }

    /* a .moon world beside the project */
    char wpath[600];
    world_path_for(wpath, sizeof wpath, proj);
    world_load(wpath);
    cover_init(&COVER);
    cover_load_project(&COVER, proj, r);

    int quit = 0, n = 0;
    while (!quit) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_QUIT) quit = 1;
            if (e.type == SDL_MOUSEBUTTONDOWN || e.type == SDL_KEYDOWN) brand_splash_skip();
            if (e.type == SDL_DROPFILE && e.drop.file) {
                int mx = 0, my = 0; SDL_GetMouseState(&mx, &my);
                int on_cover = cur == 0 && cover_drop_rect.w > 0 &&
                    mx >= cover_drop_rect.x && mx < cover_drop_rect.x + cover_drop_rect.w &&
                    my >= cover_drop_rect.y && my < cover_drop_rect.y + cover_drop_rect.h;
                if (on_cover) {
                    int okc = cover_import(&COVER, e.drop.file, proj, r);
                    snprintf(status, sizeof status, "%s %.200s",
                             okc ? (COVER.warn ? "Cover set with warning:" : "Cover set:") :
                                   "Cover not changed:", COVER.msg);
                } else {
                    int sh = sheet_import(e.drop.file, r);
                    if (sh >= 0) {
                        spr_sheet_sel = sh;
                        if (W.tileset < 0) W.tileset = sh;
                        char rep[256];
                        sheet_report(sh, rep, sizeof rep);
                        snprintf(status, sizeof status, "Imported %s (%d pictures of %dx%d).  %s",
                                 SHEET[sh].name, sheet_cells(sh), SHEET[sh].cell, SHEET[sh].cell, rep);
                        if (SHEET[sh].verdict == IMP_DIRTY) cur = 0;   /* show them the problem */
                    } else snprintf(status, sizeof status, "Could not read that file as a PNG");
                }
                SDL_free(e.drop.file);
            }
            ui_event(&e);
        }
        editor_frame(r, win, wpath);

        if (frames && ++n >= frames) {
            if (shot) {
                int ww = 0, wh = 0;
                SDL_GetWindowSize(win, &ww, &wh);
                SDL_Surface *s = SDL_CreateRGBSurfaceWithFormat(0, ww, wh, 32, SDL_PIXELFORMAT_ARGB8888);
                SDL_RenderReadPixels(r, NULL, SDL_PIXELFORMAT_ARGB8888, s->pixels, s->pitch);
                SDL_SaveBMP(s, shot); SDL_FreeSurface(s);
                printf("wrote %s\n", shot);
            }
            quit = 1;
        }
    }
    sound_audio_quit();
    brand_shutdown();
    ui_shutdown();
    SDL_DestroyRenderer(r); SDL_DestroyWindow(win); SDL_Quit();
    return 0;
}
