local INK, DIM, TRACK, OFFC, OK = 0xFFFFFF, 0x8A8F98, 0x4A4D55, 0x3A3C42, 0x34C759
local HOUR, MIN, SEC = 0xFF9F43, 0x4C8DFF, 0xE8ECF4
local WDAY = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"}
local MONTH = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"}
local BT = {connected = MIN, on = DIM, off = OFFC}

local function clock(w)
  if w.h24 then return string.format("%02d:%02d", w.hour, w.min) end
  return string.format("%d:%02d", (w.hour + 11) % 12 + 1, w.min)
end

local function at(cx, cy, r, turn)
  local a = turn * 2 * math.pi
  return cx + math.sin(a) * r, cy - math.cos(a) * r
end

local function trail(cx, cy, r, turn, size, c)
  for i = 5, 1, -1 do
    local x, y = at(cx, cy, r, turn - i * 0.022)
    local k = 6 - i
    local red, green, blue = c >> 16, c >> 8 & 255, c & 255
    circle(x, y, size * (0.25 + 0.1 * k), (red * k // 9) << 16 | (green * k // 9) << 8 | blue * k // 9)
  end
end

local function planet(cx, cy, r, turn, size, c)
  trail(cx, cy, r, turn, size, c)
  local x, y = at(cx, cy, r, turn)
  circle(x, y, size + 4, 0x000000)
  circle(x, y, size, c)
  return x, y
end

local DOTS = {}
for i = 0, 59 do
  local x, y = at(205, 251, 188, i / 60)
  DOTS[#DOTS + 1] = {x, y, i % 5 == 0 and 2.5 or 1.5, i % 5 == 0 and DIM or TRACK}
end
for i = 0, 59 do
  local x, y = at(205, 251, 150, i / 60)
  DOTS[#DOTS + 1] = {x, y, i % 5 == 0 and 2.5 or 1.5, i % 5 == 0 and DIM or TRACK}
end
for i = 0, 47 do
  local x, y = at(205, 251, 112, i / 48)
  DOTS[#DOTS + 1] = {x, y, i % 4 == 0 and 2.5 or 1.5, i % 4 == 0 and DIM or TRACK}
end

function draw(w)
  local cx, cy = 205, 251
  for _, d in ipairs(DOTS) do circle(d[1], d[2], d[3], d[4]) end
  local m = w.min / 60
  planet(cx, cy, 112, (w.hour % 12 + m) / 12, 17, HOUR)
  planet(cx, cy, 150, m, 13, MIN)
  if w.secs then
    local x, y = at(cx, cy, 188, w.sec / 60)
    circle(x, y, 11, 0x000000)
    circle(x, y, 7, SEC)
  end
  text("dial", clock(w), cx, cy - 8, INK)
  local half = w.h24 and "" or w.hour < 12 and " AM" or " PM"
  text("small", WDAY[w.wday] .. " " .. w.day .. half, cx, cy + 46, DIM)
  local c = w.charging and OK or DIM
  icon("bluetooth", cx, cy - 66, BT[w.bluetooth])
  icon("battery", 176, 478, c, 0x000000, w.battery)
  text("small", w.battery < 0 and "--" or w.battery .. "%", 198, 478, c, "left")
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
  circle(0, 0, 6, INK)
end
