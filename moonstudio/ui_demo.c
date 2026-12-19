/* Every widget on one screen. This exists so the widget layer is looked at, not assumed: `ui_demo --shot
 * out.png` renders one frame and writes it, which is how the editor's own look is checked before anyone
 * else sees it. Also the quickest way to try a new widget. */
#include "ui.h"
#include <stdio.h>
#include <string.h>

int main(int argc, char **argv)
{
    const char *shot = NULL;
    int frames = 0;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--shot") && i + 1 < argc) shot = argv[++i];
        else if (!strcmp(argv[i], "--frames") && i + 1 < argc) frames = atoi(argv[++i]);
    }
    if (shot && !frames) frames = 3;

    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "0");
    if (SDL_Init(SDL_INIT_VIDEO) != 0) { fprintf(stderr, "SDL: %s\n", SDL_GetError()); return 1; }
    SDL_Window *w = SDL_CreateWindow("Moon Studio widgets", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                                     1180, 760, SDL_WINDOW_SHOWN);
    SDL_Renderer *r = SDL_CreateRenderer(w, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (!r) r = SDL_CreateRenderer(w, -1, SDL_RENDERER_SOFTWARE);
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    if (!ui_init(r)) { fprintf(stderr, "ui_init failed\n"); return 1; }

    static const char *const behaviours[] = { "Shambler (slow walk)", "Runner (charges)", "Lurker (waits)",
                                              "Spitter (ranged)", "Horde (follows the pack)" };
    static const char *const senses[] = { "Sight", "Sound", "Smell", "Sight + sound" };
    static const char *const enemies[] = { "Shambler", "Runner", "Spitter", "Bloater", "Crawler",
                                           "Screamer", "Tank  (boss)", "The Mother  (boss)" };
    int behaviour = 0, sense = 3, sel = 2, scale = 1, awake = 1, armoured = 0;
    int hp = 12, dmg = 3, xp = 20;
    float speed = 0.45f, aggro = 6.0f, pitch = 1.0f;
    char name[64] = "Shambler";
    char notes[512] = "Slow until it sees you.\nTakes two hits to the head.";
    static const char *const scales[] = { "8 x 8", "16 x 16", "32 x 32", "64 x 64" };

    int quit = 0, n = 0;
    while (!quit) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_QUIT) quit = 1;
            if (e.type == SDL_KEYDOWN && e.key.keysym.scancode == SDL_SCANCODE_ESCAPE && !ui_want_text()) quit = 1;
            ui_event(&e);
        }
        int ww, wh; SDL_GetWindowSize(w, &ww, &wh);
        ui_begin(ww, wh);

        /* top bar */
        ui_fill(ui_r(0, 0, ww, 34), UI_PANEL);
        ui_hline(0, 34, ww, UI_MINT_DIM);
        ui_draw_text(12, 9, "MOON STUDIO  -  widget layer", UI_MINT);
        ui_draw_text(ww - 230, 9, "drag numbers, open dropdowns", UI_MINT_DIM);

        /* left: a list with add/remove, as every data tab will have */
        ui_panel(ui_r(10, 44, 300, wh - 54), "ENEMIES");
        {
            int ws[] = { 0, 0, 0 };
            ui_row(3, ws, 26);
            ui_button("+ new"); ui_button("copy"); ui_button_col("delete", UI_WARN);
            ui_row1(22);
            ui_label_dim("%d of 128 used", (int)(sizeof enemies / sizeof *enemies));
            ui_list("enemylist", enemies, (int)(sizeof enemies / sizeof *enemies), &sel, 330);
            ui_sep();
            ui_row1(22);
            ui_label("Drag one onto the map:");
            ui_row1(26);
            ui_rect d = ui_next();
            ui_line_rect(d, UI_MINT_DIM);
            ui_draw_text_c(d, enemies[sel], UI_MINT);
            if (ui_press(d)) ui_drag_set("enemy", sel, enemies[sel]);
        }
        ui_panel_end();

        /* middle: the property form, which is what the schema system will generate */
        ui_panel(ui_r(320, 44, 470, wh - 54), "PROPERTIES");
        {
            int lw[] = { -1, 20 };
            ui_row1(26); ui_title("Identity");
            ui_row(2, lw, 26); ui_text("Name", name, sizeof name); ui_help("Shown in the editor only.");
            ui_row(2, lw, 26); ui_dropdown("Sprite scale", &scale, scales, 4);
            ui_help("8, 16, 32 or 64 pixels. Bigger sprites eat more of the tile budget.");
            ui_space(4);
            ui_row1(26); ui_title("Fight");
            ui_row(2, lw, 26); ui_int("Health", &hp, 1, 999); ui_help("Hits before it dies.");
            ui_row(2, lw, 26); ui_int("Touch damage", &dmg, 0, 99);
            ui_help("Hearts taken when it touches the player.");
            ui_row(2, lw, 26); ui_int("XP dropped", &xp, 0, 9999);
            ui_row(2, lw, 26); ui_float("Walk speed", &speed, 0.0f, 4.0f, 0.05f);
            ui_help("Tiles per frame. 0.45 is a slow shuffle.");
            ui_space(4);
            ui_row1(26); ui_title("Brain");
            ui_row(2, lw, 26); ui_dropdown("Behaviour", &behaviour, behaviours, 5);
            ui_help("What it does when it has not noticed you.");
            ui_row(2, lw, 26); ui_dropdown("Notices you by", &sense, senses, 4);
            ui_row1(26); ui_slider("Aggro range", &aggro, 0.0f, 20.0f);
            ui_row1(26); ui_checkbox("Starts awake", &awake);
            ui_row1(26); ui_checkbox("Armoured head", &armoured);
            ui_space(4);
            ui_row1(26); ui_title("Sound");
            ui_row1(26); ui_slider("Growl pitch", &pitch, 0.25f, 4.0f);
            ui_textarea("Designer notes", notes, sizeof notes, 4);
        }
        ui_panel_end();

        /* right: canvas + a drop target */
        ui_panel(ui_r(800, 44, ww - 810, wh - 54), "MAP  (drop an enemy here)");
        {
            ui_rect inner = ui_panel_rect();
            static float zoom = 3.0f; static int px = 0, py = 0;
            ui_rect c = ui_canvas("map", ui_r(inner.x, inner.y, inner.w, inner.h - 40), &zoom, &px, &py);
            for (int gy = 0; gy < 40; gy++)
                for (int gx = 0; gx < 40; gx++) {
                    int sx = c.x + (int)(gx * 16 * zoom) - px, sy = c.y + (int)(gy * 16 * zoom) - py;
                    if (sx > c.x + c.w || sy > c.y + c.h) continue;
                    ui_col t = ((gx + gy) & 1) ? (ui_col){ 26, 38, 30, 255 } : (ui_col){ 20, 30, 24, 255 };
                    ui_fill(ui_r(sx, sy, (int)(16 * zoom), (int)(16 * zoom)), t);
                }
            int cx, cy;
            if (ui_canvas_cell(c, zoom, px, py, 16, &cx, &cy)) {
                int sx = c.x + (int)(cx * 16 * zoom) - px, sy = c.y + (int)(cy * 16 * zoom) - py;
                ui_line_rect(ui_r(sx, sy, (int)(16 * zoom), (int)(16 * zoom)), UI_MINT);
            }
            ui_clip_off();
            int which;
            if (ui_drop(c, "enemy", &which)) { /* placed */ }
            if (ui_drag_active("enemy", &which))
                ui_draw_text(c.x + 8, c.y + 8, "release to place", UI_GOLD);
            ui_label_dim("ctrl+wheel zooms, right-drag pans");
        }
        ui_panel_end();

        ui_end();
        SDL_RenderPresent(r);

        if (frames && ++n >= frames) {
            if (shot) {
                SDL_Surface *s = SDL_CreateRGBSurfaceWithFormat(0, ww, wh, 32, SDL_PIXELFORMAT_ARGB8888);
                SDL_RenderReadPixels(r, NULL, SDL_PIXELFORMAT_ARGB8888, s->pixels, s->pitch);
                SDL_SaveBMP(s, shot);
                SDL_FreeSurface(s);
                printf("wrote %s\n", shot);
            }
            quit = 1;
        }
    }
    ui_shutdown();
    SDL_DestroyRenderer(r); SDL_DestroyWindow(w); SDL_Quit();
    return 0;
}
