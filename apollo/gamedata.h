/* The records a Moonboy action-RPG is built from. The fields, their ranges and their help text live in
 * gamedata.c; these are just the boxes they live in. */
#ifndef APOLLO_GAMEDATA_H
#define APOLLO_GAMEDATA_H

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
    int cooldown, infects;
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
    int rate, ammo, mag, reload, noise;
    int durability, repair, two_handed;
    char notes[NOTE];
} weapon_t;

typedef struct {
    char name[NM];
    int kind, sprite, stack;
    int pal;
    float weight;
    int value, use, amount, duration, consumed;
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

#endif

/* The rules of the whole game, rather than of one thing in it. One of these per project. */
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
    int  slots, hotbar, weight_on, weight_max, drop_on_death;
    int  xp_on, max_level, xp_curve;
    int  stealth, crouch, noise_walk, noise_run, noise_shot;
    int  fps, start_map, text_speed, transition;
    char notes[NOTE];
} gameplay_t;

extern const ui_schema GAMEPLAY_S;
