-- MOONBOY HOME: the home screen. Runs as the "system cart": it is an ordinary Lua cart that is also given the
-- `sys` table (cart list, settings, battery, launch). Games never get `sys`.
-- Layout: Director's launcher v1.1 - 320 x 240, black-dominant, grayscale glyphs, three portrait panels
-- showing each cart's optional cover art (center = selected, sides = neighbours), segmented selector meter,
-- light bottom info panel. Cart drawing is in the PLACEHOLDER GRAPHICS section below.
-- Settings keeps the player's system palette (THEME) and system font; the home screen's grayscale uses the
-- live palette because no fixed palette is neutral gray.

local home_pal = sys.get("theme")
local home_font = sys.get("font")
local SHADES = 5
local D, M, L, B = 1, 2, 4, 5
local W, H = SCREEN_W, SCREEN_H

local S_HOME, S_SETTINGS, S_CREDITS = 1, 2, 3

-- The console's own sounds, by name rather than number. sfx 8 is reserved for the error sound.
local SFX_BOOT, SFX_BOOT_SPARKLE = 0, 1
local SFX_MOVE, SFX_FORWARD, SFX_BACK, SFX_LAUNCH, SFX_TICK = 2, 3, 4, 5, 6
local scene = S_HOME
local t = 0
local carts = {}
local sel = 1
local setrow = 1
local ticker_x = 0
local start_guard = false

local function ctext(s, cx, y, c) text(s, cx - textw(s) // 2, y, c) end
local function clamp(v, a, b) return v < a and a or (v > b and b or v) end

local function load_carts()
  carts = {}
  for i = 1, sys.count() do carts[i] = sys.info(i) end
  if sel > #carts then sel = math.max(1, #carts) end
end

function _init()
  setfps(60)
  load_carts()
  -- The first tick after entering home sees a still-held START as a fresh press; suppress that one tick.
  start_guard = true
  sfx(0); sfx(1)
end

-- ================================================================================================
-- PLACEHOLDER GRAPHICS - Director's launcher v1
-- Every coordinate, glyph and panel drawing call for the home screen lives in this section.
-- Replace these helpers with the Director's sprite art later without touching layout/navigation logic.
-- ================================================================================================
local LIVE = LIVE_PALETTE
local G_BLACK, G_DARK, G_MID, G_LIGHT, G_WHITE = 1, 2, 3, 4, 5

local BAR_H = 20
local PANEL_Y, PANEL_W, PANEL_H, PANEL_GAP = 30, 72, 104, 8
local PANEL_X0 = (W - (3 * PANEL_W + 2 * PANEL_GAP)) // 2     -- 44
local FRAME_T = 4
local METER_Y, METER_H = 143, 12
local SEG_W, SEG_GAP, SEG_H, SEG_MAX = 7, 3, 7, 9
local INFO_Y = 160

local function ph_apply_grayscale()
  sys.tint(G_BLACK, 0, 0, 0)
  sys.tint(G_DARK, 26, 26, 26)
  sys.tint(G_MID, 90, 90, 90)
  sys.tint(G_LIGHT, 190, 190, 190)
  sys.tint(G_WHITE, 245, 245, 245)
end

local function ph_frame(x0, y0, x1, y1, t, shade)
  rectfill(x0, y0, x1, y0 + t - 1, shade)
  rectfill(x0, y1 - t + 1, x1, y1, shade)
  rectfill(x0, y0, x0 + t - 1, y1, shade)
  rectfill(x1 - t + 1, y0, x1, y1, shade)
end

local function ph_dashed(x0, y0, x1, y1, shade)
  for x = x0, x1, 8 do
    local xe = math.min(x + 3, x1)
    rectfill(x, y0, xe, y0, shade)
    rectfill(x, y1, xe, y1, shade)
  end
  for y = y0, y1, 8 do
    local ye = math.min(y + 3, y1)
    rectfill(x0, y, x0, ye, shade)
    rectfill(x1, y, x1, ye, shade)
  end
end

local function ph_top_bar()
  rectfill(0, 0, W - 1, BAR_H - 1, G_DARK)
  rectfill(0, BAR_H, W - 1, BAR_H, G_MID)
  -- left: menu/window glyph
  rect(8, 5, 19, 13, G_LIGHT)
  rectfill(8, 8, 19, 8, G_LIGHT)
  -- left: sound indicator glyph (three bars)
  rectfill(28, 10, 30, 13, G_LIGHT)
  rectfill(33, 7, 35, 13, G_LIGHT)
  rectfill(38, 4, 40, 13, G_LIGHT)
  -- right: speaker glyph
  local sx, sy = W - 58, 4
  rectfill(sx, sy + 3, sx + 3, sy + 6, G_LIGHT)
  rectfill(sx + 4, sy + 1, sx + 5, sy + 8, G_LIGHT)
  rectfill(sx + 6, sy, sx + 7, sy + 9, G_LIGHT)
  -- right: battery glyph (decorative only: no cart API exposes battery state today)
  rect(W - 38, 5, W - 24, 14, G_LIGHT)
  rectfill(W - 23, 8, W - 22, 11, G_LIGHT)
  rectfill(W - 36, 7, W - 28, 12, G_MID)
  -- right: settings gear glyph
  rectfill(W - 18, 7, W - 11, 12, G_LIGHT)
  rectfill(W - 16, 5, W - 13, 14, G_LIGHT)
  rectfill(W - 15, 8, W - 14, 11, G_DARK)
end

local function ph_panel(x0, y0, x1, y1, has_cart, has_cover, idx)
  palette(LIVE)
  if has_cart and has_cover then
    -- the cart's cover fills the frame interior; transparent pixels show black
    rectfill(x0, y0, x1, y1, G_BLACK)
    sys.cover(idx, x0 + FRAME_T, y0 + FRAME_T)
    palette(LIVE)
  elseif has_cart then
    -- no cover: a clean dark placeholder with a dashed inner border
    rectfill(x0, y0, x1, y1, G_DARK)
  else
    rectfill(x0, y0, x1, y1, G_BLACK)
  end
  ph_frame(x0, y0, x1, y1, FRAME_T, G_LIGHT)
  if has_cart and not has_cover then
    ph_dashed(x0 + FRAME_T + 2, y0 + FRAME_T + 2, x1 - FRAME_T - 2, y1 - FRAME_T - 2, G_MID)
  end
end

local function ph_meter(count, selected)
  local nseg = math.min(count, SEG_MAX)
  local mw = nseg * SEG_W + (nseg - 1) * SEG_GAP
  local mx0 = W // 2 - mw // 2
  rectfill(mx0 - 4, METER_Y, mx0 + mw + 3, METER_Y + METER_H - 1, G_BLACK)
  rect(mx0 - 4, METER_Y, mx0 + mw + 3, METER_Y + METER_H - 1, G_MID)
  local active
  if count <= SEG_MAX then
    active = selected
  else
    active = 1 + math.floor((selected - 1) * (SEG_MAX - 1) / (count - 1) + 0.5)
  end
  for k = 1, nseg do
    local x = mx0 + (k - 1) * (SEG_W + SEG_GAP)
    rectfill(x, METER_Y + 2, x + SEG_W - 1, METER_Y + 2 + SEG_H - 1, k == active and G_WHITE or G_MID)
  end
  text("<", mx0 - 14, METER_Y + 1, selected > 1 and G_WHITE or G_MID)
  text(">", mx0 + mw + 8, METER_Y + 1, selected < count and G_WHITE or G_MID)
end

local function ph_info_panel(info)
  palette(LIVE)
  rectfill(0, INFO_Y, W - 1, H - 1, G_LIGHT)
  if info then
    local title = info.title ~= "" and info.title or "UNTITLED"
    ctext(title, W // 2, INFO_Y + 18, G_BLACK)
    if info.author ~= "" then ctext(info.author, W // 2, INFO_Y + 40, G_MID) end
  else
    ctext("NO GAMES FOUND", W // 2, INFO_Y + 18, G_BLACK)
    ctext("PUT .MBC FILES IN /CARTS ON THE SD CARD", W // 2, INFO_Y + 40, G_MID)
  end
end

local function ph_draw_home()
  ph_apply_grayscale()
  palette(LIVE)
  cls(G_BLACK)
  ph_top_bar()
  for k = 1, 3 do
    local i = sel + k - 2
    local x0 = PANEL_X0 + (k - 1) * (PANEL_W + PANEL_GAP)
    local x1 = x0 + PANEL_W - 1
    local has_cart = i >= 1 and i <= #carts
    ph_panel(x0, PANEL_Y, x1, PANEL_Y + PANEL_H - 1, has_cart,
             has_cart and carts[i].has_cover, i)
  end
  if #carts > 0 then ph_meter(#carts, sel) end
  ph_info_panel(carts[sel])
end

-- Returns "settings", 1/2/3 (gallery slot), or "left"/"right" (selector meter) for touch taps.
local function ph_hit(px, py)
  if py < BAR_H and px > W - 26 then return "settings" end
  if py >= METER_Y - 4 and py <= METER_Y + METER_H + 4 then
    if px < W // 2 then return "left" else return "right" end
  end
  if py >= PANEL_Y and py < PANEL_Y + PANEL_H then
    for k = 1, 3 do
      local x0 = PANEL_X0 + (k - 1) * (PANEL_W + PANEL_GAP)
      if px >= x0 and px < x0 + PANEL_W then return k end
    end
  end
  return nil
end
-- ================================================================================================
-- END PLACEHOLDER GRAPHICS
-- ================================================================================================

-- ---------------------------------------------------------------------------------------------- settings helpers
local function marquee(s, y)
  local w = textw(s)
  if w <= W - 12 then ctext(s, W // 2, y, L); return end
  clip(6, 0, W - 12, H)
  local x = 6 - math.floor(math.max(0, ticker_x / 2 - 45) % (w + 24))
  text(s, x, y, L); text(s, x + w + 24, y, L)
  clip()
end

local function top_bar(title)
  local bh = (H * 10) // 120
  rectfill(0, 0, W - 1, bh, M); line(0, bh + 1, W - 1, bh + 1, D)
  text(title or "MOONBOY", 5, (bh - 6) // 2, B)
end

local settings_rows = { "VOLUME", "BRIGHTNESS", "LEDS", "THEME", "FONT", "CREDITS", "ABOUT" }
local ROW_VOLUME, ROW_BRIGHT, ROW_LEDS, ROW_THEME, ROW_FONT, ROW_CREDITS, ROW_ABOUT = 1, 2, 3, 4, 5, 6, 7
local ROW_Y0, ROW_STEP = (H * 15) // 120, (H * 11) // 120
local SL_X0, SL_X1 = (W * 74) // 160, (W * 130) // 160

local function slider(y, v, on)
  local x0, x1 = SL_X0, SL_X1
  y = y + 1
  rectfill(x0, y + 1, x1, y + 4, D)
  rectfill(x0 + 1, y + 2, x1 - 1, y + 3, M)
  local f = x0 + 1 + (x1 - x0 - 2) * v // 100
  rectfill(x0 + 1, y + 2, f, y + 3, on and B or L)
  rectfill(f - 1, y, f + 1, y + 5, D); rectfill(f, y + 1, f, y + 4, B)
  text(v .. "", x1 + 5, y - 1, L)
end

local function draw_settings()
  cls(D)
  top_bar("SETTINGS")
  text("<", W - 9, ((H * 10) // 120 - 6) // 2, B)
  for i, name in ipairs(settings_rows) do
    local y = ROW_Y0 + (i - 1) * ROW_STEP
    local on = (i == setrow)
    local extra = (i == ROW_ABOUT) and (ROW_STEP - 3) or 0
    if on then
      rectfill(3, y - 3, W - 4, y + ROW_STEP - 3 + extra, M); rect(3, y - 3, W - 4, y + ROW_STEP - 3 + extra, L)
    end
    text(name, 9, i == ROW_ABOUT and y - 1 or y, on and B or L)
    if i == ROW_VOLUME then slider(y, sys.get("volume"), on)
    elseif i == ROW_BRIGHT then slider(y, sys.get("brightness"), on)
    elseif i == ROW_LEDS then
      local v = sys.get("leds") == 1
      text(v and "ON" or "OFF", SL_X0, y, v and B or (on and L or M))
    elseif i == ROW_THEME then
      local sw = (W * 8) // 160
      for k = 1, SHADES do rectfill(SL_X0 + (k - 1) * sw, y, SL_X0 + k * sw - 1, y + 6, k) end
      rect(SL_X0 - 1, y - 1, SL_X0 + SHADES * sw, y + 7, B)
      text((home_pal + 1) .. "/" .. PALETTES, SL_X0 + SHADES * sw + 5, y, L)
    elseif i == ROW_FONT then
      text(font_name(home_font), SL_X0, y, L)
    elseif i == ROW_CREDITS then
      text("OPEN >", SL_X0, y, L)
    else
      local ax = (W * 48) // 160
      text("MOONBOY SDK " .. sys.version(), ax, y - 1, L)
      text(sys.get("sd") == 1 and "SD CARD IN" or "NO SD CARD", ax, y + ROW_STEP - 2, L)
    end
  end
  if setrow == ROW_THEME then
    local name = sys.palette_name(home_pal)
    marquee(name, H - 10)
  elseif setrow == ROW_FONT then
    marquee((home_font + 1) .. "/" .. FONTS .. "  " .. font_name(home_font), H - 10)
  else
    marquee("UP/DOWN  LEFT/RIGHT  B BACK", H - 10)
  end
end

-- ---------------------------------------------------------------------------------------------- credits (its own little app)
local credits_data = include("credits")
local CR_HOLD, CR_MOVE = 110, 45
local CR_LEN = CR_HOLD + 2 * CR_MOVE
local cr_entries = {}
local cr_i, cr_t = 1, 0
local cr_stars = {}

local function build_credits()
  cr_entries = {}
  for p = 0, PALETTES - 1 do
    local pname, author = sys.palette_name(p)
    cr_entries[#cr_entries + 1] = { pal = p, name = author, sub = pname, label = "SYSTEM PALETTE BY" }
  end
  for _, sec in ipairs(credits_data) do
    for _, it in ipairs(sec.items) do cr_entries[#cr_entries + 1] = { name = it[1], sub = it[2], label = sec.title } end
  end
  cr_i, cr_t = 1, 0
  cr_stars = {}
  srand(11)
  for i = 1, 44 do cr_stars[i] = { x = irnd(W), y = irnd(H), z = 1 + irnd(3) } end
end

local function credits_step(d)
  cr_i = (cr_i - 1 + d) % #cr_entries + 1; cr_t = 0; sfx(2)
end

local function colour_name(s, cx, y, seed)
  local x = cx - textw(s) // 2
  for k = 1, #s do
    local ch = s:sub(k, k)
    local c = SHADES - 2 + (k * 7 + seed * 5 + (k * k) // 3) % 3
    local bob = math.floor(math.sin(t * 0.05 + k * 0.7) * 1.4 + 0.5)
    x = text(ch, x, y + bob, c)
  end
end

local function draw_credits()
  local e = cr_entries[cr_i]
  local own = e.pal ~= nil
  palette(own and e.pal or home_pal)
  cls(1)
  for _, st in ipairs(cr_stars) do
    local x = (st.x - t * st.z * 0.25) % W
    pset(x, st.y, SHADES - 3 + st.z)
    if st.z == 3 and (t // 20 + st.y) % 6 == 0 then pset(x + 1, st.y, 3); pset(x - 1, st.y, 3) end
  end
  local ox = 0
  if cr_t < CR_MOVE then local f = 1 - cr_t / CR_MOVE; ox = math.floor(f * f * (W + 40) + 0.5)
  elseif cr_t > CR_MOVE + CR_HOLD then local f = (cr_t - CR_MOVE - CR_HOLD) / CR_MOVE; ox = -math.floor(f * f * (W + 40) + 0.5) end
  ctext(e.label, W // 2 + ox, 30, 4)
  colour_name(e.name, W // 2 + ox, 50, e.pal or 0)
  ctext(e.sub, W // 2 + ox, 68, 4)
  if own then
    local x0 = W // 2 - (SHADES * 9) // 2 + ox
    for k = 1, SHADES do rectfill(x0 + (k - 1) * 9, 82, x0 + k * 9 - 2, 88, k) end
    rect(x0 - 1, 81, x0 + SHADES * 9 - 1, 89, 4)
  end
  text("<", W - 9, 2, 5)
  if cr_i and #cr_entries > 1 then
    local w = (W - 20) * (cr_i - 1) // (#cr_entries - 1)
    rectfill(10, H - 6, W - 11, H - 5, 2); rectfill(10, H - 6, 10 + w, H - 5, 4)
  end
  ctext("B BACK", W // 2, H - 15, 2)
end

-- ---------------------------------------------------------------------------------------------- input
local function set_sel(i)
  i = clamp(i, 1, math.max(1, #carts))
  if i ~= sel then sel = i; sfx(2); ticker_x = 0 end
end

local function launch()
  if #carts == 0 then return end
  sfx(5)
  sys.launch(sel)
end

local function open_settings() scene = S_SETTINGS; setrow = 1; sfx(3) end
local function close_settings() scene = S_HOME; sfx(4) end
local function open_credits() scene = S_CREDITS; build_credits(); sfx(3) end
local function close_credits() scene = S_SETTINGS; sfx(4) end

local function adjust(key, d)
  local v = sys.get(key) + d
  sys.set(key, v)
  sfx(6)
end

local function update_home()
  local first_tick = start_guard
  start_guard = false
  if #carts > 0 then
    if btnp(LEFT) then set_sel(sel - 1) end
    if btnp(RIGHT) then set_sel(sel + 1) end
    if btnp(A) or (btnp(START) and not first_tick) then launch() end
    if btnp(Y) then open_settings(); return end
  elseif btnp(Y) then
    open_settings(); return
  end
  local px, py = touchp()
  if px then
    local hit = ph_hit(px, py)
    if hit == "settings" then open_settings(); return
    elseif hit == 1 then set_sel(sel - 1)
    elseif hit == 2 then launch()
    elseif hit == 3 then set_sel(sel + 1)
    elseif hit == "left" then set_sel(sel - 1)
    elseif hit == "right" then set_sel(sel + 1) end
  end
  ticker_x = ticker_x + 1
end

local function slider_touch(row, tx)
  local v = clamp((tx - (SL_X0 + 1)) * 100 // (SL_X1 - SL_X0 - 2), 0, 100)
  local key = row == ROW_VOLUME and "volume" or "brightness"
  if v ~= sys.get(key) then sys.set(key, v); if t % 6 == 0 then sfx(6) end end
end

local switch_keys = { [ROW_LEDS] = "leds" }

local function change_theme(d)
  sys.set("theme", (sys.get("theme") + d) % PALETTES); ticker_x = 0; sfx(6)
end

local function change_font(d)
  sys.set("font", (sys.get("font") + d) % FONTS); ticker_x = 0; sfx(6)
end

local function update_settings()
  ticker_x = ticker_x + 1
  if btnp(UP) then setrow = (setrow - 2) % #settings_rows + 1; sfx(2) end
  if btnp(DOWN) then setrow = setrow % #settings_rows + 1; sfx(2) end
  local sw = switch_keys[setrow]
  if btnp(LEFT) then
    if setrow <= ROW_BRIGHT then adjust(setrow == ROW_VOLUME and "volume" or "brightness", -10)
    elseif setrow == ROW_THEME then change_theme(-1)
    elseif setrow == ROW_FONT then change_font(-1)
    elseif sw then sys.set(sw, 0); sfx(6) end
  end
  if btnp(RIGHT) then
    if setrow <= ROW_BRIGHT then adjust(setrow == ROW_VOLUME and "volume" or "brightness", 10)
    elseif setrow == ROW_THEME then change_theme(1)
    elseif setrow == ROW_FONT then change_font(1)
    elseif sw then sys.set(sw, 1); sfx(6) end
  end
  if btnp(A) then
    if sw then sys.set(sw, 1 - sys.get(sw)); sfx(3)
    elseif setrow == ROW_THEME then change_theme(1)
    elseif setrow == ROW_FONT then change_font(1)
    elseif setrow == ROW_CREDITS then open_credits(); return end
  end
  if btnp(B) or btnp(START) then close_settings(); return end
  local px, py = touchp()
  if px and py < 12 and px > W - 22 then close_settings(); return end
  local tx, ty = touch()
  if tx then
    local row = (ty - (ROW_Y0 - 3)) // ROW_STEP + 1
    if px and row >= 1 and row <= #settings_rows then
      setrow = row
      local rsw = switch_keys[row]
      if rsw then sys.set(rsw, 1 - sys.get(rsw)); sfx(3)
      elseif row == ROW_THEME then change_theme(1)
      elseif row == ROW_FONT then change_font(1)
      elseif row == ROW_CREDITS then open_credits(); return end
    end
    if (setrow == ROW_VOLUME or setrow == ROW_BRIGHT) and tx >= SL_X0 - 4 and ty >= ROW_Y0 - 3 then
      local r = (ty - (ROW_Y0 - 3)) // ROW_STEP + 1
      if r == setrow then slider_touch(setrow, tx) end
    end
  end
end

local function update_credits()
  if btnp(B) or btnp(START) then close_credits(); return end
  local px, py = touchp()
  if px then
    if py < 12 and px > W - 22 then close_credits(); return end
    credits_step(px > W // 2 and 1 or -1)
    return
  end
  if btnp(RIGHT) or btnp(A) then credits_step(1); return end
  if btnp(LEFT) then credits_step(-1); return end
  cr_t = cr_t + 1
  if cr_t >= CR_LEN then cr_i = cr_i % #cr_entries + 1; cr_t = 0 end
end

function _update()
  home_pal = sys.get("theme")
  home_font = sys.get("font")
  t = t + 1
  if scene == S_HOME then update_home()
  elseif scene == S_SETTINGS then update_settings()
  else update_credits() end
  local b = 18 + (math.sin(t * 0.035) + 1) * 14
  if sys.get("leds") == 1 then led(0, 0, math.floor(b), math.floor(b * 0.6)); led(1, 0, 0, 0); led(2, 0, 0, 0); led(3, 0, 0, 0) else ledall(0, 0, 0) end
end

function _draw()
  font(home_font)
  if scene == S_HOME then
    ph_draw_home()
  elseif scene == S_SETTINGS then
    palette(home_pal)
    draw_settings()
  else
    draw_credits()
  end
end
