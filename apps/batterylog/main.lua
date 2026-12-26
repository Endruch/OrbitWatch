local INK, DIM, PANE, OK, BAD, WARN = 0xFFFFFF, 0x8A8F98, 0x1C1E22, 0x34C759, 0xFF453A, 0xFFB340
local WORDS = {on = "Recording", off = "Off", nocard = "No card", failed = "Card error"}
local COLORS = {on = OK, off = DIM, nocard = WARN, failed = BAD}

local function row(y, name, value)
  text("small", name, 45, y, DIM, "left")
  text("mid", value, 365, y, INK, "right")
end

function draw(w)
  local state, lines, secs, touches = cardlog()
  text("mid", WORDS[state], 205, 140, COLORS[state])
  row(200, "Battery", w.battery >= 0 and w.battery .. "%" or "--")
  row(250, "Time", string.format("%d:%02d:%02d", secs // 3600, secs // 60 % 60, secs % 60))
  row(300, "Touches", tostring(touches))
  row(350, "Records", tostring(lines))
  local on = state ~= "off"
  rect(95, 400, 220, 76, 38, on and BAD or OK)
  text("mid", on and "Stop" or "Start", 205, 438, 0x000000)
end

function tap(x, y, w)
  if y < 390 or x < 85 or x > 325 then return false end
  cardlog(cardlog() == "off" and "start" or "stop")
  wake(150)
  return true
end

function preview()
  rect(-18, -10, 32, 20, 5, INK)
  rect(-15, -7, 26, 14, 3, PANE)
  rect(-15, -7, 15, 14, 3, OK)
  rect(15, -4, 4, 8, 2, INK)
end
