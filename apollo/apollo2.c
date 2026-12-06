/* Apollo's data tabs, on the new widget layer.
 *
 * Eight tabs, none of them written by hand: each one is a schema from gamedata.c, drawn by the same list
 * panel and the same property form. The project file is written straight from the schemas too, so a field
 * added there is saved, loaded and edited without another line anywhere.
 *
 *   apollo2                 open the editor
 *   apollo2 game.moon       open a project
 *   apollo2 --selftest      save every table, load it back, check it survived
 */
#include "gamedata.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct { ui_table t; const ui_schema *s; } tab_t;

static tab_t T[8];
static const char *const TABNAME[8] = { "ENEMIES", "WEAPONS", "ITEMS", "NPCs",
                                        "QUESTS", "CRAFTING", "FARMING", "FACTIONS" };
static int cur;
static char proj[512] = "moon-of-the-dead.moon";
static char status[800] = "";

static void tables_init(void)
{
    const ui_schema *all[8] = { &ENEMY_S, &WEAPON_S, &ITEM_S, &NPC_S,
                                &QUEST_S, &RECIPE_S, &CROP_S, &FACTION_S };
    for (int i = 0; i < 8; i++) {
        T[i].s = all[i];
        tbl_init(&T[i].t, all[i]);
        tbl_register(&T[i].t);
    }
}

static int save_all(const char *path)
{
    FILE *f = fopen(path, "wb");
    if (!f) return 0;
    fputs("# Moonboy project. Written by Apollo. Safe to read and to keep in version control.\n\n", f);
    for (int i = 0; i < 8; i++) tbl_save(f, &T[i].t);
    fclose(f);
    return 1;
}

static int load_all(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    for (int i = 0; i < 8; i++) { tbl_free(&T[i].t); tbl_init(&T[i].t, T[i].s); }
    char line[1024];
    ui_table *into = NULL;
    while (fgets(line, sizeof line, f)) {
        char *nl = strpbrk(line, "\r\n"); if (nl) *nl = 0;
        if (line[0] == '[') {
            char kind[64] = "";
            sscanf(line, "[%63[^ ]", kind);
            into = tbl_find(kind);
            if (into) tbl_load_line(into, line);
            continue;
        }
        if (into) tbl_load_line(into, line);
    }
    fclose(f);
    for (int i = 0; i < 8; i++) T[i].t.sel = 0;
    return 1;
}

/* A little starter world, so the editor is never a blank page. */
static void seed(void)
{
    ui_table *e = &T[0].t, *w = &T[1].t, *it = &T[2].t, *fa = &T[7].t;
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
    for (int i = 0; i < 8; i++) T[i].t.sel = 0;
}

/* ------------------------------------------------------------------ self test */

static int selftest(void)
{
    tables_init();
    seed();
    enemy_t *a = tbl_sel(&T[0].t);
    snprintf(a->notes, sizeof a->notes, "two\nlines \\ here");
    a->speed = 1.2345f;
    int counts[8];
    for (int i = 0; i < 8; i++) counts[i] = T[i].t.n;

    if (!save_all("/tmp/_apollo_rt.moon")) { puts("FAIL: save"); return 1; }
    if (!load_all("/tmp/_apollo_rt.moon")) { puts("FAIL: load"); return 1; }

    int bad = 0;
    for (int i = 0; i < 8; i++)
        if (T[i].t.n != counts[i]) { printf("FAIL: %s %d -> %d\n", TABNAME[i], counts[i], T[i].t.n); bad = 1; }
    enemy_t *b = tbl_at(&T[0].t, 0);
    if (!b || strcmp(b->name, "Shambler")) { puts("FAIL: name"); bad = 1; }
    else if (strcmp(b->notes, "two\nlines \\ here")) { printf("FAIL: notes [%s]\n", b->notes); bad = 1; }
    else if (b->speed < 1.2f || b->speed > 1.27f) { printf("FAIL: speed %f\n", (double)b->speed); bad = 1; }
    else if (b->boss != 0 || tbl_at(&T[0].t, 5) == NULL ||
             ((enemy_t *)tbl_at(&T[0].t, 5))->boss != 1) { puts("FAIL: boss flag"); bad = 1; }

    /* every field must have a key, and keys must be unique within a schema */
    const ui_schema *all[8] = { &ENEMY_S, &WEAPON_S, &ITEM_S, &NPC_S, &QUEST_S, &RECIPE_S, &CROP_S, &FACTION_S };
    for (int s = 0; s < 8; s++)
        for (int i = 0; i < all[s]->nf; i++) {
            const ui_field *f = &all[s]->f[i];
            if (f->type == F_TITLE) continue;
            if (!f->key || !*f->key) { printf("FAIL: %s field %d has no key\n", all[s]->kind, i); bad = 1; continue; }
            for (int j = i + 1; j < all[s]->nf; j++)
                if (all[s]->f[j].type != F_TITLE && !strcmp(all[s]->f[j].key, f->key)) {
                    printf("FAIL: %s key '%s' used twice\n", all[s]->kind, f->key); bad = 1;
                }
        }
    if (!bad) printf("ok: 8 tables, %d records, round trip clean\n",
                     counts[0]+counts[1]+counts[2]+counts[3]+counts[4]+counts[5]+counts[6]+counts[7]);
    return bad;
}

/* ------------------------------------------------------------------ main */

int main(int argc, char **argv)
{
    const char *shot = NULL; int frames = 0;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--selftest")) return selftest();
        else if (!strcmp(argv[i], "--shot") && i + 1 < argc) shot = argv[++i];
        else if (!strcmp(argv[i], "--frames") && i + 1 < argc) frames = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--tab") && i + 1 < argc) cur = atoi(argv[++i]);
        else snprintf(proj, sizeof proj, "%s", argv[i]);
    }
    if (shot && !frames) frames = 3;

    tables_init();
    if (!load_all(proj)) { seed(); snprintf(status, sizeof status, "New project. Save it when you like it."); }
    else snprintf(status, sizeof status, "Opened %s", proj);

    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "0");
    if (SDL_Init(SDL_INIT_VIDEO) != 0) { fprintf(stderr, "SDL: %s\n", SDL_GetError()); return 1; }
    SDL_Window *win = SDL_CreateWindow("Apollo Editor", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                                       1280, 800, SDL_WINDOW_SHOWN | SDL_WINDOW_RESIZABLE);
    SDL_Renderer *r = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (!r) r = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE);
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    if (!ui_init(r)) { fprintf(stderr, "ui_init failed\n"); return 1; }

    int quit = 0, n = 0;
    while (!quit) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_QUIT) quit = 1;
            ui_event(&e);
        }
        int ww, wh; SDL_GetWindowSize(win, &ww, &wh);
        ui_begin(ww, wh);

        if (!ui_want_text()) {
            if (ui_ctrl() && ui_key(SDL_SCANCODE_S)) {
                snprintf(status, sizeof status, save_all(proj) ? "Saved %s" : "COULD NOT SAVE %s", proj);
            }
            for (int i = 0; i < 8; i++)
                if (ui_key((SDL_Scancode)(SDL_SCANCODE_1 + i))) cur = i;
        }

        /* ---- top bar: the tabs ---- */
        ui_fill(ui_r(0, 0, ww, 38), UI_PANEL);
        ui_hline(0, 38, ww, UI_MINT_DIM);
        int tx = 8;
        for (int i = 0; i < 8; i++) {
            int tw = ui_text_w(TABNAME[i]) + 22;
            ui_rect tab = ui_r(tx, 4, tw, 31);
            int hov = ui_hover(tab);
            if (i == cur) { ui_fill(tab, UI_MINT_DIM); ui_fill(ui_r(tab.x, tab.y + tab.h - 3, tab.w, 3), UI_MINT); }
            else if (hov) ui_fill(tab, UI_EDGE);
            ui_draw_text_c(tab, TABNAME[i], i == cur || hov ? UI_PALE : UI_MINT);
            if (ui_click(tab)) cur = i;
            tx += tw + 3;
        }
        {
            ui_rect sv = ui_r(ww - 150, 5, 68, 28), ld = ui_r(ww - 76, 5, 68, 28);
            ui_line_rect(sv, UI_MINT); ui_draw_text_c(sv, "save", ui_hover(sv) ? UI_PALE : UI_MINT);
            ui_line_rect(ld, UI_MINT); ui_draw_text_c(ld, "reload", ui_hover(ld) ? UI_PALE : UI_MINT);
            if (ui_click(sv)) snprintf(status, sizeof status, save_all(proj) ? "Saved %s" : "COULD NOT SAVE %s", proj);
            if (ui_click(ld)) snprintf(status, sizeof status, load_all(proj) ? "Reloaded %s" : "No file %s", proj);
        }

        /* ---- the tab itself: list on the left, form on the right ---- */
        int top = 46, bot = wh - 30;
        tbl_list_panel(&T[cur].t, ui_r(10, top, 300, bot - top));

        char title[96];
        snprintf(title, sizeof title, "%s  -  %s", T[cur].s->title,
                 T[cur].t.n ? tbl_name(&T[cur].t, T[cur].t.sel) : "nothing yet");
        ui_panel(ui_r(320, top, ww - 330, bot - top), title);
        {
            ui_rect in = ui_panel_rect();
            if (!T[cur].t.n) {
                ui_row1(26);
                ui_label("This tab is empty. Press \"+ new\" on the left to make one.");
            } else {
                ui_scroll_begin("form", in.h);
                ui_form(T[cur].s, tbl_sel(&T[cur].t));
                ui_scroll_end();
            }
        }
        ui_panel_end();

        /* ---- status line ---- */
        ui_fill(ui_r(0, wh - 26, ww, 26), UI_PANEL);
        ui_hline(0, wh - 26, ww, UI_EDGE);
        ui_draw_text(12, wh - 20, status, UI_MINT_DIM);
        {
            const char *hint = "1-8 switch tabs   ctrl+S saves   drag a number or click to type it";
            ui_draw_text(ww - ui_text_w(hint) - 12, wh - 20, hint, UI_MINT_DIM);
        }

        ui_end();
        SDL_RenderPresent(r);

        if (frames && ++n >= frames) {
            if (shot) {
                SDL_Surface *s = SDL_CreateRGBSurfaceWithFormat(0, ww, wh, 32, SDL_PIXELFORMAT_ARGB8888);
                SDL_RenderReadPixels(r, NULL, SDL_PIXELFORMAT_ARGB8888, s->pixels, s->pitch);
                SDL_SaveBMP(s, shot); SDL_FreeSurface(s);
                printf("wrote %s\n", shot);
            }
            quit = 1;
        }
    }
    ui_shutdown();
    SDL_DestroyRenderer(r); SDL_DestroyWindow(win); SDL_Quit();
    return 0;
}
