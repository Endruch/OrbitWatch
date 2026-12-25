local OFFC, OK = 0x3A3C42, 0x34C759
local MARKS, SMALL, HANDS, SECS = color("marks", 0xFFFFFF), color("marks.small", 0x8A8F98), color("hands", 0xFFFFFF), color("seconds", 0x4C8DFF)
local BLUE, BAT, DATE = color("bluetooth", 0x4C8DFF), color("battery", 0x8A8F98), color("date", 0x8A8F98)
local WDAY = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"}
local BT = {connected = BLUE, on = 0x8A8F98, off = OFFC}

local function dial(w, cx, cy, r, secs)
  local function hand(turn, from, to, half, c)
    local a = turn * 2 * math.pi
    local s, k = math.sin(a) * r, -math.cos(a) * r
    line(cx + s * from, cy + k * from, cx + s * to, cy + k * to, half * r / 186, c)
  end
  part("marks", cx, cy)
  for i = 0, 11 do
    if i % 3 == 0 then hand(i / 12, 0.85, 0.98, 5, MARKS) else hand(i / 12, 0.93, 0.98, 3, SMALL) end
  end
  local m = w.min / 60
  part("hands", cx, cy)
  hand((w.hour % 12 + m) / 12, 0, 0.5, 8, HANDS)
  hand(m, 0, 0.78, 6, HANDS)
  part("seconds", cx, cy)
  if secs then hand(w.sec / 60, -0.15, 0.85, 2.5, SECS) end
  part("hands", cx, cy)
  circle(cx, cy, math.max(3, 11 * r // 186), SECS)
  part()
end

function draw(w)
  local c = w.charging and OK or BAT
  part("bluetooth", 158, 160)
  icon("bluetooth", 158, 160, BT[w.bluetooth])
  part("battery", 220, 160)
  icon("battery", 202, 160, c, 0x000000, w.battery)
  text("small", w.battery < 0 and "--" or w.battery .. "%", 224, 160, c, "left")
  part("date", 205, 340)
  text("tile", WDAY[w.wday] .. " " .. w.day, 205, 340, DATE)
  part()
  dial(w, 205, 251, 186, w.secs)
end

function preview(w)
  dial(w, 0, 0, 72, false)
end
