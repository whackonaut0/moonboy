/* The runtime, tested without a console.
 *
 * The engine is the whole of a cart's main.lua, so there is no room inside a cart for test code, and
 * running one in the emulator only ever tells you "state=running" - which it did happily for an
 * engine whose combat did not exist and again for one that used functions Moonboy's Lua does not
 * have. This loads the engine into a plain Lua state with the console's calls stubbed out, and
 * appends the test to the SAME chunk, so the test can see the engine's own locals: the actors, the
 * player, their health. Then it plays a few hundred frames and checks what happened.
 */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "lua.h"
#include "lauxlib.h"
#include "lualib.h"

extern const unsigned char apollo_engine2_lua[];
extern const unsigned int  apollo_engine2_lua_len;

static uint32_t g_held;                      /* which buttons the test is holding this frame */
static uint32_t g_last;

static int l_btn(lua_State *L)  { int b = (int)luaL_checkinteger(L, 1); lua_pushboolean(L, (g_held >> b) & 1); return 1; }
static int l_btnp(lua_State *L) { int b = (int)luaL_checkinteger(L, 1);
                                  lua_pushboolean(L, ((g_held >> b) & 1) && !((g_last >> b) & 1)); return 1; }
static int l_nop(lua_State *L)  { (void)L; return 0; }
static int l_zero(lua_State *L) { lua_pushinteger(L, 0); return 1; }
static int l_rnd(lua_State *L)  { double n = luaL_optnumber(L, 1, 1.0); lua_pushnumber(L, n * 0.5); return 1; }
/* The cart loads its data with include("data.lua"); the test built that table itself, so hand it back. */
static int l_include(lua_State *L) { (void)L; lua_getglobal(L, "D"); return 1; }

static void stub(lua_State *L, const char *name, lua_CFunction fn)
{
    lua_pushcfunction(L, fn);
    lua_setglobal(L, name);
}

/* A tiny world: one room, a player, one zombie standing right next to him, one weapon. */
static const char *CART =
"D = {\n"
"  game = { start_x=2, start_y=2, walk=1.0, run=1.0, diagonals=1, max_hp=6, iframes=30,\n"
"           knockback=1, respawn=0, start_map=0, slots=4, hotbar=2,\n"
"           weight_on=1, weight_max=50, drop_on_death=0 },\n"
"  psize = 8, player_spr = 1, player_pal = 0, ui_pal = 0,\n"
"  tileflags = {}, meters = {}, triggers = {}, actions = {},\n"
"  weapons = { { name='Bat', damage=4, range=1.5, rate=10, knockback=2 } },\n"
"  items = { { name='Bandage', kind=2, sprite=9, stack=5, weight=1, use=1, amount=3, consumed=1 },\n"
"            { name='Brick',   kind=4, sprite=10, stack=2, weight=40 } },\n"
"  enemies = { { name='Shambler', hp=10, armour=1, damage=2, reach=1.2, cooldown=40,\n"
"                speed=0.4, chase_speed=0.8, spot=1, sight=8, lose=120,\n"
"                spr_move=1, n_move=4, spd_move=8, spr_death=1, n_death=4, spd_death=6,\n"
"                corpse_mode=0, xp=5 } },\n"
"  npcs = {}, mounts = {}, projectiles = {}, effects = {}, statuses = {},\n"
"  quests = {}, recipes = {}, crops = {}, factions = {}, vars = {},\n"
"  maps = { { w=20, h=20, g=string.rep('\\1', 400), gp=string.rep('\\0', 400), mid={}, over={{},{}},\n"
"            who = { { k=0, id=0, x=4, y=2, spr=1, pal=0, face=3, act=4, rng=8 } } } },\n"
"}\n";

static int fail;
#define CHECK(cond, ...) do { if (!(cond)) { printf("  FAIL "); printf(__VA_ARGS__); printf("\n"); fail++; } } while (0)

static double num(lua_State *L, const char *expr)
{
    char buf[512];
    snprintf(buf, sizeof buf, "return %s", expr);
    if (luaL_dostring(L, buf) != LUA_OK) {
        printf("  FAIL cannot read %s: %s\n", expr, lua_tostring(L, -1));
        fail++; lua_pop(L, 1); return -1e9;
    }
    double v = lua_tonumber(L, -1);
    lua_pop(L, 1);
    return v;
}

static void frames(lua_State *L, int n, uint32_t held)
{
    for (int i = 0; i < n; i++) {
        g_last = g_held; g_held = held;
        lua_getglobal(L, "_update");
        if (lua_pcall(L, 0, 0, 0) != LUA_OK) {
            /* One throw is the whole story; without this a single bad line prints two hundred times
               and buries everything the test actually found. */
            printf("  FAIL the engine threw on frame %d: %s\n", i, lua_tostring(L, -1));
            lua_pop(L, 1);
            printf("stopping: nothing after this would mean anything\n");
            exit(1);
        }
    }
}

int main(void)
{
    lua_State *L = luaL_newstate();
    luaL_openlibs(L);
    stub(L, "btn", l_btn); stub(L, "btnp", l_btnp);
    stub(L, "spr", l_nop); stub(L, "cls", l_nop); stub(L, "map", l_nop);
    stub(L, "mset", l_nop); stub(L, "mget", l_zero); stub(L, "sfx", l_nop);
    stub(L, "music", l_nop); stub(L, "rect", l_nop); stub(L, "rectfill", l_nop);
    stub(L, "camera", l_nop); stub(L, "text", l_nop); stub(L, "rnd", l_rnd);
    stub(L, "include", l_include);   /* the cart pulls in data.lua; the test supplies D itself */
    stub(L, "setfps", l_nop); stub(L, "pal", l_nop); stub(L, "palt", l_nop);
    stub(L, "depth", l_nop); stub(L, "clip", l_nop); stub(L, "line", l_nop);
    lua_pushinteger(L, 320); lua_setglobal(L, "SCREEN_W");
    lua_pushinteger(L, 240); lua_setglobal(L, "SCREEN_H");
    lua_pushinteger(L, 0); lua_setglobal(L, "UP");
    lua_pushinteger(L, 1); lua_setglobal(L, "DOWN");
    lua_pushinteger(L, 2); lua_setglobal(L, "LEFT");
    lua_pushinteger(L, 3); lua_setglobal(L, "RIGHT");
    lua_pushinteger(L, 4); lua_setglobal(L, "A");
    lua_pushinteger(L, 5); lua_setglobal(L, "B");
    lua_pushinteger(L, 6); lua_setglobal(L, "X");
    lua_pushinteger(L, 7); lua_setglobal(L, "Y");
    lua_pushinteger(L, 8); lua_setglobal(L, "START");

    if (luaL_dostring(L, CART) != LUA_OK) {
        printf("the test cart itself is broken: %s\n", lua_tostring(L, -1)); return 1;
    }

    /* the engine and the probe as one chunk, so the probe can see the engine's locals */
    static const char *PROBE =
        "\nfunction probe_hp()      return actors[1] and actors[1].hp or -1 end"
        "\nfunction probe_dead()    return (actors[1] and actors[1].dead) and 1 or 0 end"
        "\nfunction probe_gone()    return (actors[1] and actors[1].gone) and 1 or 0 end"
        "\nfunction probe_php()     return player.hp or -1 end"
        "\nfunction probe_pdead()   return player.dead and 1 or 0 end"
        "\nfunction probe_xp()      return player.xp or 0 end"
        "\nfunction probe_count()   return #actors end"
        "\nfunction probe_clear()   while #inv > 0 do table.remove(inv) end"
        "\n                          while #drops > 0 do table.remove(drops) end end"
        "\nfunction probe_drop(i,n) drops[#drops+1] = { item=i, n=n, x=player.x, y=player.y, t=0 } end"
        "\nfunction probe_w()       return inv_weight() end"
        "\nfunction probe_won()     return D.game.weight_on or -1 end"
        "\nfunction probe_wmax()    return D.game.weight_max or -1 end"
        "\nfunction probe_inv(id)   return inv_count(id) end"
        "\nfunction probe_slots()   return #inv end"
        "\nfunction probe_drops()   return #drops end"
        "\nfunction probe_give(i,n) return inv_add(i, n) end"
        "\nfunction probe_use(s)    return inv_use(s) and 1 or 0 end"
        "\nfunction probe_sethp(v)  player.hp = v end"
        "\nfunction probe_deaths()  return player.deaths or 0 end"
        "\nfunction probe_face(d)   player.face = d end"
        "\nfunction probe_revive()  player.hp = player.max_hp; player.dead = false; player.inv_t = 0 end"
        "\nfunction probe_near()    local a = actors[1]"
        "\n  if not a then return -1 end"
        "\n  local dx, dy = a.x - player.x, a.y - player.y"
        "\n  return math.sqrt(dx*dx + dy*dy) end";
    size_t elen = apollo_engine2_lua_len;
    char *chunk = malloc(elen + strlen(PROBE) + 2);
    memcpy(chunk, apollo_engine2_lua, elen);
    strcpy(chunk + elen, PROBE);
    if (luaL_loadbuffer(L, chunk, strlen(chunk), "engine") != LUA_OK ||
        lua_pcall(L, 0, 0, 0) != LUA_OK) {
        printf("the engine will not even load: %s\n", lua_tostring(L, -1)); return 1;
    }
    free(chunk);

    lua_getglobal(L, "_init");
    if (lua_pcall(L, 0, 0, 0) != LUA_OK) { printf("_init threw: %s\n", lua_tostring(L, -1)); return 1; }

    CHECK(num(L, "probe_count()") == 1, "the placed enemy did not spawn");
    CHECK(num(L, "probe_hp()") == 10, "it did not take its health from its record (got %g)", num(L, "probe_hp()"));
    CHECK(num(L, "probe_php()") == 6, "the player did not take his health from the game settings");

    /* It should come for him: chase on sight, within its notice range. */
    double was = num(L, "probe_near()");
    frames(L, 40, 0);
    CHECK(num(L, "probe_near()") < was - 1, "it never came after the player (%g then %g)", was, num(L, "probe_near()"));

    /* And it should hurt him when it gets there. */
    frames(L, 120, 0);
    CHECK(num(L, "probe_php()") < 6, "it reached him and never hurt him");

    /* Left alone, it should finish him: a player who cannot die is not in any danger. */
    frames(L, 400, 0);
    CHECK(num(L, "probe_deaths()") >= 1, "it never managed to kill him (health %g)", num(L, "probe_php()"));
    /* and he must come back, or dying is just the game stopping */
    CHECK(num(L, "probe_pdead()") == 0, "he died and never came back");
    CHECK(num(L, "probe_php()") == 6, "he came back on %g health instead of a full bar", num(L, "probe_php()"));

    luaL_dostring(L, "probe_revive()");

    /* Swinging at it must take its health off, armour and all: 4 damage less 1 armour is 3. */
    double hp0 = num(L, "probe_hp()");
    g_held = 0;
    frames(L, 1, 1u << 4);                     /* A, pressed this frame */
    double hp1 = num(L, "probe_hp()");
    CHECK(hp1 == hp0 - 3, "a 4-damage hit against 1 armour took %g, expected 3", hp0 - hp1);

    /* Keep swinging and it must die, leave a death animation, then be gone - its corpse mode is 0. */
    for (int i = 0; i < 60 && num(L, "probe_dead()") == 0; i++) {
        luaL_dostring(L, "probe_revive(); probe_face(1)");   /* facing it; he is standing in its reach, this test is about HIS swing */
        g_held = 0; frames(L, 1, 0);
        frames(L, 1, 1u << 4);
        frames(L, 9, 0);
    }
    CHECK(num(L, "probe_dead()") == 1, "it never died, health %g", num(L, "probe_hp()"));
    CHECK(num(L, "probe_xp()") == 5, "killing it gave %g xp, expected 5", num(L, "probe_xp()"));
    frames(L, 60, 0);
    CHECK(num(L, "probe_gone()") == 1, "its corpse mode is \"gone at once\" and it is still lying there");

    /* A dead thing must stop hurting him. */
    double php = num(L, "probe_php()");
    frames(L, 240, 0);
    CHECK(num(L, "probe_php()") == php, "a dead enemy went on hurting the player");

    /* ---- what you are carrying ---------------------------------------------------------------- */
    CHECK(num(L, "probe_inv(0)") == 0, "he started with something in his pockets");

    /* Stacks of five, four slots: twenty bandages fit and the twenty-first does not. */
    CHECK(num(L, "probe_give(0, 20)") == 20, "twenty bandages did not fit in four slots of five");
    CHECK(num(L, "probe_slots()") == 4, "they did not stack: %g slots used", num(L, "probe_slots()"));
    CHECK(num(L, "probe_give(0, 1)") == 0, "a twenty-first went in with nowhere to put it");

    /* Weight is checked as well as room. A brick weighs 40 and he can carry 50. */
    luaL_dostring(L, "probe_clear()");
    double got = num(L, "probe_give(1, 2)");
    CHECK(got == 1, "two bricks at 40 each went into a 50 weight limit (took %g; limit %g, on=%g, carrying %g)",
          got, num(L, "probe_wmax()"), num(L, "probe_won()"), num(L, "probe_w()"));

    /* Using one does what the record says and is used up because the record says so. */
    luaL_dostring(L, "probe_clear()");
    luaL_dostring(L, "probe_give(0, 2); probe_sethp(1)");
    CHECK(num(L, "probe_use(1)") == 1, "a bandage that heals would not be used");
    CHECK(num(L, "probe_php()") == 4, "it healed to %g, expected 1 + 3", num(L, "probe_php()"));
    CHECK(num(L, "probe_inv(0)") == 1, "it was marked used up and was not");
    luaL_dostring(L, "probe_sethp(6)");
    luaL_dostring(L, "probe_use(1)");
    CHECK(num(L, "probe_php()") == 6, "healing went past the maximum");

    /* And a thing on the floor is picked up by walking over it. */
    luaL_dostring(L, "probe_clear()");
    luaL_dostring(L, "probe_drop(0, 3)");
    frames(L, 3, 0);
    CHECK(num(L, "probe_drops()") == 0, "he stood on it and did not pick it up");
    CHECK(num(L, "probe_inv(0)") == 3, "picking it up gave him %g, expected 3", num(L, "probe_inv(0)"));

    lua_close(L);
    printf(fail ? "%d problem(s) in the runtime\n" : "ok   the runtime fights, and you can carry things\n", fail);
    return fail ? 1 : 0;
}
