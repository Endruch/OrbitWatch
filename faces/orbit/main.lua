local OFFC, OK = 0x3A3C42, 0x34C759
local TIME, DATE, BLUE, BAT = color("time", 0xF1F4EF), color("date", 0xA0AABA), color("bluetooth", 0x4C8DFF), color("battery", 0xA0AABA)
local HOUR, MIN, SEC = color("hours", 0xFF9F43), color("minutes", 0x4C8DFF), color("seconds", 0xF1F4EF)
local DIM, TRACK = color("marks", 0x8A8F98), color("marks.small", 0x565A63)
local WDAY = {"sun", "mon", "tue", "wed", "thu", "fri", "sat"}
local BT = {connected = BLUE, on = 0x8A8F98, off = OFFC}

local function clock(w)
  if w.h24 then return string.format("%02d:%02d", w.hour, w.min) end
  return string.format("%d:%02d", (w.hour + 11) % 12 + 1, w.min)
end

local function at(cx, cy, r, turn)
  local a = turn * 2 * math.pi
  return cx + math.sin(a) * r, cy - math.cos(a) * r
end

local function trail(cx, cy, r, turn, size, c)
  local step = (4 + size * 0.2) / (2 * math.pi * r)
  for i = 5, 1, -1 do
    local x, y = at(cx, cy, r, turn - i * step)
    local k = 6 - i
    local red, green, blue = c >> 16, c >> 8 & 255, c & 255
    line(x, y, x, y, size * (0.35 + 0.12 * k), (red * k // 8) << 16 | (green * k // 8) << 8 | blue * k // 8)
  end
end

local function planet(cx, cy, r, turn, size, c)
  trail(cx, cy, r, turn, size, c)
  local x, y = at(cx, cy, r, turn)
  line(x, y, x, y, size, c)
  return x, y
end

local DOTS = {}
for i = 0, 59 do
  local x, y = at(205, 251, 188, i / 60)
  DOTS[#DOTS + 1] = {x, y, i % 5 == 0 and 2.2 or 1.6, i % 5 == 0 and DIM or TRACK}
end
for i = 0, 59 do
  local x, y = at(205, 251, 150, i / 60)
  DOTS[#DOTS + 1] = {x, y, i % 5 == 0 and 2.2 or 1.6, i % 5 == 0 and DIM or TRACK}
end
for i = 0, 47 do
  local x, y = at(205, 251, 112, i / 48)
  DOTS[#DOTS + 1] = {x, y, i % 4 == 0 and 2.2 or 1.6, i % 4 == 0 and DIM or TRACK}
end

function draw(w)
  local cx, cy = 205, 251
  part("marks", cx, cy)
  for _, d in ipairs(DOTS) do line(d[1], d[2], d[1], d[2], d[3], d[4]) end
  local m = w.min / 60
  part("hours", cx, cy)
  planet(cx, cy, 112, (w.hour % 12 + m) / 12, 12.5, HOUR)
  part("minutes", cx, cy)
  planet(cx, cy, 150, m, 12.5, MIN)
  part("seconds", cx, cy)
  if w.secs then
    planet(cx, cy, 188, w.sec / 60, 7, SEC)
  end
  part("time", cx, cy - 8)
  text("dial", clock(w), cx, cy - 8, TIME)
  local half = w.h24 and "" or w.hour < 12 and " AM" or " PM"
  part("date", cx, cy + 46)
  text("small", word(WDAY[w.wday]) .. " " .. w.day .. half, cx, cy + 46, DATE)
  local c = w.charging and OK or BAT
  part("bluetooth", cx, cy - 66)
  local b, x, y = BT[w.bluetooth], cx, cy - 72
  line(x, y - 14, x, y + 14, 1.3, b)
  line(x, y - 14, x + 8, y - 7, 1.3, b)
  line(x + 8, y - 7, x - 8, y + 7, 1.3, b)
  line(x, y + 14, x + 8, y + 7, 1.3, b)
  line(x + 8, y + 7, x - 8, y - 7, 1.3, b)
  part("battery", 205, 466)
  text("small", w.battery < 0 and "--" or w.battery .. "%", 205, 466, c)
end

function preview(w)
  for i = 0, 35 do
    local x, y = at(0, 0, 72, i / 36)
    circle(x, y, 1.5, DIM)
  end
  for i = 0, 23 do
    local x, y = at(0, 0, 44, i / 24)
    circle(x, y, 1.5, DIM)
  end
  local m = w.min / 60
  local x, y = at(0, 0, 44, (w.hour % 12 + m) / 12)
  circle(x, y, 12, HOUR)
  x, y = at(0, 0, 72, m)
  circle(x, y, 9, MIN)
  circle(0, 0, 6, TIME)
end
