#include "schema.h"
#include "sheets.h"
#include <stdlib.h>
#include <string.h>

#define MAXTBL 32
static ui_table *g_tbl[MAXTBL];
static int g_ntbl;

void tbl_register(ui_table *t) { if (g_ntbl < MAXTBL) g_tbl[g_ntbl++] = t; }

ui_table *tbl_find(const char *kind)
{
    for (int i = 0; i < g_ntbl; i++)
        if (g_tbl[i] && g_tbl[i]->s && !strcmp(g_tbl[i]->s->kind, kind)) return g_tbl[i];
    return NULL;
}

void tbl_init(ui_table *t, const ui_schema *s)
{
    memset(t, 0, sizeof *t);
    t->s = s;
    t->cap = 16;
    t->item = calloc((size_t)t->cap, s->size);
}

void tbl_free(ui_table *t) { free(t->item); t->item = NULL; t->n = t->cap = 0; }

void *tbl_at(ui_table *t, int i)
{
    if (!t->item || i < 0 || i >= t->n) return NULL;
    return t->item + (size_t)i * t->s->size;
}

void *tbl_sel(ui_table *t) { return tbl_at(t, t->sel); }

const char *tbl_name(ui_table *t, int i)
{
    void *r = tbl_at(t, i);
    if (!r) return "";
    const char *n = (const char *)r + t->s->name_off;
    return *n ? n : "(unnamed)";
}

/* A new record starts from the schema's own defaults, so nothing is ever zero by accident. */
static void fill_defaults(const ui_schema *s, void *rec)
{
    memset(rec, 0, s->size);
    for (int i = 0; i < s->nf; i++) {
        const ui_field *f = &s->f[i];
        unsigned char *p = (unsigned char *)rec + f->off;
        switch (f->type) {
        case F_INT: case F_ENUM: case F_BOOL: case F_PALETTE: *(int *)p = (int)f->lo; break;
        case F_SPRITE: *(int *)p = SPR_NONE; break;
        case F_REF: *(int *)p = -1; break;
        case F_FLOAT: case F_SLIDER: *(float *)p = f->lo; break;
        default: break;
        }
    }
}

int tbl_add(ui_table *t)
{
    if (t->n >= t->s->max) return -1;
    if (t->n >= t->cap) {
        int nc = t->cap * 2;
        unsigned char *p = realloc(t->item, (size_t)nc * t->s->size);
        if (!p) return -1;
        t->item = p; t->cap = nc;
    }
    void *rec = t->item + (size_t)t->n * t->s->size;
    fill_defaults(t->s, rec);
    snprintf((char *)rec + t->s->name_off, t->s->name_cap, "New %s %d", t->s->one, t->n + 1);
    t->sel = t->n;
    return t->n++;
}

int tbl_dup(ui_table *t, int i)
{
    void *src = tbl_at(t, i);
    if (!src) return -1;
    unsigned char keep[4096];
    size_t sz = t->s->size < sizeof keep ? t->s->size : sizeof keep;
    memcpy(keep, src, sz);
    int ni = tbl_add(t);
    if (ni < 0) return -1;
    void *dst = tbl_at(t, ni);
    memcpy(dst, keep, sz);
    char *nm = (char *)dst + t->s->name_off;
    char tmp[128];
    snprintf(tmp, sizeof tmp, "%.100s copy", nm);
    snprintf(nm, t->s->name_cap, "%s", tmp);
    t->sel = ni;
    return ni;
}

void tbl_del(ui_table *t, int i)
{
    if (i < 0 || i >= t->n) return;
    memmove(t->item + (size_t)i * t->s->size, t->item + (size_t)(i + 1) * t->s->size,
            (size_t)(t->n - i - 1) * t->s->size);
    t->n--;
    if (t->sel >= t->n) t->sel = t->n - 1;
    if (t->sel < 0) t->sel = 0;
}

/* ------------------------------------------------------------------ the form */

int ui_form(const ui_schema *s, void *rec)
{
    if (!rec) { ui_row1(24); ui_label_dim("Nothing selected."); return 0; }
    int changed = 0;
    const int lw[2] = { -1, 20 };

    for (int i = 0; i < s->nf; i++) {
        const ui_field *f = &s->f[i];
        unsigned char *p = (unsigned char *)rec + f->off;

        if (f->when) {                       /* does this field apply right now? */
            int shown = 1;
            for (int k = 0; k < s->nf; k++)
                if (s->f[k].key && !strcmp(s->f[k].key, f->when)) {
                    int v = *(int *)((unsigned char *)rec + s->f[k].off);
                    shown = (v >= 0 && v < 32) ? ((f->when_mask >> v) & 1u) : 0;
                    break;
                }
            if (!shown) continue;
        }

        if (f->type == F_TITLE) { ui_space(3); ui_row1(24); ui_title(f->label); continue; }
        if (f->type == F_NOTE) { changed |= ui_textarea(f->label, (char *)p, f->cap, f->lines ? f->lines : 3); continue; }

        ui_row(f->help ? 2 : 1, f->help ? lw : NULL, f->type == F_SPRITE ? 42 : 26);
        switch (f->type) {
        case F_TEXT:   changed |= ui_text(f->label, (char *)p, f->cap); break;
        case F_INT:    changed |= ui_int(f->label, (int *)p, (int)f->lo, (int)f->hi); break;
        case F_FLOAT:  changed |= ui_float(f->label, (float *)p, f->lo, f->hi, f->step ? f->step : 0.05f); break;
        case F_SLIDER: changed |= ui_slider(f->label, (float *)p, f->lo, f->hi); break;
        case F_BOOL:   changed |= ui_checkbox(f->label, (int *)p); break;
        case F_ENUM:   changed |= ui_dropdown(f->label, (int *)p, f->opts, f->nopts); break;
        case F_SPRITE:  changed |= ui_sprite_field(f->label, (int *)p, ui_renderer()); break;
        case F_PALETTE: changed |= ui_palette_field(f->label, (int *)p); break;
        case F_REF: {
            /* the choices are whatever that other table holds right now, plus "none" */
            static const char *names[257];
            ui_table *o = tbl_find(f->ref);
            int n = 0;
            names[n++] = "(none)";
            if (o) for (int k = 0; k < o->n && n < 256; k++) names[n++] = tbl_name(o, k);
            int idx = *(int *)p + 1;
            if (idx < 0) idx = 0;
            if (idx >= n) idx = 0;
            if (ui_dropdown(f->label, &idx, names, n)) { *(int *)p = idx - 1; changed = 1; }
            break;
        }
        default: break;
        }
        if (f->help) ui_help(f->help);
    }
    return changed;
}

int tbl_list_panel(ui_table *t, ui_rect r)
{
    char title[64];
    snprintf(title, sizeof title, "%s", t->s->title);
    ui_panel(r, title);
    int ws[] = { 0, 0, 0 };
    ui_row(3, ws, 26);
    if (ui_button("+ new")) tbl_add(t);
    if (ui_button("copy"))  tbl_dup(t, t->sel);
    if (ui_button_col("delete", UI_WARN)) tbl_del(t, t->sel);
    ui_row1(20);
    ui_label_dim("%d of %d", t->n, t->s->max);

    static const char *names[1024];
    int n = t->n < 1024 ? t->n : 1024;
    for (int i = 0; i < n; i++) names[i] = tbl_name(t, i);

    ui_rect in = ui_panel_rect();
    int h = in.y + in.h - (in.y + 54);
    int ch = ui_list(t->s->kind, names, n, &t->sel, h > 60 ? h : 60);
    ui_panel_end();
    return ch;
}

/* ------------------------------------------------------------------ saving */

static void put_escaped(FILE *f, const char *s)
{
    for (; *s; s++) {
        if (*s == '\n') fputs("\\n", f);
        else if (*s == '\\') fputs("\\\\", f);
        else fputc(*s, f);
    }
}

/* The same records, into a growable string. tbl_save writes it out; undo keeps it in memory. */
char *tbl_save_str(ui_table *t)
{
    size_t cap = 4096, len = 0;
    char *buf = malloc(cap);
    if (!buf) return NULL;
    buf[0] = 0;
    const ui_schema *s = t->s;
    for (int i = 0; i < t->n; i++) {
        unsigned char *rec = t->item + (size_t)i * s->size;
        for (int k = -1; k < s->nf; k++) {
            char line[1024];
            int w;
            if (k < 0) w = snprintf(line, sizeof line, "[%s %d]\n", s->kind, i);
            else {
                const ui_field *fd = &s->f[k];
                unsigned char *p = rec + fd->off;
                switch (fd->type) {
                case F_TITLE: continue;
                case F_TEXT: case F_NOTE: {
                    w = snprintf(line, sizeof line, "%s = ", fd->key);
                    for (const char *c = (char *)p; *c && w < (int)sizeof line - 4; c++) {
                        if (*c == '\n')      { line[w++] = '\\'; line[w++] = 'n'; }
                        else if (*c == '\\') { line[w++] = '\\'; line[w++] = '\\'; }
                        else line[w++] = *c;
                    }
                    line[w++] = '\n'; line[w] = 0;
                    break;
                }
                case F_FLOAT: case F_SLIDER:
                    w = snprintf(line, sizeof line, "%s = %.4f\n", fd->key, *(float *)p); break;
                default:
                    w = snprintf(line, sizeof line, "%s = %d\n", fd->key, *(int *)p); break;
                }
            }
            if (len + (size_t)w + 2 > cap) {
                while (len + (size_t)w + 2 > cap) cap *= 2;
                char *nb = realloc(buf, cap);
                if (!nb) { free(buf); return NULL; }
                buf = nb;
            }
            memcpy(buf + len, line, (size_t)w);
            len += (size_t)w;
            buf[len] = 0;
        }
    }
    return buf;
}

void tbl_load_str(ui_table *t, const char *text)
{
    int keep = t->sel;
    const ui_schema *s = t->s;
    tbl_free(t);
    tbl_init(t, s);
    if (!text) return;
    const char *p = text;
    char line[1024];
    while (*p) {
        const char *nl = strchr(p, '\n');
        size_t n = nl ? (size_t)(nl - p) : strlen(p);
        if (n > sizeof line - 1) n = sizeof line - 1;
        memcpy(line, p, n); line[n] = 0;
        tbl_load_line(t, line);
        if (!nl) break;
        p = nl + 1;
    }
    t->sel = keep < t->n ? keep : (t->n ? t->n - 1 : 0);
}

int tbl_save(FILE *f, ui_table *t)
{
    const ui_schema *s = t->s;
    for (int i = 0; i < t->n; i++) {
        unsigned char *rec = t->item + (size_t)i * s->size;
        fprintf(f, "[%s %d]\n", s->kind, i);
        for (int k = 0; k < s->nf; k++) {
            const ui_field *fd = &s->f[k];
            unsigned char *p = rec + fd->off;
            switch (fd->type) {
            case F_TITLE: break;
            case F_TEXT: case F_NOTE:
                fprintf(f, "%s = ", fd->key); put_escaped(f, (char *)p); fputc('\n', f); break;
            case F_INT: case F_BOOL: case F_ENUM: case F_SPRITE: case F_REF: case F_PALETTE:
                fprintf(f, "%s = %d\n", fd->key, *(int *)p); break;
            case F_FLOAT: case F_SLIDER:
                fprintf(f, "%s = %.4f\n", fd->key, *(float *)p); break;
            }
        }
        fputc('\n', f);
    }
    return 0;
}

/* Feed one line at a time. "[kind n]" starts a record; "key = value" fills it. Unknown keys are skipped,
 * so a project saved by a newer Apollo still opens in an older one. */
int tbl_load_line(ui_table *t, const char *line)
{
    const ui_schema *s = t->s;
    while (*line == ' ' || *line == '\t') line++;
    if (!*line || *line == '#') return 0;

    if (*line == '[') {
        int idx = tbl_add(t);
        if (idx >= 0) { void *r = tbl_at(t, idx); ((char *)r)[s->name_off] = 0; }
        return 1;
    }
    if (!t->n) return 0;
    const char *eq = strchr(line, '=');
    if (!eq) return 0;

    char key[64];
    size_t kl = (size_t)(eq - line);
    while (kl && (line[kl - 1] == ' ' || line[kl - 1] == '\t')) kl--;
    if (kl >= sizeof key) kl = sizeof key - 1;
    memcpy(key, line, kl); key[kl] = 0;

    const char *val = eq + 1;
    while (*val == ' ') val++;

    unsigned char *rec = t->item + (size_t)(t->n - 1) * s->size;
    for (int k = 0; k < s->nf; k++) {
        const ui_field *fd = &s->f[k];
        if (fd->type == F_TITLE || strcmp(fd->key, key)) continue;
        unsigned char *p = rec + fd->off;
        switch (fd->type) {
        case F_TEXT: case F_NOTE: {
            char *d = (char *)p; size_t room = fd->cap - 1, w = 0;
            for (const char *c = val; *c && w < room; c++) {
                if (*c == '\\' && c[1] == 'n') { d[w++] = '\n'; c++; }
                else if (*c == '\\' && c[1] == '\\') { d[w++] = '\\'; c++; }
                else if (*c == '\n' || *c == '\r') break;
                else d[w++] = *c;
            }
            d[w] = 0;
            break;
        }
        case F_INT: case F_BOOL: case F_ENUM: case F_SPRITE: case F_REF: case F_PALETTE:
            *(int *)p = atoi(val); break;
        case F_FLOAT: case F_SLIDER:
            *(float *)p = (float)atof(val); break;
        default: break;
        }
        return 1;
    }
    return 0;
}
