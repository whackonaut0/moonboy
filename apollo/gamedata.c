/* What a Moonboy action-RPG is made of.
 *
 * Each record type below is declared once. The editor's tab, its property form, its save format and its
 * loader all come out of these tables, so a new field is one line here and nothing else. Every field
 * carries a help line, because the person using this may never have made a game before. */
#include "gamedata.h"
#include <stddef.h>

#define F(st, m)  offsetof(st, m), sizeof(((st *)0)->m)
#define N(st, m)  offsetof(st, m), 0

static const char *const SCALES[]  = { "8 x 8", "16 x 16", "32 x 32", "64 x 64" };
static const char *const MOVE[]    = { "Stand still", "Wander", "Pace left and right", "Pace up and down",
                                       "Follow a path", "Chase the player", "Keep its distance", "Flee" };
static const char *const SPOT[]    = { "Never (always asleep)", "Sight", "Sound", "Smell",
                                       "Sight and sound", "Anything nearby" };
static const char *const ATTACK[]  = { "Touch", "Swipe (short reach)", "Lunge", "Spit (ranged)",
                                       "Throw", "Explode", "Call the horde" };
static const char *const DEATH[]   = { "Vanish", "Leave a corpse", "Split into two", "Explode",
                                       "Drop and stay down (can get up)" };
static const char *const CORPSE[]  = { "Gone at once", "Stays for a while", "Stays forever",
                                       "Sinks into the ground" };
static const char *const WKIND[]   = { "Melee", "Pistol", "Shotgun", "Rifle", "Automatic", "Thrown", "Placed trap" };
static const char *const AMMO[]    = { "None", "Pistol rounds", "Shells", "Rifle rounds", "Fuel", "Battery" };
static const char *const IKIND[]   = { "Junk", "Food", "Medicine", "Ammo", "Material", "Key item",
                                       "Clothing", "Seed", "Tool" };
static const char *const USES[]    = { "Cannot be used", "Heals", "Cures infection", "Restores stamina",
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
 { "scale", "Sprite size", F_ENUM, N(enemy_t, scale), 0,3,1, SCALES,4, NULL, "Bigger sprites cost more of the 256-tile budget.", 0 },
 { "pal", "Palette", F_PALETTE, N(enemy_t, pal), 0,44,1, NULL,0, NULL, "Which of the console's 45 palettes this is drawn in.", 0 },
 { "frames", "Walk frames", F_INT, N(enemy_t, frames), 1,8,1, NULL,0, NULL, "How many frames the walk cycle uses.", 0 },
 { "", "Animation", F_TITLE, 0,0, 0,0,0, NULL,0, NULL, NULL, 0 },
 { "spr_move", "Walking - first frame", F_SPRITE, N(enemy_t, spr_move), 0,4095,1, NULL,0, NULL, "The frames that follow it on the sheet are used in order.", 0 },
 { "n_move", "Walking - how many", F_INT, N(enemy_t, n_move), 1,16,1, NULL,0, NULL, NULL, 0 },
 { "spd_move", "Walking - ticks a frame", F_INT, N(enemy_t, spd_move), 1,60,1, NULL,0, NULL, "Lower is faster. 8 is a steady shuffle.", 0 },
 { "spr_attack", "Attacking - first frame", F_SPRITE, N(enemy_t, spr_attack), 0,4095,1, NULL,0, NULL, NULL, 0 },
 { "n_attack", "Attacking - how many", F_INT, N(enemy_t, n_attack), 1,16,1, NULL,0, NULL, NULL, 0 },
 { "spd_attack", "Attacking - ticks a frame", F_INT, N(enemy_t, spd_attack), 1,60,1, NULL,0, NULL, NULL, 0 },
 { "spr_hurt", "Being hurt - first frame", F_SPRITE, N(enemy_t, spr_hurt), 0,4095,1, NULL,0, NULL, "Shown for the flinch after a hit.", 0 },
 { "n_hurt", "Being hurt - how many", F_INT, N(enemy_t, n_hurt), 1,16,1, NULL,0, NULL, NULL, 0 },
 { "spr_death", "Dying - first frame", F_SPRITE, N(enemy_t, spr_death), 0,4095,1, NULL,0, NULL, "Played once, then the corpse takes over.", 0 },
 { "n_death", "Dying - how many", F_INT, N(enemy_t, n_death), 1,16,1, NULL,0, NULL, NULL, 0 },
 { "spd_death", "Dying - ticks a frame", F_INT, N(enemy_t, spd_death), 1,60,1, NULL,0, NULL, NULL, 0 },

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
 { "calls", "Calls other zombies", F_BOOL, N(enemy_t, calls), 0,1,1, NULL,0, NULL, "Wakes everything inside its notice range.", 0 },

 { "", "Attack", F_TITLE, 0,0, 0,0,0, NULL,0, NULL, NULL, 0 },
 { "attack", "Attack", F_ENUM, N(enemy_t, attack), 0,6,1, ATTACK,7, NULL, NULL, 0 },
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
 { "pal", "Palette", F_PALETTE, N(weapon_t, pal), 0,44,1, NULL,0, NULL, "Which of the console's 45 palettes this is drawn in.", 0 },

 { "", "Damage", F_TITLE, 0,0, 0,0,0, NULL,0, NULL, NULL, 0 },
 { "damage", "Damage per hit", F_INT, N(weapon_t, damage), 0,999,1, NULL,0, NULL, NULL, 0 },
 { "pellets", "Shots per trigger", F_INT, N(weapon_t, pellets), 1,16,1, NULL,0, NULL, "A shotgun fires several at once.", 0 },
 { "spread", "Spread", F_SLIDER, N(weapon_t, spread), 0,45,0, NULL,0, NULL, "Degrees either side. 0 is dead straight.", 0 },
 { "range", "Range", F_FLOAT, N(weapon_t, range), 0.5f,32,0.5f, NULL,0, NULL, "In tiles.", 0 },
 { "knockback", "Knockback", F_SLIDER, N(weapon_t, knockback), 0,8,0, NULL,0, NULL, NULL, 0 },

 { "", "Handling", F_TITLE, 0,0, 0,0,0, NULL,0, NULL, NULL, 0 },
 { "rate", "Frames between shots", F_INT, N(weapon_t, rate), 1,240,1, NULL,0, NULL, "Lower is faster. 60 = one shot a second.", 0 },
 { "ammo", "Ammo type", F_ENUM, N(weapon_t, ammo), 0,5,1, AMMO,6, NULL, "Melee weapons use None.", 0 },
 { "mag", "Magazine", F_INT, N(weapon_t, mag), 0,200,1, NULL,0, NULL, "0 means it never reloads.", 0 },
 { "reload", "Reload frames", F_INT, N(weapon_t, reload), 0,600,1, NULL,0, NULL, NULL, 0 },
 { "noise", "Noise", F_ENUM, N(weapon_t, noise), 0,4,1, NOISE,5, NULL, "Loud weapons wake zombies that hear.", 0 },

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
 { "pal", "Palette", F_PALETTE, N(item_t, pal), 0,44,1, NULL,0, NULL, "Which of the console's 45 palettes this is drawn in.", 0 },
 { "stack", "Stacks up to", F_INT, N(item_t, stack), 1,99,1, NULL,0, NULL, "How many fit in one inventory slot.", 0 },
 { "weight", "Weight", F_FLOAT, N(item_t, weight), 0,100,0.1f, NULL,0, NULL, "The player can carry a limited total.", 0 },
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
 { "scale", "Sprite size", F_ENUM, N(npc_t, scale), 0,3,1, SCALES,4, NULL, NULL, 0 },
 { "pal", "Palette", F_PALETTE, N(npc_t, pal), 0,44,1, NULL,0, NULL, "Which of the console's 45 palettes this is drawn in.", 0 },
 { "mood", "Mood", F_ENUM, N(npc_t, mood), 0,5,1, NPCMOOD,6, NULL, NULL, 0 },
 { "role", "What they are", F_ENUM, N(npc_t, role), 0,12,1, ROLE,13, NULL, "Decides which sections below apply.", 0 },

 { "", "Animation", F_TITLE, 0,0, 0,0,0, NULL,0, NULL, NULL, 0 },
 { "spr_idle", "Standing - first frame", F_SPRITE, N(npc_t, spr_idle), 0,4095,1, NULL,0, NULL, "Frames that follow on the sheet are used in order.", 0 },
 { "n_idle", "Standing - how many", F_INT, N(npc_t, n_idle), 1,16,1, NULL,0, NULL, NULL, 0 },
 { "spd_idle", "Standing - ticks a frame", F_INT, N(npc_t, spd_idle), 1,60,1, NULL,0, NULL, NULL, 0 },
 { "spr_move", "Walking - first frame", F_SPRITE, N(npc_t, spr_move), 0,4095,1, NULL,0, NULL, NULL, 0 },
 { "n_move", "Walking - how many", F_INT, N(npc_t, n_move), 1,16,1, NULL,0, NULL, NULL, 0 },
 { "spd_move", "Walking - ticks a frame", F_INT, N(npc_t, spd_move), 1,60,1, NULL,0, NULL, NULL, 0 },
 { "spr_talk", "Talking - first frame", F_SPRITE, N(npc_t, spr_talk), 0,4095,1, NULL,0, NULL, "Played while a dialogue box is open.", 0 },
 { "n_talk", "Talking - how many", F_INT, N(npc_t, n_talk), 1,16,1, NULL,0, NULL, NULL, 0 },
 { "spr_hurt", "Being hurt - first frame", F_SPRITE, N(npc_t, spr_hurt), 0,4095,1, NULL,0, NULL, NULL, 0 },
 { "n_hurt", "Being hurt - how many", F_INT, N(npc_t, n_hurt), 1,16,1, NULL,0, NULL, NULL, 0 },
 { "spr_death", "Dying - first frame", F_SPRITE, N(npc_t, spr_death), 0,4095,1, NULL,0, NULL, NULL, 0 },
 { "n_death", "Dying - how many", F_INT, N(npc_t, n_death), 1,16,1, NULL,0, NULL, NULL, 0 },
 { "spd_death", "Dying - ticks a frame", F_INT, N(npc_t, spd_death), 1,60,1, NULL,0, NULL, NULL, 0 },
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
 { "time_limit", "Time limit (seconds)", F_INT, N(quest_t, time_limit), 0,36000,1, NULL,0, NULL, "0 means no limit.", 0 },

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
 { "pal", "Palette", F_PALETTE, N(crop_t, pal), 0,44,1, NULL,0, NULL, "Which of the console's 45 palettes this is drawn in.", 0 },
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
static const char *const SPEEDS[] = { "Slow", "Normal", "Fast", "Instant" };

#define TOPDOWN_GENRES 0x3Du          /* every genre except Platformer (bit 1) */
#define PLATFORM_ONLY  0x02u

static const ui_field GAMEPLAY_F[] = {
 { "title", "Game title", F_TEXT, F(gameplay_t, title), 0,0,0, NULL,0, NULL, "Shown on the console's menu.", 0 },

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
 { "aim", "Aiming", F_ENUM, N(gameplay_t, aim), 0,3,1, AIMS,4, NULL, "Locking your facing is what lets you strafe round a horde.", 0 },
 { "shoot_moving", "Can shoot while moving", F_BOOL, N(gameplay_t, shoot_moving), 0,1,1, NULL,0, NULL, NULL, 0 },

 { "", "Surviving", F_TITLE, 0,0, 0,0,0, NULL,0, NULL, NULL, 0 },
 { "hunger", "Hunger", F_BOOL, N(gameplay_t, hunger), 0,1,1, NULL,0, NULL, "The player must eat.", 0 },
 { "hunger_rate", "Minutes to go hungry", F_INT, N(gameplay_t, hunger_rate), 1,240,1, NULL,0, NULL, NULL, 0, "hunger", 0x02u },
 { "thirst", "Thirst", F_BOOL, N(gameplay_t, thirst), 0,1,1, NULL,0, NULL, NULL, 0 },
 { "thirst_rate", "Minutes to go thirsty", F_INT, N(gameplay_t, thirst_rate), 1,240,1, NULL,0, NULL, NULL, 0, "thirst", 0x02u },
 { "stamina", "Stamina", F_BOOL, N(gameplay_t, stamina), 0,1,1, NULL,0, NULL, "Running and swinging cost stamina.", 0 },
 { "stamina_drain", "Seconds of running", F_INT, N(gameplay_t, stamina_drain), 1,120,1, NULL,0, NULL, NULL, 0, "stamina", 0x02u },
 { "infection", "Infection", F_BOOL, N(gameplay_t, infection), 0,1,1, NULL,0, NULL, "A bite starts a clock. Medicine stops it.", 0 },
 { "infect_time", "Minutes before you turn", F_INT, N(gameplay_t, infect_time), 1,240,1, NULL,0, NULL, NULL, 0, "infection", 0x02u },
 { "daynight", "Day and night", F_BOOL, N(gameplay_t, daynight), 0,1,1, NULL,0, NULL, "Night can darken the screen and wake things up.", 0 },
 { "day_len", "Minutes in a day", F_INT, N(gameplay_t, day_len), 1,240,1, NULL,0, NULL, NULL, 0, "daynight", 0x02u },

 { "", "Carrying things", F_TITLE, 0,0, 0,0,0, NULL,0, NULL, NULL, 0 },
 { "slots", "Inventory slots", F_INT, N(gameplay_t, slots), 0,64,1, NULL,0, NULL, "0 turns the inventory off entirely.", 0 },
 { "hotbar", "Quick slots", F_INT, N(gameplay_t, hotbar), 0,8,1, NULL,0, NULL, "Reachable without opening the menu.", 0 },
 { "weight_on", "Weight limit", F_BOOL, N(gameplay_t, weight_on), 0,1,1, NULL,0, NULL, NULL, 0 },
 { "weight_max", "Can carry", F_INT, N(gameplay_t, weight_max), 1,999,1, NULL,0, NULL, NULL, 0, "weight_on", 0x02u },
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
 { "noise_shot", "A gunshot is heard from", F_INT, N(gameplay_t, noise_shot), 0,60,1, NULL,0, NULL, "Tiles. This is what brings the horde.", 0, "stealth", 0x02u },

 { "", "The console", F_TITLE, 0,0, 0,0,0, NULL,0, NULL, NULL, 0 },
 { "fps", "Frames per second", F_ENUM, N(gameplay_t, fps), 0,1,1, FPSOPT,2, NULL, NULL, 0 },
 { "start_map", "Starting map", F_INT, N(gameplay_t, start_map), 0,63,1, NULL,0, NULL, "Which map on the Map tab the game opens on.", 0 },
 { "text_speed", "Text speed", F_ENUM, N(gameplay_t, text_speed), 0,3,1, SPEEDS,4, NULL, NULL, 0 },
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
 { "scale", "Sprite size", F_ENUM, N(mount_t, scale), 0,3,1, SCALES,4, NULL, NULL, 0 },
 { "pal", "Palette", F_PALETTE, N(mount_t, pal), 0,44,1, NULL,0, NULL, NULL, 0 },

 { "", "Animation", F_TITLE, 0,0, 0,0,0, NULL,0, NULL, NULL, 0 },
 { "spr_idle", "Standing - first frame", F_SPRITE, N(mount_t, spr_idle), 0,4095,1, NULL,0, NULL, NULL, 0 },
 { "n_idle", "Standing - how many", F_INT, N(mount_t, n_idle), 1,16,1, NULL,0, NULL, NULL, 0 },
 { "spr_move", "Moving - first frame", F_SPRITE, N(mount_t, spr_move), 0,4095,1, NULL,0, NULL, NULL, 0 },
 { "n_move", "Moving - how many", F_INT, N(mount_t, n_move), 1,16,1, NULL,0, NULL, NULL, 0 },
 { "spd_move", "Moving - ticks a frame", F_INT, N(mount_t, spd_move), 1,60,1, NULL,0, NULL, NULL, 0 },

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
 { "run_over", "Runs zombies down", F_BOOL, N(mount_t, run_over), 0,1,1, NULL,0, NULL, NULL, 0 },
 { "run_over_damage", "Damage done by ramming", F_INT, N(mount_t, run_over_damage), 0,999,1, NULL,0, NULL, NULL, 0, "run_over", 0x02u },

 { "", "The world", F_TITLE, 0,0, 0,0,0, NULL,0, NULL, NULL, 0 },
 { "noise", "Noise", F_ENUM, N(mount_t, noise), 0,4,1, NOISE,5, NULL, "A loud engine is a dinner bell.", 0 },
 { "draws_horde", "Draws the horde", F_BOOL, N(mount_t, draws_horde), 0,1,1, NULL,0, NULL, "Zombies that hear it come towards it, not towards you.", 0 },
 { "crosses_water", "Crosses water", F_BOOL, N(mount_t, crosses_water), 0,1,1, NULL,0, NULL, NULL, 0 },
 { "crosses_rubble", "Crosses rubble", F_BOOL, N(mount_t, crosses_rubble), 0,1,1, NULL,0, NULL, NULL, 0 },
 { "blocked_by", "Stopped by", F_ENUM, N(mount_t, blocked_by), 0,4,1, BLOCKEDBY,5, NULL, NULL, 0 },
 { "stays_put", "Stays where you leave it", F_BOOL, N(mount_t, stays_put), 0,1,1, NULL,0, NULL, "Off means an animal wanders off.", 0 },
 { "notes", "Designer notes", F_NOTE, F(mount_t, notes), 0,0,0, NULL,0, NULL, NULL, 3 },
};
const ui_schema MOUNT_S = { "mount", "MOUNTS", "mount", sizeof(mount_t),
    offsetof(mount_t, name), sizeof(((mount_t *)0)->name), MOUNT_F, (int)(sizeof MOUNT_F / sizeof *MOUNT_F), 32 };
