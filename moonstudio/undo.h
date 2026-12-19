/* Undo and redo.
 *
 * Two kinds of change need two kinds of record, because one size would be wrong for both:
 *
 *  - Painting a map touches thousands of cells but changes nothing else, so a stroke is kept as a list of
 *    the cells it altered, with what was there before. A whole-map copy would be a megabyte a brush stroke.
 *  - Everything else - adding an enemy, renaming a map, dragging a number, changing a tile's behaviour -
 *    touches a small table, so the table is simply kept before and after as text, using the same writer
 *    that saves the project. Nothing has to be wired up per field, which means no edit can be forgotten.
 *
 * Dragging a slider fires a change every frame, so changes to the same thing in quick succession are
 * merged into one step: one drag is one undo. */
#ifndef MOONSTUDIO_UNDO_H
#define MOONSTUDIO_UNDO_H

#include "schema.h"

#define UNDO_DEPTH 64

typedef struct {
    int map, layer, x, y;
    unsigned short old_t, new_t;
    unsigned char  old_p, new_p;
} ucell_t;

void undo_init(void);
void undo_clear(void);                       /* after opening a project */

/* map strokes */
void undo_stroke_begin(const char *label);
void undo_stroke_cell(int map, int layer, int x, int y,
                      unsigned short ot, unsigned char op,
                      unsigned short nt, unsigned char np);
void undo_stroke_end(void);

/* tables: call before the edit, then after it */
void undo_watch(ui_table *t, const char *label);   /* remember this table's current state */
void undo_watch_actors(void);                      /* the same, for the actors placed on the open map */
void undo_actors_changed(void);
void undo_changed(void);                           /* the watched table just changed */

int  undo_can(void);
int  redo_can(void);
void undo_do(void);
void undo_redo(void);
const char *undo_label(void);                      /* "undo paint" or "" */
const char *redo_label(void);

#endif
