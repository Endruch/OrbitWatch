-- Dial: hands on a round face
local INK, DIM, ACC, OFFC, OK = 0xFFFFFF, 0x8A8F98, 0x4C8DFF, 0x3A3C42, 0x34C759
local WDAY = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"}
local BT = {connected = ACC, on = DIM, off = OFFC}

-- Of any size: its centre, its radius (the face: 186; its preview: 72)
local function dial(w, cx, cy, r, secs)
  local function hand(turn, from, to, half, c)  -- turn: 0..1 from the top; from, to: parts of r
    local a = turn * 2 * math.pi
    local s, k = math.sin(a) * r, -math.cos(a) * r
    line(cx + s * from, cy + k * from, cx + s * to, cy + k * to, half * r / 186, c)
  end
  for i = 0, 11 do
    if i % 3 == 0 then hand(i / 12, 0.85, 0.98, 5, INK) else hand(i / 12, 0.93, 0.98, 3, DIM) end
  end
  local m = w.min / 60
  hand((w.hour % 12 + m) / 12, 0, 0.5, 8, INK)
  hand(m, 0, 0.78, 6, INK)
  if secs then hand(w.sec / 60, -0.15, 0.85, 2.5, ACC) end
  circle(cx, cy, math.max(3, 11 * r // 186), ACC)
end

function draw(w)
  local c = w.charging and OK or DIM
  icon("bluetooth", 158, 160, BT[w.bluetooth])
  icon("battery", 202, 160, c, 0x000000, w.battery)
  text("small", w.battery < 0 and "--" or w.battery .. "%", 224, 160, c, "left")
  text("tile", WDAY[w.wday] .. " " .. w.day, 205, 340, DIM)
  dial(w, 205, 251, 186, w.secs)
end

function preview(w)
  dial(w, 0, 0, 72, false)
end
