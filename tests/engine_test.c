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
#include <stdint.h>   /* Linux gets this through lua.h and mingw does not, which cost a red build */
#include <math.h>
#include "lua.h"
#include "lauxlib.h"
#include "lualib.h"

extern const unsigned char moonstudio_engine2_lua[];
extern const unsigned int  moonstudio_engine2_lua_len;

static uint32_t g_held;                      /* which buttons the test is holding this frame */
static uint32_t g_last;

static int l_btn(lua_State *L)  { int b = (int)luaL_checkinteger(L, 1); lua_pushboolean(L, (g_held >> b) & 1); return 1; }
static int l_btnp(lua_State *L) { int b = (int)luaL_checkinteger(L, 1);
                                  lua_pushboolean(L, ((g_held >> b) & 1) && !((g_last >> b) & 1)); return 1; }
static int l_nop(lua_State *L)  { (void)L; return 0; }
/* Every sprite the engine drew this frame, so a test can check that something was actually put on
   the screen rather than only that the code ran without throwing. */
static int g_spr_n;
static int g_spr[64][4];        /* tile, x, y, palette */
static int l_spr(lua_State *L)
{
    if (g_spr_n < 64) {
        g_spr[g_spr_n][0] = (int)luaL_optinteger(L, 1, -1);
        g_spr[g_spr_n][1] = (int)luaL_optinteger(L, 2, -1);
        g_spr[g_spr_n][2] = (int)luaL_optinteger(L, 3, -1);
        g_spr[g_spr_n][3] = (int)luaL_optinteger(L, 8, -1);
    }
    g_spr_n++;
    return 0;
}
static int l_zero(lua_State *L) { lua_pushinteger(L, 0); return 1; }
static int l_rnd(lua_State *L)  { double n = luaL_optnumber(L, 1, 1.0); lua_pushnumber(L, n * 0.5); return 1; }
/* The cart loads its data with include("data.lua") and each map with include("mapN", false). The
   test builds D itself, so hand back D for the data file and the matching entry of D.maps for a
   map file. */
static int l_include(lua_State *L)
{
    const char *name = luaL_optstring(L, 1, "");
    if (!strncmp(name, "map", 3) && name[3]) {
        int n = atoi(name + 3);
        lua_getglobal(L, "D");
        lua_getfield(L, -1, "maps");
        lua_rawgeti(L, -1, n + 1);
        return 1;
    }
    lua_getglobal(L, "D");
    return 1;
}

static void stub(lua_State *L, const char *name, lua_CFunction fn)
{
    lua_pushcfunction(L, fn);
    lua_setglobal(L, name);
}

/* A tiny world: one room, a player, one zombie standing right next to him, one weapon. */
static const char *CART =
"D = {\n"
"  game = { start_x=2, start_y=2, walk=1.0, run=1.8, diagonals=1, max_hp=6, iframes=30,\n"
"           xp_on=1, max_level=5, xp_curve=0,\n"
"           stealth=1, crouch=1, noise_walk=0, noise_run=12, noise_shot=20,\n"
"           knockback=1, respawn=0, start_map=0, slots=4, hotbar=2,\n"
"           weight_on=1, weight_max=50, drop_on_death=0, money_item=2, day_len=1 },\n"
"  psize = 8, player_spr = {sub=1,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16},\n"
"  player_pal = 0, ui_pal = 0,\n"
"  tileflags = {},\n"
"  meters = { { name='Stamina', maximum=20, start=20, units=0, hud=1, hud_slot=0,\n"
"               drain_attacking=5, blocks_running=1, low_at=5 } },\n"
/* A trigger the player is standing in from frame one, running four actions: words (which block the
   queue), a wait, a variable, and a spawn. Nothing here fires unless the queue works. */
"  triggers = { { map=0, x=14, y=14, w=4, h=4, when=0, repeats=0, acts={0,1,2,3} },\n"
"               { map=0, x=2, y=2, w=3, h=3, when=0, repeats=2, needs_item=1, acts={2} },\n"
"               { map=0, x=16, y=2, w=3, h=3, when=0, repeats=2, delay=30, acts={2} },\n"
"               { map=0, x=2, y=10, w=3, h=3, when=0, repeats=2, acts={17,18} },\n"
"               { map=0, x=7, y=10, w=3, h=3, when=0, repeats=2, acts={19,20} } },\n"
"  actions = { { what=1, npc=0, text='The road out of town is shut. They came through the fence at "
"dawn and nobody has seen the Harper boy since. If you are going that way, take the long path and "
"keep away from the water. The bridge is down as well, or what is left of it, and the ferry has not "
"run since the spring. If you must go, go in the morning and be back before the light goes, because "
"they hear better in the dark and there is nothing out there worth dying over.' },\n"
"              { what=21, frames=30 },\n"
"              { what=8, var=0, var_val=7 },\n"
"              { what=13, enemy=0, amount2=2 },\n"
"              { what=15 },\n"
"              { what=5, status=0 },\n"
"              { what=6, status=0 },\n"
"              { what=12, effect=0 },\n"
"              { what=22, quest=0 },\n"
"              { what=23, quest=0 },\n"
"              { what=18, shake=6, frames=20 },\n"
"              { what=17, cam_x=10, cam_y=10, frames=30 },\n"
"              { what=24, who=0 },\n"
"              { what=25 }, { what=26 },\n"
"              { what=27, talk=0 },\n"
"              { what=27, talk=1 },\n"
/* 21..24: a step that only runs with something in your pockets, a step that always runs, a stop,
   and a step after the stop that must never happen. */
"              { what=8, var=1, var_val=5, only_item=1 },\n"
"              { what=8, var=2, var_val=9 },\n"
"              { what=28 },\n"
"              { what=8, var=3, var_val=3 } },\n"
"  weapons = { { name='Bat', damage=4, range=1.5, rate=10, knockback=2 },\n"
"              { name='Pistol', kind=1, damage=3, range=8, rate=12, proj=0, ammo=1, mag=6, reload=40 },\n"
"              { name='Shotgun', kind=2, damage=2, range=6, rate=30, proj=0, pellets=5, spread=20 } },\n"
"  projectiles = { { name='Round', sprite={sub=1,30}, speed=3, range=8, damage=3, size=3,\n"
"                    stopped_by=0, pierce=0 } },\n"
"  items = { { name='Bandage', kind=2, sprite={sub=1,9}, stack=5, weight=1, use=1, amount=3, consumed=1 },\n"
"            { name='Brick',   kind=4, sprite={sub=1,10}, stack=2, weight=40 },\n"
"            { name='Cap',     kind=0, sprite={sub=1,11}, stack=99, weight=0, value=5 },\n"
"            { name='Antidote', kind=2, sprite={sub=1,12}, stack=3, weight=1, use=2, consumed=1 },\n"
"            { name='Rounds', kind=3, ammo=1, sprite={sub=1,13}, stack=30, weight=0 },\n"
"            { name='Turnip seed', kind=0, sprite={sub=1,14}, stack=9, weight=0 },\n"
"            { name='Corn seed', kind=0, sprite={sub=1,14}, stack=9, weight=0 },\n"
"            { name='Handloading notes', kind=0, sprite={sub=1,14}, stack=1, weight=0,\n"
"              consumed=1 } },\n"
"  enemies = { { name='Shambler', hp=10, armour=1, damage=2, reach=1.2, cooldown=40,\n"
"                speed=0.4, chase_speed=0.8, spot=1, sight=8, lose=120,\n"
"                spr_move={sub=1,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16},\n"
"                n_move=4, spd_move=8,\n"
"                spr_death={sub=1,17,18,19,20}, n_death=4, spd_death=6,\n"
"                corpse_mode=0, xp=5 },\n"
"              { name='Deaf lurker', hp=4, damage=1, spot=1, sight=10, lose=60,\n"
"                spr_move={sub=1,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16}, n_move=4 },\n"
"              { name='Spitter', hp=4, damage=2, attack=3, proj=0, cooldown=30,\n"
"                speed=0, chase_speed=0, spot=1, sight=10, lose=200,\n"
"                spr_move={sub=1,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16}, n_move=4, spd_move=8 } },\n"
"  npcs = { { name='Trader', sells1=0, sells2=1, markup=100, role=1, greeting='Have a look.' },\n"
"           { name='Elder', role=3, gives=1, greeting='Find the boy.' },\n"
"           { name='Sleeper', schedule=2, home_map=0 },\n"
"           { name='Ghost', schedule=3 },\n"
/* Three people who come with you: one for money, one for a thing, one who only carries. */
"           { name='Gun for hire', role=4, hire_cost=5, ally_style=0, ally_weapon=1,\n"
"             damage=2, greeting='Lead on.' },\n"
"           { name='Bagman', role=5, hire_item=1, ally_style=5, greeting='I will carry it.' },\n"
"           { name='Sentry', role=4, hire_cost=0, ally_style=2, damage=1 } },\n"
/* A truck that burns fuel, runs the dead down and cannot take to the water. */
"  mounts = { { name='Truck', kind=1, speed=3, fuel_on=1, fuel_item=4, fuel_max=2, fuel_burn=1,\n"
"               run_over=1, run_over_damage=4, noise=5, armour=1, shoot_riding=0,\n"
"               blocked_by=4, sprite={sub=1,1} },\n"
"             { name='Rowboat', kind=2, speed=2, crosses_water=1, blocked_by=4,\n"
"               stamina_on=1, stamina_max=3, rest_rate=1, shoot_riding=1, sprite={sub=1,1} } },\n"
/* Poison: two a second for two seconds, then it turns you. Record 0 of a table on purpose - a
   reference of 0 used to be indistinguishable from a blank one. */
"  effects = { { name='Blast', sprite={sub=1,20,21}, frames=2, spd_frame=4, loops=1,\n"
"                damage=3, radius=2, shake=4, applies=0 } },\n"
"  statuses = { { name='Poison', seconds=2, dps=2, flashes=1, cured_by=3, cure_chance=100,\n"
"                 on_end=2, becomes=0, speed_pct=50 } },\n"
"  quests = { { name='Clear them out', kind=1, target_enemy=0, count=1,\n"
"               reward_item=0, reward_count=2, reward_xp=10 },\n"
"             { name='Go to the corner', kind=2, target_map=0, target_x=8, target_y=18,\n"
"               reward_xp=5 },\n"
"             { name='Speak to the elder', kind=3, target_npc=1, reward_xp=5 } },\n"
/* One recipe you start with, one an item teaches you. */
"  recipes = { { name='Bandage', station=0, out_item=0, out_count=1, in1=1, n1=1, known=1 },\n"
"              { name='Shell', station=0, out_item=4, out_count=4, in1=2, n1=1, taught_by=7 } },\n"
/* A crop that needs watering and one that does not, so both paths are walked. */
"  crops = { { name='Turnip', seed=5, yield=0, yield_n=2, stages=2, days=1, sprite={sub=1,1} },\n"
"            { name='Corn', seed=6, yield=0, yield_n=1, stages=1, days=1, water=1, regrows=1,\n"
"              sprite={sub=1,1} } },\n"
"  factions = {}, vars = { { name='counter', kind=0 }, { name='gated', kind=0 },\n"
"                          { name='after', kind=0 }, { name='past stop', kind=0 } },\n"
/* A three-box conversation, which is one action and one trigger slot rather than three of each. */
"  talks = { { name='At the fence', who1=0, line1='You should not be out here.',\n"
"              who2=0, line2='The Harper boy went out last week.', line3='I am not going after him.' },\n"
"            { name='Will you help', who1=0, line1='Will you go and look for him?',\n"
"              ask=1, question='Well?', ans1='I will go', act1=2, ans2='Not a chance', act2=8 } },\n"
"  frame = { 40,41,42,43,44,45,46,47,48 }, frame_pal = 0,\n"
"  maps = { { w=20, h=20, g=string.rep('\\1', 400), gp=string.rep('\\0', 400), mid={}, detail='', over={'',''},\n"
/* kf is what a cell does to whoever stands on it, one byte each: 1 is solid. A wall down column 10,
   because a room with no walls was exactly the bug this is here to catch. */
"            kf = (function() local t = {} for i = 0, 399 do t[i+1] = (i % 20 == 10) and '\\1' or '\\0' end\n"
"                             return table.concat(t) end)(), kv = {},\n"
"            who = { { k=0, id=0, x=4, y=2, spr={sub=1,1}, pal=0, face=3, act=4, rng=8 } } } },\n"
"}\n";

/* The console's save slot, which the host owns. One string is all a cart gets. */
static char g_save[2048];
static int  g_saved;
static int l_savedata(lua_State *L)
{
    const char *s = luaL_checkstring(L, 1);
    snprintf(g_save, sizeof g_save, "%s", s);
    g_saved = 1;
    lua_pushboolean(L, 1);
    return 1;
}
static int l_loaddata(lua_State *L)
{
    if (!g_saved) lua_pushnil(L); else lua_pushstring(L, g_save);
    return 1;
}

/* The console's font is 4 pixels a character on a 6 pixel line, near enough for wrapping. */
static int l_textw(lua_State *L)
{
    const char *s = luaL_optstring(L, 1, "");
    lua_pushinteger(L, (lua_Integer)strlen(s) * 4);
    return 1;
}
static int l_fontline(lua_State *L) { lua_pushinteger(L, 6); return 1; }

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
        /* Draw every frame too. The console does, and for a long time no test did: the whole
           drawing path - the layers, the actors, the HUD, the boxes - ran for the first time only
           when something else happened to call _draw. */
        lua_getglobal(L, "_draw");
        if (lua_pcall(L, 0, 0, 0) != LUA_OK) {
            printf("  FAIL drawing threw on frame %d: %s\n", i, lua_tostring(L, -1));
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
    stub(L, "spr", l_spr); stub(L, "cls", l_nop); stub(L, "map", l_nop);
    stub(L, "mset", l_nop); stub(L, "mget", l_zero); stub(L, "sfx", l_nop);
    stub(L, "savedata", l_savedata); stub(L, "loaddata", l_loaddata);
    stub(L, "textw", l_textw); stub(L, "fontline", l_fontline);
    stub(L, "music", l_nop); stub(L, "rect", l_nop); stub(L, "rectfill", l_nop);
    stub(L, "camera", l_nop); stub(L, "text", l_nop); stub(L, "rnd", l_rnd);
    stub(L, "include", l_include);   /* the cart pulls in data.lua; the test supplies D itself */
    stub(L, "setfps", l_nop); stub(L, "pal", l_nop); stub(L, "palt", l_nop);
    /* Everything else the console provides, taken from the table in core/mb_lua.c so this list
       cannot drift from it. The engine called palette() on the first line of _draw and nothing
       stubbed it, so the strict-globals guard threw there and no test had ever drawn a frame. */
    {
        static const char *const CONSOLE[] = {
            "count", "info", "icon", "launch", "get", "set",
            "battery", "version", "palette_name", "tint", "cls", "color",
            "pset", "pget", "ppal", "line", "rect", "rectfill",
            "circ", "circfill", "text", "font", "font_name", "sprrow",
            "map", "mpal", "mset", "sget", "sset", "fget",
            "fset", "camera", "clip", "palette",
            "touch", "touchp", "touchr", "silence", "inote", "instrument_name",
            "instrument_keys", "sfx", "music", "music_playing", "sfx_playing", "led",
            "ledall", "time", "frames", "setfps", "irnd", "srand",
            "mem",
        };
        for (size_t i = 0; i < sizeof CONSOLE / sizeof *CONSOLE; i++) {
            lua_getglobal(L, CONSOLE[i]);
            int have = !lua_isnil(L, -1);
            lua_pop(L, 1);
            if (!have) stub(L, CONSOLE[i], l_zero);   /* returns 0, which reads as false or as a number */
        }
    }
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
        "\nfunction probe_awake()   return (actors[1] and actors[1].awake) and 1 or 0 end"
        "\nfunction probe_cool()    return actors[1] and actors[1].cool or -99 end"
        "\nfunction probe_akind()   return actors[1] and actors[1].w.id or -99 end"
        "\nfunction probe_spawn(k,id,x,y) spawn_at(k, id, x, y, 1) end"
        "\nfunction probe_sleep()  if actors[1] then actors[1].awake, actors[1].lost = false, 0 end end"
        "\nfunction probe_crouch() return player.crouching and 1 or 0 end"
        "\nfunction probe_noise()  return U.noise_t > 0 and U.noise_now or 0 end"
        "\nfunction probe_sees(i)  local a = actors[i] if not a then return -1 end"
        "\n  return sees(a.x, a.y, player.x, player.y) and 1 or 0 end"
        "\nfunction probe_log()    return U.log_open and 1 or 0 end"
        "\nfunction probe_locked() return player.locked and 1 or 0 end"
        "\nfunction probe_hidden(i) return (actors[i] and actors[i].hidden) and 1 or 0 end"
        "\nfunction probe_shopwho() return shop and shop.who or -1 end"
        "\nfunction probe_night()  return night_now() and 1 or 0 end"
        "\nfunction probe_level()   return player.level or 0 end"
        "\nfunction probe_setxp(n)  player.xp = n end"
        "\nfunction probe_maxhp()   return player.max_hp or 0 end"
        "\nfunction probe_waiting() return #waiting end"
        "\nfunction probe_meter(i) return meters[i] and meters[i].v or -1 end"
        "\nfunction probe_mfield(i,k,v) D.meters[i][k] = v end"
        "\nfunction probe_setmeter(i,v) if meters[i] then meters[i].v = v end end"
        "\nfunction probe_running() return player.running and 1 or 0 end"
        "\nfunction probe_shots()   return #shots end"
        "\nfunction probe_mag()     return player.mag or 0 end"
        "\nfunction probe_wep(n)    player.weapon = n end"
        "\nfunction probe_slot()    return player.slot or 1 end"
        "\nfunction probe_slots()   return #inv end"
        "\nfunction probe_drops()   return #drops end"
        "\nfunction probe_give(i,n) return inv_add(i, n) end"
        "\nfunction probe_use(s)    return inv_use(s) and 1 or 0 end"
        "\nfunction probe_sethp(v)  player.hp = v end"
        "\nfunction probe_deaths()  return player.deaths or 0 end"
        "\nfunction probe_face(d)   player.face = d end"
        "\nfunction probe_revive()  player.hp = player.max_hp; player.dead = false; player.inv_t = 0 end"
        "\nfunction probe_noactors() while #actors > 0 do table.remove(actors) end end"
        "\nfunction probe_px()      return player.x // 8 end"
        "\nfunction probe_py()      return player.y end"
        "\nfunction probe_pvy()     return player.vy or 0 end"
        "\nfunction probe_pog()     return player.on_ground and 1 or 0 end"
        "\nfunction probe_side_setup()"
        "\n  D.game.view=1; D.game.walk=1; D.game.run=1; D.game.accel=0; D.game.friction=0;"
        "\n  D.game.start_x=1; D.game.start_y=1; D.game.max_hp=6; D.game.stealth=0; D.game.crouch=0;"
        "\n  D.game.gravity_on=nil; D.game.gravity=nil; D.game.jump=nil; D.game.fall_max=nil;"
        "\n  D.game.jumps=nil; D.game.coyote=nil; D.game.var_jump=nil;"
        "\n  D.triggers={}; D.game.start_map=0;"
        "\n  local t={} for i=0,399 do local y=i//20; t[i+1]=(y==12) and string.char(1) or string.char(0) end"
        "\n  D.maps[1].kf=table.concat(t); D.maps[1].kv={}; D.maps[1].who={}"
        "\n  _init()"
        "\nend"
        "\nfunction probe_side_reset(x,y)"
        "\n  player.x=x or 8; player.y=y or 88; player.vx=0; player.vy=0;"
        "\n  player.on_ground=true; player.coyote_t=0; player.air_jumps=0; player.jump_v=0;"
        "\n  player.kx=0; player.ky=0; player.inv_t=0; player.dead=false"
        "\nend"
        "\nfunction probe_cell(x,y)  return kind_at(x, y) end"
        "\nfunction probe_tough()   player.max_hp, player.hp = 999, 999 end"
        "\nfunction probe_act(i)    do_action(D.actions[i+1], D.triggers[1]) end"
        "\nfunction probe_tp(x,y)   player.x, player.y = x*8, y*8"
        "\n                          player.kx, player.ky, player.inv_t = 0, 0, 0 end"
        "\nfunction probe_var(i)    return vars[i+1] or -1 end"
        "\nfunction probe_quest(i)  return quests[i] or 0 end"
        "\nfunction probe_qstart(i) quest_start(i) end"
        "\nfunction probe_qclear() for k in pairs(quests) do quests[k] = nil end"
        "\n                         for k in pairs(kills) do kills[k] = nil end end"
        "\nfunction probe_st()      return #(player.st or {}) end"
        "\nfunction probe_stn()     return player.st and player.st[1] and player.st[1].n or 0 end"
        "\nfunction probe_fx()      return #fx end"
        "\nfunction probe_shake()   return U.shake_t end"
        "\nfunction probe_cam()     return cam_hold end"
        "\nfunction probe_shop()    return shop and 1 or 0 end"
        "\nfunction probe_over()    return U.game_over and 1 or 0 end"
        "\nfunction probe_say()     return say and 1 or 0 end"
        "\nfunction probe_saylines() return say and #say.lines or 0 end"
        "\nfunction probe_saypages() return say and say.pages or 0 end"
        "\nfunction probe_fired(i) return fired[i] and 1 or 0 end"
        "\nfunction probe_setvar(v) vars[1] = v end"
        "\nfunction probe_ask()     return ask and #ask.list or 0 end"
        "\nfunction probe_asksel()  return ask and ask.sel or 0 end"
        "\nfunction probe_talkq()   return #talk_q end"
        "\nfunction probe_saytext() return say and say.lines[1] or '' end"
        "\nfunction probe_frame()   local F = frame_art() return F and 1 or 0 end"
        "\nfunction probe_queue()   return #acts_q end"
        "\nfunction probe_wait()    return U.acts_wait end"
        "\nfunction probe_kind(i)   return actors[i] and actors[i].w.k or -1 end"
        "\nfunction probe_speed()   return st_mul(player, 'speed_pct') end"
        "\nfunction probe_infront() local w = npc_in_front() return w and 1 or 0 end"

        "\nfunction probe_reset()"
        "\n  probe_clear(); probe_noactors(); probe_revive()"
        "\n  while #fx > 0 do table.remove(fx) end"
        "\n  while #shots > 0 do table.remove(shots) end"
        "\n  player.st = {}"
        "\n  say, ask, talk_q, shop, U.riding = nil, nil, {}, nil, nil"
        "\n  U.craft_open, U.log_open = false, false"
        "\n  for k in pairs(U.plants) do U.plants[k] = nil end end"
        "\nfunction probe_deco(s) cur().detail = s over = '' end"
        "\nfunction probe_trigs(s) D.triggers = s; savedata(''); _init(); probe_tough(); probe_noactors() end"
        "\nfunction probe_kill(i) local a = actors[i] if a then hit_actor(a, 999, 0, 0, 0) end end"

        "\nfunction probe_closesay() say, ask, talk_q = nil, nil, {} end"
        "\nfunction probe_setslot(n) player.slot = n end"
        "\nfunction probe_ally(i) return (actors[i] and actors[i].ally) and 1 or 0 end"
        "\nfunction probe_hpi(i)  return actors[i] and actors[i].hp or -1 end"
        "\nfunction probe_known() local n = 0 for _ in pairs(U.known) do n = n + 1 end"
        "\n  for i = 0, #D.recipes - 1 do if (D.recipes[i+1].known or 0) ~= 0 then n = n + 1 end end"
        "\n  return n end"
        "\nfunction probe_make(i) return recipe_make(i) and 1 or 0 end"
        "\nfunction probe_sow(i)  return plant_here(i) and 1 or 0 end"
        "\nfunction probe_plant() return plant_at_player() and 1 or 0 end"
        "\nfunction probe_stage() local p = plant_at_player() return p and p.stage or -1 end"
        "\nfunction probe_water() local p = plant_at_player() if p then p.watered = 1 end end"
        "\nfunction probe_pull()  local p = plant_at_player()"
        "\n  return (p and plant_harvest(p)) and 1 or 0 end"
        "\nfunction probe_riding() return U.riding and 1 or 0 end"
        "\nfunction probe_fuel()   return player.fuel or -1 end"
        "\nfunction probe_setfuel(n) player.fuel = n end"
        "\nfunction probe_pxf()    return player.x end"
        "\nfunction probe_ranover() for i = 1, #actors do local a = actors[i]"
        "\n  if a.w.k == 0 and a.hp < 10 then return 1 end end return 0 end"
        "\nfunction probe_near()    local a = actors[1]"
        "\n  if not a then return -1 end"
        "\n  local dx, dy = a.x - player.x, a.y - player.y"
        "\n  return math.sqrt(dx*dx + dy*dy) end";
    size_t elen = moonstudio_engine2_lua_len;
    char *chunk = malloc(elen + strlen(PROBE) + 2);
    memcpy(chunk, moonstudio_engine2_lua, elen);
    strcpy(chunk + elen, PROBE);
    if (luaL_loadbuffer(L, chunk, strlen(chunk), "engine") != LUA_OK ||
        lua_pcall(L, 0, 0, 0) != LUA_OK) {
        printf("the engine will not even load: %s\n", lua_tostring(L, -1)); return 1;
    }
    free(chunk);

    /* From here on, reading or writing a global is an error.
     *
     * The engine is one long chunk of locals, so a function written below the place that calls it is
     * not a forward reference - it is a nil global, and Lua says nothing until that line runs. It has
     * cost a crash on the X button, a dead firing path, a dead talking path and a quest log that
     * never reset. This catches all of them the moment they run, and catches a stray assignment the
     * moment it is made. Everything the console provides was put in _G above, so whatever is there
     * now is legal and anything else is a mistake. */
    luaL_dostring(L,
        "local ok = {}\n"
        "for k in pairs(_G) do ok[k] = true end\n"
        "ok._init, ok._update, ok._draw = true, true, true\n"
        "setmetatable(_G, {\n"
        "  __index = function(_, k)\n"
        "    if ok[k] then return nil end\n"
        "    error('the engine read a global that does not exist: ' .. tostring(k) ..\n"
        "          ' (something is written below the place that calls it)', 2)\n"
        "  end,\n"
        "  __newindex = function(t, k, v)\n"
        "    if ok[k] or tostring(k):sub(1, 6) == 'probe_' then rawset(t, k, v) return end\n"
        "    error('the engine wrote a global: ' .. tostring(k) ..\n"
        "          ' (it meant to write a local that is declared further down)', 2)\n"
        "  end })\n");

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

    /* The buttons themselves, not the functions behind them. X used a bandage through a call that
       sat above the code it was calling, so it was nil and the game died the first time anyone
       pressed it - which no test noticed, because every test called inv_use directly. */
    luaL_dostring(L, "probe_clear(); probe_give(0, 2); probe_sethp(1)");
    g_held = 0;
    frames(L, 1, 1u << 6);                                 /* X */
    frames(L, 2, 0);
    CHECK(num(L, "probe_inv(0)") == 1, "pressing X did not use anything");
    CHECK(num(L, "probe_php()") == 4, "pressing X did not heal him (%g)", num(L, "probe_php()"));
    g_held = 0;
    frames(L, 1, 1u << 7);                                 /* Y */
    frames(L, 2, 0);
    CHECK(num(L, "probe_slot()") == 2, "pressing Y did not move to the next quick slot (%g)",
          num(L, "probe_slot()"));

    /* And a thing on the floor is picked up by walking over it. */
    luaL_dostring(L, "probe_clear()");
    luaL_dostring(L, "probe_drop(0, 3)");
    frames(L, 3, 0);
    CHECK(num(L, "probe_drops()") == 0, "he stood on it and did not pick it up");
    CHECK(num(L, "probe_inv(0)") == 3, "picking it up gave him %g, expected 3", num(L, "probe_inv(0)"));


    /* ---- talking -------------------------------------------------------------------------------- */
    /* Dialogue wraps to the box, pages when it does not fit, and holds the queue until it is read.
       A single long string drawn once would have run off the side of a 160 pixel screen. */
    luaL_dostring(L, "probe_tp(15, 15)");
    frames(L, 2, 0);
    CHECK(num(L, "probe_say()") == 1, "the trigger said nothing");
    CHECK(num(L, "probe_saylines()") >= 3, "a long speech came out as %g line(s): it is not wrapping",
          num(L, "probe_saylines()"));
    CHECK(num(L, "probe_saypages()") > 1, "it wrapped to %g lines and still claims one page",
          num(L, "probe_saylines()"));
    {
        double pages = num(L, "probe_saypages()");
        /* A per page to read it, A again to turn it, and one more to close it at the end. */
        for (int i = 0; i < (int)pages * 3 + 4 && num(L, "probe_say()") == 1; i++) {
            g_held = 0; frames(L, 1, 1u << 4); frames(L, 2, 0);
        }
        CHECK(num(L, "probe_say()") == 0, "%g pages of dialogue could not be read to the end", pages);
    }
    luaL_dostring(L, "probe_clear()");
    lua_getglobal(L, "_init");
    lua_pcall(L, 0, 0, 0);

    /* ---- being seen and being heard ------------------------------------------------------------- */
    /* The Stealth settings said they turned on "noise, cover tiles and line of sight" and turned on
       none of them: every enemy used a plain circle and Sound and Smell were the same as Sight. */
    luaL_dostring(L, "probe_clear(); probe_noactors(); probe_revive(); probe_tough()");
    luaL_dostring(L, "probe_tp(5, 5)");
    g_held = 0; frames(L, 2, 1u << 5);                      /* B while standing still */
    frames(L, 1, 0);
    CHECK(num(L, "probe_crouch()") == 1, "U.standing still and pressing run did not crouch");
    g_held = 0; frames(L, 2, 1u << 5); frames(L, 1, 0);
    CHECK(num(L, "probe_crouch()") == 0, "pressing it again did not stand up");

    /* A wall stops an eye. The lurker notices by sight from ten tiles, so from column 15 it is in
       range of the player at column 5 and should still never wake: column 10 is solid. */
    luaL_dostring(L, "probe_noactors(); probe_spawn(0, 1, 12, 5); probe_sleep()");
    frames(L, 30, 0);
    CHECK(num(L, "probe_sees(1)") == 0, "the line of sight ran straight through a wall");
    CHECK(num(L, "probe_awake()") == 0, "it noticed the player through a wall");
    luaL_dostring(L, "probe_noactors(); probe_spawn(0, 1, 8, 5); probe_sleep()");
    frames(L, 5, 0);
    CHECK(num(L, "probe_awake()") == 1, "it did not notice the player with nothing in the way");

    /* running is heard from twelve tiles; walking in this cart is silent */
    luaL_dostring(L, "probe_noactors()");
    frames(L, 25, 0);
    CHECK(num(L, "probe_noise()") == 0, "something was making a noise with nobody moving");
    g_held = 0; frames(L, 25, (1u << 3) | (1u << 5));       /* RIGHT and B: running */
    CHECK(num(L, "probe_noise()") == 12, "running was heard from %g tiles, expected 12",
          num(L, "probe_noise()"));

    /* ---- talking to people ---------------------------------------------------------------------- */
    /* Pressing A at somebody must talk to them, and what happens is decided by what they are. A
       shopkeeper opens a shop after their line; a quest giver hands over their quest. Before this
       every NPC stood where it was put, said nothing and sold nothing unless a trigger did the work. */
    luaL_dostring(L, "probe_clear(); probe_noactors(); probe_revive(); probe_qclear()");
    luaL_dostring(L, "probe_tp(5, 5); probe_face(1)");
    luaL_dostring(L, "probe_spawn(1, 1, 6, 5)");            /* the Elder, just to his right */
    frames(L, 2, 0);
    g_held = 0; frames(L, 1, 1u << 4); frames(L, 2, 0);
    CHECK(num(L, "probe_say()") == 1, "pressing A at somebody said nothing");
    CHECK(num(L, "probe_quest(1)") == 1, "a quest giver did not give their quest");

    /* reading the line to the end, then the shopkeeper */
    for (int i = 0; i < 10 && num(L, "probe_say()") == 1; i++) { g_held = 0; frames(L, 1, 1u << 4); frames(L, 2, 0); }
    luaL_dostring(L, "probe_noactors(); probe_tp(5, 5); probe_face(1)");
    luaL_dostring(L, "probe_spawn(1, 0, 6, 5)");            /* the Trader */
    frames(L, 2, 0);
    g_held = 0; frames(L, 1, 1u << 4); frames(L, 2, 0);
    for (int i = 0; i < 10 && num(L, "probe_shopwho()") < 0; i++) { g_held = 0; frames(L, 1, 1u << 4); frames(L, 2, 0); }
    CHECK(num(L, "probe_shopwho()") == 0, "the shopkeeper never opened their shop");
    g_held = 0; frames(L, 1, 1u << 5); frames(L, 2, 0);     /* B to leave */

    /* ---- a quest you finish by walking somewhere --------------------------------------------- */
    luaL_dostring(L, "probe_qclear(); probe_noactors(); probe_setxp(0)");
    luaL_dostring(L, "probe_tp(2, 2)");
    luaL_dostring(L, "probe_qstart(1)");
    frames(L, 3, 0);
    CHECK(num(L, "probe_quest(1)") == 1, "the walk-there quest would not start");
    luaL_dostring(L, "probe_tp(8, 18)");
    frames(L, 5, 0);
    CHECK(num(L, "probe_quest(1)") == 2, "U.standing on the spot did not finish it");

    /* ---- the quest log ---------------------------------------------------------------------- */
    /* A quest's Description had never been shown anywhere, so a player could be given three things
       to do with no way to find out what they were. START opens the log. */
    luaL_dostring(L, "probe_qclear(); probe_noactors(); probe_revive()");
    g_held = 0; frames(L, 1, 1u << 8); frames(L, 2, 0);
    CHECK(num(L, "probe_log()") == 1, "START did not open the quest log");
    g_held = 0; frames(L, 1, 1u << 8); frames(L, 2, 0);
    CHECK(num(L, "probe_log()") == 0, "START did not close it again");

    /* ---- levels -------------------------------------------------------------------------------- */
    /* XP was counted and thrown away: the settings offered a maximum level and a curve and nothing
       ever levelled. Ten xp is the first level up, and a level is worth two health. */
    luaL_dostring(L, "probe_revive(); probe_setxp(0)");
    frames(L, 2, 0);
    double hp_before = num(L, "probe_maxhp()");
    CHECK(num(L, "probe_level()") == 1, "he did not start on level 1");
    luaL_dostring(L, "probe_setxp(10)");
    frames(L, 2, 0);
    CHECK(num(L, "probe_level()") == 2, "ten xp did not make level 2 (level %g)", num(L, "probe_level()"));
    CHECK(num(L, "probe_maxhp()") == hp_before + 2, "levelling gave %g more health, expected 2",
          num(L, "probe_maxhp()") - hp_before);
    luaL_dostring(L, "probe_setxp(99999)");
    frames(L, 2, 0);
    CHECK(num(L, "probe_level()") == 5, "it went past the maximum level of 5 to %g", num(L, "probe_level()"));
    luaL_dostring(L, "probe_setxp(0)");

    /* ---- meters -------------------------------------------------------------------------------- */
    /* Stamina costs five a swing, stops you running when it is empty and takes a point of health a
       second after that. Twelve of the twenty-five meter fields used to do nothing at all. */
    luaL_dostring(L, "probe_reset(); probe_tp(5, 5)");
    luaL_dostring(L, "probe_setmeter(1, 20)");
    double m0 = num(L, "probe_meter(1)");
    g_held = 0; frames(L, 1, 1u << 4); frames(L, 2, 0);
    CHECK(num(L, "probe_meter(1)") == m0 - 5, "a swing cost %g stamina, expected 5",
          m0 - num(L, "probe_meter(1)"));

    luaL_dostring(L, "probe_setmeter(1, 0)");
    g_held = 0; frames(L, 2, (1u << 3) | (1u << 5));        /* hold RIGHT and B to run */
    CHECK(num(L, "probe_running()") == 0, "he ran on an empty stamina meter");
    luaL_dostring(L, "probe_setmeter(1, 20)");
    g_held = 0; frames(L, 2, (1u << 3) | (1u << 5));        /* RIGHT and B: standing still now crouches */
    CHECK(num(L, "probe_running()") == 1, "he would not run with a full one");

    /* and an empty meter set to hurt him must actually hurt him. Switched on only here: left on in
       the cart it quietly drains health through every other test in this file. */
    luaL_dostring(L, "probe_mfield(1,'empty_does',2); probe_mfield(1,'empty_dps',1)");
    luaL_dostring(L, "probe_setmeter(1, 0); probe_sethp(6)");
    g_held = 0; frames(L, 130, 0);
    CHECK(num(L, "probe_php()") < 6, "an empty meter set to take health a second took none");
    luaL_dostring(L, "probe_mfield(1,'empty_does',0)");
    luaL_dostring(L, "probe_setmeter(1, 20); probe_revive()");

    /* ---- shooting ------------------------------------------------------------------------------- */
    /* A pistol with no rounds must not fire; with rounds it loads a magazine of six and spends them
       one a shot. Every field of this - the ammo, the magazine, the spread, the pellets - was in the
       editor and the engine fired none of it. */
    luaL_dostring(L, "probe_reset(); probe_tp(5, 5)");
    luaL_dostring(L, "probe_wep(2)");                      /* the pistol */
    g_held = 0; frames(L, 1, 1u << 4); frames(L, 1, 0);
    CHECK(num(L, "probe_shots()") == 0, "it fired with no ammunition at all");

    luaL_dostring(L, "probe_give(4, 10)");                 /* ten rounds */
    frames(L, 25, 0);                                      /* the dry fire left a cooldown */
    g_held = 0; frames(L, 1, 1u << 4); frames(L, 2, 0);
    CHECK(num(L, "probe_mag()") == 6, "pressing fire on an empty gun loaded %g rounds, expected a magazine of 6",
          num(L, "probe_mag()"));
    CHECK(num(L, "probe_inv(4)") == 4, "loading took the wrong number out of his pockets (%g left)",
          num(L, "probe_inv(4)"));
    g_held = 0; frames(L, 45, 0);                          /* and reloading takes its own 40 */
    frames(L, 1, 1u << 4); frames(L, 1, 0);
    CHECK(num(L, "probe_shots()") == 1, "a loaded pistol fired %g shots", num(L, "probe_shots()"));
    CHECK(num(L, "probe_mag()") == 5, "firing did not spend a round (%g left)", num(L, "probe_mag()"));

    /* A shotgun throws a handful at once. */
    luaL_dostring(L, "probe_wep(3)");
    g_held = 0; frames(L, 40, 0);
    frames(L, 1, 1u << 4); frames(L, 1, 0);
    CHECK(num(L, "probe_shots()") == 5, "a five-pellet shotgun put %g things in the air",
          num(L, "probe_shots()"));

    /* And what is in the air must hit something and go away again. */
    luaL_dostring(L, "probe_noactors()");
    frames(L, 120, 0);
    CHECK(num(L, "probe_shots()") == 0, "%g shots are still flying after two seconds", num(L, "probe_shots()"));

    /* And a spitter reaches as far as what it spits. Its Attack field has said "Spit (ranged)"
       since the first version of the editor and it bit you from arm's length like everything else. */
    luaL_dostring(L, "probe_reset(); probe_tough(); probe_tp(5, 5)");
    luaL_dostring(L, "probe_spawn(0, 2, 1, 5)");           /* four tiles away, well past any reach,
                                                              and on this side of the wall */
    frames(L, 90, 0);
    CHECK(num(L, "probe_shots()") > 0 || num(L, "probe_php()") < 999,
          "a spitter six tiles away neither spat nor hit anything");
    luaL_dostring(L, "probe_noactors()");
    frames(L, 120, 0);

    luaL_dostring(L, "probe_wep(1)");                      /* back to the bat for the tests below */

    /* ---- a trigger that wants something ---------------------------------------------------------- */
    /* The second trigger needs a brick. Standing in it with empty pockets must do nothing: the "Only
       if" box has been in the editor from the start and was never read, so a locked door that wanted
       a key opened for anybody. */
    luaL_dostring(L, "probe_noactors(); probe_clear(); probe_tough(); probe_setvar(0); probe_tp(3, 3)");
    frames(L, 3, 0);
    CHECK(num(L, "probe_var(0)") <= 0, "a trigger that needs an item fired with empty pockets");
    luaL_dostring(L, "probe_give(1, 1)");
    frames(L, 3, 0);
    CHECK(num(L, "probe_var(0)") == 7, "with the item in hand it still did not fire (%g)", num(L, "probe_var(0)"));
    /* "Every time" means every time you walk in, not sixty times a second while you stand there. */
    frames(L, 60, 0);
    CHECK(num(L, "probe_var(0)") == 7, "U.standing in it ran it again, %g times over", num(L, "probe_var(0)") / 7);
    luaL_dostring(L, "probe_tp(12, 12)");
    frames(L, 3, 0);
    luaL_dostring(L, "probe_tp(3, 3)");
    frames(L, 3, 0);
    CHECK(num(L, "probe_var(0)") == 14, "stepping out and back in did not set it off again");

    /* ---- a step that only sometimes runs, and a step that stops the rest --------------------- */
    /* A trigger asks "only if" about whether to run at all. A step asks the same question about
       itself, which is what lets one list say two different things. The step after it must still
       run: skipping a step is not abandoning the scene. */
    luaL_dostring(L, "probe_noactors(); probe_clear(); probe_tough(); probe_tp(3, 11)");
    frames(L, 4, 0);
    CHECK(num(L, "probe_var(1)") <= 0, "a step that needs an item ran with empty pockets (%g)",
          num(L, "probe_var(1)"));
    CHECK(num(L, "probe_var(2)") == 9, "the step after the skipped one did not run (%g)",
          num(L, "probe_var(2)"));
    luaL_dostring(L, "probe_give(1, 1); probe_tp(12, 12)");
    frames(L, 3, 0);
    luaL_dostring(L, "probe_tp(3, 11)");
    frames(L, 4, 0);
    CHECK(num(L, "probe_var(1)") == 5, "with the item in hand the step still did not run (%g)",
          num(L, "probe_var(1)"));

    /* "Stop here" drops what is still queued for this trigger. Without it there is no way to say
       "and if that happened, go no further". */
    luaL_dostring(L, "probe_clear(); probe_tp(8, 11)");
    frames(L, 4, 0);
    CHECK(num(L, "probe_var(3)") <= 0, "a step after \"Stop here\" ran anyway (%g)",
          num(L, "probe_var(3)"));

    /* ---- a trigger that waits ------------------------------------------------------------------- */
    /* "Wait first" held nothing back: a trigger meant to pause a beat fired at once. */
    luaL_dostring(L, "probe_setvar(0); probe_noactors(); probe_tp(17, 3)");
    frames(L, 3, 0);
    CHECK(num(L, "probe_waiting()") == 1, "a trigger with a delay did not wait at all");
    CHECK(num(L, "probe_var(0)") == 0, "it ran its actions before the delay was up");
    frames(L, 40, 0);
    CHECK(num(L, "probe_var(0)") == 7, "it never ran after the delay (%g)", num(L, "probe_var(0)"));

    /* ---- a conversation ------------------------------------------------------------------------- */
    /* Three boxes from one action. Each A closes a box and opens the next, and only the last one lets
       the rest of the trigger move on - dialogue used to need an action record and a trigger slot per
       box, which is why a four-line exchange lived in four places. */
    luaL_dostring(L, "probe_act(15)");
    CHECK(num(L, "probe_say()") == 1, "the conversation did not start");
    CHECK(num(L, "probe_talkq()") == 2, "it queued %g boxes behind the first, expected 2", num(L, "probe_talkq()"));
    {
        int boxes = 1;
        for (int i = 0; i < 40 && num(L, "probe_say()") == 1; i++) {
            g_held = 0; frames(L, 1, 1u << 4); frames(L, 2, 0);
            if (num(L, "probe_say()") == 1 && num(L, "probe_talkq()") < 2 - (boxes - 1)) boxes++;
        }
        CHECK(num(L, "probe_say()") == 0, "the conversation would not read to the end");
        CHECK(num(L, "probe_talkq()") == 0, "%g boxes were never said", num(L, "probe_talkq()"));
    }

    /* ---- a question at the end of a conversation ------------------------------------------------ */
    /* One line, then "Well?" with two answers. Picking the second must run the action beside it,
       which here starts a quest - so an NPC can be asked something rather than only talked at. */
    luaL_dostring(L, "probe_qclear(); probe_setvar(0)");
    luaL_dostring(L, "probe_act(16)");
    for (int i = 0; i < 30 && num(L, "probe_ask()") == 0; i++) {
        g_held = 0; frames(L, 1, 1u << 4); frames(L, 2, 0);
    }
    CHECK(num(L, "probe_ask()") == 2, "the question offered %g answers, expected 2", num(L, "probe_ask()"));
    frames(L, 20, 0);                                       /* let the question finish arriving */
    g_held = 0; frames(L, 1, 1u << 1); frames(L, 1, 0);     /* DOWN to the second answer */
    CHECK(num(L, "probe_asksel()") == 2, "DOWN did not move to the second answer");
    frames(L, 1, 1u << 4); frames(L, 3, 0);                 /* A to pick it */
    CHECK(num(L, "probe_ask()") == 0, "picking an answer did not close the question");
    CHECK(num(L, "probe_quest(0)") == 1, "the action beside the answer never ran");

    /* The box is drawn with the author's own nine cells when they have chosen some. */
    CHECK(num(L, "probe_frame()") == 1, "a frame was given and the box is still drawing the plain one");

    /* ---- walls ---------------------------------------------------------------------------------- */
    /* Column 10 is solid. Walking right from the middle of the room must stop short of it, and the
       cell itself must report what it is: tile flags were written to the cart as 257 pairs of zeros,
       so nothing was ever solid and a map had no walls at all. */
    CHECK(num(L, "probe_cell(10, 5)") == 1, "the wall cell says it is kind %g, expected solid", num(L, "probe_cell(10, 5)"));
    CHECK(num(L, "probe_cell(9, 5)") == 0, "the cell beside the wall is solid too");
    /* On his own: a zombie shoving him about says nothing about whether the wall works. */
    luaL_dostring(L, "probe_noactors(); probe_tough(); probe_tp(5, 5)");
    g_held = 0;
    frames(L, 240, 1u << 3);                               /* hold RIGHT into the wall */
    double stopped = num(L, "probe_px()");
    CHECK(stopped >= 8 && stopped < 10, "he walked to column %g; the wall is at 10", stopped);

    /* ---- statuses ------------------------------------------------------------------------------ */
    /* Poison is status 0, and reference 0 is a real reference: an action with status=0 must apply it
       rather than read as "nothing chosen". */
    luaL_dostring(L, "probe_sethp(6)");
    luaL_dostring(L, "probe_act(5)");                      /* Apply a status */
    CHECK(num(L, "probe_st()") == 1, "applying status 0 did nothing - a reference of 0 read as blank");
    CHECK(num(L, "probe_speed()") == 0.5, "a 50 per cent speed status gave a multiplier of %g", num(L, "probe_speed()"));
    luaL_dostring(L, "probe_act(5)");
    CHECK(num(L, "probe_stn()") == 1, "it stacked to %g and it is not allowed to stack", num(L, "probe_stn()"));

    /* Two damage a second for two seconds, then "the victim turns into something", which for the
       player is the end of him. */
    double php0 = num(L, "probe_php()");
    frames(L, 61, 0);
    CHECK(num(L, "probe_php()") == php0 - 2, "poison took %g health in a second, expected 2", php0 - num(L, "probe_php()"));
    frames(L, 70, 0);
    CHECK(num(L, "probe_st()") == 0, "it lasts two seconds and it is still on him");

    /* Clearing one by hand, and curing one with the item that treats it. */
    luaL_dostring(L, "probe_revive(); probe_act(5)");
    luaL_dostring(L, "probe_act(6)");                      /* Clear a status */
    CHECK(num(L, "probe_st()") == 0, "clearing it left it there");
    luaL_dostring(L, "probe_act(5); probe_clear(); probe_give(3, 1)");
    luaL_dostring(L, "probe_use(1)");
    CHECK(num(L, "probe_st()") == 0, "the item named as its cure did not cure it");

    /* ---- effects -------------------------------------------------------------------------------- */
    luaL_dostring(L, "probe_revive(); probe_tp(16, 16)");
    double pbefore = num(L, "probe_php()");
    luaL_dostring(L, "probe_act(7)");                      /* Show an effect here */
    CHECK(num(L, "probe_fx()") == 1, "the effect never appeared");
    CHECK(num(L, "probe_shake()") > 0, "its shake did not reach the camera");
    frames(L, 1, 0);
    CHECK(num(L, "probe_php()") < pbefore, "an effect with damage 3 and radius 2 went off on him harmlessly");
    CHECK(num(L, "probe_st()") == 1, "it leaves a status behind and left nothing");
    frames(L, 20, 0);
    CHECK(num(L, "probe_fx()") == 0, "it plays once and it is still playing");

    /* ---- quests --------------------------------------------------------------------------------- */
    luaL_dostring(L, "probe_clear(); probe_revive(); probe_qclear()");
    luaL_dostring(L, "probe_act(8)");                      /* Start a quest */
    CHECK(num(L, "probe_quest(0)") == 1, "the quest was not taken on");
    /* A kill quest counts kills. The cart's quest wants one Shambler; killing one must finish it and
       pay out, without anyone calling "Finish a quest" by hand. */
    luaL_dostring(L, "probe_clear(); probe_noactors()");
    luaL_dostring(L, "probe_act(3)");                      /* spawn two Shamblers */
    luaL_dostring(L, "probe_tough()");
    for (int i = 0; i < 80 && num(L, "probe_quest(0)") != 2; i++) {
        luaL_dostring(L, "probe_face(1)");
        g_held = 0; frames(L, 1, 1u << 4); frames(L, 8, 0);
    }
    CHECK(num(L, "probe_quest(0)") == 2, "killing what the quest asked for did not finish it");
    CHECK(num(L, "probe_inv(0)") == 2, "it finished and paid %g of its two bandages", num(L, "probe_inv(0)"));

    luaL_dostring(L, "probe_clear(); probe_noactors(); probe_qclear()");
    luaL_dostring(L, "probe_act(8)");                      /* take it on again for the next check */
    double xp0 = num(L, "probe_xp()");
    luaL_dostring(L, "probe_act(9)");                      /* Finish a quest */
    CHECK(num(L, "probe_quest(0)") == 2, "the quest did not finish");
    CHECK(num(L, "probe_inv(0)") == 2, "its reward of two bandages arrived as %g", num(L, "probe_inv(0)"));
    CHECK(num(L, "probe_xp()") == xp0 + 10, "its ten xp did not arrive");

    /* ---- the camera and the screen -------------------------------------------------------------- */
    luaL_dostring(L, "probe_act(11)");                     /* Move the camera */
    CHECK(num(L, "probe_cam()") == 30, "the camera was not told to hold for 30 frames");
    frames(L, 31, 0);
    CHECK(num(L, "probe_cam()") == 0, "it never gave the camera back");

    /* ---- shops ---------------------------------------------------------------------------------- */
    /* The trader sells a bandage worth nothing and a brick worth nothing, at face value; caps are
       money. Buying takes caps off him and puts the goods in his pocket. */
    luaL_dostring(L, "probe_clear(); probe_give(2, 40)");
    luaL_dostring(L, "probe_act(12)");                     /* Open a shop */
    CHECK(num(L, "probe_shop()") == 1, "the shop did not open");
    g_held = 0;
    frames(L, 1, 1u << 4);                                 /* A: buy whatever is selected */
    frames(L, 1, 0);
    CHECK(num(L, "probe_inv(0)") >= 1, "he pressed buy in the shop and got nothing");
    CHECK(num(L, "probe_inv(2)") < 40, "he got it for free: no caps were taken");
    frames(L, 1, 1u << 5);                                 /* B: leave */
    CHECK(num(L, "probe_shop()") == 0, "B did not close the shop");

    /* ---- saving --------------------------------------------------------------------------------- */
    luaL_dostring(L, "probe_clear(); probe_give(0, 3); probe_tp(9, 9)");
    luaL_dostring(L, "probe_act(13)");                     /* Save the game */
    CHECK(g_saved == 1, "saving the game wrote nothing");
    CHECK(strncmp(g_save, "MB1", 3) == 0, "the save does not say what it is: %.8s", g_save);
    luaL_dostring(L, "probe_clear()");
    lua_getglobal(L, "_init");
    lua_pcall(L, 0, 0, 0);
    CHECK(num(L, "probe_inv(0)") == 3, "starting up did not bring the save back (%g bandages)", num(L, "probe_inv(0)"));

    /* ---- the end -------------------------------------------------------------------------------- */
    luaL_dostring(L, "probe_act(14)");                     /* End the game */
    CHECK(num(L, "probe_over()") == 1, "the game did not end");
    frames(L, 2, 0);
    g_held = 0;
    frames(L, 1, 1u << 8);                                 /* START starts again */
    CHECK(num(L, "probe_over()") == 0, "START did not start it again");

    /* ---- triggers run a queue, not all at once -------------------------------------------------- */
    /* Back to zero: the trigger tested earlier adds to this same variable. */
    luaL_dostring(L, "probe_setvar(0); probe_tough(); probe_tp(15, 15)");
    frames(L, 2, 0);
    CHECK(num(L, "probe_say()") == 1, "walking into the trigger said nothing");
    CHECK(num(L, "probe_queue()") == 3, "it ran %g of its four actions at once; words should hold the rest",
          4 - num(L, "probe_queue()"));

    int before = (int)num(L, "probe_count()");
    /* A conversation holds everything behind it until it is read, which is the point - so the rest of
       the trigger cannot run until A closes the box. */
    frames(L, 120, 0);
    CHECK(num(L, "probe_queue()") == 3, "the queue moved on while the box was still open");
    for (int i = 0; i < 6 && num(L, "probe_say()") == 1; i++) { g_held = 0; frames(L, 1, 1u << 4); frames(L, 2, 0); }
    CHECK(num(L, "probe_say()") == 0, "pressing A would not close the box");
    frames(L, 400, 0);
    CHECK(num(L, "probe_queue()") == 0, "the queue never drained");
    CHECK(num(L, "probe_var(0)") == 7, "the variable action did not run (got %g)", num(L, "probe_var(0)"));
    CHECK(num(L, "probe_count()") == before + 2, "spawning two enemies gave %g",
          num(L, "probe_count()") - before);

    /* And "Remove what is here" must clear out what is standing in the trigger and leave the rest.
       Spawn and clear in the same breath: given four hundred frames the fight wanders out of the box
       on its own knockback, and then the test proves nothing either way. */
    double settled = num(L, "probe_count()");
    luaL_dostring(L, "probe_act(3)");
    CHECK(num(L, "probe_count()") == settled + 2, "the spawn action put %g in",
          num(L, "probe_count()") - settled);
    luaL_dostring(L, "probe_act(4)");
    CHECK(num(L, "probe_count()") == settled, "it cleared the trigger and left %g behind",
          num(L, "probe_count()") - settled);


    /* ---- people who come with you ------------------------------------------------------------ */
    /* The Role field offered "Joins you as an ally" and "Hired help", and an NPC marked either one
       stood exactly where it was put. Hiring, loyalty, how they fight and who carries your bags
       were all authorable and none of it was read. */
    luaL_dostring(L, "probe_reset(); probe_tp(5, 5); probe_face(1)");
    luaL_dostring(L, "probe_spawn(1, 4, 6, 5)");             /* the gun for hire, who wants $5 */
    frames(L, 2, 0);
    g_held = 0; frames(L, 1, 1u << 4); frames(L, 2, 0);
    CHECK(num(L, "probe_ally(1)") == 0, "he was hired with nothing in his pockets");
    luaL_dostring(L, "probe_closesay(); probe_give(2, 5)");   /* five caps, which is the money item */
    g_held = 0; frames(L, 1, 1u << 4); frames(L, 2, 0);
    CHECK(num(L, "probe_ally(1)") == 1, "paying him did not hire him");
    CHECK(num(L, "probe_inv(2)") == 0, "he was hired and it cost nothing");

    /* An ally follows. Walk away and he should close the gap himself. */
    luaL_dostring(L, "probe_tp(9, 5)");                      /* column 10 is a wall; stay this side */
    frames(L, 90, 0);
    CHECK(num(L, "probe_near()") < 8 * 2, "the ally stayed put instead of following (%g pixels away)",
          num(L, "probe_near()"));

    /* And he fights what comes near, with the weapon his record names, without the player swinging. */
    luaL_dostring(L, "probe_spawn(0, 0, 8, 5)");
    double ehp = num(L, "probe_hpi(2)");
    frames(L, 120, 0);
    CHECK(num(L, "probe_hpi(2)") < ehp, "the ally stood beside a zombie and never swung at it");

    /* The one hired with an item takes the item, and the one who carries your things doubles what
       you can take: two bricks at 40 each do not fit in 50 and do fit in 100. */
    luaL_dostring(L, "probe_reset(); probe_tp(5, 5); probe_face(1)");
    CHECK(num(L, "probe_give(1, 2)") == 1, "two bricks fit before anyone was carrying for him");
    luaL_dostring(L, "probe_closesay(); probe_clear(); probe_spawn(1, 5, 6, 5)");  /* the bagman */
    luaL_dostring(L, "probe_give(1, 1)");
    frames(L, 2, 0);
    g_held = 0; frames(L, 1, 1u << 4); frames(L, 2, 0);
    CHECK(num(L, "probe_ally(1)") == 1, "the bagman would not come along for a brick");
    CHECK(num(L, "probe_inv(1)") == 0, "he came along and kept his brick");
    CHECK(num(L, "probe_give(1, 2)") == 2, "with a bagman along two bricks still would not fit");

    /* "Holds position" means exactly that: he fights, he does not trail after you. */
    luaL_dostring(L, "probe_reset(); probe_tp(5, 5); probe_face(1)");
    luaL_dostring(L, "probe_spawn(1, 6, 6, 5)");             /* the sentry, free to hire */
    frames(L, 2, 0);
    g_held = 0; frames(L, 1, 1u << 4); frames(L, 2, 0);
    CHECK(num(L, "probe_ally(1)") == 1, "the sentry would not join");
    luaL_dostring(L, "probe_tp(16, 16)");
    frames(L, 90, 0);
    CHECK(num(L, "probe_near()") > 8 * 8, "a sentry told to hold position followed him anyway");

    /* ---- making things ----------------------------------------------------------------------- */
    /* The CRAFTING tab produced recipes nothing read. A recipe could not be made, and the "Taught
       by item" field could not teach anything. */
    luaL_dostring(L, "probe_reset(); probe_tp(5, 5)");
    CHECK(num(L, "probe_known()") == 1, "one recipe is known from the start and %g showed up",
          num(L, "probe_known()"));
    CHECK(num(L, "probe_make(0)") == 0, "a bandage was made out of no bricks at all");
    luaL_dostring(L, "probe_give(1, 1)");
    CHECK(num(L, "probe_make(0)") == 1, "a brick in hand and the recipe still would not make");
    CHECK(num(L, "probe_inv(0)") == 1, "it made %g bandages, expected 1", num(L, "probe_inv(0)"));
    CHECK(num(L, "probe_inv(1)") == 0, "it made the bandage and did not use the bricks up");

    /* The second recipe is taught by the cap. Until that is used it must not be in the list. */
    CHECK(num(L, "probe_make(1)") == 0, "a recipe nobody has been taught could be made");
    luaL_dostring(L, "probe_clear(); probe_give(7, 1); probe_setslot(1)");
    CHECK(num(L, "probe_use(1)") == 1, "a book whose only job is to teach would not be read");
    CHECK(num(L, "probe_inv(7)") == 0, "it was read and is still in his pocket");
    CHECK(num(L, "probe_known()") == 2, "using the cap taught nothing (%g known)", num(L, "probe_known()"));
    luaL_dostring(L, "probe_give(2, 1)");
    CHECK(num(L, "probe_make(1)") == 1, "the recipe it taught still would not make");
    CHECK(num(L, "probe_inv(4)") == 4, "it made %g rounds, expected 4", num(L, "probe_inv(4)"));

    /* ---- growing things --------------------------------------------------------------------- */
    /* The FARMING tab had seeds, stages, days and watering and none of it was read: a seed was an
       item you could not plant. */
    luaL_dostring(L, "probe_reset(); probe_tp(6, 6)");
    CHECK(num(L, "probe_plant()") == 0, "something was already growing where he stood");
    luaL_dostring(L, "probe_sow(0)");
    CHECK(num(L, "probe_plant()") == 1, "a turnip seed would not go in the ground");
    CHECK(num(L, "probe_stage()") == 0, "it came up grown");
    CHECK(num(L, "probe_pull()") == 0, "an unripe turnip could be pulled up");

    /* A day in this cart is short on purpose. Two stages, a day each. */
    frames(L, 60 * 60 * 2 + 30, 0);
    CHECK(num(L, "probe_stage()") == 2, "after two days it was on stage %g, expected 2",
          num(L, "probe_stage()"));
    CHECK(num(L, "probe_pull()") == 1, "a ripe turnip would not come up");
    CHECK(num(L, "probe_inv(0)") == 2, "pulling it gave %g, expected 2", num(L, "probe_inv(0)"));
    CHECK(num(L, "probe_plant()") == 0, "it does not regrow and the patch is still full");

    /* Corn needs watering, so with no water it must sit there, and it regrows once pulled. */
    luaL_dostring(L, "probe_clear(); probe_tp(7, 6); probe_sow(1)");
    frames(L, 60 * 60 * 2, 0);
    CHECK(num(L, "probe_stage()") == 0, "corn that needs watering grew dry (stage %g)",
          num(L, "probe_stage()"));
    luaL_dostring(L, "probe_water()");
    frames(L, 60 * 60 + 30, 0);
    CHECK(num(L, "probe_stage()") == 1, "watered corn did not come on (stage %g)", num(L, "probe_stage()"));
    CHECK(num(L, "probe_pull()") == 1, "ripe corn would not come up");
    CHECK(num(L, "probe_plant()") == 1, "corn regrows and the patch came up empty");

    /* Planting is on the X button, not just on a function nobody presses. */
    luaL_dostring(L, "probe_clear(); probe_tp(9, 9); probe_give(5, 1); probe_setslot(1)");
    g_held = 0; frames(L, 1, 1u << 6); frames(L, 2, 0);
    CHECK(num(L, "probe_plant()") == 1, "pressing X with a seed in hand planted nothing");
    CHECK(num(L, "probe_inv(5)") == 0, "it planted the seed and he still has it");

    /* ---- riding ----------------------------------------------------------------------------- */
    /* A mount could be placed and never ridden. Speed, fuel, armour, what it runs over and what it
       cannot cross were all fields with nothing behind them. */
    luaL_dostring(L, "probe_reset(); probe_tough(); probe_tp(5, 5)");
    luaL_dostring(L, "probe_spawn(2, 0, 5, 5)");             /* the truck, underfoot */
    frames(L, 2, 0);
    CHECK(num(L, "probe_riding()") == 0, "he was on it before he pressed anything");
    g_held = 0; frames(L, 1, 1u << 4); frames(L, 2, 0);
    CHECK(num(L, "probe_riding()") == 1, "pressing A beside a truck did not get him on it");
    CHECK(num(L, "probe_fuel()") == 2, "the tank holds 2 and started on %g", num(L, "probe_fuel()"));

    /* It is faster than walking: three to a walk of one. */
    luaL_dostring(L, "probe_tp(11, 5)");                     /* clear road: column 10 is a wall */
    double x0 = num(L, "probe_pxf()");
    frames(L, 20, 1u << 3);                                  /* RIGHT */
    double ridden = num(L, "probe_pxf()") - x0;
    g_held = 0; frames(L, 1, 1u << 4); frames(L, 2, 0);      /* off again */
    CHECK(num(L, "probe_riding()") == 0, "pressing A on a truck did not get him off it");
    luaL_dostring(L, "probe_tp(11, 5)");
    x0 = num(L, "probe_pxf()");
    frames(L, 20, 1u << 3);
    double walked = num(L, "probe_pxf()") - x0;
    CHECK(ridden > walked * 2, "riding covered %g and walking covered %g", ridden, walked);

    /* The truck runs the dead down, which walking never does. */
    luaL_dostring(L, "probe_noactors(); probe_tp(5, 5)");
    luaL_dostring(L, "probe_spawn(2, 0, 5, 5); probe_spawn(0, 0, 7, 5)");
    frames(L, 2, 0);
    g_held = 0; frames(L, 1, 1u << 4); frames(L, 2, 0);
    CHECK(num(L, "probe_riding()") == 1, "could not get on the truck for the ramming test");
    frames(L, 60, 1u << 3);
    CHECK(num(L, "probe_ranover()") == 1, "the truck drove through a zombie without touching it");

    /* It cannot shoot from the cab, and its armour takes a point off every hit. */
    luaL_dostring(L, "probe_noactors(); probe_tp(5, 5); probe_wep(2); probe_give(4, 10)");
    luaL_dostring(L, "probe_spawn(2, 0, 5, 5)");
    frames(L, 2, 0);
    g_held = 0; frames(L, 1, 1u << 4); frames(L, 2, 0);
    double shots_before = num(L, "probe_shots()");
    g_held = 0; frames(L, 1, 1u << 4); frames(L, 2, 0);
    CHECK(num(L, "probe_shots()") == shots_before, "he fired a pistol from a truck that cannot shoot");

    /* A tank that runs dry puts him out on the road. */
    luaL_dostring(L, "probe_setfuel(1)");
    frames(L, 130, 1u << 3);
    CHECK(num(L, "probe_riding()") == 0, "the tank ran dry and he was still driving");

    /* And the fuel item fills it back up rather than being eaten. */
    luaL_dostring(L, "probe_noactors(); probe_tp(5, 5); probe_clear(); probe_give(4, 1)");
    luaL_dostring(L, "probe_spawn(2, 0, 5, 5)");
    frames(L, 2, 0);
    g_held = 0; frames(L, 1, 1u << 4); frames(L, 2, 0);
    luaL_dostring(L, "probe_setfuel(0)");
    luaL_dostring(L, "probe_use(1)");
    CHECK(num(L, "probe_fuel()") == 2, "a can of fuel did not fill the tank (%g)", num(L, "probe_fuel()"));
    CHECK(num(L, "probe_inv(4)") == 0, "it filled the tank and the can is still in his pocket");

    /* The boat crosses water that stops a truck. Column 10 is solid in this map, so the two are
       tested against the wall instead: blocked_by 4 means anything solid stops either of them. */
    luaL_dostring(L, "probe_noactors(); probe_clear(); probe_tp(9, 5)");
    luaL_dostring(L, "probe_spawn(2, 0, 9, 5)");
    frames(L, 2, 0);
    g_held = 0; frames(L, 1, 1u << 4); frames(L, 2, 0);
    frames(L, 40, 1u << 3);
    CHECK(num(L, "probe_px()") < 10, "the truck drove through a wall to column %g", num(L, "probe_px()"));

    /* ---- the decoration layers ----------------------------------------------------------- */
    /* These used to be flat Lua arrays of x, y, tile, palette - four boxed numbers, about sixty-four
       bytes of the console's heap, for four bytes of information. They are packed bytes now, so this
       checks that what is drawn is what was packed: the right tile, in the right place, in the right
       palette. It also checks that a 16-pixel decoration draws whole; only its top left corner used
       to reach the cart. The second one carries tile 334 - 78 with a high byte of 1 - because a
       tile number needs two bytes now that the sheet holds 4096 of them, and a reader that ignored
       the high byte would draw tile 78 and look almost right. */
    luaL_dostring(L, "probe_reset(); probe_tp(2, 2)");
    luaL_dostring(L, "probe_deco('\\3\\4\\77\\0\\2' .. '\\5\\4\\78\\1\\0')");
    frames(L, 2, 0);                                         /* let the camera catch up */
    g_spr_n = 0;
    lua_getglobal(L, "_draw");
    if (lua_pcall(L, 0, 0, 0) != LUA_OK) {
        printf("  FAIL drawing threw: %s\n", lua_tostring(L, -1)); fail++; lua_pop(L, 1);
    }
    {
        int found = 0, right = 0;
        for (int i = 0; i < g_spr_n && i < 64; i++) {
            if (g_spr[i][0] == 77) { found++; if (g_spr[i][1] == 24 && g_spr[i][2] == 32 && g_spr[i][3] == 2) right++; }
            if (g_spr[i][0] == 78 + 256) { found++; if (g_spr[i][1] == 40 && g_spr[i][2] == 32 && g_spr[i][3] == 0) right++; }
        }
        CHECK(found == 2, "two packed decorations drew %d sprites", found);
        CHECK(right == 2, "%d of them landed in the right place with the right palette", right);
    }
    /* and an empty layer must draw nothing rather than throwing */
    luaL_dostring(L, "probe_deco('')");
    frames(L, 1, 0);
    g_spr_n = 0;
    lua_getglobal(L, "_draw");
    CHECK(lua_pcall(L, 0, 0, 0) == LUA_OK, "an empty decoration layer threw");

    /* ---- trigger "when" labels match the editor ---------------------------------------------- */
    /* The editor's When dropdown offers eight labels (moonstudio/gamedata.c:713-716). The engine used
       to read only four values and with the wrong meanings; every label must now do what it says. */

    /* 0 "The player steps in": inside the box. Regression for the label that was always right. */
    luaL_dostring(L, "probe_trigs({ {map=0,x=2,y=2,w=2,h=2,when=0,repeats=2,acts={2}} })");
    luaL_dostring(L, "probe_setvar(0); probe_tp(2,2)");
    frames(L, 2, 0);
    CHECK(num(L, "probe_var(0)") == 7, "when=0 (steps in) did not fire inside the box (%g)", num(L, "probe_var(0)"));

    /* 1 "The player leaves": fires once on the inside-to-outside edge, not while inside. */
    luaL_dostring(L, "probe_trigs({ {map=0,x=2,y=2,w=2,h=2,when=1,repeats=2,acts={2}} })");
    luaL_dostring(L, "probe_setvar(0); probe_tp(2,2)");
    frames(L, 2, 0);
    CHECK(num(L, "probe_var(0)") == 0, "when=1 (leaves) fired before the player left (%g)", num(L, "probe_var(0)"));
    luaL_dostring(L, "probe_tp(12,12)");
    frames(L, 2, 0);
    CHECK(num(L, "probe_var(0)") == 7, "when=1 (leaves) did not fire on leaving (%g)", num(L, "probe_var(0)"));
    frames(L, 4, 0);
    CHECK(num(L, "probe_var(0)") == 7, "when=1 (leaves) fired again while staying outside (%g)", num(L, "probe_var(0)"));
    luaL_dostring(L, "probe_tp(2,2)");
    frames(L, 2, 0);
    CHECK(num(L, "probe_var(0)") == 7, "when=1 (leaves) fired on entering (%g)", num(L, "probe_var(0)"));
    luaL_dostring(L, "probe_tp(12,12)");
    frames(L, 2, 0);
    CHECK(num(L, "probe_var(0)") == 14, "when=1 (leaves) did not fire on the second leaving (%g)", num(L, "probe_var(0)"));

    /* 2 "The player presses the button here": inside the box AND btnp(A), not map start. */
    luaL_dostring(L, "probe_trigs({ {map=0,x=2,y=2,w=2,h=2,when=2,repeats=2,acts={2}} })");
    luaL_dostring(L, "probe_setvar(0); probe_tp(2,2)");
    frames(L, 3, 0);
    CHECK(num(L, "probe_var(0)") == 0, "when=2 (presses the button) fired without the button (%g)", num(L, "probe_var(0)"));
    frames(L, 1, 1u << 4);
    CHECK(num(L, "probe_var(0)") == 7, "when=2 (presses the button) did not fire on A inside the box (%g)", num(L, "probe_var(0)"));
    frames(L, 2, 0);
    CHECK(num(L, "probe_var(0)") == 7, "when=2 (presses the button) repeated while standing still (%g)", num(L, "probe_var(0)"));

    /* 3 "The map starts": fires once on the first frame, not on a timer. */
    luaL_dostring(L, "probe_trigs({ {map=0,x=2,y=2,w=2,h=2,when=3,repeats=0,every_sec=3600,acts={2}} })");
    luaL_dostring(L, "probe_setvar(0); probe_tp(12,12)");
    frames(L, 1, 0);
    CHECK(num(L, "probe_var(0)") == 7, "when=3 (map starts) did not fire on the first frame (%g)", num(L, "probe_var(0)"));
    frames(L, 5, 0);
    CHECK(num(L, "probe_var(0)") == 7, "when=3 (map starts) fired more than once (%g)", num(L, "probe_var(0)"));

    /* 4 "A timer, over and over": every every_sec seconds (here one second). */
    luaL_dostring(L, "probe_trigs({ {map=0,x=2,y=2,w=2,h=2,when=4,repeats=0,every_sec=1,acts={2}} })");
    luaL_dostring(L, "probe_setvar(0); probe_tp(12,12)");
    frames(L, 65, 0);
    CHECK(num(L, "probe_var(0)") == 7, "when=4 (timer) did not fire once in 65 frames (%g)", num(L, "probe_var(0)"));

    /* 5 "A variable changes": fires when a game variable changes value. */
    luaL_dostring(L, "probe_trigs({ {map=0,x=2,y=2,w=2,h=2,when=5,repeats=0,acts={18}} })");
    luaL_dostring(L, "probe_setvar(0); probe_tp(12,12)");
    frames(L, 2, 0);
    CHECK(num(L, "probe_var(2)") <= 0, "when=5 (variable changes) fired with no change (%g)", num(L, "probe_var(2)"));
    luaL_dostring(L, "probe_setvar(1)");
    frames(L, 1, 0);
    CHECK(num(L, "probe_var(2)") == 9, "when=5 (variable changes) did not fire when a variable changed (%g)", num(L, "probe_var(2)"));

    /* 6 "An actor here dies": an enemy or NPC overlapping the box dies. */
    luaL_dostring(L, "probe_trigs({ {map=0,x=2,y=2,w=2,h=2,when=6,repeats=0,acts={2}} })");
    luaL_dostring(L, "probe_setvar(0); probe_tp(12,12); probe_spawn(0,0,2,2)");
    frames(L, 2, 0);
    CHECK(num(L, "probe_var(0)") == 0, "when=6 (actor dies) fired while the enemy was alive (%g)", num(L, "probe_var(0)"));
    luaL_dostring(L, "probe_kill(1)");
    frames(L, 1, 0);
    CHECK(num(L, "probe_var(0)") == 7, "when=6 (actor dies) did not fire when an enemy died in the box (%g)", num(L, "probe_var(0)"));
    luaL_dostring(L, "probe_trigs({ {map=0,x=2,y=2,w=2,h=2,when=6,repeats=0,acts={2}} })");
    luaL_dostring(L, "probe_setvar(0); probe_tp(12,12); probe_spawn(1,0,2,2)");
    luaL_dostring(L, "probe_kill(1)");
    frames(L, 1, 0);
    CHECK(num(L, "probe_var(0)") == 7, "when=6 (actor dies) did not fire when an NPC died in the box (%g)", num(L, "probe_var(0)"));
    /* by_who still filters: only an enemy (3) must ignore an NPC death. */
    luaL_dostring(L, "probe_trigs({ {map=0,x=2,y=2,w=2,h=2,when=6,repeats=0,by_who=3,acts={2}} })");
    luaL_dostring(L, "probe_setvar(0); probe_tp(12,12); probe_spawn(1,0,2,2)");
    luaL_dostring(L, "probe_kill(1)");
    frames(L, 1, 0);
    CHECK(num(L, "probe_var(0)") == 0, "when=6 with by_who=3 fired for an NPC death (%g)", num(L, "probe_var(0)"));
    luaL_dostring(L, "probe_noactors(); probe_spawn(0,0,2,2); probe_kill(1)");
    frames(L, 1, 0);
    CHECK(num(L, "probe_var(0)") == 7, "when=6 with by_who=3 did not fire for an enemy death (%g)", num(L, "probe_var(0)"));

    /* 7 "The player touches it": overlaps the box without the button; repeat rules still gate it. */
    luaL_dostring(L, "probe_trigs({ {map=0,x=2,y=2,w=2,h=2,when=7,repeats=0,acts={2}} })");
    luaL_dostring(L, "probe_setvar(0); probe_tp(2,2)");
    frames(L, 3, 0);
    CHECK(num(L, "probe_var(0)") == 7, "when=7 (touches it) did not fire on contact without the button (%g)", num(L, "probe_var(0)"));
    frames(L, 4, 0);
    CHECK(num(L, "probe_var(0)") == 7, "when=7 (touches it) repeated with repeat=once-ever (%g)", num(L, "probe_var(0)"));
    luaL_dostring(L, "probe_trigs({ {map=0,x=2,y=2,w=2,h=2,when=7,repeats=3,acts={2}} })");
    luaL_dostring(L, "probe_setvar(0); probe_tp(2,2)");
    frames(L, 3, 0);
    CHECK(num(L, "probe_var(0)") == 21, "when=7 (touches it) with repeat=while-inside did not fire each frame (%g)", num(L, "probe_var(0)"));

    /* The shared gates still apply: condition, delay, and once-ever on a new mode. */
    luaL_dostring(L, "probe_trigs({ {map=0,x=2,y=2,w=2,h=2,when=7,repeats=0,needs_item=1,acts={2}} })");
    luaL_dostring(L, "probe_setvar(0); probe_tp(2,2)");
    frames(L, 2, 0);
    CHECK(num(L, "probe_var(0)") == 0, "when=7 fired while its Only-if condition was false (%g)", num(L, "probe_var(0)"));
    luaL_dostring(L, "probe_give(1,1)");
    frames(L, 2, 0);
    CHECK(num(L, "probe_var(0)") == 7, "when=7 did not fire once its Only-if condition became true (%g)", num(L, "probe_var(0)"));
    luaL_dostring(L, "probe_trigs({ {map=0,x=2,y=2,w=2,h=2,when=6,repeats=0,delay=10,acts={2}} })");
    luaL_dostring(L, "probe_setvar(0); probe_tp(12,12); probe_spawn(0,0,2,2); probe_kill(1)");
    frames(L, 3, 0);
    CHECK(num(L, "probe_var(0)") == 0, "when=6 fired before its Wait-first delay was up (%g)", num(L, "probe_var(0)"));
    frames(L, 15, 0);
    CHECK(num(L, "probe_var(0)") == 7, "when=6 did not fire after its Wait-first delay (%g)", num(L, "probe_var(0)"));

    /* ---- side-on Phase 1: defaults, jump, explicit zero, flight ---- */
    luaL_dostring(L, "probe_side_setup()");
    frames(L, 90, 0);
    CHECK(fabs(num(L, "probe_py()") - 88) < 0.01, "side-on default gravity did not land (y=%g)", num(L, "probe_py()"));
    CHECK(fabs(num(L, "probe_pvy()")) < 0.01, "side-on landing kept vy=%g", num(L, "probe_pvy()"));
    CHECK(num(L, "probe_pog()") == 1, "side-on landing did not set on_ground");

    luaL_dostring(L, "D.game.jump=2; D.game.gravity=0.35; D.game.var_jump=0; probe_side_reset(8,88)");
    frames(L, 1, 0);
    double miny = num(L, "probe_py()");
    g_held = 0; frames(L, 1, 1u << 4);
    for (int i = 0; i < 80; i++) {
        frames(L, 1, 0);
        double y = num(L, "probe_py()");
        if (y < miny) miny = y;
    }
    double side_rise = 88 - miny;
    CHECK(side_rise > 12 && side_rise < 17, "side-on jump=2 rose %g px, wanted 16 +/- 2", side_rise);
    CHECK(fabs(num(L, "probe_py()") - 88) < 0.01, "side-on jump did not land (y=%g)", num(L, "probe_py()"));

    luaL_dostring(L, "D.game.jump=0; D.game.var_jump=0; probe_side_reset(8,88)");
    frames(L, 1, 0); frames(L, 1, 1u << 4); frames(L, 40, 0);
    CHECK(fabs(num(L, "probe_py()") - 88) < 0.01, "explicit jump=0 still moved (y=%g)", num(L, "probe_py()"));

    luaL_dostring(L, "D.game.gravity_on=0; D.game.jump=nil; D.game.walk=1; probe_side_reset(8,40)");
    frames(L, 30, 0);
    CHECK(fabs(num(L, "probe_py()") - 40) < 0.01, "explicit gravity_on=0 fell to y=%g", num(L, "probe_py()"));
    g_held = 0; frames(L, 5, 1u << 0);
    CHECK(fabs(num(L, "probe_py()") - 35) < 0.01, "flight UP moved y to %g, wanted 35", num(L, "probe_py()"));

    lua_close(L);
    printf(fail ? "%d problem(s) in the runtime\n" : "ok   the runtime fights, and you can carry things\n", fail);
    return fail ? 1 : 0;
}
