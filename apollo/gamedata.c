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
static const char *const WKIND[]   = { "Melee", "Pistol", "Shotgun", "Rifle", "Automatic", "Thrown", "Placed trap" };
static const char *const AMMO[]    = { "None", "Pistol rounds", "Shells", "Rifle rounds", "Fuel", "Battery" };
static const char *const IKIND[]   = { "Junk", "Food", "Medicine", "Ammo", "Material", "Key item",
                                       "Clothing", "Seed", "Tool" };
static const char *const USES[]    = { "Cannot be used", "Heals", "Cures infection", "Restores stamina",
                                       "Buffs for a while", "Unlocks something", "Plants a crop" };
static const char *const NPCMOOD[] = { "Friendly", "Wary", "Hostile", "Trader", "Quest giver", "Silent" };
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
 { "frames", "Walk frames", F_INT, N(enemy_t, frames), 1,8,1, NULL,0, NULL, "How many frames the walk cycle uses.", 0 },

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
 { "mood", "Mood", F_ENUM, N(npc_t, mood), 0,5,1, NPCMOOD,6, NULL, NULL, 0 },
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
