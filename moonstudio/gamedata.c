/* What a Moonboy game is made of - any Moonboy game.
 *
 * Each record type below is declared once. The editor's tab, its property form, its save format and its
 * loader all come out of these tables, so a new field is one line here and nothing else. Every field
 * carries a help line, because the person using this may never have made a game before.
 *
 * Nothing here belongs to one genre. A meter is health or hunger or mana or oxygen; a status is poison or
 * burning or an infection that turns you; a projectile is a bullet or an arrow or a thrown rock. The test
 * this file has to pass is whether the same console could make one game nine different ways. */
#include "gamedata.h"
#include "sfxshape.h"
#include "sound.h"
#include <stddef.h>

#define F(st, m)  offsetof(st, m), sizeof(((st *)0)->m)
#define N(st, m)  offsetof(st, m), 0

static const char *const SCALES[]  = { "8 x 8", "16 x 16", "32 x 32", "64 x 64" };
static const char *const MOVE[]    = { "Stand still", "Wander", "Pace left and right", "Pace up and down",
                                       "Follow a path", "Chase the player", "Keep its distance", "Flee" };
static const char *const SPOT[]    = { "Never (always asleep)", "Sight", "Sound", "Smell",
                                       "Sight and sound", "Anything nearby" };
static const char *const ATTACK[]  = { "Touch", "Swipe (short reach)", "Lunge", "Spit (ranged)",
                                       "Throw", "Explode", "Call for help" };
static const char *const DEATH[]   = { "Vanish", "Leave a corpse", "Split into two", "Explode",
                                       "Drop and stay down (can get up)" };
static const char *const CORPSE[]  = { "Gone at once", "Stays for a while", "Stays forever",
                                       "Sinks into the ground" };
static const char *const WKIND[]   = { "Melee", "Pistol", "Shotgun", "Rifle", "Automatic", "Thrown", "Placed trap" };
static const char *const AMMO[]    = { "None", "Pistol rounds", "Shells", "Rifle rounds", "Fuel", "Battery" };
static const char *const IKIND[]   = { "Junk", "Food", "Medicine", "Ammo", "Material", "Key item",
                                       "Clothing", "Seed", "Tool" };
static const char *const USES[]    = { "Cannot be used", "Heals", "Cures a status", "Restores stamina",
                                       "Buffs for a while", "Unlocks something", "Plants a crop" };
static const char *const NPCMOOD[] = { "Friendly", "Wary", "Hostile", "Trader", "Quest giver", "Silent" };
static const char *const ROLE[]    = { "Just lives here", "Shopkeeper", "Travelling trader", "Quest giver",
                                       "Gun for hire", "Joins you as an ally", "Healer", "Trainer",
                                       "Guard", "Mechanic", "Farmer", "Story character", "Enemy in disguise" };
static const char *const BUYS[]    = { "Anything", "Junk and materials", "Food and water", "Medicine",
                                       "Ammo", "Weapons", "Nothing - sells only" };
static const char *const ALLYST[]  = { "Follows and fights", "Follows, hangs back", "Holds position",
                                       "Guards a place", "Scavenges for you", "Carries your things" };
static const char *const SCHED[]   = { "Always in the same place", "Indoors at night",
                                       "Works by day, sleeps at night", "Only appears at night",
                                       "Wanders between maps" };
static const char *const MKIND[]   = { "Animal mount", "Bicycle", "Motorbike", "Car", "Truck", "Boat",
                                       "Cart (pulled)", "Something else" };
static const char *const BLOCKEDBY[] = { "Nothing", "Rubble and debris", "Water", "Fences and doors",
                                         "Anything solid" };
static const char *const SCARED[]  = { "Nothing", "Gunfire", "Zombies nearby", "Fire", "The dark" };
static const char *const QKIND[]   = { "Fetch (bring me things)", "Kill (clear them out)",
                                       "Reach a place", "Talk to someone", "Survive for a time",
                                       "Escort someone", "Build or craft something" };
static const char *const FACMOOD[] = { "Hostile", "Unfriendly", "Neutral", "Friendly", "Allied" };
static const char *const STATION[] = { "By hand", "Workbench", "Campfire", "Chemistry set", "Forge", "Reloading bench" };
static const char *const SEASON[]  = { "Any", "Spring", "Summer", "Autumn", "Winter" };
static const char *const NOISE[]   = { "Silent", "Quiet", "Normal", "Loud", "Very loud" };

/* ---------------------------------------------------------------- enemies */
static const ui_field ENEMY_F[] = {
 { "", "Identity", F_TITLE, 0,0, 0,0,0, NULL,0, NULL, NULL, 0 },
 { "name", "Name", F_TEXT, F(enemy_t, name), 0,0,0, NULL,0, NULL, "Editor only. The player never sees it unless a dialogue uses it.", 0 },
 { "sprite", "Sprite", F_SPRITE, N(enemy_t, sprite), 0,1023,1, NULL,0, NULL, "First frame on the sprite sheet.", 0 },
 { "pal", "Palette", F_PALETTE, N(enemy_t, pal), 0,49,1, NULL,0, NULL, "Which of the console's 50 palettes this is drawn in.", 0 },
 { "frames", "Walk frames", F_INT, N(enemy_t, frames), 1,8,1, NULL,0, NULL, "How many frames the walk cycle uses.", 0 },
 { "", "Animation", F_TITLE, 0,0, 0,0,0, NULL,0, NULL, NULL, 0 },
 { "spr_move", "Walking - first frame", F_SPRITE, N(enemy_t, spr_move), 0,4095,1, NULL,0, NULL, "The frames that follow it on the sheet are used in order.", 0 },
 { "n_move", "Walking - how many", F_INT, N(enemy_t, n_move), 1,16,1, NULL,0, NULL, NULL, 0 },
 { "spd_move", "Walking - ticks a frame", F_INT, N(enemy_t, spd_move), 1,60,1, NULL,0, NULL, "Lower is faster. 8 is a steady shuffle.", 0 },
 { "", "Walking, as it will look", F_ANIM, 0,0, 0,0,0, NULL,0, "spr_move,n_move,spd_move,pal", NULL, 0 },
 { "spr_attack", "Attacking - first frame", F_SPRITE, N(enemy_t, spr_attack), 0,4095,1, NULL,0, NULL, NULL, 0 },
 { "n_attack", "Attacking - how many", F_INT, N(enemy_t, n_attack), 1,16,1, NULL,0, NULL, NULL, 0 },
 { "spd_attack", "Attacking - ticks a frame", F_INT, N(enemy_t, spd_attack), 1,60,1, NULL,0, NULL, NULL, 0 },
 { "", "Attacking, as it will look", F_ANIM, 0,0, 0,0,0, NULL,0, "spr_attack,n_attack,spd_attack,pal", NULL, 0 },
 { "spr_hurt", "Being hurt - first frame", F_SPRITE, N(enemy_t, spr_hurt), 0,4095,1, NULL,0, NULL, "Shown for the flinch after a hit.", 0 },
 { "n_hurt", "Being hurt - how many", F_INT, N(enemy_t, n_hurt), 1,16,1, NULL,0, NULL, NULL, 0 },
 { "spr_death", "Dying - first frame", F_SPRITE, N(enemy_t, spr_death), 0,4095,1, NULL,0, NULL, "Played once, then the corpse takes over.", 0 },
 { "n_death", "Dying - how many", F_INT, N(enemy_t, n_death), 1,16,1, NULL,0, NULL, NULL, 0 },
 { "spd_death", "Dying - ticks a frame", F_INT, N(enemy_t, spd_death), 1,60,1, NULL,0, NULL, NULL, 0 },
 { "", "Dying, as it will look", F_ANIM, 0,0, 0,0,0, NULL,0, "spr_death,n_death,spd_death,pal", NULL, 0 },

 { "", "The corpse", F_TITLE, 0,0, 0,0,0, NULL,0, NULL, NULL, 0 },
 { "spr_corpse", "Corpse picture", F_SPRITE, N(enemy_t, spr_corpse), 0,4095,1, NULL,0, NULL, "What is left lying there.", 0 },
 { "corpse_mode", "Corpses", F_ENUM, N(enemy_t, corpse_mode), 0,3,1, CORPSE,4, NULL, "Corpses that stay cost sprites on screen. Many of them at once will slow the console.", 0 },
 { "corpse_secs", "Stays for (seconds)", F_INT, N(enemy_t, corpse_secs), 1,600,1, NULL,0, NULL, NULL, 0, "corpse_mode", 0x0Au },
 { "corpse_blocks", "Corpse blocks the way", F_BOOL, N(enemy_t, corpse_blocks), 0,1,1, NULL,0, NULL, "Off means you walk over it. On makes a pile of bodies into cover.", 0, "corpse_mode", 0x0Eu },

 { "", "Body", F_TITLE, 0,0, 0,0,0, NULL,0, NULL, NULL, 0 },
 { "hp", "Health", F_INT, N(enemy_t, hp), 1,999,1, NULL,0, NULL, "Damage it soaks before dying.", 0 },
 { "armour", "Armour", F_INT, N(enemy_t, armour), 0,20,1, NULL,0, NULL, "Taken off every hit. Armour 2 makes a 3-damage pistol do 1.", 0 },
 { "headshot", "Headshot kills it", F_BOOL, N(enemy_t, headshot), 0,1,1, NULL,0, NULL, "A hit from directly in front drops it in one.", 0 },
 { "speed", "Walk speed", F_FLOAT, N(enemy_t, speed), 0,4,0.05f, NULL,0, NULL, "Tiles per frame. 0.4 shuffles, 1.5 runs.", 0 },
 { "chase_speed", "Chase speed", F_FLOAT, N(enemy_t, chase_speed), 0,6,0.05f, NULL,0, NULL, "Speed once it has noticed the player.", 0 },

 { "", "Brain", F_TITLE, 0,0, 0,0,0, NULL,0, NULL, NULL, 0 },
 { "move", "Idle behaviour", F_ENUM, N(enemy_t, move), 0,7,1, MOVE,8, NULL, "What it does before it notices anyone.", 0 },
 { "spot", "Notices the player by", F_ENUM, N(enemy_t, spot), 0,5,1, SPOT,6, NULL, "Sound hears gunfire and running. Smell ignores walls.", 0 },
 { "sight", "Notice range", F_SLIDER, N(enemy_t, sight), 0,24,0, NULL,0, NULL, "In tiles.", 0 },
 { "lose", "Gives up after", F_INT, N(enemy_t, lose), 0,600,1, NULL,0, NULL, "Frames of not seeing the player before it wanders off. 60 = one second.", 0 },
 { "calls", "Calls others nearby", F_BOOL, N(enemy_t, calls), 0,1,1, NULL,0, NULL, "Wakes every other actor inside its notice range.", 0 },

 { "", "Attack", F_TITLE, 0,0, 0,0,0, NULL,0, NULL, NULL, 0 },
 { "attack", "Attack", F_ENUM, N(enemy_t, attack), 0,6,1, ATTACK,7, NULL, NULL, 0 },
 { "proj", "What it spits or throws", F_REF, N(enemy_t, proj), 0,0,0, NULL,0, "proj", "Only for the ranged attacks. Make it on the PROJECTILES tab.", 0, "attack", 0x18u },
 { "damage", "Damage", F_INT, N(enemy_t, damage), 0,99,1, NULL,0, NULL, "Hearts taken per hit.", 0 },
 { "reach", "Reach", F_FLOAT, N(enemy_t, reach), 0,16,0.25f, NULL,0, NULL, "In tiles. 1.0 is touching.", 0 },
 { "cooldown", "Frames between attacks", F_INT, N(enemy_t, cooldown), 1,600,1, NULL,0, NULL, NULL, 0 },
 { "infects", "Can infect the player", F_BOOL, N(enemy_t, infects), 0,1,1, NULL,0, NULL, "Starts the infection timer. Cure it with medicine.", 0 },

 { "", "When it dies", F_TITLE, 0,0, 0,0,0, NULL,0, NULL, NULL, 0 },
 { "death", "Death", F_ENUM, N(enemy_t, death), 0,4,1, DEATH,5, NULL, NULL, 0 },
 { "drop", "Usually drops", F_REF, N(enemy_t, drop), 0,0,0, NULL,0, "item", "Which item, if the roll succeeds.", 0 },
 { "drop_pct", "Drop chance", F_SLIDER, N(enemy_t, drop_pct), 0,100,0, NULL,0, NULL, "Per cent.", 0 },
 { "xp", "XP given", F_INT, N(enemy_t, xp), 0,9999,1, NULL,0, NULL, NULL, 0 },
 { "boss", "Is a boss", F_BOOL, N(enemy_t, boss), 0,1,1, NULL,0, NULL, "Shows a health bar and will not despawn.", 0 },
 { "notes", "Designer notes", F_NOTE, F(enemy_t, notes), 0,0,0, NULL,0, NULL, NULL, 4 },
};
const ui_schema ENEMY_S = { "enemy", "ENEMIES", "enemy", sizeof(enemy_t),
    offsetof(enemy_t, name), sizeof(((enemy_t *)0)->name), ENEMY_F, (int)(sizeof ENEMY_F / sizeof *ENEMY_F), 128 };

/* ---------------------------------------------------------------- weapons */
static const ui_field WEAPON_F[] = {
 { "", "Identity", F_TITLE, 0,0, 0,0,0, NULL,0, NULL, NULL, 0 },
 { "name", "Name", F_TEXT, F(weapon_t, name), 0,0,0, NULL,0, NULL, NULL, 0 },
 { "kind", "Kind", F_ENUM, N(weapon_t, kind), 0,6,1, WKIND,7, NULL, NULL, 0 },
 { "sprite", "Sprite", F_SPRITE, N(weapon_t, sprite), 0,1023,1, NULL,0, NULL, "Shown in the inventory and in the player's hand.", 0 },
 { "pal", "Palette", F_PALETTE, N(weapon_t, pal), 0,49,1, NULL,0, NULL, "Which of the console's 50 palettes this is drawn in.", 0 },

 { "", "Damage", F_TITLE, 0,0, 0,0,0, NULL,0, NULL, NULL, 0 },
 { "damage", "Damage per hit", F_INT, N(weapon_t, damage), 0,999,1, NULL,0, NULL, NULL, 0 },
 { "pellets", "Shots per trigger", F_INT, N(weapon_t, pellets), 1,16,1, NULL,0, NULL, "A shotgun fires several at once.", 0 },
 { "spread", "Spread", F_SLIDER, N(weapon_t, spread), 0,45,0, NULL,0, NULL, "Degrees either side. 0 is dead straight.", 0 },
 { "range", "Range", F_FLOAT, N(weapon_t, range), 0.5f,32,0.5f, NULL,0, NULL, "In tiles.", 0 },
 { "knockback", "Knockback", F_SLIDER, N(weapon_t, knockback), 0,8,0, NULL,0, NULL, NULL, 0 },

 { "", "Handling", F_TITLE, 0,0, 0,0,0, NULL,0, NULL, NULL, 0 },
 { "rate", "Frames between shots", F_INT, N(weapon_t, rate), 1,240,1, NULL,0, NULL, "Lower is faster. 60 = one shot a second.", 0 },
 { "proj", "What it fires", F_REF, N(weapon_t, proj), 0,0,0, NULL,0, "proj", "Make it on the PROJECTILES tab. A melee weapon leaves this blank.", 0, "kind", 0x7Eu },
 { "ammo", "Ammo type", F_ENUM, N(weapon_t, ammo), 0,5,1, AMMO,6, NULL, "Melee weapons use None.", 0 },
 { "mag", "Magazine", F_INT, N(weapon_t, mag), 0,200,1, NULL,0, NULL, "0 means it never reloads.", 0 },
 { "reload", "Reload frames", F_INT, N(weapon_t, reload), 0,600,1, NULL,0, NULL, NULL, 0 },
 { "noise", "Noise", F_ENUM, N(weapon_t, noise), 0,4,1, NOISE,5, NULL, "Loud weapons wake anything that listens for sound. 0 is not silent: noise = Noise shot * (noise + 1) / 3, so 0 still makes a third of the shot noise.", 0 },

 { "", "Wear", F_TITLE, 0,0, 0,0,0, NULL,0, NULL, NULL, 0 },
 { "durability", "Durability", F_INT, N(weapon_t, durability), 0,9999,1, NULL,0, NULL, "Uses before it breaks. 0 never breaks.", 0 },
 { "repair", "Repaired with", F_REF, N(weapon_t, repair), 0,0,0, NULL,0, "item", NULL, 0 },
 { "two_handed", "Two handed", F_BOOL, N(weapon_t, two_handed), 0,1,1, NULL,0, NULL, "Cannot be used with a shield or a torch.", 0 },
 { "notes", "Designer notes", F_NOTE, F(weapon_t, notes), 0,0,0, NULL,0, NULL, NULL, 3 },
};
const ui_schema WEAPON_S = { "weapon", "WEAPONS", "weapon", sizeof(weapon_t),
    offsetof(weapon_t, name), sizeof(((weapon_t *)0)->name), WEAPON_F, (int)(sizeof WEAPON_F / sizeof *WEAPON_F), 64 };

/* ---------------------------------------------------------------- items */
static const ui_field ITEM_F[] = {
 { "name", "Name", F_TEXT, F(item_t, name), 0,0,0, NULL,0, NULL, NULL, 0 },
 { "kind", "Kind", F_ENUM, N(item_t, kind), 0,8,1, IKIND,9, NULL, NULL, 0 },
 { "sprite", "Sprite", F_SPRITE, N(item_t, sprite), 0,1023,1, NULL,0, NULL, NULL, 0 },
 { "pal", "Palette", F_PALETTE, N(item_t, pal), 0,49,1, NULL,0, NULL, "Which of the console's 50 palettes this is drawn in.", 0 },
 { "stack", "Stacks up to", F_INT, N(item_t, stack), 1,99,1, NULL,0, NULL, "How many fit in one inventory slot.", 0 },
 { "weight", "Weight", F_FLOAT, N(item_t, weight), 0,100,0.1f, NULL,0, NULL, "The player can carry a limited total.", 0 },
 { "ammo", "Which ammo", F_ENUM, N(item_t, ammo), 0,5,1, AMMO,6, NULL, "Only for Ammo items: which weapons it loads.", 0, "kind", 0x08u },
 { "value", "Trade value", F_INT, N(item_t, value), 0,9999,1, NULL,0, NULL, NULL, 0 },

 { "", "Using it", F_TITLE, 0,0, 0,0,0, NULL,0, NULL, NULL, 0 },
 { "use", "What it does", F_ENUM, N(item_t, use), 0,6,1, USES,7, NULL, NULL, 0 },
 { "amount", "How much", F_INT, N(item_t, amount), 0,999,1, NULL,0, NULL, "Hearts healed, stamina restored, and so on.", 0 },
 { "duration", "Lasts (frames)", F_INT, N(item_t, duration), 0,36000,1, NULL,0, NULL, "For buffs. 60 = one second.", 0 },
 { "consumed", "Used up", F_BOOL, N(item_t, consumed), 0,1,1, NULL,0, NULL, NULL, 0 },
 { "notes", "Designer notes", F_NOTE, F(item_t, notes), 0,0,0, NULL,0, NULL, NULL, 3 },
};
const ui_schema ITEM_S = { "item", "ITEMS", "item", sizeof(item_t),
    offsetof(item_t, name), sizeof(((item_t *)0)->name), ITEM_F, (int)(sizeof ITEM_F / sizeof *ITEM_F), 255 };

/* ---------------------------------------------------------------- NPCs */
static const ui_field NPC_F[] = {
 { "name", "Name", F_TEXT, F(npc_t, name), 0,0,0, NULL,0, NULL, "The player sees this above their head.", 0 },
 { "sprite", "Sprite", F_SPRITE, N(npc_t, sprite), 0,1023,1, NULL,0, NULL, NULL, 0 },
 { "pal", "Palette", F_PALETTE, N(npc_t, pal), 0,49,1, NULL,0, NULL, "Which of the console's 50 palettes this is drawn in.", 0 },
 { "mood", "Mood", F_ENUM, N(npc_t, mood), 0,5,1, NPCMOOD,6, NULL, NULL, 0 },
 { "role", "What they are", F_ENUM, N(npc_t, role), 0,12,1, ROLE,13, NULL, "Decides which sections below apply.", 0 },

 { "", "Animation", F_TITLE, 0,0, 0,0,0, NULL,0, NULL, NULL, 0 },
 { "spr_idle", "Standing - first frame", F_SPRITE, N(npc_t, spr_idle), 0,4095,1, NULL,0, NULL, "Frames that follow on the sheet are used in order.", 0 },
 { "n_idle", "Standing - how many", F_INT, N(npc_t, n_idle), 1,16,1, NULL,0, NULL, NULL, 0 },
 { "spd_idle", "Standing - ticks a frame", F_INT, N(npc_t, spd_idle), 1,60,1, NULL,0, NULL, NULL, 0 },
 { "", "Standing, as it will look", F_ANIM, 0,0, 0,0,0, NULL,0, "spr_idle,n_idle,spd_idle,pal", NULL, 0 },
 { "spr_move", "Walking - first frame", F_SPRITE, N(npc_t, spr_move), 0,4095,1, NULL,0, NULL, NULL, 0 },
 { "n_move", "Walking - how many", F_INT, N(npc_t, n_move), 1,16,1, NULL,0, NULL, NULL, 0 },
 { "spd_move", "Walking - ticks a frame", F_INT, N(npc_t, spd_move), 1,60,1, NULL,0, NULL, NULL, 0 },
 { "", "Walking, as it will look", F_ANIM, 0,0, 0,0,0, NULL,0, "spr_move,n_move,spd_move,pal", NULL, 0 },
 { "spr_talk", "Talking - first frame", F_SPRITE, N(npc_t, spr_talk), 0,4095,1, NULL,0, NULL, "Played while a dialogue box is open.", 0 },
 { "n_talk", "Talking - how many", F_INT, N(npc_t, n_talk), 1,16,1, NULL,0, NULL, NULL, 0 },
 { "spr_hurt", "Being hurt - first frame", F_SPRITE, N(npc_t, spr_hurt), 0,4095,1, NULL,0, NULL, NULL, 0 },
 { "n_hurt", "Being hurt - how many", F_INT, N(npc_t, n_hurt), 1,16,1, NULL,0, NULL, NULL, 0 },
 { "spr_death", "Dying - first frame", F_SPRITE, N(npc_t, spr_death), 0,4095,1, NULL,0, NULL, NULL, 0 },
 { "n_death", "Dying - how many", F_INT, N(npc_t, n_death), 1,16,1, NULL,0, NULL, NULL, 0 },
 { "spd_death", "Dying - ticks a frame", F_INT, N(npc_t, spd_death), 1,60,1, NULL,0, NULL, NULL, 0 },
 { "", "Dying, as it will look", F_ANIM, 0,0, 0,0,0, NULL,0, "spr_death,n_death,spd_death,pal", NULL, 0 },
 { "spr_corpse", "Corpse picture", F_SPRITE, N(npc_t, spr_corpse), 0,4095,1, NULL,0, NULL, NULL, 0 },
 { "corpse_mode", "Corpses", F_ENUM, N(npc_t, corpse_mode), 0,3,1, CORPSE,4, NULL, NULL, 0 },
 { "corpse_secs", "Stays for (seconds)", F_INT, N(npc_t, corpse_secs), 1,600,1, NULL,0, NULL, NULL, 0, "corpse_mode", 0x0Au },

 { "", "Shop", F_TITLE, 0,0, 0,0,0, NULL,0, NULL, NULL, 0, "role", 0x0446u },
 { "sells1", "Sells", F_REF, N(npc_t, sells1), 0,0,0, NULL,0, "item", NULL, 0, "role", 0x0446u },
 { "sells2", "Sells", F_REF, N(npc_t, sells2), 0,0,0, NULL,0, "item", NULL, 0, "role", 0x0446u },
 { "sells3", "Sells", F_REF, N(npc_t, sells3), 0,0,0, NULL,0, "item", NULL, 0, "role", 0x0446u },
 { "sells4", "Sells", F_REF, N(npc_t, sells4), 0,0,0, NULL,0, "item", NULL, 0, "role", 0x0446u },
 { "buys_kind", "Buys", F_ENUM, N(npc_t, buys_kind), 0,6,1, BUYS,7, NULL, NULL, 0, "role", 0x0446u },
 { "markup", "Mark-up (per cent)", F_INT, N(npc_t, markup), 0,500,1, NULL,0, NULL, "100 means they sell at an item's trade value. 150 means half again.", 0, "role", 0x0446u },
 { "restock", "Restocks every (days)", F_INT, N(npc_t, restock), 0,60,1, NULL,0, NULL, "0 never restocks.", 0, "role", 0x0446u },

 { "", "Hiring and allying", F_TITLE, 0,0, 0,0,0, NULL,0, NULL, NULL, 0, "role", 0x0030u },
 { "hire_cost", "Costs to hire", F_INT, N(npc_t, hire_cost), 0,9999,1, NULL,0, NULL, NULL, 0, "role", 0x0030u },
 { "hire_item", "Or wants this item", F_REF, N(npc_t, hire_item), 0,0,0, NULL,0, "item", NULL, 0, "role", 0x0030u },
 { "loyalty", "Leaves if standing drops below", F_INT, N(npc_t, loyalty), -100,100,1, NULL,0, NULL, NULL, 0, "role", 0x0030u },
 { "ally_style", "While with you they", F_ENUM, N(npc_t, ally_style), 0,5,1, ALLYST,6, NULL, NULL, 0, "role", 0x0030u },
 { "ally_weapon", "Fights with", F_REF, N(npc_t, ally_weapon), 0,0,0, NULL,0, "weapon", NULL, 0, "role", 0x0030u },
 { "revive", "Can be revived when downed", F_BOOL, N(npc_t, revive), 0,1,1, NULL,0, NULL, "Off means losing them is permanent.", 0, "role", 0x0030u },

 { "", "If it comes to a fight", F_TITLE, 0,0, 0,0,0, NULL,0, NULL, NULL, 0 },
 { "armed", "Armed", F_BOOL, N(npc_t, armed), 0,1,1, NULL,0, NULL, NULL, 0 },
 { "weapon", "Carries", F_REF, N(npc_t, weapon), 0,0,0, NULL,0, "weapon", NULL, 0, "armed", 0x02u },
 { "damage", "Damage", F_INT, N(npc_t, damage), 0,99,1, NULL,0, NULL, "Used when they carry no weapon.", 0 },

 { "", "Where they are", F_TITLE, 0,0, 0,0,0, NULL,0, NULL, NULL, 0 },
 { "schedule", "Routine", F_ENUM, N(npc_t, schedule), 0,4,1, SCHED,5, NULL, NULL, 0 },
 { "home_map", "Lives on map", F_INT, N(npc_t, home_map), 0,63,1, NULL,0, NULL, NULL, 0 },
 { "faction", "Faction", F_REF, N(npc_t, faction), 0,0,0, NULL,0, "faction", "Their standing with the player follows this faction.", 0 },
 { "move", "Behaviour", F_ENUM, N(npc_t, move), 0,7,1, MOVE,8, NULL, NULL, 0 },
 { "hp", "Health", F_INT, N(npc_t, hp), 1,999,1, NULL,0, NULL, NULL, 0 },
 { "essential", "Cannot be killed", F_BOOL, N(npc_t, essential), 0,1,1, NULL,0, NULL, "Use for anyone a quest needs alive.", 0 },

 { "", "Talking", F_TITLE, 0,0, 0,0,0, NULL,0, NULL, NULL, 0 },
 { "greeting", "First line", F_NOTE, F(npc_t, greeting), 0,0,0, NULL,0, NULL, "What they say when you talk to them.", 3 },
 { "gives", "Gives the quest", F_REF, N(npc_t, gives), 0,0,0, NULL,0, "quest", NULL, 0 },
 { "trades", "Sells", F_BOOL, N(npc_t, trades), 0,1,1, NULL,0, NULL, "Opens a shop when talked to.", 0 },
 { "notes", "Designer notes", F_NOTE, F(npc_t, notes), 0,0,0, NULL,0, NULL, NULL, 3 },
};
const ui_schema NPC_S = { "npc", "NPCs", "NPC", sizeof(npc_t),
    offsetof(npc_t, name), sizeof(((npc_t *)0)->name), NPC_F, (int)(sizeof NPC_F / sizeof *NPC_F), 128 };

/* ---------------------------------------------------------------- quests */
static const ui_field QUEST_F[] = {
 { "name", "Title", F_TEXT, F(quest_t, name), 0,0,0, NULL,0, NULL, "Shown in the quest log.", 0 },
 { "kind", "Kind", F_ENUM, N(quest_t, kind), 0,6,1, QKIND,7, NULL, NULL, 0 },
 { "brief", "Description", F_NOTE, F(quest_t, brief), 0,0,0, NULL,0, NULL, "What the log tells the player to do.", 3 },

 { "", "What finishes it", F_TITLE, 0,0, 0,0,0, NULL,0, NULL, NULL, 0 },
 { "target_item", "Bring this item", F_REF, N(quest_t, target_item), 0,0,0, NULL,0, "item", "For a fetch quest.", 0 },
 { "target_enemy", "Kill this enemy", F_REF, N(quest_t, target_enemy), 0,0,0, NULL,0, "enemy", NULL, 0 },
 { "count", "How many", F_INT, N(quest_t, count), 1,999,1, NULL,0, NULL, NULL, 0 },
 { "target_npc", "Who to talk to", F_REF, N(quest_t, target_npc), 0,0,0, NULL,0, "npc", NULL, 0, "kind", 0x28u },
 { "target_map", "Which map", F_INT, N(quest_t, target_map), 0,63,1, NULL,0, NULL, NULL, 0, "kind", 0x04u },
 { "target_x", "Reach x", F_INT, N(quest_t, target_x), 0,255,1, NULL,0, NULL, "In tiles. Standing within two tiles of it counts.", 0, "kind", 0x04u },
 { "target_y", "Reach y", F_INT, N(quest_t, target_y), 0,255,1, NULL,0, NULL, NULL, 0, "kind", 0x04u },
 { "time_limit", "Time limit (seconds)", F_INT, N(quest_t, time_limit), 0,36000,1, NULL,0, NULL, "Blank defaults to 60 seconds. 0 is not unlimited: a Survive quest with 0 finishes at once.", 0 },

 { "", "Reward", F_TITLE, 0,0, 0,0,0, NULL,0, NULL, NULL, 0 },
 { "reward_item", "Gives item", F_REF, N(quest_t, reward_item), 0,0,0, NULL,0, "item", NULL, 0 },
 { "reward_count", "How many", F_INT, N(quest_t, reward_count), 0,99,1, NULL,0, NULL, NULL, 0 },
 { "reward_xp", "Gives XP", F_INT, N(quest_t, reward_xp), 0,9999,1, NULL,0, NULL, NULL, 0 },
 { "faction", "Pleases faction", F_REF, N(quest_t, faction), 0,0,0, NULL,0, "faction", NULL, 0 },
 { "standing", "Standing change", F_INT, N(quest_t, standing), -100,100,1, NULL,0, NULL, "Can be negative if it angers them.", 0 },
 { "needs", "Needs this quest first", F_REF, N(quest_t, needs), 0,0,0, NULL,0, "quest", "Chains quests into a story.", 0 },
 { "notes", "Designer notes", F_NOTE, F(quest_t, notes), 0,0,0, NULL,0, NULL, NULL, 3 },
};
const ui_schema QUEST_S = { "quest", "QUESTS", "quest", sizeof(quest_t),
    offsetof(quest_t, name), sizeof(((quest_t *)0)->name), QUEST_F, (int)(sizeof QUEST_F / sizeof *QUEST_F), 128 };

/* ---------------------------------------------------------------- crafting */
static const ui_field RECIPE_F[] = {
 { "name", "Name", F_TEXT, F(recipe_t, name), 0,0,0, NULL,0, NULL, NULL, 0 },
 { "station", "Made at", F_ENUM, N(recipe_t, station), 0,5,1, STATION,6, NULL, NULL, 0 },
 { "out_item", "Makes", F_REF, N(recipe_t, out_item), 0,0,0, NULL,0, "item", NULL, 0 },
 { "out_count", "How many", F_INT, N(recipe_t, out_count), 1,99,1, NULL,0, NULL, NULL, 0 },

 { "", "Ingredients", F_TITLE, 0,0, 0,0,0, NULL,0, NULL, NULL, 0 },
 { "in1", "Ingredient 1", F_REF, N(recipe_t, in1), 0,0,0, NULL,0, "item", NULL, 0 },
 { "n1", "How many", F_INT, N(recipe_t, n1), 0,99,1, NULL,0, NULL, NULL, 0 },
 { "in2", "Ingredient 2", F_REF, N(recipe_t, in2), 0,0,0, NULL,0, "item", NULL, 0 },
 { "n2", "How many", F_INT, N(recipe_t, n2), 0,99,1, NULL,0, NULL, NULL, 0 },
 { "in3", "Ingredient 3", F_REF, N(recipe_t, in3), 0,0,0, NULL,0, "item", NULL, 0 },
 { "n3", "How many", F_INT, N(recipe_t, n3), 0,99,1, NULL,0, NULL, NULL, 0 },
 { "in4", "Ingredient 4", F_REF, N(recipe_t, in4), 0,0,0, NULL,0, "item", NULL, 0 },
 { "n4", "How many", F_INT, N(recipe_t, n4), 0,99,1, NULL,0, NULL, NULL, 0 },

 { "", "Conditions", F_TITLE, 0,0, 0,0,0, NULL,0, NULL, NULL, 0 },
 { "time", "Takes (seconds)", F_INT, N(recipe_t, time), 0,3600,1, NULL,0, NULL, "0 is instant.", 0 },
 { "known", "Known from the start", F_BOOL, N(recipe_t, known), 0,1,1, NULL,0, NULL, "Otherwise the player must find the recipe.", 0 },
 { "taught_by", "Taught by item", F_REF, N(recipe_t, taught_by), 0,0,0, NULL,0, "item", "A note or book that unlocks it.", 0 },
};
const ui_schema RECIPE_S = { "recipe", "CRAFTING", "recipe", sizeof(recipe_t),
    offsetof(recipe_t, name), sizeof(((recipe_t *)0)->name), RECIPE_F, (int)(sizeof RECIPE_F / sizeof *RECIPE_F), 128 };

/* ---------------------------------------------------------------- farming */
static const ui_field CROP_F[] = {
 { "name", "Name", F_TEXT, F(crop_t, name), 0,0,0, NULL,0, NULL, NULL, 0 },
 { "seed", "Grown from", F_REF, N(crop_t, seed), 0,0,0, NULL,0, "item", NULL, 0 },
 { "yield", "Harvests into", F_REF, N(crop_t, yield), 0,0,0, NULL,0, "item", NULL, 0 },
 { "yield_n", "How many", F_INT, N(crop_t, yield_n), 1,20,1, NULL,0, NULL, NULL, 0 },
 { "stages", "Growth stages", F_INT, N(crop_t, stages), 1,6,1, NULL,0, NULL, "Each stage is a sprite, drawn in order.", 0 },
 { "sprite", "First stage sprite", F_SPRITE, N(crop_t, sprite), 0,1023,1, NULL,0, NULL, "The later stages follow it on the sheet.", 0 },
 { "days", "Days per stage", F_INT, N(crop_t, days), 1,30,1, NULL,0, NULL, NULL, 0 },
 { "pal", "Palette", F_PALETTE, N(crop_t, pal), 0,49,1, NULL,0, NULL, "Which of the console's 50 palettes this is drawn in.", 0 },
 { "water", "Needs watering", F_BOOL, N(crop_t, water), 0,1,1, NULL,0, NULL, "Dries out and dies if left.", 0 },
 { "season", "Season", F_ENUM, N(crop_t, season), 0,4,1, SEASON,5, NULL, NULL, 0 },
 { "regrows", "Regrows after harvest", F_BOOL, N(crop_t, regrows), 0,1,1, NULL,0, NULL, NULL, 0 },
 { "attracts", "Attracts", F_REF, N(crop_t, attracts), 0,0,0, NULL,0, "enemy", "Ripe crops can draw something in at night.", 0 },
};
const ui_schema CROP_S = { "crop", "FARMING", "crop", sizeof(crop_t),
    offsetof(crop_t, name), sizeof(((crop_t *)0)->name), CROP_F, (int)(sizeof CROP_F / sizeof *CROP_F), 64 };

/* ---------------------------------------------------------------- factions */
static const ui_field FACTION_F[] = {
 { "name", "Name", F_TEXT, F(faction_t, name), 0,0,0, NULL,0, NULL, NULL, 0 },
 { "start", "Starting attitude", F_ENUM, N(faction_t, start), 0,4,1, FACMOOD,5, NULL, "How they feel about the player at the start.", 0 },
 { "standing", "Starting standing", F_INT, N(faction_t, standing), -100,100,1, NULL,0, NULL, "-100 shoots on sight, +100 opens every door.", 0 },
 { "attacks", "Attacks on sight below", F_INT, N(faction_t, attacks), -100,100,1, NULL,0, NULL, NULL, 0 },
 { "trades", "Will trade above", F_INT, N(faction_t, trades), -100,100,1, NULL,0, NULL, NULL, 0 },
 { "enemy_of", "Enemy of", F_REF, N(faction_t, enemy_of), 0,0,0, NULL,0, "faction", "Helping one angers the other.", 0 },
 { "spill", "Standing spills over by", F_INT, N(faction_t, spill), 0,100,1, NULL,0, NULL, "Per cent of the change passed to their enemy, negated.", 0 },
 { "notes", "Designer notes", F_NOTE, F(faction_t, notes), 0,0,0, NULL,0, NULL, NULL, 3 },
};
const ui_schema FACTION_S = { "faction", "FACTIONS", "faction", sizeof(faction_t),
    offsetof(faction_t, name), sizeof(((faction_t *)0)->name), FACTION_F, (int)(sizeof FACTION_F / sizeof *FACTION_F), 32 };

/* ---------------------------------------------------------------- the rules of the game */
static const char *const GENRE[]  = { "Action RPG (Zelda-like)", "Platformer", "Top-down shooter",
                                      "Turn-based / grid", "Puzzle", "Something else" };
static const char *const VIEW[]   = { "Top-down", "Side-on" };
static const char *const MOVES[]  = { "Free in 8 directions", "Free in 4 directions",
                                      "One tile at a time (grid)", "Left and right only" };
static const char *const CAMERA[] = { "One screen at a time (flick between rooms)",
                                      "Follows the player smoothly", "Locked on the player",
                                      "Follows, but stops at the map edge" };
static const char *const AIMS[]   = { "Shoots the way you walk", "Hold a button to lock your facing",
                                      "Aim with the second stick / buttons", "Aims at the nearest enemy" };
static const char *const RESPAWN[]= { "Back at the start of the map", "At the last door you used",
                                      "Where you died", "Game over, back to the title" };
static const char *const CURVE[]  = { "Even", "Gets steeper", "Gets much steeper" };
static const char *const TRANS[]  = { "Cut", "Fade to black", "Wipe across", "Push the screen" };
static const char *const FPSOPT[] = { "30 (more room for heavy games)", "60 (smooth)" };
static const char *const SCREENS[] = { "320 x 240  -  the whole panel",
                                       "160 x 120  -  chunky, doubled on the way out" };
static const char *const SPEEDS[] = { "Slow", "Normal", "Fast", "Instant" };
/* Same numbers as the console's own button constants: left/right/up/down are 0..3, then A, B, X, Y, start. */
static const char *const BTNOPTS[] = { "Left", "Right", "Up", "Down", "A", "B", "X", "Y", "Start" };

#define TOPDOWN_GENRES 0x3Du          /* every genre except Platformer (bit 1) */
#define PLATFORM_ONLY  0x02u

static const ui_field GAMEPLAY_F[] = {
 { "title", "Game title", F_TEXT, F(gameplay_t, title), 0,0,0, NULL,0, NULL, "Shown on the console's menu.", 0 },

 { "", "The player", F_TITLE, 0,0, 0,0,0, NULL,0, NULL, NULL, 0 },
 { "player_spr", "First frame", F_SPRITE, N(gameplay_t, player_spr), 0,4095,1, NULL,0, NULL,
   "Sixteen frames follow it on the sheet: four walking, for up, right, down then left.", 0 },
 { "player_size", "Size", F_ENUM, N(gameplay_t, player_size), 0,3,1, SCALES,4, NULL, NULL, 0 },
 { "player_pal", "Palette", F_PALETTE, N(gameplay_t, player_pal), 0,49,1, NULL,0, NULL, NULL, 0 },
 { "", "Walking, as it will look", F_ANIM, 0,0, 0,0,0, NULL,0, "player_spr,,,player_pal", NULL, 0 },
 { "start_x", "Starts at x", F_INT, N(gameplay_t, start_x), 0,255,1, NULL,0, NULL, "In tiles, on the starting map.", 0 },
 { "start_y", "Starts at y", F_INT, N(gameplay_t, start_y), 0,255,1, NULL,0, NULL, NULL, 0 },
 { "ui_pal", "Menus and text", F_PALETTE, N(gameplay_t, ui_pal), 0,49,1, NULL,0, NULL, "The palette the HUD and dialogue boxes are drawn in.", 0 },
 { "music_on", "Start the music", F_BOOL, N(gameplay_t, music_on), 0,1,1, NULL,0, NULL, "Plays the first pattern when the game begins.", 0 },

 { "", "What kind of game is this", F_TITLE, 0,0, 0,0,0, NULL,0, NULL, NULL, 0 },
 { "genre", "Genre", F_ENUM, N(gameplay_t, genre), 0,5,1, GENRE,6, NULL, "Sets sensible defaults. You can still change anything below.", 0 },
 { "view", "Camera angle", F_ENUM, N(gameplay_t, view), 0,1,1, VIEW,2, NULL, "Top-down looks down at the floor. Side-on looks at it from the side.", 0 },
 { "move_style", "Movement", F_ENUM, N(gameplay_t, move_style), 0,3,1, MOVES,4, NULL, NULL, 0 },
 { "diagonals", "Allow diagonals", F_BOOL, N(gameplay_t, diagonals), 0,1,1, NULL,0, NULL, "Off means you only ever face up, down, left or right.", 0,
   "move_style", 0x01u },
 { "walk", "Walk speed", F_FLOAT, N(gameplay_t, walk), 0,8,0.05f, NULL,0, NULL, "Tiles per frame.", 0 },
 { "run", "Run speed", F_FLOAT, N(gameplay_t, run), 0,12,0.05f, NULL,0, NULL, "Same as walk speed means no running.", 0 },
 { "accel", "Gets going in", F_SLIDER, N(gameplay_t, accel), 0,30,0, NULL,0, NULL, "Frames to reach full speed. 0 is instant, arcade-like.", 0 },
 { "friction", "Stops in", F_SLIDER, N(gameplay_t, friction), 0,30,0, NULL,0, NULL, "Frames to stop. High values feel like ice.", 0 },

 { "", "Buttons", F_TITLE, 0,0, 0,0,0, NULL,0, NULL, NULL, 0 },
 { "btn_jump", "Jump", F_ENUM, N(gameplay_t, btn_jump), 0,8,1, BTNOPTS,9, NULL, "Side-on games. A jumps by default.", 0 },
 { "btn_run", "Run / hold", F_ENUM, N(gameplay_t, btn_run), 0,8,1, BTNOPTS,9, NULL, "Hold to run. In side-on it is also crouch's button in top-down.", 0 },
 { "btn_action", "Talk / attack", F_ENUM, N(gameplay_t, btn_action), 0,8,1, BTNOPTS,9, NULL, "Talks to people, attacks and gets on a mount. A does this top-down; side-on defaults to Up because A jumps.", 0 },
 { "btn_use", "Use / craft", F_ENUM, N(gameplay_t, btn_use), 0,8,1, BTNOPTS,9, NULL, "Uses the quick slot, plants a seed and opens crafting at a door.", 0 },
 { "btn_slots", "Quick slots", F_ENUM, N(gameplay_t, btn_slots), 0,8,1, BTNOPTS,9, NULL, "Moves to the next quick slot. Top-down also locks your facing with it.", 0 },
 { "players_remap", "Players can change the buttons", F_BOOL, N(gameplay_t, players_remap), 0,1,1, NULL,0, NULL, "Adds a controls list to the START menu so players can rebind these for themselves.", 0 },

 { "", "Gravity and jumping", F_TITLE, 0,0, 0,0,0, NULL,0, NULL, NULL, 0, "view", 0x02u },
 { "gravity_on", "Things fall", F_BOOL, N(gameplay_t, gravity_on), 0,1,1, NULL,0, NULL, "Off makes a flying or swimming game.", 0, "view", 0x02u },
 { "gravity", "Gravity", F_FLOAT, N(gameplay_t, gravity), 0,2,0.01f, NULL,0, NULL, "Pixels added to fall speed each frame.", 0, "view", 0x02u },
 { "jump", "Jump height", F_FLOAT, N(gameplay_t, jump), 0,12,0.1f, NULL,0, NULL, "In tiles.", 0, "view", 0x02u },
 { "fall_max", "Fastest fall", F_FLOAT, N(gameplay_t, fall_max), 0,20,0.1f, NULL,0, NULL, "Stops the player tunnelling through floors.", 0, "view", 0x02u },
 { "jumps", "Jumps in a row", F_INT, N(gameplay_t, jumps), 1,4,1, NULL,0, NULL, "2 gives a double jump.", 0, "view", 0x02u },
 { "coyote", "Grace after a ledge", F_INT, N(gameplay_t, coyote), 0,20,1, NULL,0, NULL, "Frames you can still jump after walking off. 6 feels forgiving.", 0, "view", 0x02u },
 { "var_jump", "Taller jump if held", F_BOOL, N(gameplay_t, var_jump), 0,1,1, NULL,0, NULL, "Tap for a small hop, hold for a full one.", 0, "view", 0x02u },

 { "", "Camera", F_TITLE, 0,0, 0,0,0, NULL,0, NULL, NULL, 0 },
 { "camera", "Camera", F_ENUM, N(gameplay_t, camera), 0,3,1, CAMERA,4, NULL, "Room-at-a-time is the old Zelda feel. Following suits an open world.", 0 },
 { "deadzone", "Slack before it moves", F_INT, N(gameplay_t, deadzone), 0,60,1, NULL,0, NULL, "Pixels the player can move before the camera follows.", 0, "camera", 0x0Eu },
 { "shake", "Screen shake", F_BOOL, N(gameplay_t, shake), 0,1,1, NULL,0, NULL, "On explosions and big hits.", 0 },

 { "", "The player", F_TITLE, 0,0, 0,0,0, NULL,0, NULL, NULL, 0 },
 { "hearts", "Show health as hearts", F_BOOL, N(gameplay_t, hearts), 0,1,1, NULL,0, NULL, "Off shows a number instead.", 0 },
 { "max_hp", "Starting health", F_INT, N(gameplay_t, max_hp), 1,999,1, NULL,0, NULL, NULL, 0 },
 { "iframes", "Safe after a hit", F_INT, N(gameplay_t, iframes), 0,180,1, NULL,0, NULL, "Frames you cannot be hurt again. 60 = one second.", 0 },
 { "knockback", "Knocked back when hit", F_BOOL, N(gameplay_t, knockback), 0,1,1, NULL,0, NULL, NULL, 0 },
 { "respawn", "When you die", F_ENUM, N(gameplay_t, respawn), 0,3,1, RESPAWN,4, NULL, NULL, 0 },
 { "permadeath", "One life only", F_BOOL, N(gameplay_t, permadeath), 0,1,1, NULL,0, NULL, "Wipes the save when you die. Brutal.", 0 },

 { "", "Fighting", F_TITLE, 0,0, 0,0,0, NULL,0, NULL, NULL, 0 },
 { "aim", "Aiming", F_ENUM, N(gameplay_t, aim), 0,3,1, AIMS,4, NULL, "Locking your facing is what lets you circle an enemy while still shooting at it.", 0 },
 { "shoot_moving", "Can shoot while moving", F_BOOL, N(gameplay_t, shoot_moving), 0,1,1, NULL,0, NULL, NULL, 0 },

 /* Hunger, thirst, stamina and infection used to live here as four fixed switches. They are meters and
  * statuses now, which you author yourself on their own tabs - so are mana, oxygen, sanity and fuel. */
 { "", "Day and night", F_TITLE, 0,0, 0,0,0, NULL,0, NULL, NULL, 0 },
 { "daynight", "Day and night", F_BOOL, N(gameplay_t, daynight), 0,1,1, NULL,0, NULL, "Night can darken the screen and change what is awake.", 0 },
 { "day_len", "Minutes in a day", F_INT, N(gameplay_t, day_len), 1,240,1, NULL,0, NULL, NULL, 0, "daynight", 0x02u },

 { "", "Carrying things", F_TITLE, 0,0, 0,0,0, NULL,0, NULL, NULL, 0 },
 { "slots", "Inventory slots", F_INT, N(gameplay_t, slots), 0,64,1, NULL,0, NULL, "0 turns the inventory off entirely.", 0 },
 { "hotbar", "Quick slots", F_INT, N(gameplay_t, hotbar), 0,8,1, NULL,0, NULL, "Reachable without opening the menu.", 0 },
 { "weight_on", "Weight limit", F_BOOL, N(gameplay_t, weight_on), 0,1,1, NULL,0, NULL, NULL, 0 },
 { "weight_max", "Can carry", F_INT, N(gameplay_t, weight_max), 1,999,1, NULL,0, NULL, "Blank defaults to 999. A written 0 is read as 999 too, not as carry nothing; use 1 for the smallest limit.", 0, "weight_on", 0x02u },
 { "money_item", "What people trade in", F_REF, N(gameplay_t, money_item), 0,0,0, NULL,0, "item", "Caps, scrap, coins. Shops charge in this. Leave it blank and nothing can be bought.", 0 },
 { "drop_on_death", "Drop everything on death", F_BOOL, N(gameplay_t, drop_on_death), 0,1,1, NULL,0, NULL, NULL, 0 },

 { "", "Getting stronger", F_TITLE, 0,0, 0,0,0, NULL,0, NULL, NULL, 0 },
 { "xp_on", "Experience and levels", F_BOOL, N(gameplay_t, xp_on), 0,1,1, NULL,0, NULL, NULL, 0 },
 { "max_level", "Highest level", F_INT, N(gameplay_t, max_level), 1,99,1, NULL,0, NULL, NULL, 0, "xp_on", 0x02u },
 { "xp_curve", "Levels get harder", F_ENUM, N(gameplay_t, xp_curve), 0,2,1, CURVE,3, NULL, NULL, 0, "xp_on", 0x02u },

 { "", "Sneaking", F_TITLE, 0,0, 0,0,0, NULL,0, NULL, NULL, 0 },
 { "stealth", "Stealth", F_BOOL, N(gameplay_t, stealth), 0,1,1, NULL,0, NULL, "Turns on noise, cover tiles and line of sight.", 0 },
 { "crouch", "Can crouch", F_BOOL, N(gameplay_t, crouch), 0,1,1, NULL,0, NULL, "Slower, quieter, hides in cover.", 0, "stealth", 0x02u },
 { "noise_walk", "Walking is heard from", F_INT, N(gameplay_t, noise_walk), 0,40,1, NULL,0, NULL, "Tiles.", 0, "stealth", 0x02u },
 { "noise_run", "Running is heard from", F_INT, N(gameplay_t, noise_run), 0,40,1, NULL,0, NULL, "Tiles.", 0, "stealth", 0x02u },
 { "noise_shot", "A gunshot is heard from", F_INT, N(gameplay_t, noise_shot), 0,60,1, NULL,0, NULL, "Tiles. The loudest thing most games have.", 0, "stealth", 0x02u },

 { "", "The console", F_TITLE, 0,0, 0,0,0, NULL,0, NULL, NULL, 0 },
 { "screen", "Screen", F_ENUM, N(gameplay_t, screen), 0,1,1, SCREENS,2, NULL,
   "The panel is 320 x 240. Choosing 160 x 120 draws every pixel twice as big and hands the memory it saves back to your game's code.", 0 },
 { "fps", "Frames per second", F_ENUM, N(gameplay_t, fps), 0,1,1, FPSOPT,2, NULL, NULL, 0 },
 { "start_map", "Starting map", F_INT, N(gameplay_t, start_map), 0,63,1, NULL,0, NULL, "Which map on the Map tab the game opens on.", 0 },
 { "text_speed", "Text speed", F_ENUM, N(gameplay_t, text_speed), 0,3,1, SPEEDS,4, NULL, NULL, 0 },
 { "frame_spr", "Dialogue box frame", F_SPRITE, N(gameplay_t, frame_spr), 0,0,0, NULL,0, NULL, "A 24 x 24 pixel frame starting at this cell: corners, edges and middle, nine 8-pixel squares. Leave it blank for the plain box.", 0 },
 { "frame_pal", "Frame palette", F_PALETTE, N(gameplay_t, frame_pal), 0,49,1, NULL,0, NULL, NULL, 0 },
 { "transition", "Between maps", F_ENUM, N(gameplay_t, transition), 0,3,1, TRANS,4, NULL, NULL, 0 },
 { "notes", "Designer notes", F_NOTE, F(gameplay_t, notes), 0,0,0, NULL,0, NULL, NULL, 4 },
};
const ui_schema GAMEPLAY_S = { "gameplay", "GAMEPLAY", "game", sizeof(gameplay_t),
    offsetof(gameplay_t, title), sizeof(((gameplay_t *)0)->title),
    GAMEPLAY_F, (int)(sizeof GAMEPLAY_F / sizeof *GAMEPLAY_F), 1 };

/* ---------------------------------------------------------------- mounts and vehicles */
static const ui_field MOUNT_F[] = {
 { "name", "Name", F_TEXT, F(mount_t, name), 0,0,0, NULL,0, NULL, NULL, 0 },
 { "kind", "Kind", F_ENUM, N(mount_t, kind), 0,7,1, MKIND,8, NULL, "Animals get stamina, engines get fuel.", 0 },
 { "sprite", "Sprite", F_SPRITE, N(mount_t, sprite), 0,4095,1, NULL,0, NULL, NULL, 0 },
 { "pal", "Palette", F_PALETTE, N(mount_t, pal), 0,49,1, NULL,0, NULL, NULL, 0 },

 { "", "Animation", F_TITLE, 0,0, 0,0,0, NULL,0, NULL, NULL, 0 },
 { "spr_idle", "Standing - first frame", F_SPRITE, N(mount_t, spr_idle), 0,4095,1, NULL,0, NULL, NULL, 0 },
 { "n_idle", "Standing - how many", F_INT, N(mount_t, n_idle), 1,16,1, NULL,0, NULL, NULL, 0 },
 { "spr_move", "Moving - first frame", F_SPRITE, N(mount_t, spr_move), 0,4095,1, NULL,0, NULL, NULL, 0 },
 { "n_move", "Moving - how many", F_INT, N(mount_t, n_move), 1,16,1, NULL,0, NULL, NULL, 0 },
 { "spd_move", "Moving - ticks a frame", F_INT, N(mount_t, spd_move), 1,60,1, NULL,0, NULL, NULL, 0 },
 { "", "Moving, as it will look", F_ANIM, 0,0, 0,0,0, NULL,0, "spr_move,n_move,spd_move,pal", NULL, 0 },

 { "", "Handling", F_TITLE, 0,0, 0,0,0, NULL,0, NULL, NULL, 0 },
 { "speed", "Top speed", F_FLOAT, N(mount_t, speed), 0,12,0.05f, NULL,0, NULL, "Tiles per frame. The player walks at about 0.9.", 0 },
 { "accel", "Gets going in", F_SLIDER, N(mount_t, accel), 0,60,0, NULL,0, NULL, "Frames to reach top speed. A truck should be slow.", 0 },
 { "turn", "Turning", F_SLIDER, N(mount_t, turn), 0,10,0, NULL,0, NULL, "Low turns like a boat, high turns on the spot.", 0 },
 { "mount_time", "Takes (frames) to get on", F_INT, N(mount_t, mount_time), 0,180,1, NULL,0, NULL, "A long mount time makes a chase frightening.", 0 },

 { "", "Keeping it going", F_TITLE, 0,0, 0,0,0, NULL,0, NULL, NULL, 0 },
 { "fuel_on", "Burns fuel", F_BOOL, N(mount_t, fuel_on), 0,1,1, NULL,0, NULL, NULL, 0 },
 { "fuel_item", "Runs on", F_REF, N(mount_t, fuel_item), 0,0,0, NULL,0, "item", NULL, 0, "fuel_on", 0x02u },
 { "fuel_max", "Tank holds", F_INT, N(mount_t, fuel_max), 1,999,1, NULL,0, NULL, NULL, 0, "fuel_on", 0x02u },
 { "fuel_burn", "Seconds a unit lasts", F_INT, N(mount_t, fuel_burn), 1,600,1, NULL,0, NULL, NULL, 0, "fuel_on", 0x02u },
 { "stamina_on", "Tires out", F_BOOL, N(mount_t, stamina_on), 0,1,1, NULL,0, NULL, "For animals, and for pedalling.", 0 },
 { "stamina_max", "Seconds of running", F_INT, N(mount_t, stamina_max), 1,600,1, NULL,0, NULL, NULL, 0, "stamina_on", 0x02u },
 { "rest_rate", "Seconds to recover fully", F_INT, N(mount_t, rest_rate), 1,600,1, NULL,0, NULL, NULL, 0, "stamina_on", 0x02u },
 { "scared_by", "Spooked by", F_ENUM, N(mount_t, scared_by), 0,4,1, SCARED,5, NULL, "A spooked mount throws you off.", 0 },

 { "", "Taking damage", F_TITLE, 0,0, 0,0,0, NULL,0, NULL, NULL, 0 },
 { "hp", "Condition", F_INT, N(mount_t, hp), 1,999,1, NULL,0, NULL, NULL, 0 },
 { "armour", "Protects the rider by", F_INT, N(mount_t, armour), 0,20,1, NULL,0, NULL, "Taken off damage that reaches you while riding.", 0 },
 { "can_break", "Can be wrecked", F_BOOL, N(mount_t, can_break), 0,1,1, NULL,0, NULL, NULL, 0 },
 { "repair_item", "Repaired with", F_REF, N(mount_t, repair_item), 0,0,0, NULL,0, "item", NULL, 0, "can_break", 0x02u },

 { "", "Carrying and fighting", F_TITLE, 0,0, 0,0,0, NULL,0, NULL, NULL, 0 },
 { "seats", "Seats", F_INT, N(mount_t, seats), 1,8,1, NULL,0, NULL, "Allies can ride along.", 0 },
 { "cargo", "Extra inventory slots", F_INT, N(mount_t, cargo), 0,64,1, NULL,0, NULL, NULL, 0 },
 { "shoot_riding", "Can shoot while riding", F_BOOL, N(mount_t, shoot_riding), 0,1,1, NULL,0, NULL, NULL, 0 },
 { "run_over", "Runs actors down", F_BOOL, N(mount_t, run_over), 0,1,1, NULL,0, NULL, NULL, 0 },
 { "run_over_damage", "Damage done by ramming", F_INT, N(mount_t, run_over_damage), 0,999,1, NULL,0, NULL, NULL, 0, "run_over", 0x02u },

 { "", "The world", F_TITLE, 0,0, 0,0,0, NULL,0, NULL, NULL, 0 },
 { "noise", "Noise", F_ENUM, N(mount_t, noise), 0,4,1, NOISE,5, NULL, "A loud engine is a dinner bell.", 0 },
 { "draws_horde", "Draws listeners to it", F_BOOL, N(mount_t, draws_horde), 0,1,1, NULL,0, NULL, "Anything that hears it heads for the vehicle rather than for you.", 0 },
 { "crosses_water", "Crosses water", F_BOOL, N(mount_t, crosses_water), 0,1,1, NULL,0, NULL, NULL, 0 },
 { "crosses_rubble", "Crosses rubble", F_BOOL, N(mount_t, crosses_rubble), 0,1,1, NULL,0, NULL, NULL, 0 },
 { "blocked_by", "Stopped by", F_ENUM, N(mount_t, blocked_by), 0,4,1, BLOCKEDBY,5, NULL, NULL, 0 },
 { "stays_put", "Stays where you leave it", F_BOOL, N(mount_t, stays_put), 0,1,1, NULL,0, NULL, "Off means an animal wanders off.", 0 },
 { "notes", "Designer notes", F_NOTE, F(mount_t, notes), 0,0,0, NULL,0, NULL, NULL, 3 },
};
const ui_schema MOUNT_S = { "mount", "MOUNTS", "mount", sizeof(mount_t),
    offsetof(mount_t, name), sizeof(((mount_t *)0)->name), MOUNT_F, (int)(sizeof MOUNT_F / sizeof *MOUNT_F), 32 };

/* ---------------------------------------------------------------- sounds, projectiles, effects, statuses */
static const char *const STOPBY[]  = { "Walls", "Walls and actors", "Nothing - flies through everything" };
static const char *const ONEND[]   = { "Just wears off", "The victim dies", "The victim turns into something" };
static const char *const PSIZE[]   = { "Tiny (a pixel or two)", "Small", "Medium", "Large" };
static const char *const LIGHTS[]  = { "None", "A little", "A lot" };

/* The instrument list lives in sound.c, filled from the console's own bank at startup, so the editor can
 * never offer an instrument the hardware does not have. */

static const ui_field SOUND_F[] = {
 { "name", "Name", F_TEXT, F(sound_t, name), 0,0,0, NULL,0, NULL, "What you will call it elsewhere in the editor.", 0 },

 { "", "SHAPE", F_TITLE, 0,0, 0,0,0, NULL,0, NULL, NULL, 0 },
 { "shape", "Drive it with sliders", F_BOOL, N(sound_t, shape), 0,1,1, NULL,0, NULL, "On: everything below writes the notes for you. Off: the notes at the bottom are yours to place by hand.", 0 },
 { "family", "Starting point", F_ENUM, N(sound_t, family), 0,0,0, SFX_FAMILY,0, NULL, "A whole sound to begin from. Pick one, then push the sliders around.", 0, "shape", 2 },
 { "inst", "Instrument", F_ENUM, N(sound_t, inst), 0,127,1, MOONSTUDIO_INST,0, NULL, "From the console's built-in bank. Every sound is an instrument playing notes, so this is most of its character.", 0 },
 { "note", "Starting note", F_INT, N(sound_t, note), 0,63,1, NULL,0, NULL, "0 is C1, 63 is D#6 - the console's whole range.", 0, "shape", 2 },
 { "len", "Steps long", F_INT, N(sound_t, len), 1,32,1, NULL,0, NULL, "How many notes it lasts. 2 is a tick, 20 is a whoosh.", 0, "shape", 2 },
 { "slide", "Slide", F_INT, N(sound_t, slide), -36,36,1, NULL,0, NULL, "Semitones travelled from the first note to the last. Negative falls. This one slider is most of what makes a laser a laser.", 0, "shape", 2 },
 { "curve", "Slide shape", F_ENUM, N(sound_t, curve), 0,0,0, SFX_CURVE,0, NULL, "Whether the slide moves evenly or rushes one end.", 0, "shape", 2 },
 { "arp", "Arpeggio", F_ENUM, N(sound_t, arp), 0,0,0, SFX_ARP,0, NULL, "A jump added on top, repeating. Coins and powerups live here.", 0, "shape", 2 },
 { "arp_every", "Jump every", F_INT, N(sound_t, arp_every), 1,8,1, NULL,0, NULL, "Steps between arpeggio jumps.", 0, "arp", 0x1FE },
 { "vib", "Wobble depth", F_INT, N(sound_t, vib), 0,12,1, NULL,0, NULL, "Semitones either side of the line. 0 is none, 5 is an alarm.", 0, "shape", 2 },
 { "vib_rate", "Wobble every", F_INT, N(sound_t, vib_rate), 1,16,1, NULL,0, NULL, "Steps per wobble. Smaller is faster.", 0, "vib", 0x1FFE },
 { "attack", "Fade in", F_INT, N(sound_t, attack), 0,16,1, NULL,0, NULL, "Steps spent rising to full volume. 0 starts loud.", 0, "shape", 2 },
 { "release", "Fade out", F_INT, N(sound_t, release), 0,32,1, NULL,0, NULL, "Steps spent falling away to silence.", 0, "shape", 2 },
 { "level", "Loudest", F_INT, N(sound_t, level), 1,15,1, NULL,0, NULL, "Its peak volume, 1 to 15.", 0, "shape", 2 },
 { "scatter", "Scatter", F_INT, N(sound_t, scatter), 0,12,1, NULL,0, NULL, "Random semitones either side of every note. This is what makes explosions and static.", 0, "shape", 2 },
 { "scale", "Keep to", F_ENUM, N(sound_t, scale), 0,0,0, SFX_SCALE,0, NULL, "Snaps every note to a scale, so a scattered or randomised sound still sounds like music instead of noise.", 0, "shape", 2 },
 { "seed", "Roll", F_INT, N(sound_t, seed), 0,32767,1, NULL,0, NULL, "Which scatter you happened to get. Change it for a different one of the same shape.", 0, "scatter", 0x1FFE },

 { "", "TIMING", F_TITLE, 0,0, 0,0,0, NULL,0, NULL, NULL, 0 },
 { "speed", "Ticks a step", F_INT, N(sound_t, speed), 1,255,1, NULL,0, NULL, "One tick is about 8.3ms. 6 is brisk, 20 is slow.", 0 },
 { "loop_a", "Loop from step", F_INT, N(sound_t, loop_a), 0,31,1, NULL,0, NULL, "Used while the sound is held. Leave both at 0 for no loop.", 0 },
 { "loop_b", "Loop to step", F_INT, N(sound_t, loop_b), 0,32,1, NULL,0, NULL, NULL, 0 },

 { "", "THE NOTES THEMSELVES", F_TITLE, 0,0, 0,0,0, NULL,0, NULL, NULL, 0 },
 { "steps", "Steps", F_NOTE, F(sound_t, steps), 0,0,0, NULL,0, NULL, "The console's own notation: C4:12 E4 G4:15 - . The sliders write this for you; to write it yourself, turn the shape off first or it will be overwritten.", 5 },
};
const ui_schema SOUND_S = { "sound", "SOUNDS", "sound", sizeof(sound_t),
    offsetof(sound_t, name), sizeof(((sound_t *)0)->name), SOUND_F, (int)(sizeof SOUND_F / sizeof *SOUND_F), 64 };

static const ui_field PROJ_F[] = {
 { "name", "Name", F_TEXT, F(proj_t, name), 0,0,0, NULL,0, NULL, NULL, 0 },
 { "sprite", "Sprite", F_SPRITE, N(proj_t, sprite), 0,4095,1, NULL,0, NULL, NULL, 0 },
 { "pal", "Palette", F_PALETTE, N(proj_t, pal), 0,49,1, NULL,0, NULL, NULL, 0 },
 { "frames", "Frames", F_INT, N(proj_t, frames), 1,16,1, NULL,0, NULL, "1 for a still bullet, more for a flickering flame.", 0 },
 { "spd_frame", "Ticks a frame", F_INT, N(proj_t, spd_frame), 1,60,1, NULL,0, NULL, NULL, 0, "frames", 0xFFFFFFFCu },
 { "", "In flight, as it will look", F_ANIM, 0,0, 0,0,0, NULL,0, "sprite,frames,spd_frame,pal", NULL, 0 },
 { "spin", "Spins as it flies", F_BOOL, N(proj_t, spin), 0,1,1, NULL,0, NULL, "For thrown things - axes, rocks, grenades.", 0 },

 { "", "Flight", F_TITLE, 0,0, 0,0,0, NULL,0, NULL, NULL, 0 },
 { "speed", "Speed", F_FLOAT, N(proj_t, speed), 0.1f,16,0.1f, NULL,0, NULL, "Tiles per frame.", 0 },
 { "range", "Range", F_FLOAT, N(proj_t, range), 0.5f,64,0.5f, NULL,0, NULL, "Tiles before it gives up and plays its miss.", 0 },
 { "gravity", "Falls", F_FLOAT, N(proj_t, gravity), 0,2,0.01f, NULL,0, NULL, "0 flies flat. Raise it for arrows and grenades.", 0 },
 { "homing", "Follows its target", F_SLIDER, N(proj_t, homing), 0,100,0, NULL,0, NULL, "0 flies straight, 100 never misses.", 0 },
 { "size", "Size", F_ENUM, N(proj_t, size), 0,3,1, PSIZE,4, NULL, "How big a thing it counts as when deciding what it hit.", 0 },
 { "stopped_by", "Stopped by", F_ENUM, N(proj_t, stopped_by), 0,2,1, STOPBY,3, NULL, NULL, 0 },
 { "pierce", "Passes through", F_INT, N(proj_t, pierce), 0,16,1, NULL,0, NULL, "How many actors it can hit before it stops. 0 stops at the first.", 0 },
 { "bounces", "Bounces", F_INT, N(proj_t, bounces), 0,16,1, NULL,0, NULL, "Off walls.", 0 },

 { "", "What it does", F_TITLE, 0,0, 0,0,0, NULL,0, NULL, NULL, 0 },
 { "damage", "Damage", F_INT, N(proj_t, damage), 0,999,1, NULL,0, NULL, NULL, 0 },
 { "applies", "Leaves behind", F_REF, N(proj_t, applies), 0,0,0, NULL,0, "status", "A status on whatever it hits - burning, poisoned, frozen.", 0 },

 { "", "What you see", F_TITLE, 0,0, 0,0,0, NULL,0, NULL, NULL, 0 },
 { "trail", "Trail", F_REF, N(proj_t, trail), 0,0,0, NULL,0, "effect", "Left behind it as it flies - smoke, sparks.", 0 },
 { "hit_effect", "When it hits", F_REF, N(proj_t, hit_effect), 0,0,0, NULL,0, "effect", NULL, 0 },
 { "miss_effect", "When it misses", F_REF, N(proj_t, miss_effect), 0,0,0, NULL,0, "effect", "Played where it ran out or hit a wall.", 0 },

 { "", "What you hear", F_TITLE, 0,0, 0,0,0, NULL,0, NULL, NULL, 0 },
 { "snd_fire", "Fired", F_REF, N(proj_t, snd_fire), 0,0,0, NULL,0, "sound", NULL, 0 },
 { "snd_fly", "While flying", F_REF, N(proj_t, snd_fly), 0,0,0, NULL,0, "sound", "Loops until it lands.", 0 },
 { "snd_hit", "Hit something", F_REF, N(proj_t, snd_hit), 0,0,0, NULL,0, "sound", NULL, 0 },
 { "snd_miss", "Missed", F_REF, N(proj_t, snd_miss), 0,0,0, NULL,0, "sound", "Hit a wall, or ran out of range.", 0 },
 { "snd_bounce", "Bounced", F_REF, N(proj_t, snd_bounce), 0,0,0, NULL,0, "sound", NULL, 0, "bounces", 0xFFFFFFFEu },
 { "notes", "Designer notes", F_NOTE, F(proj_t, notes), 0,0,0, NULL,0, NULL, NULL, 3 },
};
const ui_schema PROJ_S = { "projectile", "PROJECTILES", "projectile", sizeof(proj_t),
    offsetof(proj_t, name), sizeof(((proj_t *)0)->name), PROJ_F, (int)(sizeof PROJ_F / sizeof *PROJ_F), 64 };

static const ui_field EFFECT_F[] = {
 { "name", "Name", F_TEXT, F(effect_t, name), 0,0,0, NULL,0, NULL, NULL, 0 },
 { "sprite", "First frame", F_SPRITE, N(effect_t, sprite), 0,4095,1, NULL,0, NULL, NULL, 0 },
 { "pal", "Palette", F_PALETTE, N(effect_t, pal), 0,49,1, NULL,0, NULL, NULL, 0 },
 { "frames", "Frames", F_INT, N(effect_t, frames), 1,16,1, NULL,0, NULL, NULL, 0 },
 { "spd_frame", "Ticks a frame", F_INT, N(effect_t, spd_frame), 1,60,1, NULL,0, NULL, NULL, 0 },
 { "", "How it plays", F_ANIM, 0,0, 0,0,0, NULL,0, "sprite,frames,spd_frame,pal", NULL, 0 },
 { "loops", "Repeats", F_INT, N(effect_t, loops), 1,99,1, NULL,0, NULL, "1 plays once and disappears.", 0 },
 { "above", "Drawn over everything", F_BOOL, N(effect_t, above), 0,1,1, NULL,0, NULL, NULL, 0 },
 { "sound", "Sound", F_REF, N(effect_t, sound), 0,0,0, NULL,0, "sound", NULL, 0 },
 { "shake", "Shakes the screen", F_INT, N(effect_t, shake), 0,20,1, NULL,0, NULL, "0 is none.", 0 },
 { "light", "Lights the area", F_ENUM, N(effect_t, light), 0,2,1, LIGHTS,3, NULL, "Only visible at night.", 0 },
 { "damage", "Hurts anything nearby", F_INT, N(effect_t, damage), 0,999,1, NULL,0, NULL, "For explosions. 0 is harmless.", 0 },
 { "radius", "Out to (tiles)", F_INT, N(effect_t, radius), 0,24,1, NULL,0, NULL, NULL, 0, "damage", 0xFFFFFFFEu },
 { "applies", "Leaves behind", F_REF, N(effect_t, applies), 0,0,0, NULL,0, "status", NULL, 0 },
 { "notes", "Designer notes", F_NOTE, F(effect_t, notes), 0,0,0, NULL,0, NULL, NULL, 3 },
};
const ui_schema EFFECT_S = { "effect", "EFFECTS", "effect", sizeof(effect_t),
    offsetof(effect_t, name), sizeof(((effect_t *)0)->name), EFFECT_F, (int)(sizeof EFFECT_F / sizeof *EFFECT_F), 64 };

static const ui_field STATUS_F[] = {
 { "name", "Name", F_TEXT, F(status_t, name), 0,0,0, NULL,0, NULL, "Poisoned, Burning, Frozen, Infected, Blessed.", 0 },
 { "icon", "Icon", F_SPRITE, N(status_t, icon), 0,4095,1, NULL,0, NULL, "Shown beside the health bar while it lasts.", 0 },
 { "pal", "Palette", F_PALETTE, N(status_t, pal), 0,49,1, NULL,0, NULL, NULL, 0 },

 { "", "How long", F_TITLE, 0,0, 0,0,0, NULL,0, NULL, NULL, 0 },
 { "seconds", "Lasts (seconds)", F_INT, N(status_t, seconds), 0,3600,1, NULL,0, NULL, "0 lasts until something cures it.", 0 },
 { "stacks", "Can stack", F_BOOL, N(status_t, stacks), 0,1,1, NULL,0, NULL, "Getting it again makes it worse rather than resetting the clock.", 0 },
 { "max_stacks", "Up to", F_INT, N(status_t, max_stacks), 1,99,1, NULL,0, NULL, NULL, 0, "stacks", 0x02u },

 { "", "What it does", F_TITLE, 0,0, 0,0,0, NULL,0, NULL, NULL, 0 },
 { "dps", "Damage a second", F_INT, N(status_t, dps), 0,99,1, NULL,0, NULL, NULL, 0 },
 { "hps", "Healing a second", F_INT, N(status_t, hps), 0,99,1, NULL,0, NULL, NULL, 0 },
 { "speed_pct", "Speed", F_INT, N(status_t, speed_pct), 0,400,1, NULL,0, NULL, "Per cent of normal. 50 is a bad limp, 150 is a sprint.", 0 },
 { "damage_pct", "Damage dealt", F_INT, N(status_t, damage_pct), 0,400,1, NULL,0, NULL, "Per cent of normal.", 0 },
 { "defence_pct", "Damage taken", F_INT, N(status_t, defence_pct), 0,400,1, NULL,0, NULL, "Per cent of normal.", 0 },
 { "flashes", "Flashes the sprite", F_BOOL, N(status_t, flashes), 0,1,1, NULL,0, NULL, NULL, 0 },
 { "effect", "Shows", F_REF, N(status_t, effect), 0,0,0, NULL,0, "effect", "Played over the victim now and then.", 0 },

 { "", "Starting and ending", F_TITLE, 0,0, 0,0,0, NULL,0, NULL, NULL, 0 },
 { "snd_start", "Sound when it starts", F_REF, N(status_t, snd_start), 0,0,0, NULL,0, "sound", NULL, 0 },
 { "snd_end", "Sound when it ends", F_REF, N(status_t, snd_end), 0,0,0, NULL,0, "sound", NULL, 0 },
 { "cured_by", "Cured by", F_REF, N(status_t, cured_by), 0,0,0, NULL,0, "item", NULL, 0 },
 { "cure_chance", "Cure works (per cent)", F_INT, N(status_t, cure_chance), 1,100,1, NULL,0, NULL, "Blank defaults to 100 per cent. The editor's minimum is 1; a hand-written 0 never cures.", 0 },
 { "on_end", "When the time runs out", F_ENUM, N(status_t, on_end), 0,2,1, ONEND,3, NULL, "This is how you build an infection that turns you.", 0 },
 { "becomes", "Turns into", F_REF, N(status_t, becomes), 0,0,0, NULL,0, "enemy", NULL, 0, "on_end", 0x04u },
 { "notes", "Designer notes", F_NOTE, F(status_t, notes), 0,0,0, NULL,0, NULL, NULL, 3 },
};
const ui_schema STATUS_S = { "status", "STATUSES", "status", sizeof(status_t),
    offsetof(status_t, name), sizeof(((status_t *)0)->name), STATUS_F, (int)(sizeof STATUS_F / sizeof *STATUS_F), 32 };

/* ---------------------------------------------------------------- meters and variables */
static const char *const UNITS[]   = { "A bar", "Hearts", "Pips", "A number", "Hidden" };
static const char *const EMPTYD[]  = { "Nothing", "The player dies", "Takes damage over time",
                                       "Applies a status", "Drains another meter" };
static const char *const FULLD[]   = { "Nothing", "Applies a status", "Overflows into health" };
static const char *const REFILL[]  = { "Only items", "Items and resting", "Resting alone",
                                       "Standing on a tile", "Over time, always" };
/* A whole number first, because a new variable gets kind 0 and a variable that silently clamps
   itself to 1 is a trap: "Add 7" would quietly become 1. */
static const char *const VKIND[]   = { "A whole number", "Yes or no (a flag)", "A timer (counts down)" };
static const char *const HUDSLOT[] = { "Top left", "Top right", "Bottom left", "Bottom right", "Under the player" };

static const ui_field METER_F[] = {
 { "name", "Name", F_TEXT, F(meter_t, name), 0,0,0, NULL,0, NULL, "Health, Hunger, Stamina, Mana, Oxygen, Sanity, Fuel.", 0 },
 { "icon", "Icon", F_SPRITE, N(meter_t, icon), 0,4095,1, NULL,0, NULL, NULL, 0 },
 { "pal", "Palette", F_PALETTE, N(meter_t, pal), 0,49,1, NULL,0, NULL, NULL, 0 },

 { "", "How it reads", F_TITLE, 0,0, 0,0,0, NULL,0, NULL, NULL, 0 },
 { "units", "Drawn as", F_ENUM, N(meter_t, units), 0,4,1, UNITS,5, NULL, NULL, 0 },
 { "hud", "Shown on screen", F_BOOL, N(meter_t, hud), 0,1,1, NULL,0, NULL, "Off keeps it working but hidden - good for a hidden sanity or suspicion meter.", 0 },
 { "hud_slot", "Where", F_ENUM, N(meter_t, hud_slot), 0,4,1, HUDSLOT,5, NULL, NULL, 0, "hud", 0x02u },
 { "colour_shade", "Shade", F_INT, N(meter_t, colour_shade), 1,5,1, NULL,0, NULL, "Which shade of its palette the bar is filled with.", 0, "hud", 0x02u },

 { "", "The numbers", F_TITLE, 0,0, 0,0,0, NULL,0, NULL, NULL, 0 },
 { "maximum", "Maximum", F_INT, N(meter_t, maximum), 1,9999,1, NULL,0, NULL, NULL, 0 },
 { "start", "Starts at", F_INT, N(meter_t, start), 0,9999,1, NULL,0, NULL, NULL, 0 },

 { "", "What empties it", F_TITLE, 0,0, 0,0,0, NULL,0, NULL, NULL, 0 },
 { "drain_per_min", "Drains a minute", F_INT, N(meter_t, drain_per_min), 0,9999,1, NULL,0, NULL, "0 means it only changes when something changes it. Health works this way.", 0 },
 { "drain_running", "Extra while running", F_INT, N(meter_t, drain_running), 0,999,1, NULL,0, NULL, "Per minute. This is what makes a stamina meter.", 0 },
 { "drain_attacking", "Cost per swing or shot", F_INT, N(meter_t, drain_attacking), 0,999,1, NULL,0, NULL, "This is what makes a mana meter.", 0 },
 { "drain_at_night", "Extra at night", F_INT, N(meter_t, drain_at_night), 0,999,1, NULL,0, NULL, "Per minute.", 0 },

 { "", "What fills it", F_TITLE, 0,0, 0,0,0, NULL,0, NULL, NULL, 0 },
 { "refill_kind", "Refilled by", F_ENUM, N(meter_t, refill_kind), 0,4,1, REFILL,5, NULL, NULL, 0 },
 { "regen_per_min", "Comes back a minute", F_INT, N(meter_t, regen_per_min), 0,9999,1, NULL,0, NULL, NULL, 0 },
 { "regen_delay", "After resting (seconds)", F_INT, N(meter_t, regen_delay), 0,600,1, NULL,0, NULL, "How long you must go unhurt before it starts coming back.", 0 },

 { "", "When it runs out", F_TITLE, 0,0, 0,0,0, NULL,0, NULL, NULL, 0 },
 { "empty_does", "At zero", F_ENUM, N(meter_t, empty_does), 0,4,1, EMPTYD,5, NULL, NULL, 0 },
 { "empty_dps", "Damage a second", F_INT, N(meter_t, empty_dps), 0,99,1, NULL,0, NULL, NULL, 0, "empty_does", 0x04u },
 { "empty_status", "Applies", F_REF, N(meter_t, empty_status), 0,0,0, NULL,0, "status", NULL, 0, "empty_does", 0x08u },
 { "empty_meter", "Drains", F_REF, N(meter_t, empty_meter), 0,0,0, NULL,0, "meter", "Hunger at zero eating into health is how most survival games do it.", 0, "empty_does", 0x10u },
 { "blocks_running", "Cannot run at zero", F_BOOL, N(meter_t, blocks_running), 0,1,1, NULL,0, NULL, NULL, 0 },
 { "blocks_attacking", "Cannot attack at zero", F_BOOL, N(meter_t, blocks_attacking), 0,1,1, NULL,0, NULL, NULL, 0 },
 { "low_at", "Counts as low below", F_INT, N(meter_t, low_at), 0,9999,1, NULL,0, NULL, NULL, 0 },
 { "snd_low", "Sound when low", F_REF, N(meter_t, snd_low), 0,0,0, NULL,0, "sound", "A heartbeat, a gasp, a warning beep.", 0 },

 { "", "When it is full", F_TITLE, 0,0, 0,0,0, NULL,0, NULL, NULL, 0 },
 { "full_does", "At full", F_ENUM, N(meter_t, full_does), 0,2,1, FULLD,3, NULL, NULL, 0 },
 { "full_status", "Applies", F_REF, N(meter_t, full_status), 0,0,0, NULL,0, "status", NULL, 0, "full_does", 0x02u },
 { "notes", "Designer notes", F_NOTE, F(meter_t, notes), 0,0,0, NULL,0, NULL, NULL, 3 },
};
const ui_schema METER_S = { "meter", "METERS", "meter", sizeof(meter_t),
    offsetof(meter_t, name), sizeof(((meter_t *)0)->name), METER_F, (int)(sizeof METER_F / sizeof *METER_F), 16 };

static const ui_field VAR_F[] = {
 { "name", "Name", F_TEXT, F(var_t, name), 0,0,0, NULL,0, NULL, "Met the doctor, Coins, Doors opened, Alarm raised.", 0 },
 { "kind", "Kind", F_ENUM, N(var_t, kind), 0,2,1, VKIND,3, NULL, NULL, 0 },
 { "start", "Starts at", F_INT, N(var_t, start), -9999,9999,1, NULL,0, NULL, NULL, 0 },
 { "minimum", "Lowest", F_INT, N(var_t, minimum), -9999,9999,1, NULL,0, NULL, NULL, 0, "kind", 0x06u },
 { "maximum", "Highest", F_INT, N(var_t, maximum), -9999,9999,1, NULL,0, NULL, NULL, 0, "kind", 0x06u },
 { "saved", "Kept in the save file", F_BOOL, N(var_t, saved), 0,1,1, NULL,0, NULL, "Off resets it every time the game starts.", 0 },
 { "shown", "Shown on screen", F_BOOL, N(var_t, shown), 0,1,1, NULL,0, NULL, "For a coin count or a timer.", 0 },
 { "show_icon", "Beside this icon", F_SPRITE, N(var_t, show_icon), 0,4095,1, NULL,0, NULL, NULL, 0, "shown", 0x02u },
 { "notes", "Designer notes", F_NOTE, F(var_t, notes), 0,0,0, NULL,0, NULL, NULL, 3 },
};
const ui_schema VAR_S = { "variable", "VARIABLES", "variable", sizeof(var_t),
    offsetof(var_t, name), sizeof(((var_t *)0)->name), VAR_F, (int)(sizeof VAR_F / sizeof *VAR_F), 128 };

/* ---------------------------------------------------------------- music, actions, triggers */
static const char *const PFLAG[]  = { "Play on to the next", "Loop starts here", "Loop back from here",
                                      "Stop after this" };
static const char *const WHEN[]   = { "The player steps in", "The player leaves",
                                      "The player presses the button here", "The map starts",
                                      "A timer, over and over", "A variable changes",
                                      "An actor here dies", "The player touches it" };
static const char *const REPEAT[] = { "Once ever", "Once each visit", "Every time", "While inside" };
static const char *const VOP[]    = { "is", "is not", "is more than", "is less than", "is at least" };
static const char *const BYWHO[]  = { "The player", "Anyone", "Only an ally", "Only an enemy" };

/* The actions. Adding one is a line here plus its fields; nothing else changes. */
static const char *const WHAT[] = {
 "Do nothing",
 "Show some words",
 "Give an item", "Take an item",
 "Change a meter", "Apply a status", "Clear a status",
 "Set a variable", "Add to a variable",
 "Play a sound", "Play music", "Stop the music",
 "Show an effect here",
 "Spawn an enemy", "Spawn an NPC", "Remove what is here",
 "Go to another map", "Move the camera", "Shake the screen",
 "Lock the player", "Unlock the player",
 "Wait",
 "Start a quest", "Finish a quest",
 "Open a shop", "Save the game", "End the game",
 "Have a conversation", "Stop here",
};
#define WHAT_N ((int)(sizeof WHAT / sizeof *WHAT))

/* The step list needs these too, and it is a different file. */
const char *const *moonstudio_when_list(void)  { return WHEN; }
int                moonstudio_when_count(void) { return 8; }
const char *const *moonstudio_what_list(void)  { return WHAT; }
int                moonstudio_what_count(void) { return WHAT_N; }
const char        *moonstudio_what_name(int i) { return (i >= 0 && i < WHAT_N) ? WHAT[i] : "?"; }
/* which action kinds each field belongs to, as a bitmask over WHAT */
#define W_WORDS   (1u<<1)
#define W_ITEM    ((1u<<2)|(1u<<3))
#define W_METER   (1u<<4)
#define W_STATUS  ((1u<<5)|(1u<<6))
#define W_VAR     ((1u<<7)|(1u<<8))
#define W_SOUND   (1u<<9)
#define W_MUSIC   (1u<<10)
#define W_EFFECT  (1u<<12)
#define W_ENEMY   (1u<<13)
#define W_NPC     (1u<<14)
#define W_SPAWN   ((1u<<13)|(1u<<14))
#define W_MAP     (1u<<16)
#define W_CAMERA  (1u<<17)
#define W_SHAKE   (1u<<18)
#define W_WAIT    (1u<<21)
#define W_QUEST   ((1u<<22)|(1u<<23))
#define W_SHOP    (1u<<24)
#define W_TALK    (1u<<27)

static const ui_field ACTION_F[] = {
 { "name", "Name", F_TEXT, F(action_t, name), 0,0,0, NULL,0, NULL, "Only so you can find it in the list.", 0 },
 { "what", "What happens", F_ENUM, N(action_t, what), 0,WHAT_N-1,1, WHAT,WHAT_N, NULL, "Everything below changes with this.", 0 },

 { "text", "The words", F_NOTE, F(action_t, text), 0,0,0, NULL,0, NULL, "What the box says. Keep lines short - the screen is 160 pixels wide.", 4, "what", W_WORDS },
 { "npc", "Said by", F_REF, N(action_t, npc), 0,0,0, NULL,0, "npc", "Their name and face appear with it.", 0, "what", W_WORDS },

 { "item", "Which item", F_REF, N(action_t, item), 0,0,0, NULL,0, "item", NULL, 0, "what", W_ITEM },
 { "count", "How many", F_INT, N(action_t, count), 1,99,1, NULL,0, NULL, NULL, 0, "what", W_ITEM },

 { "meter", "Which meter", F_REF, N(action_t, meter), 0,0,0, NULL,0, "meter", NULL, 0, "what", W_METER },
 { "amount", "By how much", F_INT, N(action_t, amount), -9999,9999,1, NULL,0, NULL, "Negative takes it away.", 0, "what", W_METER },

 { "status", "Which status", F_REF, N(action_t, status), 0,0,0, NULL,0, "status", NULL, 0, "what", W_STATUS },

 { "var", "Which variable", F_REF, N(action_t, var), 0,0,0, NULL,0, "variable", NULL, 0, "what", W_VAR },
 { "var_val", "To what", F_INT, N(action_t, var_val), -9999,9999,1, NULL,0, NULL, NULL, 0, "what", W_VAR },

 { "sound", "Which sound", F_REF, N(action_t, sound), 0,0,0, NULL,0, "sound", NULL, 0, "what", W_SOUND },
 { "music", "Which pattern to start at", F_REF, N(action_t, music), 0,0,0, NULL,0, "pattern", NULL, 0, "what", W_MUSIC },
 { "effect", "Which effect", F_REF, N(action_t, effect), 0,0,0, NULL,0, "effect", NULL, 0, "what", W_EFFECT },

 { "enemy", "Which enemy", F_REF, N(action_t, enemy), 0,0,0, NULL,0, "enemy", NULL, 0, "what", W_ENEMY },
 { "spawn_npc", "Which person", F_REF, N(action_t, spawn_npc), 0,0,0, NULL,0, "npc", NULL, 0, "what", W_NPC },
 { "amount2", "How many", F_INT, N(action_t, amount2), 1,64,1, NULL,0, NULL, "A wave. They appear around this spot.", 0, "what", W_SPAWN },

 { "target_map", "Which map", F_INT, N(action_t, target_map), 0,63,1, NULL,0, NULL, NULL, 0, "what", W_MAP },
 { "tx", "Arrive at x", F_INT, N(action_t, tx), 0,255,1, NULL,0, NULL, "In tiles.", 0, "what", W_MAP },
 { "ty", "Arrive at y", F_INT, N(action_t, ty), 0,255,1, NULL,0, NULL, NULL, 0, "what", W_MAP },
 { "transition", "How", F_ENUM, N(action_t, transition), 0,3,1, TRANS,4, NULL, NULL, 0, "what", W_MAP },

 { "cam_x", "Look at x", F_INT, N(action_t, cam_x), 0,255,1, NULL,0, NULL, "In tiles. The camera pans there and holds, then goes back to the player.", 0, "what", W_CAMERA },
 { "cam_y", "Look at y", F_INT, N(action_t, cam_y), 0,255,1, NULL,0, NULL, NULL, 0, "what", W_CAMERA },
 { "shake", "How hard", F_INT, N(action_t, shake), 1,20,1, NULL,0, NULL, NULL, 0, "what", W_SHAKE },
 { "frames", "For how long (frames)", F_INT, N(action_t, frames), 1,3600,1, NULL,0, NULL, "60 is a second.", 0, "what", (W_WAIT|W_SHAKE|W_CAMERA) },
 { "quest", "Which quest", F_REF, N(action_t, quest), 0,0,0, NULL,0, "quest", NULL, 0, "what", W_QUEST },
 { "who", "Whose shop", F_REF, N(action_t, who), 0,0,0, NULL,0, "npc", NULL, 0, "what", W_SHOP },
 { "talk", "Which conversation", F_REF, N(action_t, talk), 0,0,0, NULL,0, "talk", "Every box in it, one after another. Edit it on the TALK tab.", 0, "what", W_TALK },
 { "", "Only if", F_TITLE, 0,0, 0,0,0, NULL,0, NULL, NULL, 0 },
 { "only_item", "The player has", F_REF, N(action_t, only_item), 0,0,0, NULL,0, "item",
   "Leave it blank and this step always runs. Set it and the step is skipped without it - which is "
   "how one list of steps says two different things.", 0 },
 { "only_var", "And this variable", F_REF, N(action_t, only_var), 0,0,0, NULL,0, "variable", NULL, 0 },
 { "only_var_op", "", F_ENUM, N(action_t, only_var_op), 0,4,1, VOP,5, NULL, NULL, 0 },
 { "only_var_val", "This value", F_INT, N(action_t, only_var_val), -9999,9999,1, NULL,0, NULL, NULL, 0 },
 { "notes", "Designer notes", F_NOTE, F(action_t, notes), 0,0,0, NULL,0, NULL, NULL, 2 },
};
/* One conversation. Six boxes is enough for anything that is not a cutscene, and a cutscene is a
   trigger with several of these in it. */
static const ui_field TALK_F[] = {
 { "name", "Name", F_TEXT, F(talk_t, name), 0,0,0, NULL,0, NULL, "What you will call it in the list.", 0 },
 { "", "Box 1", F_TITLE, 0,0, 0,0,0, NULL,0, NULL, NULL, 0 },
 { "who1", "Said by", F_REF, N(talk_t, who1), 0,0,0, NULL,0, "npc", "Their name and face appear with it.", 0 },
 { "line1", "The words", F_NOTE, F(talk_t, line1), 0,0,0, NULL,0, NULL, "It wraps itself. A blank line starts a new page in the same box.", 4 },
 { "", "Box 2", F_TITLE, 0,0, 0,0,0, NULL,0, NULL, NULL, 0 },
 { "who2", "Said by", F_REF, N(talk_t, who2), 0,0,0, NULL,0, "npc", NULL, 0 },
 { "line2", "The words", F_NOTE, F(talk_t, line2), 0,0,0, NULL,0, NULL, NULL, 4 },
 { "", "Box 3", F_TITLE, 0,0, 0,0,0, NULL,0, NULL, NULL, 0 },
 { "who3", "Said by", F_REF, N(talk_t, who3), 0,0,0, NULL,0, "npc", NULL, 0 },
 { "line3", "The words", F_NOTE, F(talk_t, line3), 0,0,0, NULL,0, NULL, NULL, 4 },
 { "", "Box 4", F_TITLE, 0,0, 0,0,0, NULL,0, NULL, NULL, 0 },
 { "who4", "Said by", F_REF, N(talk_t, who4), 0,0,0, NULL,0, "npc", NULL, 0 },
 { "line4", "The words", F_NOTE, F(talk_t, line4), 0,0,0, NULL,0, NULL, NULL, 4 },
 { "", "Box 5", F_TITLE, 0,0, 0,0,0, NULL,0, NULL, NULL, 0 },
 { "who5", "Said by", F_REF, N(talk_t, who5), 0,0,0, NULL,0, "npc", NULL, 0 },
 { "line5", "The words", F_NOTE, F(talk_t, line5), 0,0,0, NULL,0, NULL, NULL, 4 },
 { "", "Box 6", F_TITLE, 0,0, 0,0,0, NULL,0, NULL, NULL, 0 },
 { "who6", "Said by", F_REF, N(talk_t, who6), 0,0,0, NULL,0, "npc", NULL, 0 },
 { "line6", "The words", F_NOTE, F(talk_t, line6), 0,0,0, NULL,0, NULL, NULL, 4 },
 { "", "Ask a question", F_TITLE, 0,0, 0,0,0, NULL,0, NULL, NULL, 0 },
 { "ask", "End with a question", F_BOOL, N(talk_t, ask), 0,1,1, NULL,0, NULL, "The player picks one of the answers and the action beside it happens.", 0 },
 { "question", "The question", F_NOTE, F(talk_t, question), 0,0,0, NULL,0, NULL, NULL, 3, "ask", 0x02u },
 { "ans1", "Answer 1", F_TEXT, F(talk_t, ans1), 0,0,0, NULL,0, NULL, NULL, 0, "ask", 0x02u },
 { "act1", "Then do", F_REF, N(talk_t, act1), 0,0,0, NULL,0, "action", NULL, 0, "ask", 0x02u },
 { "ans2", "Answer 2", F_TEXT, F(talk_t, ans2), 0,0,0, NULL,0, NULL, NULL, 0, "ask", 0x02u },
 { "act2", "Then do", F_REF, N(talk_t, act2), 0,0,0, NULL,0, "action", NULL, 0, "ask", 0x02u },
 { "ans3", "Answer 3", F_TEXT, F(talk_t, ans3), 0,0,0, NULL,0, NULL, "Leave an answer blank to offer fewer.", 0, "ask", 0x02u },
 { "act3", "Then do", F_REF, N(talk_t, act3), 0,0,0, NULL,0, "action", NULL, 0, "ask", 0x02u },
 { "notes", "Designer notes", F_NOTE, F(talk_t, notes), 0,0,0, NULL,0, NULL, NULL, 2 },
};
const ui_schema TALK_S = { "talk", "TALK", "conversation", sizeof(talk_t),
    offsetof(talk_t, name), sizeof(((talk_t *)0)->name), TALK_F,
    (int)(sizeof TALK_F / sizeof *TALK_F), 128 };

const ui_schema ACTION_S = { "action", "ACTIONS", "action", sizeof(action_t),
    offsetof(action_t, name), sizeof(((action_t *)0)->name), ACTION_F, (int)(sizeof ACTION_F / sizeof *ACTION_F), 255 };

static const ui_field TRIGGER_F[] = {
 { "name", "Name", F_TEXT, F(trigger_t, name), 0,0,0, NULL,0, NULL, NULL, 0 },
 { "when", "When", F_ENUM, N(trigger_t, when), 0,7,1, WHEN,8, NULL, NULL, 0 },
 { "repeat", "How often", F_ENUM, N(trigger_t, repeat), 0,3,1, REPEAT,4, NULL, NULL, 0 },
 { "every_sec", "Every (seconds)", F_INT, N(trigger_t, every_sec), 1,3600,1, NULL,0, NULL, NULL, 0, "when", (1u<<4) },
 { "delay", "Wait first (frames)", F_INT, N(trigger_t, delay), 0,3600,1, NULL,0, NULL, NULL, 0 },

 { "", "Where", F_TITLE, 0,0, 0,0,0, NULL,0, NULL, NULL, 0 },
 { "map", "On map", F_INT, N(trigger_t, map), 0,63,1, NULL,0, NULL, NULL, 0 },
 { "x", "x", F_INT, N(trigger_t, x), 0,255,1, NULL,0, NULL, "In tiles, from the left.", 0 },
 { "y", "y", F_INT, N(trigger_t, y), 0,255,1, NULL,0, NULL, NULL, 0 },
 { "w", "width", F_INT, N(trigger_t, w), 1,255,1, NULL,0, NULL, NULL, 0 },
 { "h", "height", F_INT, N(trigger_t, h), 1,255,1, NULL,0, NULL, NULL, 0 },
 { "show_on_map", "Draw it on the Map tab", F_BOOL, N(trigger_t, show_on_map), 0,1,1, NULL,0, NULL, "Turn on \"Show triggers\" over there to see it.", 0 },

 { "", "Only if", F_TITLE, 0,0, 0,0,0, NULL,0, NULL, NULL, 0 },
 { "by_who", "Set off by", F_ENUM, N(trigger_t, by_who), 0,3,1, BYWHO,4, NULL, NULL, 0 },
 { "needs_item", "Needs this item", F_REF, N(trigger_t, needs_item), 0,0,0, NULL,0, "item", "A key, a pass, a crowbar.", 0 },
 { "needs_var", "And this variable", F_REF, N(trigger_t, needs_var), 0,0,0, NULL,0, "variable", NULL, 0 },
 { "needs_var_op", "", F_ENUM, N(trigger_t, needs_var_op), 0,4,1, VOP,5, NULL, NULL, 0 },
 { "needs_var_val", "This value", F_INT, N(trigger_t, needs_var_val), -9999,9999,1, NULL,0, NULL, NULL, 0 },

 { "", "Then, in order", F_TITLE, 0,0, 0,0,0, NULL,0, NULL, NULL, 0 },
 { "act1", "1.", F_REF, N(trigger_t, act1), 0,0,0, NULL,0, "action", NULL, 0 },
 { "act2", "2.", F_REF, N(trigger_t, act2), 0,0,0, NULL,0, "action", NULL, 0 },
 { "act3", "3.", F_REF, N(trigger_t, act3), 0,0,0, NULL,0, "action", NULL, 0 },
 { "act4", "4.", F_REF, N(trigger_t, act4), 0,0,0, NULL,0, "action", NULL, 0 },
 { "act5", "5.", F_REF, N(trigger_t, act5), 0,0,0, NULL,0, "action", NULL, 0 },
 { "act6", "6.", F_REF, N(trigger_t, act6), 0,0,0, NULL,0, "action", NULL, 0 },
 { "act7", "7.", F_REF, N(trigger_t, act7), 0,0,0, NULL,0, "action", NULL, 0 },
 { "act8", "8.", F_REF, N(trigger_t, act8), 0,0,0, NULL,0, "action", NULL, 0 },
 { "act9",  "9.",  F_REF, N(trigger_t, act9),  0,0,0, NULL,0, "action", NULL, 0 },
 { "act10", "10.", F_REF, N(trigger_t, act10), 0,0,0, NULL,0, "action", NULL, 0 },
 { "act11", "11.", F_REF, N(trigger_t, act11), 0,0,0, NULL,0, "action", NULL, 0 },
 { "act12", "12.", F_REF, N(trigger_t, act12), 0,0,0, NULL,0, "action", NULL, 0 },
 { "act13", "13.", F_REF, N(trigger_t, act13), 0,0,0, NULL,0, "action", NULL, 0 },
 { "act14", "14.", F_REF, N(trigger_t, act14), 0,0,0, NULL,0, "action", NULL, 0 },
 { "act15", "15.", F_REF, N(trigger_t, act15), 0,0,0, NULL,0, "action", NULL, 0 },
 { "act16", "16.", F_REF, N(trigger_t, act16), 0,0,0, NULL,0, "action", NULL, 0 },
 { "notes", "Designer notes", F_NOTE, F(trigger_t, notes), 0,0,0, NULL,0, NULL, NULL, 3 },
};
const ui_schema TRIGGER_S = { "trigger", "TRIGGERS", "trigger", sizeof(trigger_t),
    offsetof(trigger_t, name), sizeof(((trigger_t *)0)->name), TRIGGER_F, (int)(sizeof TRIGGER_F / sizeof *TRIGGER_F), 128,
    "act1", 16 };  /* act1..act16 are a list of steps, not sixteen separate questions */

static const ui_field PATTERN_F[] = {
 { "name", "Name", F_TEXT, F(pattern_t, name), 0,0,0, NULL,0, NULL, NULL, 0 },
 { "order", "Position in the song", F_INT, N(pattern_t, order), 0,63,1, NULL,0, NULL, "Patterns play in this order.", 0 },
 { "", "Four at once, one per lane", F_TITLE, 0,0, 0,0,0, NULL,0, NULL, NULL, 0 },
 { "lane1", "Lane 1", F_REF, N(pattern_t, lane1), 0,0,0, NULL,0, "sound", "Usually the bass or the drums.", 0 },
 { "lane2", "Lane 2", F_REF, N(pattern_t, lane2), 0,0,0, NULL,0, "sound", NULL, 0 },
 { "lane3", "Lane 3", F_REF, N(pattern_t, lane3), 0,0,0, NULL,0, "sound", "Usually the tune.", 0 },
 { "lane4", "Lane 4", F_REF, N(pattern_t, lane4), 0,0,0, NULL,0, "sound", NULL, 0 },
 { "flag", "Afterwards", F_ENUM, N(pattern_t, flag), 0,3,1, PFLAG,4, NULL, NULL, 0 },
 { "notes", "Designer notes", F_NOTE, F(pattern_t, notes), 0,0,0, NULL,0, NULL, NULL, 2 },
};
const ui_schema PATTERN_S = { "pattern", "MUSIC", "pattern", sizeof(pattern_t),
    offsetof(pattern_t, name), sizeof(((pattern_t *)0)->name), PATTERN_F, (int)(sizeof PATTERN_F / sizeof *PATTERN_F), 64 };
