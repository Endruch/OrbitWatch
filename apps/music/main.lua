local INK, DIM, BLUE, ACTION, ORANGE = 0xF1F4EF, 0xA0AABA, 0x4C8DFF, 0x73AAFF, 0xFF9F43
local OFF, TRACK = 0x3A3C42, 0x2A3240
local X0, X1, BAR_Y, KEYS_Y = 62, 348, 337, 258

bare = true

local guess

local function fit(font, s, room)
  if width(font, s) <= room then return s, 1 end
  if width(font, s) * 0.75 <= room then return s, room / width(font, s) end
  local n = #s
  repeat
    n = n - 1
    while n > 0 and s:byte(n + 1) >= 128 and s:byte(n + 1) < 192 do n = n - 1 end
  until n <= 0 or width(font, s:sub(1, n) .. "…") * 0.75 <= room
  return s:sub(1, n) .. "…", 0.75
end

local function put(font, s, x, y, c, room, k, align)
  local cut, less = fit(font, s, room / k)
  text(font, cut, x, y, c, align or "center", k * less)
end

local function clock(ms)
  local s = ms // 1000
  if s < 3600 then return string.format("%d:%02d", s // 60, s % 60) end
  return string.format("%d:%02d:%02d", s // 3600, s // 60 % 60, s % 60)
end

local function skip(x, d, c)
  poly(c, {x + 12 * d, KEYS_Y, x - 11 * d, KEYS_Y - 14, x - 11 * d, KEYS_Y + 14})
  path(1.5, c, {x + 12 * d, KEYS_Y, x - 11 * d, KEYS_Y - 14, x - 11 * d, KEYS_Y + 14}, true)
  line(x + 16 * d, KEYS_Y - 14, x + 16 * d, KEYS_Y + 14, 2, c)
end

local function now(w)
  local p = player()
  if not p then
    guess = nil
    return
  end
  if guess and (guess.rev ~= p.rev or w.up > guess.last) then guess = nil end
  if guess then
    p.playing, p.at = guess.playing, guess.at
    if p.playing then p.at = p.at + w.up - guess.since end
    if p.length > 0 and p.at > p.length then p.at = p.length end
  end
  return p
end

function draw(w)
  line(60, 44, 49, 55, 2.4, BLUE)
  line(49, 55, 60, 66, 2.4, BLUE)
  put("title", word("music"), 205, 57, INK, 160, 1)
  local hour = w.h24 and string.format("%02d", w.hour) or tostring((w.hour + 11) % 12 + 1)
  put("body", string.format("%s:%02d", hour, w.min), 350, 57, DIM, 60, 0.8, "right")

  local p = now(w)
  if not p then return put("body", word("no_phone"), 205, 258, DIM, 340, 1) end

  if p.on then
    put("body", p.title, 205, 137, INK, 340, 1.25)
    if p.artist ~= "" then put("body", p.artist, 205, 172, DIM, 340, 0.86) end
    skip(97, -1, p.prev and INK or OFF)
    skip(313, 1, p.next and INK or OFF)
  end

  circle(205, KEYS_Y, 40, BLUE)
  if p.playing then
    line(196, KEYS_Y - 17, 196, KEYS_Y + 17, 4, INK)
    line(214, KEYS_Y - 17, 214, KEYS_Y + 17, 4, INK)
  else
    poly(INK, {195, KEYS_Y - 17, 195, KEYS_Y + 17, 223, KEYS_Y})
    path(2, INK, {195, KEYS_Y - 17, 195, KEYS_Y + 17, 223, KEYS_Y}, true)
  end
  if not p.on then return end

  if p.length > 0 then
    local x = X0 + (X1 - X0) * p.at / p.length
    line(X0, BAR_Y, X1, BAR_Y, 2.5, TRACK)
    line(X0, BAR_Y, x, BAR_Y, 2.5, BLUE)
    if p.seek then line(x, BAR_Y, x, BAR_Y, 6.5, ORANGE) end
    put("body", clock(p.at) .. " / " .. clock(p.length), 205, 371, DIM, 300, 0.8)
  elseif p.at > 0 then
    put("body", clock(p.at), 205, 371, DIM, 300, 0.8)
  end
  if p.coming ~= "" then put("body", word("up_next") .. " · " .. p.coming, 205, 435, ACTION, 300, 0.86) end
end

local function within(x, y, cx, cy, rx, ry) return math.abs(x - cx) <= rx and math.abs(y - cy) <= ry end

function tap(x, y, w)
  local p = now(w)
  if not p then return false end
  local function expect(playing, at) guess = {rev = p.rev, last = w.up + 2500, since = w.up, playing = playing, at = at} end
  if within(x, y, 205, KEYS_Y, 52, 52) then
    if not player(p.playing and "pause" or "play") then return false end
    if p.on then expect(not p.playing, p.at) end
    return true
  end
  if not p.on then return false end
  if p.prev and within(x, y, 97, KEYS_Y, 54, 50) then return player("prev") end
  if p.next and (within(x, y, 313, KEYS_Y, 54, 50) or (p.coming ~= "" and within(x, y, 205, 435, 150, 30))) then return player("next") end
  if p.seek and p.length > 0 and within(x, y, 205, BAR_Y, 163, 26) then
    local at = math.floor(p.length * math.min(1, math.max(0, (x - X0) / (X1 - X0))))
    if not player("seek", at) then return false end
    expect(p.playing, at)
    return true
  end
  return false
end

function preview()
  local bars = {{-17, 1, 6, INK}, {-11, 9, 11, BLUE}, {-5, 17, 5, INK}, {1, 7, 16, INK}, {7, 12, 7, BLUE}, {13, 4, 3, INK}, {18, 1, 4, INK}}
  for _, b in ipairs(bars) do line(b[1], -b[2], b[1], b[3], 1.5, b[4]) end
  line(-5, 13, -5, 13, 3.2, ORANGE)
end
