/* The list of steps a trigger runs, edited where you are looking at it.
 *
 * Before this, writing "the door creaks, someone speaks, you go inside" meant going to the ACTIONS
 * tab, making a record, naming it, coming back to TRIGGERS, finding it in a dropdown, and doing all
 * of that again twice. Three lines of a scene cost six tab changes and three names nobody will ever
 * read. The data was never the problem - twenty-eight kinds of step, all of them working - it was
 * that the editor made you address them by name from another room.
 *
 * So the steps live on the trigger now: one row each, saying what the step does rather than what it
 * is called, dragged to reorder, opened in place to change, and added from a menu that makes the
 * record for you.
 */
#include <stdio.h>
#include <string.h>
#include "ui.h"
#include "schema.h"
#include "world.h"
#include "gamedata.h"

/* The name of a record in another table, or a dash when nothing is chosen. Nothing in the editor
 * should ever show a bare number to mean a thing that has a name. */
static const char *ref_name(const char *kind, int idx)
{
    if (idx < 0) return "-";
    ui_table *t = tbl_find(kind);
    if (!t || idx >= t->n) return "-";
    const char *n = tbl_name(t, idx);
    return (n && *n) ? n : "-";
}

/* One line saying what this step actually does, which is the thing you are scanning the list for.
 * The step's own name is deliberately not used: a name is what you call something, and in a list of
 * steps you want to read the scene, not a column of labels somebody had to invent. */
void action_summary(const action_t *a, char *out, int cap)
{
    if (!a) { snprintf(out, (size_t)cap, "-"); return; }
    const char *what = moonstudio_what_name(a->what);
    switch (a->what) {
    case 1: {                                    /* Show some words */
        char line[80]; int n = 0;
        for (const char *p = a->text; *p && n < (int)sizeof line - 1; p++)
            line[n++] = (*p == '\n') ? ' ' : *p;
        line[n] = 0;
        while (n > 0 && line[n - 1] == ' ') line[--n] = 0;
        if (!n) { snprintf(out, (size_t)cap, "Say  (nothing yet)"); return; }
        if (a->npc >= 0) snprintf(out, (size_t)cap, "%s:  %s", ref_name("npc", a->npc), line);
        else             snprintf(out, (size_t)cap, "Say:  %s", line);
        return;
    }
    case 2: snprintf(out, (size_t)cap, "Give %d x %s", a->count, ref_name("item", a->item)); return;
    case 3: snprintf(out, (size_t)cap, "Take %d x %s", a->count, ref_name("item", a->item)); return;
    case 4: snprintf(out, (size_t)cap, "%s %+d", ref_name("meter", a->meter), a->amount); return;
    case 5: snprintf(out, (size_t)cap, "Apply %s", ref_name("status", a->status)); return;
    case 6: snprintf(out, (size_t)cap, "Clear %s", ref_name("status", a->status)); return;
    case 7: snprintf(out, (size_t)cap, "%s = %d", ref_name("variable", a->var), a->var_val); return;
    case 8: snprintf(out, (size_t)cap, "%s %+d", ref_name("variable", a->var), a->var_val); return;
    case 9: snprintf(out, (size_t)cap, "Sound:  %s", ref_name("sound", a->sound)); return;
    case 10: snprintf(out, (size_t)cap, "Music from %s", ref_name("pattern", a->music)); return;
    case 12: snprintf(out, (size_t)cap, "Effect:  %s", ref_name("effect", a->effect)); return;
    case 13: snprintf(out, (size_t)cap, "Spawn %d x %s", a->amount2, ref_name("enemy", a->enemy)); return;
    case 14: snprintf(out, (size_t)cap, "Spawn %s", ref_name("npc", a->spawn_npc)); return;
    case 16: snprintf(out, (size_t)cap, "Go to map %d at %d,%d", a->target_map, a->tx, a->ty); return;
    case 17: snprintf(out, (size_t)cap, "Camera to %d,%d", a->cam_x, a->cam_y); return;
    case 18: snprintf(out, (size_t)cap, "Shake, strength %d", a->shake); return;
    case 21: snprintf(out, (size_t)cap, "Wait %d frames  (%.1fs)", a->frames, a->frames / 60.0); return;
    case 22: snprintf(out, (size_t)cap, "Start quest:  %s", ref_name("quest", a->quest)); return;
    case 23: snprintf(out, (size_t)cap, "Finish quest:  %s", ref_name("quest", a->quest)); return;
    case 24: snprintf(out, (size_t)cap, "Shop:  %s", ref_name("npc", a->who)); return;
    case 27: snprintf(out, (size_t)cap, "Conversation:  %s", ref_name("talk", a->talk)); return;
    default: snprintf(out, (size_t)cap, "%s", what); return;   /* the ones with nothing to add */
    }
}

/* ---------------------------------------------------------------------------------------------
 * The widget.
 *
 * The slots are a fixed row of integers in the record - act1, act2, ... - where -1 is empty. That
 * stays, because the console reads them that way. What changes is that nothing above this line has
 * to think in slots: the list is kept packed, so there is never a hole in the middle of a scene for
 * somebody to wonder about.
 */

#define MAXSTEP 16

static int *slot_of(const ui_schema *s, void *rec, int fi0, int i)
{
    return (int *)((unsigned char *)rec + s->f[fi0 + i].off);
}



/* Which step is open for editing. Editor state, not the project's: it is not saved, and it is kept
 * per record so that clicking between triggers does not leave a stray row hanging open. */
static const void *open_rec;
static int open_row = -1;

/* Make a step. The record is created here rather than asked for, which is the whole point: a step
 * is something you add to a scene, not a thing you go and file in another tab first. */
static int new_action(int what, const char *owner, int nth)
{
    ui_table *acts = tbl_find("action");
    if (!acts) return -1;
    int k = tbl_add(acts);
    if (k < 0) return -1;
    action_t *a = (action_t *)tbl_at(acts, k);
    if (!a) return -1;
    a->what = what;
    /* Named after where it is used, because something has to appear in the ACTIONS list and
       "Front door 2" tells you where to look while "Show some words 7" does not. */
    snprintf(a->name, sizeof a->name, "%.24s %d", (owner && *owner) ? owner : "Step", nth);
    return k;
}

/* The steps of a record that has a step list, in order, empties left out. Reads them through the
 * schema rather than walking the struct, because "act1 to act8 are eight ints in a row" is true
 * today and is nobody's promise. */
int script_steps(const ui_schema *s, const void *rec, int *out, int max)
{
    if (!s || !s->script_key || !rec) return 0;
    int fi0 = -1;
    for (int i = 0; i < s->nf; i++)
        if (s->f[i].key && !strcmp(s->f[i].key, s->script_key)) { fi0 = i; break; }
    if (fi0 < 0) return 0;
    int k = 0;
    for (int i = 0; i < s->script_n && k < max; i++) {
        int v = *(const int *)((const unsigned char *)rec + s->f[fi0 + i].off);
        if (v >= 0) out[k++] = v;
    }
    return k;
}

/* What a step's "Only if" says, in a few words, or nothing when it always runs. */
int step_condition(const action_t *a, char *out, int cap)
{
    if (!a || (a->only_item < 0 && a->only_var < 0)) return 0;
    static const char *const OPS[] = { "is", "is not", "is over", "is under", "is at least" };
    int op = (a->only_var_op >= 0 && a->only_var_op < 5) ? a->only_var_op : 0;
    if (a->only_item >= 0 && a->only_var >= 0)
        snprintf(out, (size_t)cap, "only with %s, and %s %s %d", ref_name("item", a->only_item),
                 ref_name("variable", a->only_var), OPS[op], a->only_var_val);
    else if (a->only_item >= 0)
        snprintf(out, (size_t)cap, "only with %s", ref_name("item", a->only_item));
    else
        snprintf(out, (size_t)cap, "only if %s %s %d", ref_name("variable", a->only_var),
                 OPS[op], a->only_var_val);
    return 1;
}

int ui_script(const ui_schema *s, void *rec, int fi0, int n, const char *owner)
{
    if (n > MAXSTEP) n = MAXSTEP;
    int changed = 0, dirty = 0;
    ui_table *acts = tbl_find("action");

    /* The slots are read into a list with the empties taken out, and only written back when
       something is actually done to them. Packing them in place on the way past would have meant
       that merely looking at a trigger could change the project and ask to be saved. */
    int list[MAXSTEP], used = 0;
    for (int i = 0; i < n; i++) { int v = *slot_of(s, rec, fi0, i); if (v >= 0) list[used++] = v; }

    if (!used) { ui_row1(22); ui_label_dim("Nothing happens yet. Add the first step below."); }

    for (int i = 0; i < used; i++) {
        action_t *a = acts ? (action_t *)tbl_at(acts, list[i]) : NULL;
        char sum[160];
        action_summary(a, sum, sizeof sum);
        int open = (open_rec == rec && open_row == i);

        const int w[5] = { 24, -1, 24, 24, 24 };
        ui_row(5, w, 26);

        ui_rect numr = ui_next();
        char num[16]; snprintf(num, sizeof num, "%d", i + 1);
        ui_draw_text_c(numr, num, UI_MINT_DIM);

        ui_rect sr = ui_next();
        ui_fill(sr, open ? UI_EDGE : UI_SUNK);
        ui_line_rect(sr, (open || ui_hover(sr)) ? UI_MINT : UI_EDGE);
        ui_clip(sr);
        {
            const char *kind = a ? moonstudio_what_name(a->what) : "-";
            ui_draw_text(sr.x + 6, sr.y + 5, kind, UI_MINT_DIM);
            int x = sr.x + 6 + ui_text_w(kind) + 14;
            ui_draw_text(x, sr.y + 5, sum, open ? UI_PALE : UI_MINT);
            /* A step that only sometimes runs has to say so on the row, or the list stops being
               something you can read from the top and know what happens. */
            char only[120];
            if (a && step_condition(a, only, sizeof only))
                ui_draw_text(x + ui_text_w(sum) + 16, sr.y + 5, only, UI_GOLD);
        }
        ui_clip_off();
        if (ui_press(sr)) ui_drag_set("step", i, sum);
        if (ui_click(sr)) { open_rec = rec; open_row = open ? -1 : i; }
        ui_tip("Click to open it. Drag it to move it up or down the list.");
        {
            int from;
            if (ui_drop(sr, "step", &from) && from != i && from < used) {
                int moved = list[from];
                if (from < i) for (int k = from; k < i; k++) list[k] = list[k + 1];
                else          for (int k = from; k > i; k--) list[k] = list[k - 1];
                list[i] = moved;
                open_rec = rec; open_row = i;
                dirty = 1;
            }
        }

        int up = ui_icon_button("^", "Move this step up");
        int dn = ui_icon_button("v", "Move this step down");
        int rm = ui_icon_button("x", "Take this step out");

        if (up && i > 0) {
            int t = list[i - 1]; list[i - 1] = list[i]; list[i] = t;
            if (open) open_row = i - 1;
            dirty = 1;
        }
        if (dn && i < used - 1) {
            int t = list[i + 1]; list[i + 1] = list[i]; list[i] = t;
            if (open) open_row = i + 1;
            dirty = 1;
        }
        if (rm) {
            /* Only this list forgets it. The step itself stays in the ACTIONS tab, because throwing
               away somebody's writing because they moved it off a list would be unforgivable. */
            for (int k = i; k < used - 1; k++) list[k] = list[k + 1];
            used--;
            if (open) open_row = -1;
            dirty = 1;
            i--;
            continue;
        }

        if (open && a) {
            /* The step's own questions, in place and set in from the left, so the list above and
               below it still reads as a list rather than the form running on. */
            ui_space(2);
            ui_indent(28);
            changed |= ui_form(&ACTION_S, a);
            ui_outdent(28);
            ui_space(8);
        }
    }

    ui_space(4);
    {
        /* One control, one meaning: choose what happens next and the step is made and opened. The
           first entry is the invitation rather than a kind, so the resting state of the menu does
           not read as "Do nothing". */
        static const char *opts[64];
        static int nopts;
        if (!nopts) {
            nopts = moonstudio_what_count();
            if (nopts > 64) nopts = 64;
            const char *const *w = moonstudio_what_list();
            for (int k = 0; k < nopts; k++) opts[k] = w[k];
            opts[0] = "+ add a step";
        }
        const int w2[2] = { -1, 1 };
        ui_row(2, w2, 28);
        if (used >= n) {
            ui_label_dim("That is all %d steps this can hold.", n);
            ui_next();
        } else {
            static int pick;
            pick = 0;
            if (ui_dropdown("Add", &pick, opts, nopts) && pick > 0) {
                int k = new_action(pick, owner, used + 1);
                if (k >= 0) { list[used++] = k; open_rec = rec; open_row = used - 1; dirty = 1; }
            }
            ui_tip("Pick what happens next. The step is made for you and opened to fill in.");
            ui_next();
        }
    }

    if (dirty) {
        for (int i = 0; i < n; i++) *slot_of(s, rec, fi0, i) = (i < used) ? list[i] : -1;
        changed = 1;
    }
    return changed;
}
