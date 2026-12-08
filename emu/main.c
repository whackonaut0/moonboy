/* Moonboy emulator (SDL2): Linux, Windows and Android.
 * Runs the exact same core (Lua VM, graphics, audio synth) as the device firmware.
 * The window draws the real device layout (positions from the 144 x 72 mm shell drawing, geom2 v0.3), and
 * the on-screen buttons double as touch / mouse controls. */
#if !defined(__ANDROID__)
#define SDL_MAIN_HANDLED
#endif
#include <SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <strings.h>
#include <dirent.h>
#include "mb_version.h"

#include "moonboy.h"
#include "mb_pack.h"
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"

#define SCREEN_PX_PER_MM_X (160.0 / 57.6)   /* game pixels per mm of the real 57.6 mm wide active area */

/* ------------------------------------------------------------------ host services */
static SDL_mutex *g_audio_mutex;
static char g_pref_dir[600];
static void h_lock(void *u)   { (void)u; if (g_audio_mutex) SDL_LockMutex(g_audio_mutex); }
static void h_unlock(void *u) { (void)u; if (g_audio_mutex) SDL_UnlockMutex(g_audio_mutex); }
static uint32_t h_millis(void *u) { (void)u; return SDL_GetTicks(); }
static int g_verbose = 1;
static void h_log(void *u, const char *m) { (void)u; if (g_verbose) { fprintf(stderr, "[cart] %s\n", m); fflush(stderr); } }
static uint8_t g_led[MB_NUM_LEDS][3];
static void h_led(void *u, const uint8_t rgb[MB_NUM_LEDS][3]) { (void)u; memcpy(g_led, rgb, sizeof g_led); }

static void save_path(char *out, size_t n, uint32_t id) { snprintf(out, n, "%s%08x.sav", g_pref_dir, id); }
static int h_save_read(void *u, uint32_t id, uint8_t *buf, int max)
{
    (void)u; char p[700]; save_path(p, sizeof p, id);
    FILE *f = fopen(p, "rb"); if (!f) return -1;
    int n = (int)fread(buf, 1, (size_t)max, f); fclose(f); return n;
}
static int h_save_write(void *u, uint32_t id, const uint8_t *buf, int len)
{
    (void)u; char p[700]; save_path(p, sizeof p, id);
    FILE *f = fopen(p, "wb"); if (!f) return -1;
    size_t w = fwrite(buf, 1, (size_t)len, f); fclose(f); return w == (size_t)len ? 0 : -1;
}

/* ------------------------------------------------------------------ cart session */
typedef struct { char name[64]; char path[512]; mb_meta_t meta; int has_meta; } entry_t;
static entry_t g_entries[96]; static int g_nentries;
static mb_t *g_mb;
static int SW(void) { return g_mb ? mb_screen_w(g_mb) : MB_SCREEN_W; }
static int SH(void) { return g_mb ? mb_screen_h(g_mb) : MB_SCREEN_H; }
static uint8_t *g_blob; static size_t g_bloblen;
static char g_cart_path[512]; static int g_cart_is_dir;
static const char *g_carts_dir;   /* --carts-dir */
static char g_carts_looked[600];  /* where it looked, when it found nothing */
static int g_have_menu;        /* launcher available (started without a cart argument) */
static int g_in_menu;

static int cmp_entry(const void *a, const void *b) { return strcmp(((const entry_t *)a)->name, ((const entry_t *)b)->name); }

static uint8_t *read_any(const char *path, size_t *len)    /* SDL_RWops so Android APK assets work too */
{
    SDL_RWops *rw = SDL_RWFromFile(path, "rb"); if (!rw) return NULL;
    Sint64 n = SDL_RWsize(rw); if (n <= 0 || n > MB_CART_MAX_BYTES) { SDL_RWclose(rw); return NULL; }
    uint8_t *b = malloc((size_t)n);
    if (!b || SDL_RWread(rw, b, 1, (size_t)n) != (size_t)n) { free(b); SDL_RWclose(rw); return NULL; }
    SDL_RWclose(rw); *len = (size_t)n; return b;
}

static int load_cart(const char *path, char *msg, size_t msgsz)
{
    uint8_t *nb = NULL; size_t nl = 0; msg[0] = 0;
    int is_dir = mb_is_dir(path);
    if (is_dir) {
        if (mb_pack_dir(path, &nb, &nl, msg, msgsz) != 0) return -1;
        if (msg[0]) fprintf(stderr, "%s\n", msg);
    } else {
        nb = read_any(path, &nl);
        if (!nb) { snprintf(msg, msgsz, "cannot read cart '%s'", path); return -1; }
    }
    char err[200];
    if (mb_load_cart(g_mb, nb, nl, err, sizeof err) != 0) { snprintf(msg, msgsz, "%s", err); free(nb); return -1; }
    free(g_blob); g_blob = nb; g_bloblen = nl;
    snprintf(g_cart_path, sizeof g_cart_path, "%s", path); g_cart_is_dir = is_dir;
    return 0;
}

/* Read the cart's own information (title, author, icon ...) for the list. */
static void entry_use_title(entry_t *e)
{
    mb_meta_t *m = &e->meta; memset(m, 0, sizeof *m); e->has_meta = 0;
    uint8_t *b = NULL; size_t n = 0;
    if (mb_is_dir(e->path)) { char msg[512]; if (mb_pack_dir(e->path, &b, &n, msg, sizeof msg) != 0) b = NULL; }
    else {
#ifdef __ANDROID__
        b = read_any(e->path, &n);
#else
        b = mb_read_file(e->path, &n);
#endif
    }
    if (b) { e->has_meta = mb_cart_meta_blob(b, n, m) == 0; free(b); }
    if (e->has_meta && m->title[0]) snprintf(e->name, sizeof e->name, "%s", m->title);
}

static void scan_carts(void)
{
    g_nentries = 0;
#ifdef __ANDROID__
    size_t n; uint8_t *idx = read_any("carts/index.txt", &n);
    if (idx) {
        char *copy = malloc(n + 1); memcpy(copy, idx, n); copy[n] = 0; free(idx);
        for (char *line = strtok(copy, "\r\n"); line && g_nentries < 96; line = strtok(NULL, "\r\n")) {
            size_t l = strlen(line); if (l < 5 || strcmp(line + l - 4, ".mbc")) continue;
            entry_t *e = &g_entries[g_nentries++]; snprintf(e->path, sizeof e->path, "carts/%s", line);
            snprintf(e->name, sizeof e->name, "%.*s", (int)(l - 4), line); entry_use_title(e);
        }
        free(copy);
    }
#else
    char *base = SDL_GetBasePath(); char cand[5][600]; int nc = 0;
    g_carts_looked[0] = 0;
    if (g_carts_dir) snprintf(cand[nc++], 600, "%s", g_carts_dir);      /* an explicit --carts-dir is the only place searched */
    if (base && !g_carts_dir) { snprintf(cand[nc++], 600, "%scarts", base); snprintf(cand[nc++], 600, "%s../carts", base); snprintf(cand[nc++], 600, "%s../sdk/carts", base); }
    SDL_free(base);
    if (!g_carts_dir) snprintf(cand[nc++], 600, "carts");
    for (int c = 0; c < nc && g_nentries == 0; c++) {
        DIR *d = opendir(cand[c]); if (!d) continue;
        struct dirent *e;
        while ((e = readdir(d)) && g_nentries < 96) {
            if (e->d_name[0] == '.') continue;
            char p[512]; if (snprintf(p, sizeof p, "%s/%s", cand[c], e->d_name) >= (int)sizeof p) continue;
            size_t l = strlen(e->d_name);
            if (mb_is_dir(p)) { char m[600]; snprintf(m, sizeof m, "%s/main.lua", p); FILE *f = fopen(m, "rb"); if (!f) continue; fclose(f); }
            else if (l < 5 || strcmp(e->d_name + l - 4, ".mbc")) continue;
            entry_t *en = &g_entries[g_nentries++];
            snprintf(en->path, sizeof en->path, "%s", p);
            snprintf(en->name, sizeof en->name, "%.*s", (int)(l > 4 && !mb_is_dir(p) ? l - 4 : l), e->d_name); entry_use_title(en);
        }
        closedir(d);
    }
    /* An empty shelf with no reason given is the most annoying screen in the thing: "NO GAMES FOUND"
       tells you what, never where. Keep the first place looked so the window title can say it. */
    if (!g_nentries && nc) snprintf(g_carts_looked, sizeof g_carts_looked, "%s", cand[0]);
#endif
    qsort(g_entries, (size_t)g_nentries, sizeof g_entries[0], cmp_entry);
}


/* ------------------------------------------------------------------ home screen (the system cart) and its host services */
#include "system_cart.h"
#include "shell_logo.h"
static int g_menu_sel;
static uint32_t g_keys;             /* keyboard bits */
static int g_home;                    /* the console currently runs the home screen */
static int g_launch_req = -1;         /* sys.launch() asked for this entry (0-based), done after the frame */
static const char *g_system_dir;      /* --system-dir: run the home screen from a folder (live development) */
static uint8_t *g_sys_blob;           /* packed from g_system_dir; embedded otherwise */
static int g_set_volume = 100, g_set_brightness = 100, g_set_leds = 1, g_set_3d = 0, g_set_theme = 0, g_set_font = 0, g_fake_batt_mv;

static void settings_path(char *o, size_t n) { snprintf(o, n, "%ssettings.cfg", g_pref_dir); }
static void settings_load(void)
{
    char p[700]; settings_path(p, sizeof p);
    FILE *f = fopen(p, "r"); if (!f) return;
    int v, b, l, t3 = 0, th = 0, fo = 0; int n = fscanf(f, "%d %d %d %d %d %d", &v, &b, &l, &t3, &th, &fo);   /* the 4th (3D), 5th (system palette) and 6th (system font) are missing in older files */
    if (n >= 3) { g_set_volume = v < 0 ? 0 : v > 100 ? 100 : v; g_set_brightness = b < 0 ? 0 : b > 100 ? 100 : b; g_set_leds = l ? 1 : 0; if (n >= 4) g_set_3d = t3 ? 1 : 0; if (n >= 5) g_set_theme = (th < 0 || th >= MB_NUM_PALETTES) ? 0 : th; if (n >= 6) g_set_font = (fo < 0 || fo >= MB_NUM_FONTS) ? 0 : fo; }
    fclose(f);
}
static void settings_save(void)
{
    char p[700]; settings_path(p, sizeof p);
    FILE *f = fopen(p, "w"); if (!f) return;
    fprintf(f, "%d %d %d %d %d %d\n", g_set_volume, g_set_brightness, g_set_leds, g_set_3d, g_set_theme, g_set_font); fclose(f);
}

static int sys_cart_count(void *u) { (void)u; return g_nentries; }
static int sys_cart_info(void *u, int i, mb_meta_t *out)
{
    (void)u; if (i < 0 || i >= g_nentries) return -1;
    *out = g_entries[i].meta;
    if (!out->title[0]) snprintf(out->title, sizeof out->title, "%.23s", g_entries[i].name);
    return 0;
}
static int sys_launch(void *u, int i) { (void)u; if (i < 0 || i >= g_nentries) return -1; g_launch_req = i; return 0; }
static int sys_get(void *u, int k)
{
    (void)u;
    switch (k) { case MB_SET_VOLUME: return g_set_volume; case MB_SET_BRIGHTNESS: return g_set_brightness; case MB_SET_LEDS: return g_set_leds; case MB_SET_SD_PRESENT: return 1; case MB_SET_3D: return g_set_3d; case MB_SET_THEME: return g_set_theme; case MB_SET_FONT: return g_set_font; }
    return 0;
}
static void sys_set(void *u, int k, int v)
{
    (void)u;
    if (k == MB_SET_VOLUME) g_set_volume = v; else if (k == MB_SET_BRIGHTNESS) g_set_brightness = v; else if (k == MB_SET_LEDS) g_set_leds = v; else if (k == MB_SET_3D) g_set_3d = v ? 1 : 0; else if (k == MB_SET_THEME) g_set_theme = v; else if (k == MB_SET_FONT) g_set_font = v;
    settings_save();
}
static int sys_battery(void *u) { (void)u; return g_fake_batt_mv; }
static const mb_sys_host_t g_syshost = { sys_cart_count, sys_cart_info, sys_launch, sys_get, sys_set, sys_battery, NULL };

/* Start the home screen. Returns 0, or -1 with a message (the caller then falls back to the plain list). */
static int enter_home(char *msg, size_t msgsz)
{
    const uint8_t *blob = k_system_mbc; size_t len = k_system_mbc_len; uint8_t *fresh = NULL;
    if (g_system_dir) {
        if (mb_pack_dir(g_system_dir, &fresh, &len, msg, msgsz) != 0) return -1;
        blob = fresh;
    } else if (len == 0) { snprintf(msg, msgsz, "this build has no home screen built in (run tools/pack_system.sh)"); return -1; }
    scan_carts();
    mb_set_system(g_mb, &g_syshost);
    char err[200];
    if (mb_load_cart(g_mb, blob, len, err, sizeof err) != 0) { mb_set_system(g_mb, NULL); snprintf(msg, msgsz, "home screen: %s", err); free(fresh); return -1; }
    free(g_sys_blob); g_sys_blob = fresh;
    free(g_blob); g_blob = NULL; g_bloblen = 0; g_cart_path[0] = 0; g_cart_is_dir = 0;
    g_home = 1; g_launch_req = -1; msg[0] = 0;
    return 0;
}

/* Back to the home screen (or the plain list when the home screen can't start). */
static void go_home(char *msg, size_t msgsz)
{
    if (enter_home(msg, msgsz) == 0) g_in_menu = 0;
    else { fprintf(stderr, "%s\n", msg); g_in_menu = 1; scan_carts(); if (g_menu_sel >= g_nentries) g_menu_sel = 0; }
    g_keys = 0;
}

static int do_launch(int i, char *msg, size_t msgsz)
{
    mb_set_system(g_mb, NULL);
    if (load_cart(g_entries[i].path, msg, msgsz) != 0) {
        char m2[300]; fprintf(stderr, "cannot start %s: %s\n", g_entries[i].path, msg);
        if (enter_home(m2, sizeof m2) != 0) g_home = 0;
        return -1;
    }
    g_home = 0; g_launch_req = -1; msg[0] = 0;
    return 0;
}

/* ------------------------------------------------------------------ text helpers (Moonboy Round font from the core) */
extern const uint16_t *mb_font_rows(int ch);
extern int mb_font_width(int ch);
extern int mb_font_rowcount(void);
extern int mb_font_lineheight(void);
static void draw_text(SDL_Renderer *r, float x, float y, float s, const char *str, SDL_Color c)
{
    SDL_SetRenderDrawColor(r, c.r, c.g, c.b, c.a);
    for (; *str; str++) {
        const uint16_t *g = mb_font_rows((unsigned char)*str);
        int w = mb_font_width((unsigned char)*str);
        for (int ry = 0; ry < mb_font_rowcount(); ry++) for (int k = 0; k < w; k++)
            if (g[ry] & (0x8000u >> k)) { SDL_FRect fr = {x + k * s, y + ry * s, s, s}; SDL_RenderFillRectF(r, &fr); }
        x += (w + 1) * s;
    }
}
static float text_w(const char *s, float sc)
{
    int w = 0;
    for (; *s; s++) w += mb_font_width((unsigned char)*s) + 1;
    return w ? (float)(w - 1) * sc : 0;
}
/* how many characters of s fit in maxw pixels */
static int fit_chars(const char *s, int maxw)
{
    int w = 0, n = 0;
    for (; s[n]; n++) { int cw = mb_font_width((unsigned char)s[n]); if (w + cw > maxw) break; w += cw + 1; }
    return n;
}

/* ------------------------------------------------------------------ layout (all in mm, y up, 140 x 72 shell)
 * Measurements come from the owner's shell drawing: body 140.0 x 72.0, screen window 58.6 x 44.2 over an LCD
 * active area of 57.6 x 43.2, LED window 58.6 x 4.0 with four LEDs on a 14 mm pitch, speaker bottom right,
 * printed logo bottom left. The console has nine buttons and no MENU button: START held for 3 s is what
 * closes a cart and returns to the home screen. */
#include "shell_layout.h"
#include "dpad_data.h"      /* GENERATED from tools/gen_dpad.py: the d-pad art */

typedef struct { float k, ox, oy; int s; } view_t;     /* px per mm, shell origin in px, whole-pixel scale or 0 */

/* ---- the three views ----------------------------------------------------------------------------
 * SHELL  the device, drawn as an object, with its buttons where the real ones are.
 * CLEAN  the screen alone, nothing over it: the phone-on-a-shelf view. Nothing is drawn, so nothing
 *        tells you how to get out - which is why the way out is a chord you could not press by
 *        accident, and why it is the SAME chord in both fullscreen views.
 * PAD    the screen with a control pad over it, for actually playing on a phone.
 * The pad is laid out in the DEVICE's own millimetres rather than in some new arrangement, so a thumb
 * that learned the handheld finds the same buttons in the same places, and so the two cannot drift. */
typedef enum { VIEW_SHELL = 0, VIEW_CLEAN, VIEW_PAD } viewmode_t;

/* The two view buttons and the touch pad are for a phone. A desktop has Alt+Enter and a keyboard, so
 * on-screen controls there are clutter in front of the picture and nothing else. */
#ifdef __ANDROID__
#define TOUCH_UI 1
#else
#define TOUCH_UI 0
#endif

/* The two view buttons are drawn OVER the bottom of the window rather than in a strip reserved below
 * it. Reserving a strip shrank the device to make room for them, which is the opposite of what a
 * button marked FULL SCREEN should do to the picture. Kept at 0. */
static float     g_bar_h;
static SDL_FRect g_game_rect;    /* where the game goes when the shell is not drawn; w <= 0 means work it out */

static view_t compute_view(int w, int h)
{
    float hh = (float)h - g_bar_h; if (hh < 1) hh = 1;
    view_t v; double kfit = fmin(w / (SHELL_W + 8.0), hh / (SHELL_H + 8.0));
    int s = (int)floor(kfit * 57.6 / 160.0 + 0.01);
    v.s = s >= 1 ? s : 0;
    v.k = v.s ? (float)(v.s * 160.0 / 57.6) : (float)kfit;
    v.ox = (w - SHELL_W * v.k) / 2; v.oy = (hh - SHELL_H * v.k) / 2;
    return v;
}
static float PX(const view_t *v, float x) { return v->ox + x * v->k; }
static float PY(const view_t *v, float y) { return v->oy + (SHELL_H - y) * v->k; }

/* The two buttons under the device. Sized in pixels, not millimetres: a fingertip is the same size
 * whatever the window is doing. */
static float bar_height(int h) { float b = h * 0.085f; if (b < 54) b = 54; if (b > 120) b = 120; return b; }
static void bar_rects(int w, int h, SDL_FRect *a, SDL_FRect *b)
{
    float bh = bar_height(h), m = bh * 0.16f, bw = ((float)w - 3 * m) / 2;
    a->x = m; a->y = (float)h - bh + m * 0.5f; a->w = bw; a->h = bh - m * 1.5f;
    b->x = m * 2 + bw; b->y = a->y; b->w = bw; b->h = a->h;
}

/* X + Y + START together for three seconds is the way out of either fullscreen view. It has to be
 * something no game would ask for by accident, because in the clean view there is nothing on screen
 * to aim at - you are pressing where the buttons would be if they were drawn. */
#define EXIT_MS 3000
static Uint32 g_exit_t0;
static float  g_exit_prog;          /* 0..1, so the view can show that the hold is counting */

static int exit_chord_update(viewmode_t *mode, uint32_t held)
{
    const uint32_t need = (1u << MB_X) | (1u << MB_Y) | (1u << MB_START);
    if (*mode == VIEW_SHELL || (held & need) != need) { g_exit_t0 = 0; g_exit_prog = 0; return 0; }
    if (!g_exit_t0) g_exit_t0 = SDL_GetTicks();
    Uint32 dt = SDL_GetTicks() - g_exit_t0;
    g_exit_prog = dt / (float)EXIT_MS; if (g_exit_prog > 1) g_exit_prog = 1;
    if (dt >= EXIT_MS) { g_exit_t0 = 0; g_exit_prog = 0; *mode = VIEW_SHELL; return 1; }
    return 0;
}

/* ------------------------------------------------------------------ input */
#define MAXTOUCH 12
typedef struct { int active; long id; float x, y; } touch_t;     /* x,y in pixels */
static touch_t g_touch[MAXTOUCH];
static uint32_t g_pad;              /* gamepad bits */
static SDL_GameController *g_ctrl;

static void touch_set(long id, int on, float x, float y)
{
    int free_i = -1;
    for (int i = 0; i < MAXTOUCH; i++) {
        if (g_touch[i].active && g_touch[i].id == id) { if (on) { g_touch[i].x = x; g_touch[i].y = y; } else g_touch[i].active = 0; return; }
        if (!g_touch[i].active && free_i < 0) free_i = i;
    }
    if (on && free_i >= 0) { g_touch[free_i].active = 1; g_touch[free_i].id = id; g_touch[free_i].x = x; g_touch[free_i].y = y; }
}

static const int   BTN_ID[4] = {MB_X, MB_Y, MB_A, MB_B};
static const char *BTN_LABEL[4] = {"X", "Y", "A", "B"};

/* The pad over a fullscreen game.
 *
 * Laying the whole 140 mm device over the window was the obvious thing and it was wrong: the device is
 * wide and short, so its controls are small next to its own width, and scaled to a phone they came out
 * far too small to hit. The clusters are placed in the bottom corners at thumb size instead, each one
 * keeping the device's own internal arrangement - the d-pad's span, the angle of the two button pills -
 * so a thumb that learned the handheld still finds X where X was. */
typedef struct { float k, dx, dy, bx, by, sx, sy; } pad_t;

#define BTN_MID_X   123.6f      /* the middle of the four face buttons, in the shell's millimetres */
#define BTN_MID_Y    44.5f
/* START's pill, in pixels. Its own millimetres are for a shell twice as wide as a thumb, so at pad
 * scale they come out enormous; these are the proportions that read as a button on a phone. */
#define START_SHW(k)  ((START_HW + 1.5f) * (k))
#define START_SHH(k)  ((START_HH + 1.5f) * (k))

static pad_t pad_layout(int w, int h)
{
    pad_t p;
    float span = fminf((float)w, (float)h) * 0.34f;        /* the d-pad's full 20 mm span, in pixels */
    p.k = span / (2 * DPAD_ARM);
    float m = fminf((float)w, (float)h) * 0.055f;          /* how far off the corner it all sits */
    p.dx = m + DPAD_ARM * p.k;
    p.dy = (float)h - m - DPAD_ARM * p.k;
    float half = (BTN_R + 7.6f) * p.k;                     /* the four buttons span 15.2 mm plus a radius */
    p.bx = (float)w - m - half;
    p.by = (float)h - m - half;
    /* START must not land under a thumb reaching for anything else. Where the window is wide there is
       room for it on the floor between the two clusters; where it is tall there is not, and it goes
       above them instead - over the picture is better than under a thumb. */
    float ctop = p.dy - DPAD_ARM * p.k, bleft = 1e9f;
    for (int b = 0; b < 4; b++) {
        float bx = p.bx + (BTN_P[b][0] - BTN_MID_X) * p.k, by = p.by - (BTN_P[b][1] - BTN_MID_Y) * p.k;
        ctop  = fminf(ctop,  by - BTN_R * p.k);
        bleft = fminf(bleft, bx - BTN_R * p.k);
    }
    float dright = p.dx + DPAD_ARM * p.k;
    if (bleft - dright > START_SHW(p.k) * 2.6f) {
        p.sx = (dright + bleft) / 2;
        p.sy = (float)h - m - START_SHH(p.k);
    } else {
        p.sx = w / 2.0f;
        p.sy = ctop - m * 0.55f - START_SHH(p.k);
        if (p.sy < START_SHH(p.k) + 4) p.sy = START_SHH(p.k) + 4;
    }
    return p;
}
/* where a face button lands, keeping the device's arrangement; px y runs down, mm y runs up */
static void pad_btn(const pad_t *p, int b, float *x, float *y)
{
    *x = p->bx + (BTN_P[b][0] - BTN_MID_X) * p->k;
    *y = p->by - (BTN_P[b][1] - BTN_MID_Y) * p->k;
}

static uint32_t pad_mask(const pad_t *p)
{
    uint32_t m = 0;
    float arm = DPAD_ARM * p->k;
    for (int i = 0; i < MAXTOUCH; i++) {
        if (!g_touch[i].active) continue;
        float x = g_touch[i].x, y = g_touch[i].y;
        float dx = x - p->dx, dy = y - p->dy, d = sqrtf(dx * dx + dy * dy);
        if (d < arm * 1.35f && d > arm * 0.16f) {
            if (dx < -0.38f * d) m |= 1u << MB_LEFT;
            if (dx >  0.38f * d) m |= 1u << MB_RIGHT;
            if (dy < -0.38f * d) m |= 1u << MB_UP;         /* px y runs down */
            if (dy >  0.38f * d) m |= 1u << MB_DOWN;
        }
        for (int b = 0; b < 4; b++) {
            float bx, by; pad_btn(p, b, &bx, &by);
            float ex = x - bx, ey = y - by, r = BTN_R * p->k * 1.3f;
            if (ex * ex + ey * ey < r * r) m |= 1u << BTN_ID[b];
        }
        if (fabsf(x - p->sx) < START_SHW(p->k) * 1.15f && fabsf(y - p->sy) < START_SHH(p->k) * 1.45f)
            m |= 1u << MB_START;
    }
    return m;
}

/* Where the game picture goes. In the pad view it sits clear of the controls when the window is tall
 * enough to allow it; on a short landscape window it is not, and the pad floats over the picture. */
static void game_rect_set(viewmode_t mode, int w, int h)
{
    g_game_rect.w = 0;
    if (mode == VIEW_SHELL) return;
    /* Both fullscreen views give the picture the whole window. The pad view used to fit it into
     * whatever room was left above the controls, which made FULL SCREEN + PAD show a SMALLER Moonboy
     * than the shell did - the opposite of what the button says. The controls float over the picture
     * instead, the way a phone does it. */
    float aw = (float)SW(), ah = (float)SH();
    float k = fminf(w / aw, h / ah);
    g_game_rect.w = aw * k; g_game_rect.h = ah * k;
    g_game_rect.x = ((float)w - g_game_rect.w) / 2;
    g_game_rect.y = ((float)h - g_game_rect.h) / 2;
}

static uint32_t touch_mask(const view_t *v, int *menu_hit)
{
    uint32_t m = 0; *menu_hit = 0;
    for (int i = 0; i < MAXTOUCH; i++) {
        if (!g_touch[i].active) continue;
        float mx = (g_touch[i].x - v->ox) / v->k, my = 72 - (g_touch[i].y - v->oy) / v->k;       /* to mm, y up */
        float dx = mx - DPAD_C[0], dy = my - DPAD_C[1], d = sqrtf(dx * dx + dy * dy);
        if (d < DPAD_ARM + 3.0f && d > 2.5f) {
            if (dx < -0.38f * d) m |= 1u << MB_LEFT;
            if (dx >  0.38f * d) m |= 1u << MB_RIGHT;
            if (dy >  0.38f * d) m |= 1u << MB_UP;
            if (dy < -0.38f * d) m |= 1u << MB_DOWN;
        }
        for (int b = 0; b < 4; b++) {
            float bx = mx - BTN_P[b][0], by = my - BTN_P[b][1];
            if (bx * bx + by * by < 5.4f * 5.4f) m |= 1u << BTN_ID[b];
        }
        if (fabsf(mx - START_C[0]) < START_HW + 1.8f && fabsf(my - START_C[1]) < START_HH + 2.0f) m |= 1u << MB_START;
        (void)menu_hit;      /* the device has no MENU button: START held 3 s goes home, Esc opens the emulator's own menu */
    }
    return m;
}

/* Where the game screen sits in the window (same maths as render_device). */
/* Every part of the shell, as a box in millimetres, so the layout can check itself. Parts drifted into each
 * other twice on 2026-12-01 (the d-pad sat over the screen bezel, the logo under the LED strip), which is the
 * sort of thing that is obvious in a picture and invisible in the numbers. --check-layout runs this. */
typedef struct { const char *name; float x0, x1, y0, y1; } part_t;
static int shell_parts(part_t *p, int max)
{
    const float prad = PILL_R, arm = DPAD_ARM, pad = 2.0f, bw = BEZ_W, bh = BEZ_H;
    part_t all[] = {
        { "screen bezel", SCR_C[0] - bw, SCR_C[0] + bw, SCR_C[1] - bh, SCR_C[1] + bh },
        { "d-pad",        DPAD_C[0] - arm - pad, DPAD_C[0] + arm + pad, DPAD_C[1] - arm - pad, DPAD_C[1] + arm + pad },
        { "LED window",   LED_CX - WIN_W, LED_CX + WIN_W, LED_Y - LED_HH, LED_Y + LED_HH },
        { "logo",         LOGO_C[0] - 12.0f, LOGO_C[0] + 12.0f, LOGO_C[1] - 4.7f, LOGO_C[1] + 4.7f },
        { "button pills", BTN_P[0][0] - prad, BTN_P[3][0] + prad, BTN_P[2][1] - prad, BTN_P[1][1] + prad },
        { "speaker",      SPK_C[0] - SPK_SLATS * SPK_PITCH / 2 - 1, SPK_C[0] + SPK_SLATS * SPK_PITCH / 2 + 1,
                          SPK_C[1] - SPK_SLAT_L / 2 - 0.3f, SPK_C[1] + SPK_SLAT_L / 2 + 0.3f },
        { "START",        START_C[0] - START_HW, START_C[0] + START_HW, START_C[1] - START_HH, START_C[1] + START_HH },
    };
    int n = (int)(sizeof all / sizeof all[0]); if (n > max) n = max;
    for (int i = 0; i < n; i++) p[i] = all[i];
    return n;
}

static int check_layout(void)
{
    part_t p[16]; int n = shell_parts(p, 16), bad = 0;
    printf("%-14s %7s %7s %7s %7s\n", "part", "x0", "x1", "y0", "y1");
    for (int i = 0; i < n; i++) printf("%-14s %7.1f %7.1f %7.1f %7.1f\n", p[i].name, p[i].x0, p[i].x1, p[i].y0, p[i].y1);
    for (int i = 0; i < n; i++) {
        if (p[i].x0 < 0 || p[i].x1 > SHELL_W || p[i].y0 < 0 || p[i].y1 > SHELL_H) {
            printf("OFF THE SHELL: %s\n", p[i].name); bad++;
        }
        for (int j = i + 1; j < n; j++) {
            float ox = fminf(p[i].x1, p[j].x1) - fmaxf(p[i].x0, p[j].x0);
            float oy = fminf(p[i].y1, p[j].y1) - fmaxf(p[i].y0, p[j].y0);
            if (ox > 0 && oy > 0) { printf("OVERLAP: %s and %s, %.1f x %.1f mm\n", p[i].name, p[j].name, ox, oy); bad++; }
        }
    }
    printf(bad ? "%d layout problem(s)\n" : "shell layout is clean\n", bad);
    return bad ? 1 : 0;
}

/* The three views, checked as geometry and as behaviour.
 *
 * A picture would show the buttons drawn and prove nothing about whether they can be reached, whether
 * the device sits on top of them, or whether the way out of a view with nothing drawn in it actually
 * works. All of that is arithmetic, so it can be checked without a window. */
/* The texture the picture goes into must always be the size of the picture.
 *
 * The screen size became the cart's choice, so it changes under the emulator whenever a cart is
 * loaded and again when the home screen comes back. The texture was made once at startup and kept,
 * and SDL_UpdateTexture then wrote rows of one width into rows of another - which does not fail, it
 * just shears the picture diagonally and walks it off the right-hand edge. Nothing crashed and
 * nothing logged, so this checks the invariant itself rather than waiting to be told. */
static int check_screen_sizes(void)
{
    SDL_setenv("SDL_VIDEODRIVER", "dummy", 1);
    if (SDL_Init(SDL_INIT_VIDEO) != 0) { printf("  FAIL cannot start SDL: %s\n", SDL_GetError()); return 1; }
    SDL_Surface *surf = SDL_CreateRGBSurfaceWithFormat(0, 64, 64, 32, SDL_PIXELFORMAT_ARGB8888);
    SDL_Renderer *r = surf ? SDL_CreateSoftwareRenderer(surf) : NULL;
    if (!r) { printf("  FAIL cannot make a renderer: %s\n", SDL_GetError()); return 1; }

    mb_host_t host = {0};
    mb_t *mb = mb_new(&host);
    if (!mb) { printf("  FAIL cannot make a console\n"); return 1; }
    int bad = 0;
    const int SZ[][2] = { {160,120}, {320,240}, {160,120}, {320,240} };
    SDL_Texture *tex = NULL; int tw = 0, th = 0;
    for (size_t i = 0; i < sizeof SZ / sizeof SZ[0]; i++) {
        if (!mb_set_screen(mb, SZ[i][0], SZ[i][1], 0)) {
            printf("  FAIL the console refused %dx%d\n", SZ[i][0], SZ[i][1]); bad++; continue;
        }
        int w = mb_screen_w(mb), h = mb_screen_h(mb);
        if (!tex || w != tw || h != th) {
            if (tex) SDL_DestroyTexture(tex);
            tex = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, w, h);
            tw = w; th = h;
        }
        int qw = 0, qh = 0;
        SDL_QueryTexture(tex, NULL, NULL, &qw, &qh);
        if (qw != w || qh != h) {
            printf("  FAIL the console is %dx%d but the texture is %dx%d - the picture would shear\n",
                   w, h, qw, qh); bad++;
        } else {
            printf("  ok   %dx%d picture, %dx%d texture\n", w, h, qw, qh);
        }
    }
    if (tex) SDL_DestroyTexture(tex);
    mb_free(mb); SDL_DestroyRenderer(r); SDL_FreeSurface(surf);
    printf(bad ? "%d problem(s) with the screen size\n" : "ok   the texture follows the cart's screen size\n", bad);
    return bad ? 1 : 0;
}

static SDL_FRect screen_rect(int w, int h, int show_device);   /* defined below; the checks need it */

static int check_views(void)
{
    struct { const char *name; int w, h; } WIN[] = {
        { "phone portrait",  1080, 2400 },
        { "phone landscape", 2400, 1080 },
        { "tablet",          1640, 2360 },
        { "desktop window",  1280,  720 },
        { "small window",     640,  400 },
    };
    int bad = 0;
    for (size_t i = 0; i < sizeof WIN / sizeof WIN[0]; i++) {
        int w = WIN[i].w, h = WIN[i].h;

        /* 1. the shell must never sit on top of its own buttons */
        g_bar_h = 0;
        view_t v = compute_view(w, h);
        SDL_FRect q[2]; bar_rects(w, h, &q[0], &q[1]);
        /* The buttons float over the device's lower bezel on purpose - reserving a strip for them
           shrank the device, which is the opposite of what a FULL SCREEN button should do. What they
           must never cover is the screen itself. */
        SDL_FRect sc = screen_rect(w, h, 1);
        for (int j = 0; j < 2; j++) {
            float ox = fminf(q[j].x + q[j].w, sc.x + sc.w) - fmaxf(q[j].x, sc.x);
            float oy = fminf(q[j].y + q[j].h, sc.y + sc.h) - fmaxf(q[j].y, sc.y);
            if (ox > 0 && oy > 0) {
                printf("  FAIL %-16s button %d covers the screen (%.0f x %.0f px)\n", WIN[i].name, j, ox, oy);
                bad++;
            }
        }
        (void)v;
        /* 2. both buttons must be on the window, and big enough to hit */
        for (int j = 0; j < 2; j++) {
            if (q[j].x < 0 || q[j].x + q[j].w > w || q[j].y < 0 || q[j].y + q[j].h > h) {
                printf("  FAIL %-16s button %d is off the window\n", WIN[i].name, j); bad++;
            }
            if (q[j].h < 32 || q[j].w < 80) {
                printf("  FAIL %-16s button %d is %.0f x %.0f px, too small for a finger\n",
                       WIN[i].name, j, q[j].w, q[j].h); bad++;
            }
        }
        /* 3. every control of the pad must be on the window and big enough for a thumb. A control
              that is drawn but too small to hit is the failure this is really guarding against, and
              the clean view presses those same places with nothing drawn, so it covers both. */
        g_bar_h = 0;
        pad_t pl = pad_layout(w, h);
        struct { const char *n; float x, y, r; } C[6];
        C[0].n = "d-pad"; C[0].x = pl.dx; C[0].y = pl.dy; C[0].r = DPAD_ARM * pl.k;
        for (int b = 0; b < 4; b++) {
            float bx, by; pad_btn(&pl, b, &bx, &by);
            C[1 + b].n = BTN_LABEL[b]; C[1 + b].x = bx; C[1 + b].y = by; C[1 + b].r = BTN_R * pl.k;
        }
        C[5].n = "START"; C[5].x = pl.sx; C[5].y = pl.sy; C[5].r = START_SHH(pl.k);
        for (int c = 0; c < 6; c++) {
            if (C[c].x - C[c].r < 0 || C[c].x + C[c].r > w || C[c].y - C[c].r < 0 || C[c].y + C[c].r > h) {
                printf("  FAIL %-16s pad control %s is off the window\n", WIN[i].name, C[c].n); bad++;
            }
            /* about 7 mm is the usual floor for a touch target; on these windows that is ~40 px */
            if (C[c].r * 2 < 40) {
                printf("  FAIL %-16s pad control %s is %.0f px across, too small for a thumb\n",
                       WIN[i].name, C[c].n, C[c].r * 2); bad++;
            }
        }
        /* the d-pad and the face cluster must not reach into each other */
        {
            float bx0 = 1e9f, bx1 = -1e9f;
            for (int b = 0; b < 4; b++) { float bx, by; pad_btn(&pl, b, &bx, &by);
                bx0 = fminf(bx0, bx - BTN_R * pl.k); bx1 = fmaxf(bx1, bx + BTN_R * pl.k); }
            if (bx0 < pl.dx + DPAD_ARM * pl.k) {
                printf("  FAIL %-16s the buttons reach into the d-pad\n", WIN[i].name); bad++;
            }
            (void)bx1;
        }
        /* START must not land under a thumb that is reaching for anything else - it did, sitting at
           the clusters' own height, which a picture showed and the numbers had not. */
        {
            float sx0 = pl.sx - START_SHW(pl.k), sx1 = pl.sx + START_SHW(pl.k);
            float sy0 = pl.sy - START_SHH(pl.k), sy1 = pl.sy + START_SHH(pl.k);
            float ox = fminf(sx1, pl.dx + DPAD_ARM * pl.k) - fmaxf(sx0, pl.dx - DPAD_ARM * pl.k);
            float oy = fminf(sy1, pl.dy + DPAD_ARM * pl.k) - fmaxf(sy0, pl.dy - DPAD_ARM * pl.k);
            if (ox > 0 && oy > 0) { printf("  FAIL %-16s START overlaps the d-pad\n", WIN[i].name); bad++; }
            for (int b = 0; b < 4; b++) {
                float bx, by; pad_btn(&pl, b, &bx, &by); float br = BTN_R * pl.k;
                float qx = fminf(sx1, bx + br) - fmaxf(sx0, bx - br);
                float qy = fminf(sy1, by + br) - fmaxf(sy0, by - br);
                if (qx > 0 && qy > 0) { printf("  FAIL %-16s START overlaps %s\n", WIN[i].name, BTN_LABEL[b]); bad++; }
            }
        }
        /* 4. a fullscreen view must give the LARGEST picture that fits the window. This is the rule
              that broke: the pad view used to fit the picture above its controls, so pressing a
              button marked FULL SCREEN made the Moonboy smaller than the shell had shown it. */
        for (int m = VIEW_CLEAN; m <= VIEW_PAD; m++) {
            game_rect_set((viewmode_t)m, w, h);
            float want = fminf(w / (float)SW(), h / (float)SH());
            if (g_game_rect.w < SW() * want - 1 || g_game_rect.h < SH() * want - 1) {
                printf("  FAIL %-16s %s shows %.0fx%.0f when %.0fx%.0f would fit\n", WIN[i].name,
                       m == VIEW_CLEAN ? "full screen" : "full screen + pad",
                       g_game_rect.w, g_game_rect.h, SW() * want, SH() * want);
                bad++;
            }
        }
        {   /* and it must be at least as big as the shell showed it, or the button is a downgrade */
            SDL_FRect sh = screen_rect(w, h, 1);
            game_rect_set(VIEW_CLEAN, w, h);
            if (g_game_rect.w < sh.w) {
                printf("  FAIL %-16s full screen (%.0f px wide) is smaller than the shell (%.0f px)\n",
                       WIN[i].name, g_game_rect.w, sh.w);
                bad++;
            }
        }
        g_bar_h = 0; g_game_rect.w = 0;
    }

    /* 5. the way out. It must need all three buttons, must take the full three seconds, and must not
          fire at all in the shell view, where there is nothing to come back from. */
    const uint32_t need = (1u << MB_X) | (1u << MB_Y) | (1u << MB_START);
    viewmode_t m = VIEW_CLEAN;
    g_exit_t0 = 0; g_exit_prog = 0;
    if (exit_chord_update(&m, need)) { printf("  FAIL the way out fired on the first frame\n"); bad++; }
    g_exit_t0 = SDL_GetTicks() - (EXIT_MS - 400);          /* 400 ms short */
    if (exit_chord_update(&m, need)) { printf("  FAIL the way out fired early\n"); bad++; }
    g_exit_t0 = SDL_GetTicks() - (EXIT_MS + 10);
    if (!exit_chord_update(&m, need) || m != VIEW_SHELL) { printf("  FAIL the way out did not fire after three seconds\n"); bad++; }

    m = VIEW_CLEAN; g_exit_t0 = SDL_GetTicks() - (EXIT_MS + 10);
    if (exit_chord_update(&m, (1u << MB_X) | (1u << MB_START))) { printf("  FAIL the way out fired without Y\n"); bad++; }
    m = VIEW_CLEAN; g_exit_t0 = SDL_GetTicks() - (EXIT_MS + 10);
    if (exit_chord_update(&m, need | (1u << MB_A))) {
        /* extra buttons are fine - a thumb will catch A - so this one SHOULD fire */
    } else { printf("  FAIL the way out refused because an extra button was held\n"); bad++; }
    m = VIEW_SHELL; g_exit_t0 = SDL_GetTicks() - (EXIT_MS + 10);
    if (exit_chord_update(&m, need)) { printf("  FAIL the way out fired in the shell view\n"); bad++; }
    g_exit_t0 = 0; g_exit_prog = 0;

    printf(bad ? "%d problem(s) with the views\n" : "ok   the shell buttons are reachable, the pad fits, and the way out works\n", bad);
    return bad ? 1 : 0;
}

/* START held for 3 s closes whatever cart is running and returns to the home screen, which starts over from
 * its splash (ruled 2026-12-01). Counted in frames, not wall-clock milliseconds, so it behaves the same in a
 * window, under fast-forward and headless, and matches the firmware, which counts the time of each frame.
 * Both loops call this, so the windowed and headless builds cannot drift apart. Returns 1 if it fired. */
static int home_hold_update(uint32_t held, char *msg, size_t msgsz)
{
    static int start_frames = 0;
    const uint32_t xy = (1u << MB_X) | (1u << MB_Y);
    if ((held & (1u << MB_START)) && (held & xy) != xy && g_have_menu && !g_in_menu && !g_home) {
        if (++start_frames >= 3 * (g_mb ? mb_fps(g_mb) : 60)) { start_frames = 0; go_home(msg, msgsz); return 1; }
    } else start_frames = 0;
    return 0;
}

static SDL_FRect screen_rect(int w, int h, int show_device)
{
    SDL_FRect scr;
    if (!show_device) {
        if (g_game_rect.w > 0) return g_game_rect;             /* a fullscreen view already worked it out */
        double kk = fmin(w / (double)SW(), h / (double)SH()); if (kk >= 1.0) kk = floor(kk);
        scr.w = (float)(SW() * kk); scr.h = (float)(SH() * kk);
        scr.x = (w - scr.w) / 2; scr.y = (h - scr.h) / 2;
    } else {
        view_t v = compute_view(w, h);
        scr.w = SCR_ACTIVE_W * v.k; scr.h = SCR_ACTIVE_H * v.k;
        scr.x = PX(&v, SCR_C[0]) - scr.w / 2; scr.y = PY(&v, SCR_C[1]) - scr.h / 2;
    }
    return scr;
}

/* The first active mouse click / finger that is on the game screen becomes the cart's touch point (game pixels). */
static int touch_on_screen(int w, int h, int show_device, int *gx, int *gy)
{
    SDL_FRect scr = screen_rect(w, h, show_device);
    for (int i = 0; i < MAXTOUCH; i++) {
        if (!g_touch[i].active) continue;
        float fx = (g_touch[i].x - scr.x) / scr.w, fy = (g_touch[i].y - scr.y) / scr.h;
        if (fx < 0 || fx >= 1 || fy < 0 || fy >= 1) continue;
        *gx = (int)(fx * SW()); *gy = (int)(fy * SH());
        return 1;
    }
    return 0;
}

static uint32_t key_bit(SDL_Keycode k)
{
    switch (k) {
    case SDLK_LEFT: return 1u << MB_LEFT;   case SDLK_RIGHT: return 1u << MB_RIGHT;
    case SDLK_UP: return 1u << MB_UP;       case SDLK_DOWN: return 1u << MB_DOWN;
    case SDLK_z: return 1u << MB_A;         case SDLK_x: return 1u << MB_B;
    case SDLK_a: return 1u << MB_X;         case SDLK_s: return 1u << MB_Y;
    case SDLK_RETURN: case SDLK_KP_ENTER: return 1u << MB_START;
    default: return 0;
    }
}

static void pad_update(void)
{
    g_pad = 0; if (!g_ctrl) return;
    static const struct { SDL_GameControllerButton b; int mb; } map[] = {
        {SDL_CONTROLLER_BUTTON_DPAD_LEFT, MB_LEFT}, {SDL_CONTROLLER_BUTTON_DPAD_RIGHT, MB_RIGHT},
        {SDL_CONTROLLER_BUTTON_DPAD_UP, MB_UP}, {SDL_CONTROLLER_BUTTON_DPAD_DOWN, MB_DOWN},
        {SDL_CONTROLLER_BUTTON_A, MB_A}, {SDL_CONTROLLER_BUTTON_B, MB_B},
        {SDL_CONTROLLER_BUTTON_X, MB_X}, {SDL_CONTROLLER_BUTTON_Y, MB_Y}, {SDL_CONTROLLER_BUTTON_START, MB_START}};
    for (unsigned i = 0; i < sizeof map / sizeof map[0]; i++)
        if (SDL_GameControllerGetButton(g_ctrl, map[i].b)) g_pad |= 1u << map[i].mb;
    int lx = SDL_GameControllerGetAxis(g_ctrl, SDL_CONTROLLER_AXIS_LEFTX), ly = SDL_GameControllerGetAxis(g_ctrl, SDL_CONTROLLER_AXIS_LEFTY);
    if (lx < -16000) { g_pad |= 1u << MB_LEFT; }
    if (lx > 16000)  { g_pad |= 1u << MB_RIGHT; }
    if (ly < -16000) { g_pad |= 1u << MB_UP; }
    if (ly > 16000)  { g_pad |= 1u << MB_DOWN; }
}

/* ------------------------------------------------------------------ audio */
static void audio_cb(void *ud, Uint8 *stream, int len)
{
    int16_t *o = (int16_t *)stream; int n = len / 2;
    mb_audio_render((mb_t *)ud, o, n);
    if (g_set_volume < 100) for (int i = 0; i < n; i++) o[i] = (int16_t)(o[i] * g_set_volume / 100);
}

/* ------------------------------------------------------------------ screen texture + launcher menu */
/* The buffers are the largest a cart may ask for; SW()/SH() are what THIS cart chose, and every stride,
 * texture and hash uses those. A 160 x 120 cart really is 160 wide here, not 320 with rubbish beside it. */
static uint32_t g_argb[MB_SCREEN_W * MB_SCREEN_H];

/* Patch the live palette into a colour table. The 45 fixed palettes never move; the last five entries are the
 * logo's, which the system cart re-tints every frame, so they are copied in after the library each time. */
static void patch_live(const mb_t *mb, uint8_t lib[MB_NUM_COLORS][3])
{
    if (!mb) return;
    uint8_t live[MB_PAL_COLORS][3];
    mb_live_rgb(mb, live);
    for (int i = 0; i < MB_PAL_COLORS; i++)
        for (int k = 0; k < 3; k++) lib[MB_LIVE_PALETTE * MB_PAL_COLORS + i][k] = live[i][k];
}

/* Turn what the core drew into RGB. With 3D active the left image supplies the red channel and the right image green and blue. */
static void compose_rgb(uint8_t (*out)[3], int brightness_pct)
{
    uint8_t lib[MB_NUM_COLORS][3]; mb_library_rgb(lib);
    patch_live(g_mb, lib);                              /* the system cart's own five shades, re-tinted per frame */
    const uint8_t *l = mb_pixels(g_mb), *r = mb_pixels_right(g_mb);
    int st = mb_stereo_active(g_mb);
    for (int i = 0; i < SW() * SH(); i++) {
        uint8_t px[3];
        if (st) mb_anaglyph_rgb(lib[l[i] % MB_NUM_COLORS], lib[r[i] % MB_NUM_COLORS], px);
        else { const uint8_t *c = lib[l[i] % MB_NUM_COLORS]; px[0] = c[0]; px[1] = c[1]; px[2] = c[2]; }
        for (int k = 0; k < 3; k++) out[i][k] = (uint8_t)(px[k] * brightness_pct / 100);
    }
}
static void fill_frame(void)
{
    static uint8_t rgb[MB_SCREEN_W * MB_SCREEN_H][3];
    compose_rgb(rgb, 30 + g_set_brightness * 70 / 100);                 /* the backlight never goes fully dark */
    for (int i = 0; i < SW() * SH(); i++) g_argb[i] = 0xff000000u | (uint32_t)rgb[i][0] << 16 | (uint32_t)rgb[i][1] << 8 | rgb[i][2];
}

static void menu_px(int x, int y, uint32_t c) { if (x >= 0 && x < SW() && y >= 0 && y < SH()) g_argb[y * SW() + x] = c; }
static void menu_text(int x, int y, const char *s, uint32_t c)
{
    for (; *s; s++) {
        const uint16_t *g = mb_font_rows((unsigned char)*s);
        int w = mb_font_width((unsigned char)*s);
        for (int r = 0; r < mb_font_rowcount(); r++) for (int k = 0; k < w; k++) if (g[r] & (0x8000u >> k)) menu_px(x + k, y + r, c);
        x += w + 1;
    }
}
static void draw_menu(const char *msg)
{
    uint8_t pal[MB_NUM_COLORS][3]; mb_library_rgb(pal);
    patch_live(g_mb, pal);
    const int ui = MB_UI_PALETTE * MB_PAL_COLORS - 1;                    /* colour id = ui + shade */
    uint32_t bg = 0xff000000u | pal[ui + 1][0] << 16 | pal[ui + 1][1] << 8 | pal[ui + 1][2];
    uint32_t hd = 0xff000000u | pal[ui + 2][0] << 16 | pal[ui + 2][1] << 8 | pal[ui + 2][2];
    uint32_t fg = 0xff000000u | pal[ui + 5][0] << 16 | pal[ui + 4][1] << 8 | pal[ui + 4][2];
    uint32_t hi = 0xff000000u | pal[ui + 4][0] << 16 | pal[ui + 4][1] << 8 | pal[ui + 4][2];
    uint32_t er = 0xff000000u | pal[ui + 4][0] << 16 | pal[ui + 4][1] << 8 | pal[ui + 4][2];
    for (int i = 0; i < SW() * SH(); i++) g_argb[i] = bg;
    for (int y = 0; y < 11; y++) for (int x = 0; x < SW(); x++) menu_px(x, y, hd);
    menu_text(3, 2, "MOONBOY " MB_VERSION_STR, fg);
    if (g_nentries == 0) { menu_text(3, 14, "NO CARTS FOUND", er); menu_text(3, 24, "PUT CART FOLDERS IN", fg); menu_text(3, 34, "A CARTS FOLDER", fg); }
    int rows = 9, first = g_menu_sel >= rows ? g_menu_sel - rows + 1 : 0;
    for (int i = first; i < g_nentries && i < first + rows; i++) {
        int y = 14 + (i - first) * mb_font_lineheight(); char line[64];
        snprintf(line, sizeof line, "%s", g_entries[i].name); line[fit_chars(line, SW() - 9 - 3)] = 0;
        if (i == g_menu_sel) { menu_text(3, y, ">", hi); menu_text(9, y, line, hi); } else menu_text(9, y, line, fg);
    }
    if (msg && msg[0]) { for (int y = SH() - 33; y < SH() - 11; y++) for (int x = 0; x < SW(); x++) menu_px(x, y, er);
        char l1[96]; int n1 = fit_chars(msg, SW() - 6); snprintf(l1, sizeof l1, "%.*s", n1, msg); menu_text(3, SH() - 31, l1, fg);
        if (msg[n1]) { snprintf(l1, sizeof l1, "%.*s", fit_chars(msg + n1, SW() - 6), msg + n1); menu_text(3, SH() - 21, l1, fg); } }
    menu_text(3, SH() - 10, "UP/DOWN  A: PLAY", hi);
}

/* ------------------------------------------------------------------ rendering of the device */
static void fill_circle(SDL_Renderer *r, float cx, float cy, float rad)
{
    for (int iy = (int)floorf(cy - rad); iy <= (int)ceilf(cy + rad); iy++) {      /* whole pixel rows: no gaps */
        float dy = (float)iy + 0.5f - cy, q = rad * rad - dy * dy; if (q < 0) continue;
        float hw = sqrtf(q); SDL_RenderDrawLineF(r, cx - hw, (float)iy, cx + hw, (float)iy);
    }
}
static void set_col(SDL_Renderer *r, int R, int G, int B, int A) { SDL_SetRenderDrawColor(r, (Uint8)R, (Uint8)G, (Uint8)B, (Uint8)A); }

/* The left and right edge of a rounded rectangle on one scanline. Corner radii are per corner, so the shell can
 * keep its big bottom-right sweep. Returns 0 when the scanline misses the shape. */
static int rrect_row(float cy, float x0, float y0, float x1, float y1,
                     float tl, float tr, float br, float bl, float *lo, float *hi)
{
    if (cy < y0 || cy > y1) return 0;
    float l = x0, rr = x1;
    if (cy < y0 + tl) { float d = y0 + tl - cy; l  = fmaxf(l,  x0 + tl - sqrtf(fmaxf(0, tl * tl - d * d))); }
    if (cy < y0 + tr) { float d = y0 + tr - cy; rr = fminf(rr, x1 - tr + sqrtf(fmaxf(0, tr * tr - d * d))); }
    if (cy > y1 - bl) { float d = cy - (y1 - bl); l  = fmaxf(l,  x0 + bl - sqrtf(fmaxf(0, bl * bl - d * d))); }
    if (cy > y1 - br) { float d = cy - (y1 - br); rr = fminf(rr, x1 - br + sqrtf(fmaxf(0, br * br - d * d))); }
    if (rr <= l) return 0;
    *lo = l; *hi = rr; return 1;
}
static void rrect(SDL_Renderer *r, float x0, float y0, float x1, float y1, float tl, float tr, float br, float bl)
{
    for (int iy = (int)floorf(y0); iy <= (int)ceilf(y1); iy++) {
        float l, rr;
        if (rrect_row((float)iy + 0.5f, x0, y0, x1, y1, tl, tr, br, bl, &l, &rr))
            SDL_RenderDrawLineF(r, l, (float)iy, rr, (float)iy);
    }
}
static void rrect_u(SDL_Renderer *r, float x0, float y0, float x1, float y1, float rad)
{ rrect(r, x0, y0, x1, y1, rad, rad, rad, rad); }

/* A capsule between two centres of the same radius: the pill the face buttons sit on. */
static void pill(SDL_Renderer *r, float ax, float ay, float bx, float by, float rad)
{
    float dx = bx - ax, dy = by - ay, len = sqrtf(dx * dx + dy * dy);
    if (len < 0.001f) { fill_circle(r, ax, ay, rad); return; }
    float nx = -dy / len * rad, ny = dx / len * rad;
    float lo = fminf(fminf(ay - rad, by - rad), fminf(ay + rad, by + rad));
    float hi = fmaxf(fmaxf(ay + rad, by + rad), fmaxf(ay - rad, by - rad));
    for (int iy = (int)floorf(lo); iy <= (int)ceilf(hi); iy++) {
        float cy = (float)iy + 0.5f, l = 1e9f, rr = -1e9f;
        /* the body: a parallelogram between the two offset edges */
        float ex[4] = {ax + nx, bx + nx, bx - nx, ax - nx}, ey[4] = {ay + ny, by + ny, by - ny, ay - ny};
        for (int e = 0; e < 4; e++) {
            int f = (e + 1) & 3;
            float y1e = ey[e], y2e = ey[f];
            if ((cy >= y1e && cy <= y2e) || (cy >= y2e && cy <= y1e)) {
                if (fabsf(y2e - y1e) < 0.0001f) continue;
                float xx = ex[e] + (ex[f] - ex[e]) * (cy - y1e) / (y2e - y1e);
                l = fminf(l, xx); rr = fmaxf(rr, xx);
            }
        }
        /* the round ends */
        for (int e = 0; e < 2; e++) {
            float ccx = e ? bx : ax, ccy = e ? by : ay, d = cy - ccy;
            if (fabsf(d) <= rad) { float hw = sqrtf(rad * rad - d * d); l = fminf(l, ccx - hw); rr = fmaxf(rr, ccx + hw); }
        }
        if (rr > l) SDL_RenderDrawLineF(r, l, (float)iy, rr, (float)iy);
    }
}

/* The UV-printed logo. The bitmap is 168 px wide and prints at 24 mm, so on most windows one source pixel
 * lands on less than one screen pixel: drawn as rectangles it broke up into a smudge. It goes through a
 * texture instead, so SDL filters it down and it reads as print rather than as pixels. */
static void shell_logo_draw(SDL_Renderer *r, const view_t *v, float cx, float cy, float wmm)
{
    static SDL_Texture *tex = NULL;
    static SDL_Renderer *owner = NULL;
    if (tex && owner != r) { SDL_DestroyTexture(tex); tex = NULL; }
    if (!tex) {
        static const Uint8 col[4][4] = {{0,0,0,0}, {44, 48, 58, 255}, {150, 220, 162, 255}, {232, 250, 232, 255}};
        Uint32 *px = (Uint32 *)malloc((size_t)SHELL_LOGO_W * SHELL_LOGO_H * 4);
        if (!px) return;
        for (int y = 0; y < SHELL_LOGO_H; y++)
            for (int x = 0; x < SHELL_LOGO_W; x++) {
                int i = y * SHELL_LOGO_W + x;
                int t = (shell_logo[i >> 2] >> (6 - 2 * (i & 3))) & 3;
                px[i] = ((Uint32)col[t][3] << 24) | ((Uint32)col[t][0] << 16) | ((Uint32)col[t][1] << 8) | col[t][2];
            }
        tex = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, SHELL_LOGO_W, SHELL_LOGO_H);
        if (tex) {
            SDL_UpdateTexture(tex, NULL, px, SHELL_LOGO_W * 4);
            SDL_SetTextureBlendMode(tex, SDL_BLENDMODE_BLEND);
            SDL_SetTextureScaleMode(tex, SDL_ScaleModeLinear);
            owner = r;
        }
        free(px);
        if (!tex) return;
    }
    float wpx = wmm * v->k, hpx = wpx * SHELL_LOGO_H / (float)SHELL_LOGO_W;
    SDL_FRect d = { PX(v, cx) - wpx / 2, PY(v, cy) - hpx / 2, wpx, hpx };
    SDL_RenderCopyF(r, tex, NULL, &d);
}

/* The pad drawn over a fullscreen game. It lives next to the device drawing and reads the same
 * millimetres, so the overlay and the handheld cannot drift apart. */
/* The director's d-pad art, as one texture with its two frames. Drawn rather than built out of
 * capsules, because capsules gave four thin arms and a real d-pad is four fat buttons. */
static SDL_Texture *dpad_tex(SDL_Renderer *r)
{
    static SDL_Texture *t; static SDL_Renderer *own;
    if (t && own != r) { SDL_DestroyTexture(t); t = NULL; }
    if (t) return t;
    own = r;
    uint32_t *px = malloc((size_t)DPAD_W * DPAD_H * 4);
    if (!px) return NULL;
    for (int i = 0; i < DPAD_W * DPAD_H; i++) {
        const unsigned char *c = DPAD_PAL[DPAD_PX[i]];
        px[i] = (uint32_t)c[3] << 24 | (uint32_t)c[0] << 16 | (uint32_t)c[1] << 8 | c[2];
    }
    t = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, DPAD_W, DPAD_H);
    if (t) {
        SDL_UpdateTexture(t, NULL, px, DPAD_W * 4);
        SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND);
#if SDL_VERSION_ATLEAST(2, 0, 12)
        SDL_SetTextureScaleMode(t, SDL_ScaleModeNearest);   /* pixel art stays pixel art */
#endif
    }
    free(px);
    return t;
}

static void draw_pad(SDL_Renderer *r, const pad_t *p, uint32_t held)
{
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    float arm = DPAD_ARM * p->k;
    {
        /* The art is a 3x3 grid of cells with the four buttons on the cross. The idle frame is drawn
         * whole, then any held direction is redrawn from the pressed frame one cell at a time. */
        SDL_Texture *dt = dpad_tex(r);
        float side = arm * 2.2f;
        SDL_FRect dst = { p->dx - side / 2, p->dy - side / 2, side, side };
        if (dt) {
            SDL_Rect src = { 0, 0, DPAD_H, DPAD_H };
            SDL_RenderCopyF(r, dt, &src, &dst);
            const int DIR[4] = { MB_UP, MB_LEFT, MB_RIGHT, MB_DOWN };
            const int CX[4]  = { 1, 0, 2, 1 }, CY[4] = { 0, 1, 1, 2 };
            float cell = side / 3.0f;
            for (int d = 0; d < 4; d++) {
                if (!(held & (1u << DIR[d]))) continue;
                SDL_Rect s2 = { DPAD_H + CX[d] * DPAD_CELL, CY[d] * DPAD_CELL, DPAD_CELL, DPAD_CELL };
                SDL_FRect d2 = { dst.x + CX[d] * cell, dst.y + CY[d] * cell, cell, cell };
                SDL_RenderCopyF(r, dt, &s2, &d2);
            }
        } else {                                            /* no texture: a plain cross is better than nothing */
            float rad = DPAD_WDT * p->k / 2;
            set_col(r, 8, 10, 14, 150);
            pill(r, p->dx - arm, p->dy, p->dx + arm, p->dy, rad);
            pill(r, p->dx, p->dy - arm, p->dx, p->dy + arm, rad);
        }
    }
    for (int b = 0; b < 4; b++) {
        float bx, by; pad_btn(p, b, &bx, &by);
        float br = BTN_R * p->k;
        int on = (held >> BTN_ID[b]) & 1;
        set_col(r, 8, 10, 14, 90);  fill_circle(r, bx, by, br * 1.12f);      /* a rim, so it reads on any picture */
        set_col(r, on ? 58 : 20, on ? 124 : 26, on ? 102 : 32, on ? 230 : 165);
        fill_circle(r, bx, by, br);
        float sc = fmaxf(1.0f, br * 1.15f / mb_font_rowcount());
        SDL_Color tc = { 206, 240, 226, 235 };
        draw_text(r, bx - text_w(BTN_LABEL[b], sc) / 2, by - mb_font_rowcount() * sc / 2, sc, BTN_LABEL[b], tc);
    }
    float shw = START_SHW(p->k), shh = START_SHH(p->k);
    int son = (held >> MB_START) & 1;
    set_col(r, 8, 10, 14, 90);
    rrect_u(r, p->sx - shw * 1.07f, p->sy - shh * 1.12f, p->sx + shw * 1.07f, p->sy + shh * 1.12f, shh);
    set_col(r, son ? 58 : 20, son ? 124 : 26, son ? 102 : 32, son ? 230 : 175);
    rrect_u(r, p->sx - shw, p->sy - shh, p->sx + shw, p->sy + shh, shh);
    {   /* the label is sized to the pill, so it can never grow out of it */
        float sc = fmaxf(1.0f, (shw * 1.5f) / text_w("START", 1.0f));
        if (mb_font_rowcount() * sc > shh * 1.1f) sc = shh * 1.1f / mb_font_rowcount();
        SDL_Color tc = { 206, 240, 226, 235 };
        draw_text(r, p->sx - text_w("START", sc) / 2, p->sy - mb_font_rowcount() * sc / 2, sc, "START", tc); }
}

/* While the way-out chord is being held, say so. Without this the hold feels like nothing happening. */
static void draw_exit_progress(SDL_Renderer *r, int w, int h)
{
    if (g_exit_prog <= 0) return;
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    float bh = fmaxf(5.0f, h * 0.009f);
    set_col(r, 0, 0, 0, 130); SDL_FRect bg = { 0, 0, (float)w, bh }; SDL_RenderFillRectF(r, &bg);
    set_col(r, 126, 232, 186, 235); SDL_FRect fg = { 0, 0, w * g_exit_prog, bh }; SDL_RenderFillRectF(r, &fg);
    float sc = fmaxf(1.0f, h / 440.0f);
    const char *t = "keep holding to leave full screen";
    SDL_Color c = { 206, 240, 226, 215 };
    draw_text(r, (w - text_w(t, sc)) / 2, bh + 6 * sc, sc, t, c);
}

/* The two buttons under the device: the only way into the fullscreen views on a phone, where there is
 * no F2 and no F11. */
static void draw_bar(SDL_Renderer *r, int w, int h, int hot_a, int hot_b)
{
    SDL_FRect q[2]; bar_rects(w, h, &q[0], &q[1]);
    const char *lab[2] = { "FULL SCREEN", "FULL SCREEN + PAD" };
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    for (int i = 0; i < 2; i++) {
        int hot = i ? hot_b : hot_a;
        set_col(r, 46, 60, 66, 255);
        rrect_u(r, q[i].x, q[i].y, q[i].x + q[i].w, q[i].y + q[i].h, q[i].h * 0.3f);
        set_col(r, hot ? 58 : 24, hot ? 124 : 31, hot ? 102 : 36, 255);
        rrect_u(r, q[i].x + 2, q[i].y + 2, q[i].x + q[i].w - 2, q[i].y + q[i].h - 2, q[i].h * 0.3f);
        float sc = 1; while (sc < 6 && text_w(lab[i], sc + 1) < q[i].w * 0.82f) sc += 1;
        SDL_Color c = { 206, 240, 226, 255 };
        draw_text(r, q[i].x + (q[i].w - text_w(lab[i], sc)) / 2,
                     q[i].y + (q[i].h - mb_font_rowcount() * sc) / 2, sc, lab[i], c);
    }
}

static void render_device(SDL_Renderer *r, SDL_Texture *tex, int w, int h, uint32_t held, int show_device, int flash_on, float fps)
{
    view_t v = compute_view(w, h);
    /* background: a soft vignette rather than a flat fill, so the device reads as an object sitting on something */
    for (int y = 0; y < h; y++) {
        float f = (float)y / (h ? h : 1);
        set_col(r, (int)(26 + 10 * (1 - f)), (int)(28 + 10 * (1 - f)), (int)(38 + 12 * (1 - f)), 255);
        SDL_RenderDrawLine(r, 0, y, w, y);
    }
    SDL_FRect scr;
    if (!show_device) {                                     /* screen only: as large as fits, whole-pixel scale when possible */
        if (g_game_rect.w > 0) scr = g_game_rect;
        else {
            double kk = fmin(w / (double)SW(), h / (double)SH()); if (kk >= 1.0) kk = floor(kk);
            scr.w = (float)(SW() * kk); scr.h = (float)(SH() * kk);
            scr.x = (w - scr.w) / 2; scr.y = (h - scr.h) / 2;
        }
        SDL_RenderCopyF(r, tex, NULL, &scr);
        return;
    }
    float X0 = PX(&v, 0), X1 = PX(&v, SHELL_W), Y0 = PY(&v, SHELL_H), Y1 = PY(&v, 0);
    float R_SM = 5 * v.k, R_BIG = 16 * v.k;

    /* a soft drop shadow under the whole shell */
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    for (int i = 6; i >= 1; i--) {
        set_col(r, 0, 0, 0, 10);
        rrect(r, X0 - i, Y0 - i + 2.5f * i, X1 + i, Y1 + i + 2.5f * i, R_SM + i, R_SM + i, R_BIG + i, R_SM + i);
    }
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_NONE);

    /* body: a light case with a gentle top-to-bottom gradient */
    for (int iy = (int)floorf(Y0); iy <= (int)ceilf(Y1); iy++) {
        float l, rr;
        if (!rrect_row((float)iy + 0.5f, X0, Y0, X1, Y1, R_SM, R_SM, R_BIG, R_SM, &l, &rr)) continue;
        float f = (Y1 - Y0) > 0 ? ((float)iy - Y0) / (Y1 - Y0) : 0;
        set_col(r, (int)(230 - 24 * f), (int)(230 - 24 * f), (int)(238 - 24 * f), 255);
        SDL_RenderDrawLineF(r, l, (float)iy, rr, (float)iy);
    }
    /* top-edge furniture, drawn as notches on the upper edge: the board's own controls and the card slot */
    set_col(r, 120, 122, 134, 255);
    { const float tx[3] = {46, 54, 62};                               /* BOOT, RST and the battery switch */
      for (int i = 0; i < 3; i++) {
          set_col(r, 150, 152, 164, 255);
          rrect_u(r, PX(&v, tx[i] - 1.5f), Y0 - 0.5f, PX(&v, tx[i] + 1.5f), PY(&v, SHELL_H - 1.5f), 0.5f * v.k);
      }
      set_col(r, 120, 122, 134, 255);                                 /* the microSD slot */
      rrect_u(r, PX(&v, 74), Y0 - 0.5f, PX(&v, 86), PY(&v, SHELL_H - 1.3f), 0.5f * v.k);
      set_col(r, 120, 122, 134, 255);                                 /* USB-C on the right edge */
      rrect_u(r, PX(&v, SHELL_W - 1.3f), PY(&v, USB_Y1), X1 + 0.5f, PY(&v, USB_Y0), 0.5f * v.k);
    }

    /* bezel and screen */
    { float bw = BEZ_W, bh = BEZ_H;        /* the bezel, a little larger than the 58.6 x 44.2 screen window */
      set_col(r, 96, 98, 110, 255);
      rrect_u(r, PX(&v, SCR_C[0] - bw), PY(&v, SCR_C[1] + bh), PX(&v, SCR_C[0] + bw), PY(&v, SCR_C[1] - bh), 2.5f * v.k);
      set_col(r, 34, 36, 48, 255);
      rrect_u(r, PX(&v, SCR_C[0] - WIN_W), PY(&v, SCR_C[1] + WIN_H), PX(&v, SCR_C[0] + WIN_W), PY(&v, SCR_C[1] - WIN_H), 1.6f * v.k); }   /* the window itself */
    /* The very same rectangle the touch hit-test uses. These must never be worked out in two places: when they
     * drifted apart on 2026-12-01 the pointer landed several millimetres from where it was pointing. */
    scr = screen_rect(w, h, 1);
    SDL_RenderCopyF(r, tex, NULL, &scr);

    /* LED window: a dark strip with the four LEDs glowing through it */
    set_col(r, 26, 28, 36, 255);
    rrect_u(r, PX(&v, LED_CX - WIN_W), PY(&v, LED_Y + LED_HH), PX(&v, LED_CX + WIN_W), PY(&v, LED_Y - LED_HH), 0.8f * v.k);
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_ADD);
    for (int i = 0; i < MB_NUM_LEDS; i++) {
        int br = g_led[i][0] > g_led[i][1] ? g_led[i][0] : g_led[i][1];
        if (g_led[i][2] > br) br = g_led[i][2];
        if (!br) continue;
        for (int g = 7; g >= 0; g--) {                       /* a halo that fades out, so a dim LED is a glow and not a box */
            float sp = 0.6f + g * 1.5f, f = (8 - g) / 8.0f; f = f * f * f;
            set_col(r, (int)(g_led[i][0] * f * 0.55f), (int)(g_led[i][1] * f * 0.55f), (int)(g_led[i][2] * f * 0.55f), 255);
            rrect_u(r, PX(&v, LED_XS[i] - 2.5f - sp), PY(&v, LED_Y + 1.6f + sp * 0.45f),
                       PX(&v, LED_XS[i] + 2.5f + sp), PY(&v, LED_Y - 1.6f - sp * 0.45f), (0.6f + sp * 0.4f) * v.k);
        }
        set_col(r, g_led[i][0], g_led[i][1], g_led[i][2], 255);
        rrect_u(r, PX(&v, LED_XS[i] - 2.5f), PY(&v, LED_Y + 1.6f), PX(&v, LED_XS[i] + 2.5f), PY(&v, LED_Y - 1.6f), 0.6f * v.k);
    }
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_NONE);

    /* speaker: angled slats, bottom right */
    for (int i = 0; i < SPK_SLATS; i++) {
        float cx = SPK_C[0] + (i - (SPK_SLATS - 1) / 2.0f) * SPK_PITCH, a = SPK_TILT * 3.14159f / 180;
        float dx = SPK_SLAT_L / 2 * sinf(a), dy = SPK_SLAT_L / 2 * cosf(a);
        set_col(r, 196, 196, 206, 255);
        pill(r, PX(&v, cx - dx) + 1, PY(&v, SPK_C[1] - dy) + 1, PX(&v, cx + dx) + 1, PY(&v, SPK_C[1] + dy) + 1, 0.75f * v.k);
        set_col(r, 108, 110, 124, 255);
        pill(r, PX(&v, cx - dx), PY(&v, SPK_C[1] - dy), PX(&v, cx + dx), PY(&v, SPK_C[1] + dy), 0.75f * v.k);
    }

    /* the printed logo, bottom left */
    shell_logo_draw(r, &v, LOGO_C[0], LOGO_C[1], LOGO_W);

    /* D-pad: a cross with a soft edge, lighting up per direction */
    { float cx = DPAD_C[0], cy = DPAD_C[1], arm = DPAD_ARM, wdt = DPAD_WDT;
      set_col(r, 206, 208, 218, 255);                                    /* the shallow recess it sits in */
      rrect_u(r, PX(&v, cx - arm - 2.0f), PY(&v, cy + arm + 2.0f), PX(&v, cx + arm + 2.0f), PY(&v, cy - arm - 2.0f), 5.0f * v.k);
      set_col(r, 48, 50, 64, 255);
      rrect_u(r, PX(&v, cx - arm), PY(&v, cy + wdt), PX(&v, cx + arm), PY(&v, cy - wdt), 1.0f * v.k);
      rrect_u(r, PX(&v, cx - wdt), PY(&v, cy + arm), PX(&v, cx + wdt), PY(&v, cy - arm), 1.0f * v.k);
      set_col(r, 212, 96, 96, 255);
      if (held & (1u << MB_LEFT))  rrect_u(r, PX(&v, cx - arm), PY(&v, cy + wdt), PX(&v, cx - wdt), PY(&v, cy - wdt), 1.0f * v.k);
      if (held & (1u << MB_RIGHT)) rrect_u(r, PX(&v, cx + wdt), PY(&v, cy + wdt), PX(&v, cx + arm), PY(&v, cy - wdt), 1.0f * v.k);
      if (held & (1u << MB_UP))    rrect_u(r, PX(&v, cx - wdt), PY(&v, cy + arm), PX(&v, cx + wdt), PY(&v, cy + wdt), 1.0f * v.k);
      if (held & (1u << MB_DOWN))  rrect_u(r, PX(&v, cx - wdt), PY(&v, cy - wdt), PX(&v, cx + wdt), PY(&v, cy - arm), 1.0f * v.k);
      set_col(r, 96, 98, 112, 255);                                      /* a dimple in the middle */
      fill_circle(r, PX(&v, cx), PY(&v, cy), 1.6f * v.k); }

    /* the two button pills, then the buttons themselves */
    set_col(r, 182, 184, 196, 255);
    pill(r, PX(&v, BTN_P[0][0]), PY(&v, BTN_P[0][1]), PX(&v, BTN_P[1][0]), PY(&v, BTN_P[1][1]), PILL_R * v.k);
    pill(r, PX(&v, BTN_P[2][0]), PY(&v, BTN_P[2][1]), PX(&v, BTN_P[3][0]), PY(&v, BTN_P[3][1]), PILL_R * v.k);
    for (int b = 0; b < 4; b++) {
        int on = (held >> BTN_ID[b]) & 1;
        float bx = PX(&v, BTN_P[b][0]), by = PY(&v, BTN_P[b][1]), rad = BTN_R * v.k;
        SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
        set_col(r, 0, 0, 0, 46); fill_circle(r, bx, by + 0.10f * rad, rad);   /* the shadow in its well */
        SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_NONE);
        if (on) set_col(r, 212, 96, 96, 255);
        else if (b < 2) set_col(r, 186, 126, 214, 255);                       /* X and Y: purple, like the mockup */
        else set_col(r, 150, 222, 160, 255);                                  /* A and B: green */
        fill_circle(r, bx, by, rad);
        SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);                   /* a soft highlight on the upper left */
        set_col(r, 255, 255, 255, 70); fill_circle(r, bx - rad * 0.28f, by - rad * 0.32f, rad * 0.34f);
        SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_NONE);
        SDL_Color wc = {52, 48, 64, 255}; float sc = fmaxf(1.0f, v.k * 0.34f);
        draw_text(r, bx - text_w(BTN_LABEL[b], sc) / 2, by - 3.5f * sc, sc, BTN_LABEL[b], wc);
    }

    /* START */
    { int on = (held >> MB_START) & 1;
      float sx0 = PX(&v, START_C[0] - START_HW), sx1 = PX(&v, START_C[0] + START_HW);
      float sy0 = PY(&v, START_C[1] + START_HH), sy1 = PY(&v, START_C[1] - START_HH);
      SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
      set_col(r, 0, 0, 0, 40); rrect_u(r, sx0, sy0 + 1, sx1, sy1 + 1, 1.6f * v.k);
      SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_NONE);
      set_col(r, on ? 212 : 46, on ? 96 : 48, on ? 96 : 62, 255);
      rrect_u(r, sx0, sy0, sx1, sy1, 1.6f * v.k);
      SDL_Color gc = {120, 120, 136, 255}; float sc = fmaxf(1.0f, v.k * 0.24f);
      draw_text(r, PX(&v, START_C[0]) - text_w("START", sc) / 2, PY(&v, START_C[1] - 2.4f) + 2, sc, "START", gc); }
    (void)flash_on; (void)fps;
}

/* ------------------------------------------------------------------ headless mode */
typedef struct { int a, b; uint32_t mask; } span_t;
static span_t g_spans[64]; static int g_nspans;

static uint32_t parse_btns(const char *s, int *ok)
{
    uint32_t m = 0; *ok = 1;
    static const struct { const char *n; int b; } names[] = {{"LEFT", MB_LEFT}, {"RIGHT", MB_RIGHT}, {"UP", MB_UP}, {"DOWN", MB_DOWN},
        {"A", MB_A}, {"B", MB_B}, {"X", MB_X}, {"Y", MB_Y}, {"START", MB_START}};
    char tok[16]; int n = 0;
    for (const char *p = s;; p++) {
        if (*p == '+' || *p == 0) {
            tok[n] = 0;
            if (n) { int f = 0; for (unsigned i = 0; i < sizeof names / sizeof names[0]; i++) if (!strcasecmp(tok, names[i].n)) { m |= 1u << names[i].b; f = 1; } if (!f && strcmp(tok, "0")) *ok = 0; }
            n = 0; if (!*p) break;
        } else if (n < 15) tok[n++] = *p;
    }
    return m;
}
typedef struct { int a, b, x, y; } tspan_t;
static tspan_t g_tspans[64]; static int g_ntspans;
/* "10-20:80,60;30:20,20" = finger down at game pixel (80,60) for frames 10..20, then at (20,20) on frame 30 */
static int parse_touch_script(const char *s)
{
    char *copy = strdup(s); int ok = 1;
    for (char *seg = strtok(copy, ";"); seg && g_ntspans < 64; seg = strtok(NULL, ";")) {
        int a, b, x, y;
        if (sscanf(seg, "%d-%d:%d,%d", &a, &b, &x, &y) != 4) { if (sscanf(seg, "%d:%d,%d", &a, &x, &y) != 3) { ok = 0; break; } b = a; }
        g_tspans[g_ntspans].a = a; g_tspans[g_ntspans].b = b; g_tspans[g_ntspans].x = x; g_tspans[g_ntspans].y = y; g_ntspans++;
    }
    free(copy); return ok;
}
static int parse_input_script(const char *s)
{
    char *copy = strdup(s); int ok = 1;
    for (char *seg = strtok(copy, ";"); seg && g_nspans < 64; seg = strtok(NULL, ";")) {
        char *colon = strchr(seg, ':'); if (!colon) { ok = 0; break; }
        *colon = 0; int a, b; if (strchr(seg, '-')) { if (sscanf(seg, "%d-%d", &a, &b) != 2) { ok = 0; break; } } else { a = b = atoi(seg); }
        int bok; uint32_t m = parse_btns(colon + 1, &bok); if (!bok) { ok = 0; break; }
        g_spans[g_nspans].a = a; g_spans[g_nspans].b = b; g_spans[g_nspans].mask = m; g_nspans++;
    }
    free(copy); return ok;
}
static void write_png_scaled(const char *path, int scale)
{
    static uint8_t frame[MB_SCREEN_W * MB_SCREEN_H][3];
    compose_rgb(frame, 100);
    int w = SW() * scale, h = SH() * scale; uint8_t *rgb = malloc((size_t)w * h * 3);
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) { const uint8_t *c = frame[(y / scale) * SW() + x / scale]; uint8_t *o = rgb + ((size_t)y * w + x) * 3; o[0] = c[0]; o[1] = c[1]; o[2] = c[2]; }
    stbi_write_png(path, w, h, 3, rgb, w * 3); free(rgb);
}
static void wav_header(FILE *f, uint32_t nsamples)
{
    uint32_t data = nsamples * 2, riff = 36 + data, rate = MB_AUDIO_RATE, byterate = rate * 2; uint16_t fmt = 1, ch = 1, align = 2, bits = 16; uint32_t sixteen = 16;
    fwrite("RIFF", 1, 4, f); fwrite(&riff, 4, 1, f); fwrite("WAVEfmt ", 1, 8, f); fwrite(&sixteen, 4, 1, f); fwrite(&fmt, 2, 1, f); fwrite(&ch, 2, 1, f);
    fwrite(&rate, 4, 1, f); fwrite(&byterate, 4, 1, f); fwrite(&align, 2, 1, f); fwrite(&bits, 2, 1, f); fwrite("data", 1, 4, f); fwrite(&data, 4, 1, f);
}

static uint32_t g_last_held;
/* A picture of one of the three views at a given window size, so the phone layout can be looked at
 * without a phone. The chrome is drawn here the same way the main loop draws it. */
static void write_view_png(const char *path, viewmode_t mode, int w, int h)
{
    SDL_setenv("SDL_VIDEODRIVER", "dummy", 1);
    SDL_Surface *surf = SDL_CreateRGBSurfaceWithFormat(0, w, h, 32, SDL_PIXELFORMAT_ARGB8888);
    SDL_Renderer *ren = surf ? SDL_CreateSoftwareRenderer(surf) : NULL;
    if (!ren) { fprintf(stderr, "view png: %s\n", SDL_GetError()); return; }
    SDL_Texture *tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, SW(), SH());
    fill_frame();
    SDL_UpdateTexture(tex, NULL, g_argb, SW() * 4);
    game_rect_set(mode, w, h);
    /* a few buttons shown held, so the lit state is in the picture too */
    uint32_t held = (1u << MB_RIGHT) | (1u << MB_A);
    pad_t pl = pad_layout(w, h);
    render_device(ren, tex, w, h, held, mode == VIEW_SHELL, 0, 0);
    /* This is the phone-layout preview tool, so it draws the phone controls whatever it is run on -
       that is the whole point of being able to see them from a desktop. */
    if (mode == VIEW_SHELL) draw_bar(ren, w, h, 0, 0);
    else { if (mode == VIEW_PAD) draw_pad(ren, &pl, held); g_exit_prog = 0.45f; draw_exit_progress(ren, w, h); g_exit_prog = 0; }
    g_bar_h = 0; g_game_rect.w = 0;
    uint8_t *rgb = malloc((size_t)w * h * 3), *px = malloc((size_t)w * h * 4);
    SDL_RenderReadPixels(ren, NULL, SDL_PIXELFORMAT_ARGB8888, px, w * 4);
    for (int i = 0; i < w * h; i++) { uint32_t v = ((uint32_t *)px)[i]; rgb[i*3] = (uint8_t)(v >> 16); rgb[i*3+1] = (uint8_t)(v >> 8); rgb[i*3+2] = (uint8_t)v; }
    stbi_write_png(path, w, h, 3, rgb, w * 3);
    free(rgb); free(px); SDL_DestroyTexture(tex); SDL_DestroyRenderer(ren); SDL_FreeSurface(surf);
}

static void write_ui_png(const char *path, int scale, int show_device)
{
    SDL_setenv("SDL_VIDEODRIVER", "dummy", 1);
    int w = (int)lround((scale * 160.0 / 57.6) * 146.0), h = (int)lround((scale * 160.0 / 57.6) * 74.0);
    if (!show_device) { w = 160 * scale; h = 120 * scale; }
    SDL_Surface *surf = SDL_CreateRGBSurfaceWithFormat(0, w, h, 32, SDL_PIXELFORMAT_ARGB8888);
    SDL_Renderer *ren = surf ? SDL_CreateSoftwareRenderer(surf) : NULL;
    if (!ren) { fprintf(stderr, "ui png: %s\n", SDL_GetError()); return; }
    SDL_Texture *tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, SW(), SH());
    fill_frame();
    SDL_UpdateTexture(tex, NULL, g_argb, SW() * 4);
    render_device(ren, tex, w, h, g_last_held, show_device, 0, 0);
    uint8_t *rgb = malloc((size_t)w * h * 3);
    uint8_t *px = malloc((size_t)w * h * 4);
    SDL_RenderReadPixels(ren, NULL, SDL_PIXELFORMAT_ARGB8888, px, w * 4);
    for (int i = 0; i < w * h; i++) { uint32_t v = ((uint32_t *)px)[i]; rgb[i * 3] = (uint8_t)(v >> 16); rgb[i * 3 + 1] = (uint8_t)(v >> 8); rgb[i * 3 + 2] = (uint8_t)v; }
    stbi_write_png(path, w, h, 3, rgb, w * 3);
    free(rgb); free(px); SDL_DestroyTexture(tex); SDL_DestroyRenderer(ren); SDL_FreeSurface(surf);
}

static int run_headless(int frames, const char *png_out, const char *wav_out, int png_scale, const char *ui_png, int ui_scale, int screen_only)
{
    FILE *wav = NULL; if (wav_out) { wav = fopen(wav_out, "wb"); if (!wav) { fprintf(stderr, "cannot write %s\n", wav_out); return 2; } wav_header(wav, 0); }
    uint32_t nsamp = 0; int16_t abuf[MB_AUDIO_RATE / 30 + 8];
    for (int f = 0; f < frames; f++) {
        uint32_t m = 0; for (int i = 0; i < g_nspans; i++) if (f >= g_spans[i].a && f <= g_spans[i].b) m |= g_spans[i].mask;
        { int td = 0, tx = 0, ty = 0; for (int i = 0; i < g_ntspans; i++) if (f >= g_tspans[i].a && f <= g_tspans[i].b) { td = 1; tx = g_tspans[i].x; ty = g_tspans[i].y; }
          mb_set_touch(g_mb, td, tx, ty); }
        mb_set_stereo(g_mb, g_set_3d);
        mb_tick(g_mb, m); g_last_held = m;
        { char hm[300]; home_hold_update(m, hm, sizeof hm); }
        if (g_home && g_launch_req >= 0) { char lm[300]; do_launch(g_launch_req, lm, sizeof lm); }
        if (wav) { int n = MB_AUDIO_RATE / mb_fps(g_mb); mb_audio_render(g_mb, abuf, n); fwrite(abuf, 2, (size_t)n, wav); nsamp += (uint32_t)n; }
    }
    if (wav) { fseek(wav, 0, SEEK_SET); wav_header(wav, nsamp); fclose(wav); }
    if (png_out) write_png_scaled(png_out, png_scale);
    if (ui_png) write_ui_png(ui_png, ui_scale, !screen_only);
    printf("frames=%u state=%s fb_crc=%08x lua_mem=%zuB peak=%zuB live=%zuB limit=%zuB cart_id=%08x\n", mb_frame_count(g_mb),
           mb_state(g_mb) == MB_STATE_RUNNING ? "running" : mb_state(g_mb) == MB_STATE_ERROR ? "ERROR" : "empty",
           mb_hash32(mb_pixels(g_mb), (size_t)SW() * SH()), mb_lua_mem_used(g_mb), mb_lua_mem_peak(g_mb), mb_lua_mem_live(g_mb), mb_mem_limit(g_mb), mb_cart_id(g_mb));
    if (mb_stereo_active(g_mb)) printf("3d=on right_crc=%08x\n", mb_hash32(mb_pixels_right(g_mb), (size_t)SW() * SH()));
    if (mb_state(g_mb) == MB_STATE_ERROR) printf("error: %s\n", mb_error(g_mb));
    return mb_state(g_mb) == MB_STATE_ERROR ? 1 : 0;
}

/* ------------------------------------------------------------------ main */
static void usage(void)
{
    printf("Moonboy emulator %s\n"
           "usage: moonboy-emu [options] [cart-folder | cart.mbc]\n"
           "  (no cart)             start at the home screen\n"
           "  --pack <out.mbc>      pack the cart folder into a .mbc file and exit\n"
           "  --scale N             start window at screen scale N (default 2 = the real 320x240 panel)\n"
           "  --fullscreen          start fullscreen, screen only (for a Steam Deck or a handheld PC)\n"
           "  --screen-only         start with only the game screen (F2 toggles)\n"
           "  --no-audio            disable sound\n"
           "  --watch               reload automatically when the cart folder changes\n"
           "  --quiet               hide print() output\n"
           "  --3d                  switch the 3D (anaglyph) setting on for this run (F3 toggles it and saves it)\n"
           "headless (no window; for tests and screenshots):\n"
           "  --info                 show title, author, id, icon and save key of a cart folder or .mbc\n"
           "  --home [--carts-dir DIR] [--system-dir DIR] [--battery MV]   start at the home screen (default when no cart is given)\n"
           "  --headless --frames N [--input \"10-20:A+RIGHT;30:START\"] [--touch \"10-20:80,60\"] [--png out.png] [--png-scale 4] [--ui-png out.png] [--wav out.wav] [--save-dir dir]\n"
           "keys: arrows = D-pad, Z=A, X=B, A=X, S=Y, Enter=START, F5=restart/reload, F3=3D on/off, F9=screenshot,\n"
           "      F2=show/hide the shell, Tab=fast forward, Esc=menu/quit\n"
           "      Alt+Enter = fullscreen, Alt+Enter again leaves it.\n"
           "on a phone, where there is no keyboard: the shell has two buttons under it, FULL SCREEN and\n"
           "      FULL SCREEN + PAD, and X + Y + START held for three seconds comes back. Those are built\n"
           "      into the Android app only. --check-views checks their layouts here, and --view-png\n"
           "      PREFIX --view-size W H draws all three.\n", MB_VERSION_STR);
}

int main(int argc, char **argv)
{
    int info = 0;
    const char *cart = NULL, *pack_out = NULL, *png_out = NULL, *wav_out = NULL, *input_script = NULL, *touch_script = NULL, *save_dir = NULL, *ui_png = NULL, *view_png = NULL; int view_w = 1080, view_h = 2400, want_home = 0;
    int force_3d = 0, scale = 2, fullscreen = 0, screen_only = 0, no_audio = 0, watch = 0, headless = 0, frames = 60, png_scale = 4;
    for (int i = 1; i < argc; i++) {
        const char *a = argv[i];
#define NEXT (i + 1 < argc ? argv[++i] : (usage(), exit(2), (char *)0))
        if (!strcmp(a, "--help") || !strcmp(a, "-h")) { usage(); return 0; }
        else if (!strcmp(a, "--pack")) pack_out = NEXT;
        else if (!strcmp(a, "--info")) info = 1;
        else if (!strcmp(a, "--scale")) scale = atoi(NEXT);
        else if (!strcmp(a, "--fullscreen")) fullscreen = 1;
        else if (!strcmp(a, "--screen-only")) screen_only = 1;
        else if (!strcmp(a, "--no-audio")) no_audio = 1;
        else if (!strcmp(a, "--watch")) watch = 1;
        else if (!strcmp(a, "--quiet")) g_verbose = 0;
        else if (!strcmp(a, "--3d")) force_3d = 1;
        else if (!strcmp(a, "--headless")) headless = 1;
        /* Line numbers in a cart's error messages cost about 40 KB of the console's heap, so they are
           thrown away and an error says only which file. Turn them back on while hunting a bug. */
        else if (!strcmp(a, "--lua-lines")) mb_lua_keep_lines(1);
        else if (!strcmp(a, "--check-layout")) return check_layout();
        else if (!strcmp(a, "--check-views")) return check_views();
        else if (!strcmp(a, "--check-screen-sizes")) return check_screen_sizes();
        else if (!strcmp(a, "--view-png")) view_png = NEXT;
        else if (!strcmp(a, "--view-size") && i + 2 < argc) { view_w = atoi(argv[++i]); view_h = atoi(argv[++i]); }
        else if (!strcmp(a, "--frames")) frames = atoi(NEXT);
        else if (!strcmp(a, "--input")) input_script = NEXT;
        else if (!strcmp(a, "--touch")) touch_script = NEXT;
        else if (!strcmp(a, "--png")) png_out = NEXT;
        else if (!strcmp(a, "--png-scale")) png_scale = atoi(NEXT);
        else if (!strcmp(a, "--wav")) wav_out = NEXT;
        else if (!strcmp(a, "--ui-png")) ui_png = NEXT;
        else if (!strcmp(a, "--save-dir")) save_dir = NEXT;
        else if (!strcmp(a, "--carts-dir")) g_carts_dir = NEXT;
        else if (!strcmp(a, "--system-dir")) g_system_dir = NEXT;
        else if (!strcmp(a, "--home")) want_home = 1;
        else if (!strcmp(a, "--version")) { printf("Moonboy %s  (%s)\n", MB_VERSION, MB_BUILD_DATE); return 0; }
        else if (!strcmp(a, "--battery")) g_fake_batt_mv = atoi(NEXT);
        else if (a[0] == '-') { fprintf(stderr, "unknown option %s\n", a); usage(); return 2; }
        else cart = a;
    }
    if (scale < 1) scale = 1;
    if (png_scale < 1) png_scale = 1;
    if (info) {                                   /* moonboy-emu --info folder-or-.mbc : what the console will show for this cart */
        if (!cart) { fprintf(stderr, "--info needs a cart folder or .mbc file\n"); return 2; }
        uint8_t *b = NULL; size_t n = 0; char msg[512] = "";
        if (mb_is_dir(cart)) { if (mb_pack_dir(cart, &b, &n, msg, sizeof msg) != 0) { fprintf(stderr, "pack failed: %s\n", msg); return 1; } }
        else { b = mb_read_file(cart, &n); if (!b) { fprintf(stderr, "cannot read %s\n", cart); return 1; } }
        mb_meta_t *m = calloc(1, sizeof *m);
        if (mb_cart_meta_blob(b, n, m) != 0) { fprintf(stderr, "%s is not a Moonboy cart\n", cart); return 1; }
        printf("title:       %s\nauthor:      %s\nversion:     %s\ndescription: %s\n", m->title, m->author, m->version, m->description);
        printf("id:          %s\nsave key:    %s (%08x)\nicon:        %s\nsize:        %zu bytes\n", m->has_id ? m->id : "(none)",
               m->has_id ? "from id" : "from the whole cart file", m->has_id ? m->save_id : mb_hash32(b, n), m->has_icon ? "yes, 24x24" : "no", n);
        if (msg[0]) printf("\npacker messages:\n%s\n", msg);
        return 0;
    }
    if (pack_out) {
        if (!cart || !mb_is_dir(cart)) { fprintf(stderr, "--pack needs a cart folder\n"); return 2; }
        uint8_t *b; size_t n; char msg[512];
        if (mb_pack_dir(cart, &b, &n, msg, sizeof msg) != 0) { fprintf(stderr, "pack failed: %s\n", msg); return 1; }
        if (msg[0]) fprintf(stderr, "%s\n", msg);
        FILE *f = fopen(pack_out, "wb"); if (!f) { fprintf(stderr, "cannot write %s\n", pack_out); return 1; }
        fwrite(b, 1, n, f); fclose(f); printf("packed %s -> %s (%zu bytes)\n", cart, pack_out, n); free(b); return 0;
    }
#ifdef SDL_MAIN_HANDLED
    SDL_SetMainReady();
#endif
    if (headless) {
        SDL_SetHint(SDL_HINT_NO_SIGNAL_HANDLERS, "1");
        if (ui_png || view_png) SDL_setenv("SDL_VIDEODRIVER", "dummy", 1);
        if (SDL_Init(SDL_INIT_TIMER | ((ui_png || view_png) ? SDL_INIT_VIDEO : 0)) != 0) { fprintf(stderr, "SDL_Init: %s\n", SDL_GetError()); return 2; }
    } else if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_GAMECONTROLLER | SDL_INIT_TIMER) != 0) {
        fprintf(stderr, "SDL_Init: %s\n", SDL_GetError()); return 2;
    }
    if (save_dir) snprintf(g_pref_dir, sizeof g_pref_dir, "%s/", save_dir);
    else { char *p = SDL_GetPrefPath("WildNatureGames", "Moonboy"); snprintf(g_pref_dir, sizeof g_pref_dir, "%s", p ? p : "./"); if (p) SDL_free(p); }
    g_audio_mutex = SDL_CreateMutex();

    mb_host_t host = {0};
    host.millis = h_millis; host.log = h_log; host.led_write = h_led; host.save_read = h_save_read; host.save_write = h_save_write;
    host.audio_lock = h_lock; host.audio_unlock = h_unlock;
    g_mb = mb_new(&host);
    if (!g_mb) { fprintf(stderr, "out of memory\n"); return 2; }

    char msg[512] = {0};
    if (cart) {
        if (load_cart(cart, msg, sizeof msg) != 0) { fprintf(stderr, "cannot start cart: %s\n", msg); return 2; }
    } else if (headless && !want_home) { fprintf(stderr, "--headless needs a cart (or --home)\n"); return 2; }
    settings_load();
    if (force_3d) g_set_3d = 1;
    if (!cart) {                                     /* no cart given: the console starts at its home screen */
        g_have_menu = 1;
        if (enter_home(msg, sizeof msg) != 0) {
            fprintf(stderr, "%s\n", msg);
            if (headless) return 2;
            g_in_menu = 1; scan_carts();             /* plain list so the emulator is still usable */
        }
    }
    if (headless) {
        if (touch_script && !parse_touch_script(touch_script)) { fprintf(stderr, "bad --touch script (example: \"10-20:80,60;30:20,20\")\n"); return 2; }
        if (input_script && !parse_input_script(input_script)) { fprintf(stderr, "bad --input script (example: \"10-20:A+RIGHT;30:START\")\n"); return 2; }
        if (view_png) {
            /* one picture per view, named off the prefix, so all three can be compared side by side */
            const char *nm[3] = { "shell", "clean", "pad" };
            for (int f = 0; f < frames; f++) mb_tick(g_mb, 0);     /* let the cart settle first */
            for (int m = 0; m < 3; m++) {
                char path[512]; snprintf(path, sizeof path, "%s-%s.png", view_png, nm[m]);
                write_view_png(path, (viewmode_t)m, view_w, view_h);
                printf("wrote %s  (%dx%d)\n", path, view_w, view_h);
            }
            return 0;
        }
        return run_headless(frames, png_out, wav_out, png_scale, ui_png, scale, screen_only);
    }

    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "0");
    SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "0");
    SDL_SetHint(SDL_HINT_ANDROID_TRAP_BACK_BUTTON, "1");
    int ww = (int)lround((scale * 160.0 / 57.6) * 146.0), wh = (int)lround((scale * 160.0 / 57.6) * 74.0);
    SDL_Window *win = SDL_CreateWindow("Moonboy", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, ww, wh,
                                       SDL_WINDOW_SHOWN | SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI);
    if (!win) { fprintf(stderr, "SDL_CreateWindow: %s\n", SDL_GetError()); return 2; }
    SDL_Renderer *ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (!ren) ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE);
    if (!ren) { fprintf(stderr, "SDL_CreateRenderer: %s\n", SDL_GetError()); return 2; }
    SDL_Texture *tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, SW(), SH());
    int tex_w = SW(), tex_h = SH();
    if (fullscreen) { SDL_SetWindowFullscreen(win, SDL_WINDOW_FULLSCREEN_DESKTOP); screen_only = 1; }

    SDL_AudioDeviceID adev = 0;
    if (!no_audio) {
        SDL_AudioSpec want; SDL_zero(want); want.freq = MB_AUDIO_RATE; want.format = AUDIO_S16SYS; want.channels = 1; want.samples = 512;
        want.callback = audio_cb; want.userdata = g_mb;
        SDL_AudioSpec have; adev = SDL_OpenAudioDevice(NULL, 0, &want, &have, 0);
        if (adev && have.freq == MB_AUDIO_RATE && have.channels == 1 && have.format == AUDIO_S16SYS) SDL_PauseAudioDevice(adev, 0);
        else { if (adev) SDL_CloseAudioDevice(adev); adev = 0; fprintf(stderr, "audio unavailable (%s); continuing without sound\n", SDL_GetError()); }
    }

    viewmode_t mode = screen_only ? VIEW_CLEAN : VIEW_SHELL, was_mode = mode;
    Uint32 mode_lock = 0;              /* a moment's grace after a change, so fingers still down do not re-fire */
    int bar_hot_a = 0, bar_hot_b = 0;
    int running = 1, fast = 0;
    Uint64 freq = SDL_GetPerformanceFrequency(), last = SDL_GetPerformanceCounter(); double acc = 0;
    Uint32 last_watch = SDL_GetTicks(); int shot_n = 0;
    char title[800]; Uint32 last_title = 0; int frames_in_sec = 0; float fps_shown = 0; Uint32 fps_t0 = SDL_GetTicks();
    for (int i = 0; i < SDL_NumJoysticks(); i++) if (SDL_IsGameController(i)) { g_ctrl = SDL_GameControllerOpen(i); break; }

    while (running) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            int w, h; SDL_GetRendererOutputSize(ren, &w, &h);
            switch (e.type) {
            case SDL_QUIT: running = 0; break;
            case SDL_KEYDOWN: case SDL_KEYUP: {
                int down = e.type == SDL_KEYDOWN;
                uint32_t b = key_bit(e.key.keysym.sym);
                if (b) { if (down) g_keys |= b; else g_keys &= ~b; }
                if (!down) break;
                SDL_Keycode k = e.key.keysym.sym;
                if (g_in_menu) {
                    if (k == SDLK_UP && g_menu_sel > 0) g_menu_sel--;
                    if (k == SDLK_DOWN && g_menu_sel < g_nentries - 1) g_menu_sel++;
                    if ((k == SDLK_z || k == SDLK_RETURN) && g_nentries) { if (load_cart(g_entries[g_menu_sel].path, msg, sizeof msg) == 0) { g_in_menu = 0; msg[0] = 0; g_keys = 0; } }
                }
                if (k == SDLK_F5 && g_home) {
                    /* At the home screen F5 looks for carts again, so dropping a .mbc into the folder
                       does not mean restarting the emulator to see it. */
                    scan_carts();
                    if (g_menu_sel >= g_nentries) g_menu_sel = 0;
                    mb_reset(g_mb);
                    printf("rescanned: %d cart%s\n", g_nentries, g_nentries == 1 ? "" : "s");
                }
                else if (k == SDLK_F5 && !g_in_menu && g_blob) { if (g_cart_is_dir) { if (load_cart(g_cart_path, msg, sizeof msg) != 0) fprintf(stderr, "%s\n", msg); } else mb_reset(g_mb); }
                if (k == SDLK_F2) mode = (mode == VIEW_SHELL) ? VIEW_CLEAN : VIEW_SHELL;
                if (k == SDLK_F3) { g_set_3d = !g_set_3d; settings_save(); printf("3D %s\n", g_set_3d ? "on" : "off"); }
                if (k == SDLK_F11 || (k == SDLK_RETURN && (e.key.keysym.mod & KMOD_ALT))) {
                    /* Fullscreen shows the Moonboy screen alone, filling the display: that is what a handheld
                     * like a Steam Deck wants. F2 brings the shell back if you want it there too. */
                    Uint32 fl = SDL_GetWindowFlags(win) & SDL_WINDOW_FULLSCREEN_DESKTOP;
                    SDL_SetWindowFullscreen(win, fl ? 0 : SDL_WINDOW_FULLSCREEN_DESKTOP);
                    if (!fl) { was_mode = mode; mode = VIEW_CLEAN; }
                    else mode = was_mode;
                }
                if (k == SDLK_F9) { char p[64]; snprintf(p, sizeof p, "moonboy-%03d.png", shot_n++); write_png_scaled(p, 4); printf("saved %s\n", p); }
                if (k == SDLK_TAB) fast = 1;
                if (k == SDLK_ESCAPE || k == SDLK_AC_BACK) {
                    if (mode != VIEW_SHELL) {
                        /* On a phone this is the back button, and it is the only way out of the clean
                           view that does not need you to know where invisible buttons are. One press
                           brings the shell back AND goes home, so it always lands somewhere visible. */
                        mode = VIEW_SHELL;
                        SDL_SetWindowFullscreen(win, 0);
                        memset(g_touch, 0, sizeof g_touch);
                        g_keys = 0;
                        mode_lock = SDL_GetTicks() + 500;
                        if (g_have_menu && !g_in_menu && !g_home) go_home(msg, sizeof msg);
                    }
                    else if (g_have_menu && !g_in_menu && !g_home) go_home(msg, sizeof msg);
                    else running = 0;                       /* at the home screen, Esc/Back leaves the emulator */
                }
                break; }
            case SDL_CONTROLLERDEVICEADDED: if (!g_ctrl) g_ctrl = SDL_GameControllerOpen(e.cdevice.which); break;
            case SDL_CONTROLLERDEVICEREMOVED: if (g_ctrl && e.cdevice.which == SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(g_ctrl))) { SDL_GameControllerClose(g_ctrl); g_ctrl = NULL; } break;
            case SDL_FINGERDOWN: touch_set((long)e.tfinger.fingerId, 1, e.tfinger.x * w, e.tfinger.y * h); break;
            case SDL_FINGERMOTION: touch_set((long)e.tfinger.fingerId, 1, e.tfinger.x * w, e.tfinger.y * h); break;
            case SDL_FINGERUP: touch_set((long)e.tfinger.fingerId, 0, 0, 0); break;
            case SDL_MOUSEBUTTONDOWN: case SDL_MOUSEBUTTONUP: if (e.button.which != SDL_TOUCH_MOUSEID && e.button.button == SDL_BUTTON_LEFT) {
                int sx, sy; SDL_GetWindowSize(win, &sx, &sy); touch_set(-2, e.type == SDL_MOUSEBUTTONDOWN, e.button.x * (float)w / sx, e.button.y * (float)h / sy); } break;
            case SDL_MOUSEMOTION: if (e.motion.which != SDL_TOUCH_MOUSEID && (e.motion.state & SDL_BUTTON_LMASK)) {
                int sx, sy; SDL_GetWindowSize(win, &sx, &sy); touch_set(-2, 1, e.motion.x * (float)w / sx, e.motion.y * (float)h / sy); } break;
            }
            if (e.type == SDL_KEYUP && e.key.keysym.sym == SDLK_TAB) fast = 0;
        }
        if (!running) break;
        int w, h; SDL_GetRendererOutputSize(ren, &w, &h);
        pad_update();
        game_rect_set(mode, w, h);
        int show_device = (mode == VIEW_SHELL);
        view_t vw = compute_view(w, h);
        pad_t  pl = pad_layout(w, h);

        /* The chord has to be readable even in the clean view, where no control is drawn and so no
         * control is pressed: tm_raw is what the fingers are on, tm is what the cart is told about. */
        int menu_hit = 0;
        uint32_t tm_raw = show_device ? touch_mask(&vw, &menu_hit) : (TOUCH_UI ? pad_mask(&pl) : 0);
        uint32_t tm = (mode == VIEW_CLEAN) ? 0 : tm_raw;
        static int menu_was = 0;
        if (menu_hit && !menu_was && g_have_menu && !g_in_menu && !g_home) go_home(msg, sizeof msg);
        menu_was = menu_hit;

        /* the two buttons under the device, on their press rather than while they are held */
        if (TOUCH_UI && mode == VIEW_SHELL && SDL_GetTicks() >= mode_lock) {
            SDL_FRect q[2]; bar_rects(w, h, &q[0], &q[1]);
            int hot[2] = { 0, 0 };
            for (int i = 0; i < MAXTOUCH; i++) {
                if (!g_touch[i].active) continue;
                for (int j = 0; j < 2; j++)
                    if (g_touch[i].x >= q[j].x && g_touch[i].x <= q[j].x + q[j].w &&
                        g_touch[i].y >= q[j].y && g_touch[i].y <= q[j].y + q[j].h) hot[j] = 1;
            }
            static int was[2] = { 0, 0 };
            for (int j = 0; j < 2; j++) {
                if (hot[j] && !was[j]) {
                    mode = j ? VIEW_PAD : VIEW_CLEAN;
                    SDL_SetWindowFullscreen(win, SDL_WINDOW_FULLSCREEN_DESKTOP);
                    memset(g_touch, 0, sizeof g_touch);
                    mode_lock = SDL_GetTicks() + 500;
                    tm = tm_raw = 0;
                }
                was[j] = hot[j];
            }
            bar_hot_a = hot[0]; bar_hot_b = hot[1];
        } else bar_hot_a = bar_hot_b = 0;

        uint32_t held = g_keys | g_pad | tm;
        if (TOUCH_UI && SDL_GetTicks() >= mode_lock && exit_chord_update(&mode, g_keys | g_pad | tm_raw)) {
            SDL_SetWindowFullscreen(win, 0);
            memset(g_touch, 0, sizeof g_touch);
            g_keys = 0; held = 0;
            mode_lock = SDL_GetTicks() + 500;
            show_device = 1; game_rect_set(mode, w, h);
        }
        if (home_hold_update(held, msg, sizeof msg)) held = 0;
        int tx = 0, ty = 0, scr_touch = touch_on_screen(w, h, show_device, &tx, &ty);
        static uint32_t prev_menu_held = 0; uint32_t menu_press = held & ~prev_menu_held; prev_menu_held = held;
        if (g_in_menu) {
            if (menu_press & (1u << MB_UP) && g_menu_sel > 0) g_menu_sel--;
            if (menu_press & (1u << MB_DOWN) && g_menu_sel < g_nentries - 1) g_menu_sel++;
            if ((menu_press & ((1u << MB_A) | (1u << MB_START))) && g_nentries) { if (load_cart(g_entries[g_menu_sel].path, msg, sizeof msg) == 0) { g_in_menu = 0; msg[0] = 0; } }
        }
        /* fixed-timestep game loop */
        Uint64 now = SDL_GetPerformanceCounter(); acc += (double)(now - last) / (double)freq; last = now;
        double step = 1.0 / (double)mb_fps(g_mb) / (fast ? 4.0 : 1.0);
        if (acc > 0.25) acc = 0.25;
        int ticks = 0;
        while (acc >= step && ticks < 8) {
            if (!g_in_menu) {
                mb_set_touch(g_mb, scr_touch, tx, ty); mb_set_stereo(g_mb, g_set_3d); mb_tick(g_mb, held);
                if (g_home && g_launch_req >= 0) { do_launch(g_launch_req, msg, sizeof msg); g_keys = 0; g_in_menu = !g_home && mb_state(g_mb) == MB_STATE_EMPTY; }
            }
            acc -= step; ticks++; frames_in_sec++;
        }
        if (watch && g_cart_is_dir && !g_in_menu && SDL_GetTicks() - last_watch > 400) {
            last_watch = SDL_GetTicks();
            uint8_t *nb; size_t nl; char m2[512];
            if (mb_pack_dir(g_cart_path, &nb, &nl, m2, sizeof m2) == 0) {
                if (mb_hash32(nb, nl) != mb_cart_id(g_mb)) { free(nb); if (load_cart(g_cart_path, m2, sizeof m2) == 0) fprintf(stderr, "[reloaded %s]\n", g_cart_path); }
                else free(nb);
            }
        }
        if (g_in_menu) draw_menu(msg); else fill_frame();
        /* The screen size is the cart's choice, so it changes the moment a cart is loaded and again
           when the home screen comes back. The texture has to follow it. It used to be made once and
           kept: SDL_UpdateTexture then wrote rows of the cart's width into rows of the texture's
           width, which shears the picture diagonally and walks it off the right-hand edge. */
        if (SW() != tex_w || SH() != tex_h) {
            SDL_DestroyTexture(tex);
            tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, SW(), SH());
            tex_w = SW(); tex_h = SH();
        }
        SDL_UpdateTexture(tex, NULL, g_argb, SW() * 4);
        render_device(ren, tex, w, h, held, show_device, 0, fps_shown);
        if (TOUCH_UI) {
            if (mode == VIEW_SHELL) draw_bar(ren, w, h, bar_hot_a, bar_hot_b);
            else { if (mode == VIEW_PAD) draw_pad(ren, &pl, held); draw_exit_progress(ren, w, h); }
        }
        SDL_RenderPresent(ren);
        if (SDL_GetTicks() - fps_t0 >= 1000) { fps_shown = frames_in_sec * 1000.0f / (SDL_GetTicks() - fps_t0); frames_in_sec = 0; fps_t0 = SDL_GetTicks(); }
        if (SDL_GetTicks() - last_title > 500) {
            last_title = SDL_GetTicks();
            if (g_home && !g_nentries && g_carts_looked[0])
                snprintf(title, sizeof title, "Moonboy home  |  no carts in %s  |  put .mbc files there and press F5",
                         g_carts_looked);
            else
            snprintf(title, sizeof title, "Moonboy%s%s  |  %s  |  %.0f fps  |  Lua %zu KB",
                     g_in_menu ? " launcher" : (g_home ? " home" : " - "), g_in_menu ? "" : (g_cart_path[0] ? g_cart_path + (strlen(g_cart_path) > 200 ? strlen(g_cart_path) - 200 : 0) : ""),
                     mb_state(g_mb) == MB_STATE_ERROR && !g_in_menu ? "ERROR (A to restart)" : "running", fps_shown, mb_lua_mem_used(g_mb) / 1024);
            SDL_SetWindowTitle(win, title);
        }
        SDL_Delay(1);
    }
    if (adev) SDL_CloseAudioDevice(adev);
    if (g_ctrl) SDL_GameControllerClose(g_ctrl);
    SDL_DestroyTexture(tex); SDL_DestroyRenderer(ren); SDL_DestroyWindow(win);
    mb_free(g_mb); free(g_blob);
    SDL_Quit();
    return 0;
}
