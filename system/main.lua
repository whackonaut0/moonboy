-- MOONBOY HOME: the home screen. Runs as the "system cart": it is an ordinary Lua cart that is also given the
-- `sys` table (cart list, settings, battery, launch). Games never get `sys`.
-- Colour: the home screen draws with ONE console palette, the player's system palette (Settings > THEME, default 0), and its five shades:
-- 1 = darkest (background), 2 = panels and dim details, 4 = secondary text and accents, 5 = lightest (main text, highlights).
-- Shade 3 is left free for the artwork (the old four-tone art is stored as shades 1, 2, 4, 5); see D, M, L, B below.
-- Cart icons are drawn by sys.icon() in the palette each cart names in its meta.txt.
-- 3D: when the player switches 3D on, depth() puts the stars far behind the screen, the selected card in front of it, and so on.
-- With 3D off, depth() changes nothing.

-- Text: Moonboy Round (capitals 7 pixels tall, line height 10, letters 1 to 5 pixels wide). Always measure with textw().
-- Speed: the home screen runs at 60 frames per second. Counters such as t, scene_t, launching and ticker_x count 60ths of a second.
-- The credits are NOT shown on the palette (THEME) row; they live in their own little app, Settings > CREDITS (a starfield with the names).

local home_pal = sys.get("theme")    -- the system palette; read from the setting every frame
local home_font = sys.get("font")    -- the system font; read from the setting every frame
local SHADES = 5                  -- colours per palette (the three lightest are SHADES-2 .. SHADES)
local D, M, L, B = 1, 2, 4, 5          -- shades: dark, mid, light, brightest (shade 3 is kept free for the artwork)
local W, H = SCREEN_W, SCREEN_H
-- The home screen's proportions, worked out from the screen rather than typed in.
--
-- Every number here used to be a pixel count for a 160 x 120 screen - card centres 52 apart, the
-- carousel at y 44, the title at 79. The console draws 320 x 240 now, and those numbers left the
-- whole composition huddled in the top third with half the screen empty beneath it.
--
-- Each is written as the fraction of the old screen it was, so 160 x 120 comes out at exactly the
-- numbers that were there before and 320 x 240 is the same picture at twice the size.
local CARD_STEP = (W * 52) // 160    -- distance between card centres
local CARD_BIG  = (W * 60) // 160    -- the selected card
local CARD_SM   = (W * 36) // 160    -- its neighbours
local CARD_Y    = (H * 44) // 120    -- where the carousel sits
local TITLE_Y   = (H * 79) // 120
local BY_Y      = (H * 89) // 120
local DESC_Y    = (H * 99) // 120
local DOTS_Y    = (H * 111) // 120
local DOT_STEP  = math.max(5, (W * 5) // 160)
local PX        = math.max(1, W // 160)   -- one "design pixel" of the original 160-wide layout

local S_SPLASH, S_HOME, S_SETTINGS, S_CREDITS = 1, 2, 3, 4

-- The console's own sounds, by name rather than by number, so that the error sound has somewhere to
-- be referred to from before it exists. SFX_ERROR is reserved and unwritten: see system/sfx.txt.
local SFX_BOOT, SFX_BOOT_SPARKLE = 0, 1
local SFX_MOVE, SFX_FORWARD, SFX_BACK, SFX_LAUNCH, SFX_TICK, SFX_LAND = 2, 3, 4, 5, 6, 7
local SFX_ERROR = 8
local scene = S_SPLASH
local t = 0                   -- frames (60 per second) since power on
local scene_t = 0

local carts = {}              -- info tables from sys.info
local sel = 1
local scroll = 1.0            -- animated selection position (1-based)
local launching = 0           -- frames since a launch was started (0 = not launching)
local launch_index = 0
local drag = nil              -- touch drag state on the carousel
local hold_dir, hold_t = 0, 0
local stars = {}
local setrow = 1
local ticker_x = 0

local function ctext(s, cx, y, c) text(s, cx - textw(s) // 2, y, c) end
local function clamp(v, a, b) return v < a and a or (v > b and b or v) end

local function load_carts()
  carts = {}
  for i = 1, sys.count() do carts[i] = sys.info(i) end
  if sel > #carts then sel = math.max(1, #carts) end
end

function _init()
  setfps(60)
  srand(7)
  for i = 1, 26 do stars[i] = { x = irnd(W), y = irnd(H), ph = irnd(60), big = irnd(5) == 0 } end
  load_carts()
  sfx(0); sfx(1)
end

-- ---------------------------------------------------------------------------------------------- drawing helpers
local function sky(parallax)
  cls(D)
  for _, s in ipairs(stars) do
    local x = (s.x - (parallax or 0) * (s.big and 0.6 or 0.3)) % W
    local tw = (t // 8 + s.ph) % 16
    depth(s.big and -2 or -3)                              -- the stars sit behind the screen
    if s.big then
      if tw < 12 then pset(x, s.y, B); pset(x - 1, s.y, M); pset(x + 1, s.y, M); pset(x, s.y - 1, M); pset(x, s.y + 1, M) end
    else
      pset(x, s.y, tw < 8 and L or M)
    end
  end
  depth(0)
end

-- a rounded "sticker" frame like the logo: black outline, white border, filled inside
local function sticker(cx, cy, size, fill, rim)
  local h = size // 2
  local x0, y0, x1, y1 = cx - h, cy - h, cx + h - 1, cy + h - 1
  rectfill(x0 + 1, y0, x1 - 1, y1, D); rectfill(x0, y0 + 1, x1, y1 - 1, D)
  rectfill(x0 + 2, y0 + 1, x1 - 2, y1 - 1, rim); rectfill(x0 + 1, y0 + 2, x1 - 1, y1 - 2, rim)
  rectfill(x0 + 3, y0 + 2, x1 - 3, y1 - 2, D); rectfill(x0 + 2, y0 + 3, x1 - 2, y1 - 3, D)
  rectfill(x0 + 4, y0 + 3, x1 - 4, y1 - 3, fill); rectfill(x0 + 3, y0 + 4, x1 - 3, y1 - 4, fill)
end

local function battery_icon(x, y)
  local mv, pct = sys.battery()
  if not pct then return end
  rectfill(x, y + 1, x + 11, y + 6, D)
  rectfill(x + 1, y + 2, x + 10, y + 5, M)
  rectfill(x + 12, y + 3, x + 13, y + 4, D)
  local n = (pct * 9 + 50) // 100
  local c = L
  if pct <= 20 then c = (t // 16) % 2 == 0 and B or L end     -- low battery blinks
  if n > 0 then rectfill(x + 1, y + 2, x + n, y + 5, c) end
end

local COG = {
  "...###...", ".#.###.#.", ".#######.", "###...###", "###...###",
  "###...###", ".#######.", ".#.###.#.", "...###...",
}
local function cog(cx, cy, c)          -- 9x9 gear centred on cx, cy
  for r = 1, 9 do
    local row = COG[r]
    for q = 1, 9 do
      if row:sub(q, q) == "#" then pset(cx - 5 + q, cy - 5 + r, c) end
    end
  end
end

local function top_bar(title)
  local bh = (H * 10) // 120                                  -- the bar grows with the screen
  rectfill(0, 0, W - 1, bh, M); line(0, bh + 1, W - 1, bh + 1, D)
  depth(1)
  text(title or "MOONBOY", 5, (bh - 6) // 2, B)
  depth(0)
end

local function cart_face(i, cx, cy, big)
  local info = carts[i]
  -- The icon is 24 x 24 and was drawn at 2x on the selected card and 1x on its neighbours. Those
  -- were pixels of a 160-wide screen: on a 320-wide one the card doubled and the art did not, so a
  -- small picture sat in the middle of a large empty card.
  local sc = (big and 2 or 1) * PX
  if info and info.has_icon then
    sys.icon(i, cx - 12 * sc, cy - 12 * sc, sc)
  else                                   -- no icon: a plain cartridge with the first letter
    local s = 24 * sc
    rectfill(cx - s // 2 + 2 * sc, cy - s // 2 + sc, cx + s // 2 - 2 * sc, cy + s // 2 - sc, M)
    rectfill(cx - s // 2 + 4 * sc, cy - s // 2 + 3 * sc, cx + s // 2 - 4 * sc, cy, L)
    local ch = ((info and info.title or "?") .. "?"):sub(1, 1)
    text(ch, cx - textw(ch) // 2, cy + (big and 8 or 3), D)
  end
end

-- A line that holds still if it fits and scrolls sideways if it does not, looping with a gap.
local function marquee(s, y)
  local w = textw(s)
  if w <= W - 12 then ctext(s, W // 2, y, L); return end
  clip(6, 0, W - 12, H)
  local x = 6 - math.floor(math.max(0, ticker_x / 2 - 45) % (w + 24))     -- holds still for 0.75 s, then scrolls and loops
  text(s, x, y, L); text(s, x + w + 24, y, L)
  clip()
end

-- One line of hint text at the bottom. It scrolls if it is too long, so no font can overflow it.
local function draw_hint(s) marquee(s, H - 10) end

-- ---------------------------------------------------------------------------------------------- scenes
-- SPLASH. The logo pans down from above the screen to the middle, the way the Game Boy's does, then hangs
-- there waving like a flag while the stars keep streaming past behind it. It never moves on by itself:
-- the player presses a button. Every star picks one of the console's palettes for itself before it sets off.
local SP_LAND   = 150            -- frames the logo takes to come down (2.5 s at 60 fps)
local SP_PROMPT = SP_LAND + 70   -- when "PRESS A TO BEGIN" appears
local SP_X, SP_Y = 16, 30        -- where the logo comes to rest (the sprite is 128 x 56)
local SP_H = 56
local sp_stars, sp_big, sp_led = {}, {}, { 0, 0, 0, 0 }
-- LEFT and RIGHT drive the starfield on the splash. They are the two buttons that do not move the screen on
-- (that is A, B, X, Y, START or a tap), so they are free for this. The throttle runs from a slow drift the
-- other way, through a dead stop, up to four times normal; it is only ever a toy, and it resets at every boot.
local sp_rate = 1.0
local SP_RATE_MIN, SP_RATE_MAX, SP_RATE_STEP = -1.5, 4.0, 0.045
-- The logo's colour. Every other thing on the console draws from the 45 fixed palettes; the logo alone is
-- allowed its own, and it is the only exception on the device. It uses the live palette, whose five shades
-- the system cart re-tints every frame, so the whole wordmark fades evenly through the spectrum the way an
-- LED does -- the picture is never redrawn, only the colours it points at, which is how real hardware of
-- this kind cycles colour. Banding the palettes across the rows came first and was unreadable.
local SP_HUE = 1 / 460       -- turns per frame: a full circuit of the spectrum in about eight seconds
-- The ramp the five shades sit on: value and saturation from darkest to the highlight. Keeping the shape
-- fixed and moving only the hue is what makes the logo read as one object rather than five stripes.
local SP_RAMP = { {0.70, 0.16}, {0.92, 0.42}, {0.95, 0.68}, {0.80, 0.92}, {0.30, 1.00} }   -- {saturation, value}

-- hue in turns (0..1), saturation and value in 0..1, out to 0..255
local function hsv(h, sat, val)
  h = (h % 1) * 6
  local i, f = h // 1, h % 1
  local v = val * 255
  local p, q, w = v * (1 - sat), v * (1 - sat * f), v * (1 - sat * (1 - f))
  if i == 0 then return v, w, p elseif i == 1 then return q, v, p
  elseif i == 2 then return p, v, w elseif i == 3 then return p, q, v
  elseif i == 4 then return w, p, v else return v, p, q end
end

-- The director drew the big stars: four frames of a five-pointed star, 16 x 16, one step of a spin each.
-- They sit on tile rows 14-15 of the sheet, so the frames are 2 x 2 sprites starting at 224, 226, 228, 230.
local SP_STAR = 14 * SHEET_COLS   -- the star sprites sit at y = 112 in the sheet, which is tile row 14
local SP_BIG = 9                         -- big stars on screen at once; the rest of the field is dust

local function sp_place(s, fresh, back)
  s.x = fresh and (back and (-2 - irnd(40)) or (W + 2 + irnd(40))) or irnd(W)
  s.y = irnd(H)
  s.z = 1 + irnd(3)                      -- 1 far and slow .. 3 near and fast
  s.pal = irnd(PALETTES)                 -- its own colour, taken from any of the console's palettes
  s.sh = SHADES - 2 + irnd(3)            -- one of the three lightest shades of that palette
end

local function sp_place_big(s, fresh, back)
  s.x = fresh and (back and (-20 - irnd(70)) or (W + 4 + irnd(70))) or irnd(W + 16) - 16
  s.y = irnd(H + 16) - 8
  s.z = 1 + irnd(3)
  s.pal = irnd(PALETTES)
  s.f = irnd(4)                          -- which frame of the spin it starts on
  -- How fast it tumbles, and which way. In frames of the spin per screen frame: the sheet's four frames
  -- cover a fifth of a turn, because a five-pointed star repeats every 72 degrees, so a whole revolution is
  -- twenty of them. This range turns a star right round in about one to three seconds.
  s.sp = (irnd(2) == 0 and 1 or -1) * (0.12 + irnd(6) * 0.035)
end

-- Send a star back round when it leaves. It may only wrap off the edge it is travelling towards: a star just
-- placed beyond the right edge is, by definition, off the right edge, so an unconditional test teleported it
-- straight back to the left and the field emptied. The last clause is the catch for a star that was placed
-- off one side and then had the throttle reversed under it, leaving it drifting away for ever.
local function sp_wrap(s, place, margin)
  if sp_rate > 0 then
    if s.x < -margin then place(s, true, false) end
  elseif sp_rate < 0 then
    if s.x > W + 1 then place(s, true, true) end
  end
  if s.x < -margin - 90 then place(s, true, sp_rate < 0)
  elseif s.x > W + 91 then place(s, true, sp_rate < 0) end
end

local function sp_init()
  sp_stars, sp_big = {}, {}
  srand(3)
  for i = 1, 40 do sp_stars[i] = {}; sp_place(sp_stars[i], false) end
  for i = 1, SP_BIG do sp_big[i] = {}; sp_place_big(sp_big[i], false) end
end

-- One big star, tumbling as it goes. Drawn twice over the splash: the far ones before the logo and the near
-- ones after it, so the field has the logo inside it rather than pasted on top.
local function sp_draw_big(s, near)
  if (s.z == 3) ~= near then return end
  spr(SP_STAR + 2 * (s.f // 1 % 4), s.x // 1, s.y // 1, 2, 2, false, false, s.pal)
end

local function draw_splash()
  if #sp_stars == 0 then sp_init() end
  cls(1)
  -- the dust: single pixels, right to left, each in its own palette, the near ones faster and brighter
  depth(-3)
  for _, s in ipairs(sp_stars) do
    s.x = s.x - s.z * 0.22 * sp_rate
    sp_wrap(s, sp_place, 1)
    palette(s.pal)
    pset(s.x // 1, s.y, s.sh)
    if s.z == 3 and (t // 16 + s.y) % 7 == 0 then     -- the nearest ones twinkle
      palette(s.pal); pset(s.x // 1 + 1, s.y, s.sh - 2); pset(s.x // 1 - 1, s.y, s.sh - 2)
    end
  end
  palette(home_pal)

  -- the big stars, tumbling as they cross. They move every frame here; the drawing is split either side of
  -- the logo so the near ones pass in front of it and the far ones behind.
  for _, s in ipairs(sp_big) do
    s.x = s.x - (0.28 + s.z * 0.34) * sp_rate
    s.f = s.f + s.sp                                  -- the tumble is its own; the throttle does not touch it
    sp_wrap(s, sp_place_big, 17)
  end
  depth(-2)
  for _, s in ipairs(sp_big) do sp_draw_big(s, false) end

  -- the logo: down from above the screen, easing into place, then a slow flag wave
  local ly, amp
  if scene_t < SP_LAND then
    local f = scene_t / SP_LAND
    f = 1 - (1 - f) * (1 - f)                         -- nearly steady, like the Game Boy's, easing only at the end
    ly = math.floor(-SP_H + (SP_Y + SP_H) * f + 0.5)
    amp = 0
  else
    ly = SP_Y
    local into = scene_t - SP_LAND
    amp = math.min(2.2, into / 45)                    -- the wave comes up gently once it lands
  end
  depth(3)                                            -- the logo floats in front of the screen
  local hue = t * SP_HUE                              -- where the whole logo sits in the spectrum this frame
  for i = 1, SHADES do
    local sat, val = SP_RAMP[i][1], SP_RAMP[i][2]
    sys.tint(i, hsv(hue, sat, val))                   -- re-tint the live palette: no pixel is touched
  end
  for r = 0, SP_H - 1 do                              -- one pixel row at a time, for the flag wave only
    local dx = amp > 0 and math.floor(math.sin(t * 0.055 + r * 0.19) * amp + 0.5) or 0
    sprrow(0, SP_X + dx, ly + r, 16, 7, r, false, false, LIVE_PALETTE)
  end

  depth(5)                                            -- the nearest stars cross in front of the logo
  for _, s in ipairs(sp_big) do sp_draw_big(s, true) end

  depth(1)
  if scene_t > SP_PROMPT then
    local c = ((scene_t - SP_PROMPT) // 24) % 2 == 0 and L or M
    ctext("PRESS A TO BEGIN", W // 2, 96, c)
  end
  depth(0)

  -- the LED strip twinkles like the starfield: one dim flash at a time, never a sweep
  if t % 9 == 0 then sp_led[1 + irnd(4)] = 9 end
  for i = 1, 4 do
    if sp_led[i] > 0 then sp_led[i] = sp_led[i] - 1 end
    local b = sp_led[i] * 6
    led(i - 1, b // 2, b // 2, b)
  end
end

local function draw_home()
  sky(scroll * 40)
  top_bar("MOONBOY")
  local bh = (H * 10) // 120
  battery_icon(W - 38, (bh - 6) // 2)
  local mv, pct = sys.battery()
  depth(1)
  if pct then text(pct .. "", W - 22, (bh - 6) // 2, L) end
  cog(W - 9, bh // 2, B)
  depth(0)
  if #carts == 0 then
    ctext("NO GAMES FOUND", W // 2, (H * 44) // 120, B)
    ctext("PUT .MBC FILES IN", W // 2, (H * 58) // 120, L)
    ctext("/CARTS ON THE SD CARD", W // 2, (H * 68) // 120, L)
    return
  end
  -- carousel
  local lo, hi = math.max(1, math.floor(scroll) - 2), math.min(#carts, math.ceil(scroll) + 2)
  for pass = 1, 2 do
    for i = lo, hi do
      local off = i - scroll
      local big = math.abs(off) < 0.5
      if (pass == 1) ~= big then
        local cx = W // 2 + off * CARD_STEP
        local cy = CARD_Y
        if big then cy = cy + math.floor(math.sin(t * 0.09) * 1.5 + 0.5) end
        local size = big and CARD_BIG or CARD_SM
        if launching > 0 and i == launch_index then size = size + math.min(8, launching // 2) end
        depth(big and 3 or 0)                             -- the selected card comes forward
        sticker(cx, cy, size, big and M or D, big and (launching > 0 and (launching // 4) % 2 == 0 and B or L) or M)
        depth(big and 4 or 0)
        cart_face(i, cx, cy, big)
        depth(0)
      end
    end
  end
  local info = carts[sel]
  depth(1)
  if info then
    ctext(info.title ~= "" and info.title or "UNTITLED", W // 2, TITLE_Y, B)
    local by = info.author ~= "" and info.author or ""
    if info.version ~= "" then by = by .. (by ~= "" and "  V" or "V") .. info.version end
    ctext(by, W // 2, BY_Y, L)
    if info.description ~= "" then marquee(info.description, DESC_Y) end
  end
  -- page dots
  if #carts > 1 and #carts <= 12 then
    local x0 = W // 2 - (#carts * DOT_STEP) // 2
    for i = 1, #carts do
      rectfill(x0 + (i - 1) * DOT_STEP, DOTS_Y,
               x0 + (i - 1) * DOT_STEP + 2 * PX, DOTS_Y + 2 * PX - 1, i == sel and L or M)
    end
  end
  depth(0)
  if launching > 0 then
    local w = math.min(W // 2 + 4, launching * 5)
    rectfill(0, 0, w, H - 1, D); rectfill(W - 1 - w, 0, W - 1, H - 1, D)
  end
end

local settings_rows = { "VOLUME", "BRIGHTNESS", "LEDS", "3D", "THEME", "FONT", "CREDITS", "ABOUT" }
local ROW_VOLUME, ROW_BRIGHT, ROW_LEDS, ROW_3D, ROW_THEME, ROW_FONT, ROW_CREDITS, ROW_ABOUT = 1, 2, 3, 4, 5, 6, 7, 8
-- Worked out from the screen, like the home screen's, and for the same reason: typed in for a
-- 160 x 120 panel, these put eight rows and a two-line About in the top third of a 320 x 240 one
-- while the title collided with the bar above it.
local ROW_Y0, ROW_STEP = (H * 15) // 120, (H * 11) // 120
local SL_X0, SL_X1 = (W * 74) // 160, (W * 130) // 160   -- slider track; ON/OFF values start at the same x

local function slider(y, v, on)
  local x0, x1 = SL_X0, SL_X1
  y = y + 1                                              -- centre the track on the 7-pixel-tall text
  rectfill(x0, y + 1, x1, y + 4, D)
  rectfill(x0 + 1, y + 2, x1 - 1, y + 3, M)
  local f = x0 + 1 + (x1 - x0 - 2) * v // 100
  rectfill(x0 + 1, y + 2, f, y + 3, on and B or L)
  rectfill(f - 1, y, f + 1, y + 5, D); rectfill(f, y + 1, f, y + 4, B)
  text(v .. "", x1 + 5, y - 1, L)
end

local function draw_settings()
  sky(0)
  top_bar("SETTINGS")
  depth(1)
  text("<", W - 9, ((H * 10) // 120 - 6) // 2, B)
  depth(0)
  for i, name in ipairs(settings_rows) do
    local y = ROW_Y0 + (i - 1) * ROW_STEP
    local on = (i == setrow)
    local extra = (i == ROW_ABOUT) and (ROW_STEP - 3) or 0   -- the About row has two lines of text
    if on then
      depth(2)                                          -- the highlighted row comes forward
      rectfill(3, y - 3, W - 4, y + ROW_STEP - 3 + extra, M); rect(3, y - 3, W - 4, y + ROW_STEP - 3 + extra, L)
      depth(3)
    else depth(0) end
    text(name, 9, i == ROW_ABOUT and y - 1 or y, on and B or L)
    if i == ROW_VOLUME then slider(y, sys.get("volume"), on)
    elseif i == ROW_BRIGHT then slider(y, sys.get("brightness"), on)
    elseif i == ROW_LEDS then
      local v = sys.get("leds") == 1
      text(v and "ON" or "OFF", SL_X0, y, v and B or (on and L or M))
    elseif i == ROW_3D then
      local v = sys.get("3d") == 1
      text(v and "ON" or "OFF", SL_X0, y, v and B or (on and L or M))
      text("RED-CYAN", SL_X0 + (W * 28) // 160, y, L)
    elseif i == ROW_THEME then
      local sw = (W * 8) // 160                                                -- one swatch wide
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
    depth(0)
  end
  if setrow == ROW_THEME then
    local name = sys.palette_name(home_pal)                -- the name only; the authors are listed under CREDITS
    marquee(name, H - 10)
  elseif setrow == ROW_FONT then
    marquee((home_font + 1) .. "/" .. FONTS .. "  " .. font_name(home_font), H - 10)
  else draw_hint("UP/DOWN  LEFT/RIGHT  B BACK") end
end

-- ---------------------------------------------------------------------------------------------- credits (its own little app)
-- A starfield drifts past while the names of the people we owe things to glide through it, one at a time.
-- Every palette author is shown in THEIR OWN palette: the whole screen uses that palette, and each letter of the name is one of
-- the three lightest colours of it. After the palettes come the entries of credits.lua, drawn in the system palette.
local credits_data = include("credits")
local CR_HOLD, CR_MOVE = 110, 45   -- frames: an entry holds still for CR_HOLD and glides in or out for CR_MOVE
local CR_LEN = CR_HOLD + 2 * CR_MOVE
local cr_entries = {}             -- { pal = palette number or nil, name, sub }
local cr_i, cr_t = 1, 0           -- entry number and frames since it appeared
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

-- draws a name with every letter in one of the three lightest shades (fixed per letter, so it never flickers)
local function colour_name(s, cx, y, seed)
  local x = cx - textw(s) // 2
  for k = 1, #s do
    local ch = s:sub(k, k)
    local c = SHADES - 2 + (k * 7 + seed * 5 + (k * k) // 3) % 3
    local bob = math.floor(math.sin(t * 0.05 + k * 0.7) * 1.4 + 0.5)       -- a slow ripple along the name
    x = text(ch, x, y + bob, c)
  end
end

local function draw_credits()
  local e = cr_entries[cr_i]
  local own = e.pal ~= nil
  palette(own and e.pal or home_pal)
  cls(1)
  for _, st in ipairs(cr_stars) do                              -- three layers of stars flying past, slow far away, fast near
    depth(-1 - st.z)
    local x = (st.x - t * st.z * 0.25) % W
    pset(x, st.y, SHADES - 3 + st.z)
    if st.z == 3 and (t // 20 + st.y) % 6 == 0 then pset(x + 1, st.y, 3); pset(x - 1, st.y, 3) end
  end
  depth(0)
  -- the glide: in from the right, hold, out to the left
  local ox = 0
  if cr_t < CR_MOVE then local f = 1 - cr_t / CR_MOVE; ox = math.floor(f * f * (W + 40) + 0.5)
  elseif cr_t > CR_MOVE + CR_HOLD then local f = (cr_t - CR_MOVE - CR_HOLD) / CR_MOVE; ox = -math.floor(f * f * (W + 40) + 0.5) end
  depth(2)
  ctext(e.label, W // 2 + ox, 30, 4)
  colour_name(e.name, W // 2 + ox, 50, e.pal or 0)
  ctext(e.sub, W // 2 + ox, 68, 4)
  if own then                                                  -- the palette itself, as a row of swatches
    local x0 = W // 2 - (SHADES * 9) // 2 + ox
    for k = 1, SHADES do rectfill(x0 + (k - 1) * 9, 82, x0 + k * 9 - 2, 88, k) end
    rect(x0 - 1, 81, x0 + SHADES * 9 - 1, 89, 4)                -- a frame, so the darkest colour is visible too
  end
  depth(0)
  text("<", W - 9, 2, 5)
  if cr_i and #cr_entries > 1 then                               -- progress along the bottom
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
  if #carts == 0 or launching > 0 then return end
  launching = 1; launch_index = sel; sfx(5)
end

local function open_settings() scene = S_SETTINGS; scene_t = 0; setrow = 1; sfx(3) end
local function close_settings() scene = S_HOME; scene_t = 0; sfx(4) end
local function open_credits() scene = S_CREDITS; scene_t = 0; build_credits(); sfx(3) end
local function close_credits() scene = S_SETTINGS; scene_t = 0; sfx(4) end

local function adjust(key, d)
  local v = sys.get(key) + d
  sys.set(key, v)
  sfx(6)
end

local function update_home()
  if launching > 0 then
    launching = launching + 1
    if launching > 28 then sys.launch(launch_index); launching = 0 end
    return
  end
  -- buttons, with key repeat
  local dir = (btn(RIGHT) and 1 or 0) - (btn(LEFT) and 1 or 0)
  if dir ~= 0 then
    if dir ~= hold_dir then hold_dir = dir; hold_t = 0; set_sel(sel + dir)
    else hold_t = hold_t + 1; if hold_t > 24 and hold_t % 8 == 0 then set_sel(sel + dir) end end
  else hold_dir = 0 end
  if btnp(A) then launch() end
  if btnp(START) or btnp(Y) then open_settings() end
  -- touch: swipe to scroll, tap a card, tap the cog
  local px, py = touchp()
  if px then
    if py < 12 and px > W - 22 then open_settings(); return end
    drag = { x0 = px, last = px, moved = false, vel = 0, start_scroll = scroll }
  end
  local tx, ty = touch()
  if tx and drag then
    if math.abs(tx - drag.x0) > 4 then drag.moved = true end
    if drag.moved then
      drag.vel = tx - drag.last
      scroll = clamp(drag.start_scroll - (tx - drag.x0) / CARD_STEP, 1, math.max(1, #carts))
    end
    drag.last = tx
  end
  local rx, ry = touchr()
  if rx and drag then
    if drag.moved then
      local target = clamp(math.floor(scroll - drag.vel / 4 + 0.5), 1, math.max(1, #carts))
      if target ~= sel then sfx(2) end
      sel = target; ticker_x = 0
    elseif ry > 18 and ry < 74 then
      local i = math.floor(scroll + (rx - W // 2) / CARD_STEP + 0.5)
      if i >= 1 and i <= #carts then
        if i == sel then launch() else set_sel(i) end
      end
    end
    drag = nil
  end
  if not drag then scroll = scroll + (sel - scroll) * 0.194; if math.abs(sel - scroll) < 0.01 then scroll = sel end end
  ticker_x = ticker_x + 1
end

local function slider_touch(row, tx)
  local v = clamp((tx - (SL_X0 + 1)) * 100 // (SL_X1 - SL_X0 - 2), 0, 100)
  local key = row == ROW_VOLUME and "volume" or "brightness"
  if v ~= sys.get(key) then sys.set(key, v); if t % 6 == 0 then sfx(6) end end
end

local switch_keys = { [ROW_LEDS] = "leds", [ROW_3D] = "3d" }       -- the rows that are on/off switches

local function change_theme(d)                                        -- d = +1 or -1; wraps around the palettes
  sys.set("theme", (sys.get("theme") + d) % PALETTES); ticker_x = 0; sfx(6)
end

local function change_font(d)                                         -- d = +1 or -1; wraps around the console fonts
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
      elseif row == ROW_THEME then change_theme(1)                    -- a tap on the row picks the next palette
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
    credits_step(px > W // 2 and 1 or -1)                       -- tap the right half: next; left half: previous
    return
  end
  if btnp(RIGHT) or btnp(A) then credits_step(1); return end
  if btnp(LEFT) then credits_step(-1); return end
  cr_t = cr_t + 1
  if cr_t >= CR_LEN then cr_i = cr_i % #cr_entries + 1; cr_t = 0 end    -- on to the next name by itself, and round again
end

function _update()
  home_pal = sys.get("theme")
  home_font = sys.get("font")
  t = t + 1; scene_t = scene_t + 1
  if scene == S_SPLASH then
    if scene_t == SP_LAND then sfx(7) end                       -- a sparkle as the logo settles
    if btn(RIGHT) then sp_rate = math.min(SP_RATE_MAX, sp_rate + SP_RATE_STEP)
    elseif btn(LEFT) then sp_rate = math.max(SP_RATE_MIN, sp_rate - SP_RATE_STEP) end
    -- the splash never moves on by itself: the player presses a button (ruled 2026-11-30)
    if scene_t > 10 and (btnp(A) or btnp(START) or btnp(B) or btnp(X) or btnp(Y) or touchp()) then
      scene = S_HOME; scene_t = 0; ledall(0, 0, 0); sfx(3)
    end
  elseif scene == S_HOME then update_home()
  elseif scene == S_SETTINGS then update_settings()
  else update_credits() end
  if scene ~= S_SPLASH then
    -- the LEDs breathe softly on the home screen
    local b = 18 + (math.sin(t * 0.035) + 1) * 14
    if sys.get("leds") == 1 then led(0, 0, math.floor(b), math.floor(b * 0.6)); led(1, 0, 0, 0); led(2, 0, 0, 0); led(3, 0, 0, 0) else ledall(0, 0, 0) end
  end
end

function _draw()
  palette(home_pal)
  font(home_font)
  if scene == S_SPLASH then draw_splash()
  elseif scene == S_HOME then draw_home()
  elseif scene == S_SETTINGS then draw_settings()
  else draw_credits() end
end
