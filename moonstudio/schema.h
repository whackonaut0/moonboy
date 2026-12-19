/* Schema-driven data tabs.
 *
 * Every data tab in Moon Studio (enemies, weapons, items, NPCs, quests, crops, factions) is the same thing: a
 * list of records you can add to, copy, delete and edit. Writing twelve of those by hand gives twelve tabs
 * that behave differently and twelve savers that drift apart.
 *
 * So instead each record type is described once as a table of fields - name, type, range, choices, and a
 * line of help. From that one description Moon Studio draws the editor, saves the file, loads it back, and keeps
 * every tab consistent. Adding "can smell the player through walls" to zombies is one line here, not a
 * morning of UI work. */
#ifndef MOONSTUDIO_SCHEMA_H
#define MOONSTUDIO_SCHEMA_H

#include "ui.h"
#include <stddef.h>
#include <stdio.h>

typedef enum {
    F_TITLE,     /* a heading inside the form; holds no value */
    F_TEXT,      /* char[] */
    F_NOTE,      /* char[], several lines */
    F_INT,       /* int */
    F_FLOAT,     /* float */
    F_SLIDER,    /* float, drawn as a slider */
    F_BOOL,      /* int 0/1 */
    F_ENUM,      /* int index into opts */
    F_SPRITE,    /* int tile number, picked from the sheet */
    F_REF,       /* int index into another table, picked by name */
    F_PALETTE,   /* int 0..49, picked from the console's 50 */
    F_ANIM       /* not a value: a LIVE preview of an animation built from other fields in this record.
                  * `ref` names them: "first sprite,count,ticks a frame,palette,scale". This is why the
                  * editor shows you a walk cycle instead of three numbers. */
} ftype;

typedef struct {
    const char *key;              /* how it is stored: "hp" */
    const char *label;            /* how it reads: "Health" */
    ftype type;
    size_t off;                   /* offsetof(record, field) */
    size_t cap;                   /* for F_TEXT / F_NOTE: sizeof the array */
    float lo, hi, step;
    const char *const *opts; int nopts;
    const char *ref;              /* for F_REF: the kind it points at */
    const char *help;             /* shown on the "?" chip */
    int lines;                    /* for F_NOTE */
    /* Show this field only when the field named `when` holds one of the values in `when_mask`
     * (bit n set means value n is allowed). Leave `when` NULL and the field always shows.
     * This is what keeps the Gameplay tab honest: jump height is not a top-down question. */
    const char *when;
    unsigned when_mask;
} ui_field;

typedef struct {
    const char *kind;             /* "enemy" */
    const char *title;            /* "ENEMIES" */
    const char *one;              /* "enemy", for buttons and messages */
    size_t size;                  /* sizeof(record) */
    size_t name_off, name_cap;    /* where the display name lives */
    const ui_field *f; int nf;
    int max;                      /* how many the console can hold */
    /* A run of reference fields that is really a list of steps rather than a set of separate
     * questions. Named by the first one's key; `script_n` says how many follow it. The form draws
     * the step list in their place - see ui_script in script.c. Leave NULL and nothing changes. */
    const char *script_key; int script_n;
} ui_schema;

/* A growable list of records of one kind. */
typedef struct {
    const ui_schema *s;
    unsigned char *item;
    int n, cap, sel;
} ui_table;

void  tbl_init(ui_table *t, const ui_schema *s);
void  tbl_free(ui_table *t);
void *tbl_at(ui_table *t, int i);
void *tbl_sel(ui_table *t);
int   tbl_add(ui_table *t);            /* returns the new index, or -1 */
int   tbl_dup(ui_table *t, int i);
void  tbl_del(ui_table *t, int i);
const char *tbl_name(ui_table *t, int i);

/* Tables are registered by kind so F_REF fields can offer their names. */
void  tbl_register(ui_table *t);
void  tbl_registry_clear(void);   /* rebuild the registry; call before re-registering */
ui_table *tbl_find(const char *kind);
/* One well-known int field out of a record of any type, by key: see the note in schema.c. */
int  tbl_field_int(const ui_schema *sc, const void *rec, const char *key, int fallback);

/* Draws the list column (add / copy / delete / the list itself). Returns 1 if the selection changed. */
int  tbl_list_panel(ui_table *t, ui_rect r);
/* Draws the property form for one record. Returns 1 if any field changed. */
int  ui_form(const ui_schema *s, void *rec);

/* One text format for every table: readable, diffable, and written straight from the schema. */
int  tbl_save(FILE *f, ui_table *t);
char *tbl_save_str(ui_table *t);        /* malloc'd; caller frees */
void  tbl_load_str(ui_table *t, const char *text);   /* replaces the table's contents */
int  tbl_load_line(ui_table *t, const char *line);   /* feed lines of that table's section */

#endif
