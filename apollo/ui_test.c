/* Clicks the widgets, without a person.
 *
 * Screenshots prove a thing is drawn; they do not prove it works. The dropdown bug - open on release,
 * dismissed by that same release before it was ever seen - looked perfect in a screenshot and was unusable
 * in the hand. So this drives synthetic mouse and key events through the real widget code and checks what
 * came out. Run by ctest. */
#include "ui.h"
#include "sheets.h"
#include "schema.h"
#include <stdio.h>
#include <string.h>

static SDL_Renderer *R;
static int fails;

#define CHECK(cond, ...) do { if (!(cond)) { printf("FAIL: "); printf(__VA_ARGS__); printf("\n"); fails++; } } while (0)

static void ev_move(int x, int y)
{
    SDL_Event e; memset(&e, 0, sizeof e);
    e.type = SDL_MOUSEMOTION; e.motion.x = x; e.motion.y = y;
    ui_event(&e);
}
static void ev_down(int x, int y)
{
    SDL_Event e; memset(&e, 0, sizeof e);
    e.type = SDL_MOUSEBUTTONDOWN; e.button.button = SDL_BUTTON_LEFT; e.button.x = x; e.button.y = y;
    ui_event(&e);
}
static void ev_up(int x, int y)
{
    SDL_Event e; memset(&e, 0, sizeof e);
    e.type = SDL_MOUSEBUTTONUP; e.button.button = SDL_BUTTON_LEFT; e.button.x = x; e.button.y = y;
    ui_event(&e);
}
static void ev_text(const char *t)
{
    SDL_Event e; memset(&e, 0, sizeof e);
    e.type = SDL_TEXTINPUT; snprintf(e.text.text, sizeof e.text.text, "%s", t);
    ui_event(&e);
}

/* The palette chooser on its own, so a test can click a row of it. */
static void pick_screen(void)
{
    ui_begin(800, 600);
    pal_pick_draw(R, 800, 600);
    ui_end();
    SDL_RenderPresent(R);
}

/* The screen under test: one of each widget, at coordinates the test can predict. */
static int   g_enum, g_num, g_check, g_sel;
static float g_slider = 1.0f;
static char  g_text[64];
static const char *const OPTS[] = { "Alpha", "Beta", "Gamma", "Delta" };
static const char *const ROWS[] = { "row0", "row1", "row2", "row3", "row4" };

static void screen(void)
{
    ui_begin(800, 600);
    ui_panel(ui_r(0, 0, 800, 600), NULL);
    ui_row1(26); ui_dropdown("Pick", &g_enum, OPTS, 4);
    ui_row1(26); ui_int("Number", &g_num, 0, 100);
    ui_row1(26); ui_checkbox("Flag", &g_check);
    ui_row1(26); ui_text("Name", g_text, sizeof g_text);
    ui_row1(26); ui_slider("Amount", &g_slider, 0.0f, 10.0f);
    ui_list("rows", ROWS, 5, &g_sel, 120);
    ui_panel_end();
    ui_end();
    SDL_RenderPresent(R);
}

/* Row n of the form, in screen coordinates. Panel padding 6, rows 26 high with 4 between. */
static int row_y(int n) { return 6 + n * 30 + 13; }
/* Where the control half of a labelled row begins. Mirrors split() in ui.c: 46 per cent of the row,
 * capped. If that cap changes, this changes with it - and the test says so by failing. */
#define LABEL_CAP 300
static int label_w(void) { int w = 788 * 46 / 100; return w > LABEL_CAP ? LABEL_CAP : w; }
static int ctl_x(void)  { return 6 + label_w() + 40; }

int main(void)
{
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "0");
    if (SDL_Init(SDL_INIT_VIDEO) != 0) { printf("SKIP: no video (%s)\n", SDL_GetError()); return 0; }
    SDL_Window *w = SDL_CreateWindow("t", 0, 0, 800, 600, SDL_WINDOW_HIDDEN);
    R = SDL_CreateRenderer(w, -1, SDL_RENDERER_SOFTWARE);
    if (!R || !ui_init(R)) { printf("SKIP: no renderer\n"); return 0; }

    screen();   /* settle */

    /* ---- a dropdown must open, STAY open, and take a choice ---- */
    int dy = row_y(0), dx = ctl_x();
    ev_move(dx, dy); ev_down(dx, dy); screen();
    ev_up(dx, dy);   screen();
    CHECK(ui_popup_open(), "dropdown did not open on click");

    screen();
    CHECK(ui_popup_open(), "dropdown closed itself on the frame after opening");

    /* pick the third entry: the list starts just under the control, rows are line_h+4 */
    int row = ui_line_h() + 4;
    int oy = dy + 13 + 2 + row * 2 + row / 2;
    ev_move(dx + 20, oy); screen();
    ev_down(dx + 20, oy); screen();
    ev_up(dx + 20, oy);   screen();
    CHECK(!ui_popup_open(), "dropdown stayed open after choosing");
    CHECK(g_enum == 2, "dropdown chose %d, wanted 2", g_enum);

    /* ---- clicking away closes it without changing anything ---- */
    g_enum = 1;
    ev_move(dx, dy); ev_down(dx, dy); screen(); ev_up(dx, dy); screen(); screen();
    CHECK(ui_popup_open(), "dropdown did not reopen");
    ev_move(700, 560); ev_down(700, 560); screen(); ev_up(700, 560); screen();
    CHECK(!ui_popup_open(), "clicking away did not close the dropdown");
    CHECK(g_enum == 1, "clicking away changed the value to %d", g_enum);

    /* ---- the + end of a number field steps it ---- */
    int ny = row_y(1);
    int before = g_num;
    int plus_x = 800 - 6 - 8;                      /* the control runs to the panel edge */
    ev_move(plus_x, ny); ev_down(plus_x, ny); screen(); ev_up(plus_x, ny); screen();
    CHECK(g_num == before + 1, "number + gave %d, wanted %d", g_num, before + 1);

    /* ---- a checkbox toggles ---- */
    int cy = row_y(2);
    ev_move(ctl_x() - 30, cy); ev_down(ctl_x() - 30, cy); screen(); ev_up(ctl_x() - 30, cy); screen();
    CHECK(g_check == 1, "checkbox did not turn on");

    /* ---- a text field takes typing ---- */
    int ty = row_y(3);
    ev_move(dx, ty); ev_down(dx, ty); screen(); ev_up(dx, ty); screen();
    ev_text("Zed"); screen();
    CHECK(!strcmp(g_text, "Zed"), "text field holds [%s], wanted [Zed]", g_text);

    /* ---- a list row selects ---- */
    int ly = row_y(5) + 10 + (ui_line_h() + 5) * 2;
    ev_move(60, ly); ev_down(60, ly); screen(); ev_up(60, ly); screen();
    CHECK(g_sel >= 1 && g_sel <= 3, "list selected %d, wanted a middle row", g_sel);

    /* ---- choosing a colour must not take the editor down ----
       pal_pick_draw used to clear its own target pointer in the middle of the row loop, and the next
       row opened by reading through it. The open picker screenshotted perfectly and died on every pick,
       which is the whole argument for driving the clicks instead of looking at pictures. */
    {
        int target = 3;
        pal_pick_open(&target);
        pick_screen();
        CHECK(pal_pick_active(), "palette picker did not stay open");
        int px = 220, py = 120;                 /* an early row, with more rows after it */
        ev_move(px, py); pick_screen();
        ev_down(px, py); pick_screen();
        ev_up(px, py);   pick_screen();
        CHECK(!pal_pick_active(), "palette picker stayed open after a pick");
        CHECK(target != 3, "the pick did not change the palette (still %d)", target);
        CHECK(target >= 0 && target < NPAL, "the pick wrote %d, which is not a palette", target);
    }

    /* ---- two reference fields in one form must each keep their own list ----
       The list behind an F_REF dropdown was one static array shared by every reference field in the
       form. The next field overwrote it in the same frame, so an open list showed another table's
       names and picking one wrote an index from the wrong table. */
    {
        typedef struct { char name[32]; int a, b; } refrec_t;
        typedef struct { char name[32]; } refitem_t;
        static const ui_field RF[] = {
            { "a", "First", F_REF, offsetof(refrec_t, a), 0, 0.0f, 0.0f, 0.0f, NULL, 0, "thing", NULL, 0, NULL, 0 },
            { "b", "Second", F_REF, offsetof(refrec_t, b), 0, 0.0f, 0.0f, 0.0f, NULL, 0, "other", NULL, 0, NULL, 0 },
        };
        static const ui_schema RS = { "refrec", "REFS", "refrec", sizeof(refrec_t),
                                      offsetof(refrec_t, name), sizeof(((refrec_t *)0)->name), RF, 2, 8, NULL, 0 };
        static const ui_schema IS = { "thing", "THINGS", "thing", sizeof(refitem_t),
                                      offsetof(refitem_t, name), sizeof(((refitem_t *)0)->name), NULL, 0, 8, NULL, 0 };
        static const ui_schema OS = { "other", "OTHERS", "other", sizeof(refitem_t),
                                      offsetof(refitem_t, name), sizeof(((refitem_t *)0)->name), NULL, 0, 8, NULL, 0 };
        ui_table tt, ot;
        tbl_registry_clear();
        tbl_init(&tt, &IS); tbl_register(&tt);
        tbl_init(&ot, &OS); tbl_register(&ot);
        tbl_add(&tt); tbl_add(&tt); tbl_add(&tt);
        tbl_add(&ot);
        refrec_t rec; memset(&rec, 0, sizeof rec); rec.a = -1; rec.b = -1;
        for (int f = 0; f < 4; f++) {
            ui_begin(800, 600);
            ui_panel(ui_r(0, 0, 800, 600), NULL);
            ui_row1(26); ui_form(&RS, &rec);
            ui_panel_end(); ui_end(); SDL_RenderPresent(R);
        }
        int ry = row_y(0), rx = ctl_x();
        ev_move(rx, ry); ev_down(rx, ry);
        for (int f = 0; f < 3; f++) {
            ui_begin(800, 600);
            ui_panel(ui_r(0, 0, 800, 600), NULL);
            ui_row1(26); ui_form(&RS, &rec);
            ui_panel_end(); ui_end(); SDL_RenderPresent(R);
        }
        ev_up(rx, ry);
        for (int f = 0; f < 3; f++) {
            ui_begin(800, 600);
            ui_panel(ui_r(0, 0, 800, 600), NULL);
            ui_row1(26); ui_form(&RS, &rec);
            ui_panel_end(); ui_end(); SDL_RenderPresent(R);
        }
        CHECK(ui_popup_open(), "reference dropdown did not open");
        CHECK(ui_popup_label(1) && !strcmp(ui_popup_label(1), "New thing 1"),
              "the open reference list shows [%s], not the first field's own table",
              ui_popup_label(1) ? ui_popup_label(1) : "(null)");
        int row = ui_line_h() + 4;
        int oy = ry + 13 + 2 + row * 1 + row / 2;
        ev_move(rx + 20, oy);
        for (int f = 0; f < 2; f++) {
            ui_begin(800, 600);
            ui_panel(ui_r(0, 0, 800, 600), NULL);
            ui_row1(26); ui_form(&RS, &rec);
            ui_panel_end(); ui_end(); SDL_RenderPresent(R);
        }
        ev_down(rx + 20, oy);
        for (int f = 0; f < 2; f++) {
            ui_begin(800, 600);
            ui_panel(ui_r(0, 0, 800, 600), NULL);
            ui_row1(26); ui_form(&RS, &rec);
            ui_panel_end(); ui_end(); SDL_RenderPresent(R);
        }
        ev_up(rx + 20, oy);
        for (int f = 0; f < 2; f++) {
            ui_begin(800, 600);
            ui_panel(ui_r(0, 0, 800, 600), NULL);
            ui_row1(26); ui_form(&RS, &rec);
            ui_panel_end(); ui_end(); SDL_RenderPresent(R);
        }
        CHECK(rec.a == 0 && rec.b == -1, "picking row 2 of the first reference set a=%d b=%d, wanted 0,-1", rec.a, rec.b);
        CHECK(!ui_popup_open(), "reference dropdown stayed open after picking");
        tbl_free(&tt); tbl_free(&ot);
        tbl_registry_clear();
    }

    /* ---- an open dropdown whose owner disappears closes itself ----
       Switching tabs with the keyboard while a dropdown was open left the list painted over the new
       tab forever: its owner was never drawn again, so no click could reach the list and nothing
       closed it. */
    {
        int v = 0;
        for (int f = 0; f < 2; f++) {
            ui_begin(800, 600);
            ui_panel(ui_r(0, 0, 800, 600), NULL);
            ui_row1(26); ui_dropdown("Owned", &v, OPTS, 4);
            ui_panel_end(); ui_end(); SDL_RenderPresent(R);
        }
        int ry = row_y(0), rx = ctl_x();
        ev_move(rx, ry); ev_down(rx, ry); screen(); ev_up(rx, ry); screen();
        CHECK(ui_popup_open(), "dropdown did not open before the tab-switch check");
        /* the owner is simply not drawn this frame, as on a tab switch */
        ui_begin(800, 600);
        ui_panel(ui_r(0, 0, 800, 600), NULL);
        ui_row1(26); ui_label("another tab");
        ui_panel_end(); ui_end(); SDL_RenderPresent(R);
        CHECK(!ui_popup_open(), "a dropdown stayed open after its owner stopped being drawn");
    }

    ui_shutdown();
    SDL_DestroyRenderer(R); SDL_DestroyWindow(w); SDL_Quit();
    if (!fails) puts("ok: dropdowns, numbers, checkboxes, text, lists and the palette picker all respond");
    return fails ? 1 : 0;
}
