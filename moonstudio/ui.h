/* Moon Studio's own widget layer.
 *
 * microui was replaced because it had no dropdown, no selectable list, no text field worth the name and no
 * drag and drop, which left the editor a wall of buttons. Everything here draws straight onto SDL2, so the
 * same code runs on Windows, Linux, macOS and the Pi 5 (the Moonbase) with only the window changing.
 *
 * It is immediate mode: you call a widget every frame and it returns 1 on the frame its value changed. */
#ifndef MOONSTUDIO_UI_H
#define MOONSTUDIO_UI_H

#include <SDL2/SDL.h>
#include <stdint.h>

typedef struct { uint8_t r, g, b, a; } ui_col;
typedef struct { int x, y, w, h; } ui_rect;

static inline ui_rect ui_r(int x, int y, int w, int h) { ui_rect q = { x, y, w, h }; return q; }

/* The editor wears the console's colours. */
extern ui_col UI_BG, UI_PANEL, UI_SUNK, UI_EDGE, UI_MINT, UI_MINT_DIM, UI_PALE, UI_INK, UI_WARN, UI_GOLD;

/* ---- lifecycle ---- */
int  ui_init(SDL_Renderer *r);
void ui_event(const SDL_Event *e);     /* feed every SDL event */
void ui_begin(int win_w, int win_h);
void ui_end(void);                     /* draws popups and tooltips over everything */
void ui_shutdown(void);

/* ---- layout ----
 * Panels nest. Inside one, ui_row declares how the next line is divided: a positive width is pixels, -1
 * means "share what is left", 0 means "equal share". ui_next claims the next cell for a custom drawing. */
void    ui_panel(ui_rect r, const char *title);
void    ui_panel_end(void);
void    ui_row(int n, const int *widths, int h);
void    ui_row1(int h);                /* one cell, full width */
void    ui_space(int px);
void    ui_sep(void);                  /* a hairline across the panel */
ui_rect ui_next(void);
ui_rect ui_last_rect(void);            /* the cell most recently claimed */
ui_rect ui_panel_rect(void);           /* the inside of the current panel */
void    ui_indent(int px);             /* narrow the panel from the left; pair with ui_outdent */
void    ui_outdent(int px);
void    ui_scroll_begin(const char *id, int h);   /* a scrolling region inside a panel */
void    ui_scroll_end(void);

/* ---- widgets (1 when pressed or changed) ---- */
void ui_label(const char *fmt, ...);
void ui_label_dim(const char *fmt, ...);
void ui_label_wrap(const char *fmt, ...);   /* dim help text, wrapped to the panel */
void ui_title(const char *txt);
int  ui_button(const char *txt);
int  ui_button_col(const char *txt, ui_col c);
int  ui_icon_button(const char *glyph, const char *tip);
int  ui_toggle(const char *txt, int *on);
int  ui_checkbox(const char *label, int *v);
int  ui_int(const char *label, int *v, int lo, int hi);
int  ui_float(const char *label, float *v, float lo, float hi, float step);
int  ui_slider(const char *label, float *v, float lo, float hi);
int  ui_text(const char *label, char *buf, int bufsz);
int  ui_textarea(const char *label, char *buf, int bufsz, int lines);
int  ui_dropdown(const char *label, int *v, const char *const *opts, int n);
int  ui_list(const char *id, const char *const *items, int n, int *sel, int h);
void ui_help(const char *txt);         /* a "?" chip; hover shows txt */
void ui_tip(const char *txt);          /* tooltip for the cell just drawn */
void ui_tip_at(int x, int y, const char *txt);

/* ---- canvas: map, tileset and sprite surfaces ----
 * Gives back the screen rect and keeps pan and zoom. ui_canvas_cell converts the mouse into cell
 * coordinates at the given cell size, which is how every paint tool is written. */
ui_rect ui_canvas(const char *id, ui_rect r, float *zoom, int *panx, int *pany);
int  ui_canvas_cell(ui_rect r, float zoom, int panx, int pany, int cell, int *cx, int *cy);

/* ---- drag and drop ---- */
void ui_drag_set(const char *kind, int value, const char *label);
int  ui_drag_active(const char *kind, int *value);
int  ui_drop(ui_rect r, const char *kind, int *value);   /* 1 on the frame it is released inside r */

/* ---- raw drawing ---- */
void ui_fill(ui_rect r, ui_col c);
void ui_line_rect(ui_rect r, ui_col c);
void ui_hline(int x, int y, int w, ui_col c);
void ui_draw_text(int x, int y, const char *s, ui_col c);
void ui_draw_text_c(ui_rect r, const char *s, ui_col c);   /* centred in r */
int  ui_text_w(const char *s);
int  ui_line_h(void);
void ui_clip(ui_rect r);
void ui_clip_off(void);
void ui_tex(SDL_Texture *t, ui_rect src, ui_rect dst);

/* ---- input ---- */
int  ui_hover(ui_rect r);
int  ui_click(ui_rect r);              /* released inside after pressing inside */
int  ui_press(ui_rect r);              /* pressed down inside this frame */
int  ui_rclick(ui_rect r);
int  ui_down(void);
int  ui_scroll_y(void);
void ui_mouse(int *x, int *y);
int  ui_key(SDL_Scancode sc);          /* pressed this frame */
int  ui_ctrl(void);
int  ui_shift(void);
int  ui_want_text(void);               /* a text field has focus: don't treat letters as shortcuts */

/* ---- feedback and caret introspection ---- */
const char *ui_notice_take(void);      /* one-line status message posted by a widget, or NULL; clears it */
int  ui_caret_rect(ui_rect *out);      /* screen rect of the caret in the focused field; 1 if drawn */

#endif

/* A modal panel (the sprite picker) blocks the widgets underneath it while it is up. */
void ui_modal_set(ui_rect r);
void ui_modal_clear(void);
SDL_Renderer *ui_renderer(void);

/* For the interaction test: is a dropdown list showing right now, and what does row i say? */
int ui_popup_open(void);
const char *ui_popup_label(int i);
