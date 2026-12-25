local BG, TIME = color("background", 0x000000), color("time", 0xFFFFFF)

local function clock(w)
  if w.h24 then return string.format("%02d:%02d", w.hour, w.min) end
  return string.format("%d:%02d", (w.hour + 11) % 12 + 1, w.min)
end

function draw(w)
  rect(0, 0, 410, 502, 0, BG)
  part("time", 205, 251)
  text("clock", clock(w), 205, 251, TIME)
end

function preview(w)
  rect(-78, -94, 156, 188, 28, BG)
  text("dial", clock(w), 0, 0, TIME)
end
