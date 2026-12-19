/* The records a Moonboy action-RPG is built from. The fields, their ranges and their help text live in
 * gamedata.c; these are just the boxes they live in. */
#ifndef MOONSTUDIO_GAMEDATA_H
#define MOONSTUDIO_GAMEDATA_H

#include "schema.h"

#define NM   48
#define NOTE 256

typedef struct {
    char name[NM];
    int sprite, scale, frames;
    int pal;
    /* Animation. Each state is a run of frames starting at a sprite on the sheet. */
    int spr_move,   n_move,   spd_move;
    int spr_attack, n_attack, spd_attack;
    int spr_hurt,   n_hurt;
    int spr_death,  n_death,  spd_death;
    int spr_corpse, corpse_mode, corpse_secs, corpse_blocks;
    int hp, armour, headshot;
    float speed, chase_speed;
    int move, spot;
    float sight;
    int lose, calls;
    int attack, damage;
    float reach;
    int cooldown, infects, proj;
    int death, drop;
    float drop_pct;
    int xp, boss;
    char notes[NOTE];
} enemy_t;

typedef struct {
    char name[NM];
    int kind, sprite;
    int pal;
    int damage, pellets;
    float spread, range, knockback;
    int rate, ammo, mag, reload, noise, proj;
    int durability, repair, two_handed;
    char notes[NOTE];
} weapon_t;

typedef struct {
    char name[NM];
    int kind, sprite, stack;
    int pal;
    float weight;
    int value, use, amount, duration, consumed, ammo;
    char notes[NOTE];
} item_t;

typedef struct {
    char name[NM];
    int sprite, scale, mood, faction, move, hp, essential;
    int pal;
    int role;
    /* animation, the same states an enemy has */
    int spr_idle, n_idle, spd_idle;
    int spr_move, n_move, spd_move;
    int spr_talk, n_talk;
    int spr_hurt, n_hurt;
    int spr_death, n_death, spd_death;
    int spr_corpse, corpse_mode, corpse_secs;
    /* trading */
    int sells1, sells2, sells3, sells4, buys_kind, markup, restock;
    /* hiring and allying */
    int hire_cost, hire_item, loyalty, ally_style, ally_weapon, revive;
    /* fighting */
    int weapon, damage, armed;
    /* talking */
    char greeting[NOTE];
    int gives, trades;
    int schedule, home_map;
    char notes[NOTE];
} npc_t;

/* Mounts and vehicles: anything the player rides or drives. */
typedef struct {
    char name[NM];
    int kind, sprite, scale, pal;
    int spr_move, n_move, spd_move;
    int spr_idle, n_idle;
    float speed, accel, turn;
    int   hp, armour, can_break, repair_item;
    int   fuel_on, fuel_item, fuel_burn, fuel_max;
    int   stamina_on, stamina_max, rest_rate;
    int   seats, cargo;
    int   shoot_riding, run_over, run_over_damage;
    int   noise, draws_horde;
    int   crosses_water, crosses_rubble, blocked_by;
    int   mount_time, stays_put, scared_by;
    char  notes[NOTE];
} mount_t;

typedef struct {
    char name[NM];
    int kind;
    char brief[NOTE];
    int target_item, target_enemy, count, time_limit;
    int target_npc, target_map, target_x, target_y;
    int reward_item, reward_count, reward_xp, faction, standing, needs;
    char notes[NOTE];
} quest_t;

typedef struct {
    char name[NM];
    int station, out_item, out_count;
    int in1, n1, in2, n2, in3, n3, in4, n4;
    int time, known, taught_by;
} recipe_t;

typedef struct {
    char name[NM];
    int seed, yield, yield_n, stages, sprite, days, water, season, regrows, attracts;
    int pal;
} crop_t;

typedef struct {
    char name[NM];
    int start, standing, attacks, trades, enemy_of, spill;
    char notes[NOTE];
} faction_t;

extern const ui_schema ENEMY_S, WEAPON_S, ITEM_S, NPC_S, QUEST_S, RECIPE_S, CROP_S, FACTION_S, MOUNT_S;

/* The rules of the whole game, rather than of one thing in it. One of these per project. */
/* Keys written by the project file for gameplay fields where an explicit 0 is a
 * real choice and a missing key must take the engine default. Not part of the schema. */
enum {
    GP_SEEN_FPS = 1 << 0,
    GP_SEEN_GRAVITY_ON = 1 << 1,
    GP_SEEN_COYOTE = 1 << 2,
    GP_SEEN_VAR_JUMP = 1 << 3,
    GP_SEEN_JUMP = 1 << 4,
    GP_SEEN_BTN_JUMP = 1 << 5,
    GP_SEEN_BTN_RUN = 1 << 6,
    GP_SEEN_BTN_ACTION = 1 << 7,
    GP_SEEN_BTN_USE = 1 << 8,
    GP_SEEN_BTN_SLOTS = 1 << 9
};

typedef struct {
    char title[NM];
    int  genre, view, move_style, diagonals;
    float walk, run, accel, friction;
    int  gravity_on;
    float gravity, jump, fall_max;
    int  jumps, coyote, var_jump;
    int  camera, deadzone, shake;
    int  hearts, max_hp, iframes, knockback, aim, shoot_moving, respawn;
    int  hunger, hunger_rate, thirst, thirst_rate, stamina, stamina_drain;
    int  infection, infect_time, daynight, day_len, permadeath;
    int  slots, hotbar, weight_on, weight_max, drop_on_death, money_item;
    int  xp_on, max_level, xp_curve;
    int  stealth, crouch, noise_walk, noise_run, noise_shot;
    int  btn_jump, btn_run, btn_action, btn_use, btn_slots, players_remap;
    int  screen, ui_pal, music_on;
    int  player_spr, player_pal, player_size, start_x, start_y;
    int  fps, start_map, text_speed, transition;
    int  frame_spr, frame_pal;       /* the nine cells a dialogue box is drawn with, and its palette */
    unsigned seen;                   /* which keep-zero keys were present in the project file */
    char notes[NOTE];
} gameplay_t;

extern const ui_schema GAMEPLAY_S;

/* ---- the pieces that let things compose ----------------------------------------------------------
 * A ranged attack used to be the word "ranged" in a dropdown, with nowhere to put a sprite or a sound.
 * These four records are what everything else now points at. */

/* A sound effect. The steps are kept as the console's own sfx.txt text, which means the schema saves
 * them, undo covers them, and the exporter writes them out unchanged. */
typedef struct {
    char name[NM];
    int  inst, speed, loop_a, loop_b;
    char steps[320];
    /* The shape. These sliders WRITE the steps above; the console never sees them and the cart never
     * carries them. They are kept with the project so a sound stays something you can push around,
     * instead of a wall of notes you can only retype. Turn shape off and the steps are yours to
     * hand-place - that is what a sound imported from someone else's cart looks like. */
    int  shape, family, note, len, slide, curve, arp, arp_every;
    int  vib, vib_rate, attack, release, level, scatter, seed, scale;
} sound_t;

/* Something that flies: a bullet, an arrow, a fireball, a thrown rock, a spell. */
typedef struct {
    char name[NM];
    int  sprite, pal, scale, frames, spd_frame, spin;
    float speed, range, gravity, homing;
    int  damage, pierce, bounces, stopped_by, size;
    int  trail, hit_effect, miss_effect;
    int  snd_fire, snd_fly, snd_hit, snd_miss, snd_bounce;
    int  applies;                 /* a status it inflicts */
    char notes[NOTE];
} proj_t;

/* A one-shot thing that happens somewhere: an impact, an explosion, a puff of dust, a pickup sparkle. */
typedef struct {
    char name[NM];
    int  sprite, pal, scale, frames, spd_frame, loops;
    int  sound, shake, light, above;
    int  damage, radius, applies;
    char notes[NOTE];
} effect_t;

/* Something that happens to you over time. Infection, poison, burning, frozen, blessed, bleeding. */
typedef struct {
    char name[NM];
    int  icon, pal;
    int  seconds, stacks, max_stacks;
    int  dps, hps;
    int  speed_pct, damage_pct, defence_pct;
    int  flashes, effect, snd_start, snd_end;
    int  cured_by, cure_chance;
    int  on_end, becomes;
    char notes[NOTE];
} status_t;

extern const ui_schema SOUND_S, PROJ_S, EFFECT_S, STATUS_S;

/* A meter. Health, hunger, thirst, stamina, mana, oxygen, sanity, fuel, heat, radiation - they are all
 * one thing: a number that drains or fills, shows somewhere, and does something when it empties. Four
 * hardcoded survival switches became this. */
typedef struct {
    char name[NM];
    int  icon, pal, hud, hud_slot, colour_shade;
    int  start, maximum, units;
    int  drain_per_min, regen_per_min, regen_delay;
    int  drain_running, drain_attacking, drain_at_night;
    int  empty_does, empty_dps, empty_status, empty_meter;
    int  full_does, full_status;
    int  refill_kind, snd_low, low_at;
    int  blocks_running, blocks_attacking;
    char notes[NOTE];
} meter_t;

/* A variable or a flag: the memory a game keeps about itself. Quest progress, switches, counters,
 * whether a door was opened, how many coins you have. */
typedef struct {
    char name[NM];
    int  kind, start, minimum, maximum;
    int  saved, shown, show_icon;
    char notes[NOTE];
} var_t;

extern const ui_schema METER_S, VAR_S;

void sound_play(const sound_t *s, int loop);
/* The same cart the play button builds, measured instead of heard. */
int  sound_render_test(const sound_t *s, int *peak, int *loud, int *total);

/* A music pattern: four sounds playing at once, one per lane, for as long as the longest of them.
 * A song is the patterns in order, with flags saying where it loops. This is the console's own
 * music.txt model, so what you build here is what it plays. */
typedef struct {
    char name[NM];
    int  lane1, lane2, lane3, lane4;
    int  flag, order;
    char notes[NOTE];
} pattern_t;

/* An action: one thing that happens. The fields shown change with what you pick, so choosing
 * "Show some words" asks for words and choosing "Go to another map" asks which map. */
typedef struct {
    char name[NM];
    int  what;
    char text[NOTE];
    int  who, target_map, tx, ty, transition;
    int  item, count, meter, amount, status, var, var_op, var_val;
    int  sound, music, effect, enemy, npc, quest;
    int  amount2, spawn_npc, frames, shake, cam_x, cam_y, talk;
    /* A step can be skipped. The same question a trigger asks about whether to run at all, asked
     * again about one step of it, which is what lets a scene fork without the list stopping being
     * a list you can read from the top. */
    int  only_item, only_var, only_var_op, only_var_val;
    char notes[NOTE];
} action_t;

/* A trigger: when something happens, do a list of actions. This is what lets one console make a
 * cutscene, a shop door, a pressure plate, a wave spawner and a game-over screen. */
typedef struct {
    char name[NM];
    int  when, repeat;
    int  map, x, y, w, h;
    int  by_who, needs_item, needs_var, needs_var_op, needs_var_val;
    int  every_sec, delay;
    /* Eight was not a scene, it was a door. */
    int  act1, act2, act3, act4,  act5,  act6,  act7,  act8;
    int  act9, act10, act11, act12, act13, act14, act15, act16;
    int  show_on_map;
    char notes[NOTE];
} trigger_t;

/* A conversation: the boxes of one exchange, in order, each with whoever is saying it. Dialogue used
 * to need one action record per box and a trigger slot for each, so a four-line exchange ate half a
 * trigger and lived in four places. This is the thing an author actually edits. */
#define TALK_LINES 6
typedef struct {
    char name[NM];
    int  who1; char line1[NOTE];
    int  who2; char line2[NOTE];
    int  who3; char line3[NOTE];
    int  who4; char line4[NOTE];
    int  who5; char line5[NOTE];
    int  who6; char line6[NOTE];
    int  ask;  char question[NOTE];
    char ans1[NM]; int act1;
    char ans2[NM]; int act2;
    char ans3[NM]; int act3;
    char notes[NOTE];
} talk_t;

extern const ui_schema PATTERN_S, ACTION_S, TRIGGER_S, TALK_S;

/* The kinds of step an action can be, for anything that has to offer the choice. */
const char *const *moonstudio_when_list(void);
int                moonstudio_when_count(void);
const char *const *moonstudio_what_list(void);
int                moonstudio_what_count(void);
const char        *moonstudio_what_name(int i);

/* One line saying what a step does, for a list you read rather than a record you open. */
void action_summary(const action_t *a, char *out, int cap);
/* The step list itself: n consecutive reference fields of `s` starting at field fi0, each holding
 * an action number or -1. `owner` names what they belong to, for naming new steps. */
int  ui_script(const ui_schema *s, void *rec, int fi0, int n, const char *owner);
/* The steps of a record that has a step list, in order, empties left out. */
int  script_steps(const ui_schema *s, const void *rec, int *out, int max);
/* What a step's "Only if" says, in a few words; 0 when the step always runs. */
int  step_condition(const action_t *a, char *out, int cap);

#endif   /* MOONSTUDIO_GAMEDATA_H - this closes the include guard, which used to close halfway up the file
            and left everything below it unprotected. Nothing had included this header twice, so it
            never showed until something did. */
