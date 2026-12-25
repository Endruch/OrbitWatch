local INK, DIM, ACC, PANE, OK, BAD = 0xFFFFFF, 0x8A8F98, 0x4C8DFF, 0x1C1E22, 0x34C759, 0xFF453A

local running, sum, since, since_time = false, 0, 0, 0

local kept, word = {}, ""
local text_kept = (load() or "") .. " "
for i = 1, #text_kept do
  local c = string.sub(text_kept, i, i)
  if c ~= " " then word = word .. c
  elseif word ~= "" then kept[#kept + 1], word = tonumber(word), "" end
end
if #kept == 4 then running, sum, since, since_time = kept[1] == 1, kept[2], kept[3], kept[4] end
local fresh = true

local function keep()
  save(string.format("%d %d %d %d", running and 1 or 0, sum, since, since_time))
end

local function restore(w)
  fresh = false
  if not running then return end
  local gone = (w.time - since_time) * 1000
  if math.abs(w.up - since - gone) > 2000 then
    sum = sum + math.max(0, gone)
    since, since_time = w.up, w.time
    keep()
  end
end

function draw(w)
  if fresh then restore(w) end
  local ms = sum + (running and w.up - since or 0)
  local s = ms // 1000
  if s < 3600 then
    text("clock", string.format("%02d:%02d", s // 60, s % 60), 205, 215, INK)
  else
    text("dial", string.format("%d:%02d:%02d", s // 3600, s // 60 % 60, s % 60), 205, 215, INK)
  end
  text("dial", tostring(ms // 100 % 10), 205, 335, running and ACC or DIM)
  rect(25, 400, 170, 76, 38, PANE)
  text("mid", "Reset", 110, 438, ms > 0 and INK or DIM)
  rect(215, 400, 170, 76, 38, running and BAD or OK)
  text("mid", running and "Stop" or "Start", 300, 438, 0x000000)
  if running then wake(100) end
end

function tap(x, y, w)
  if y < 390 then return false end
  if x > 205 then
    if running then sum = sum + w.up - since end
    running, since, since_time = not running, w.up, w.time
  else
    if sum == 0 and not running then return false end
    sum, since, since_time = 0, w.up, w.time
  end
  keep()
  return true
end

function preview()
  rect(-3, -21, 6, 7, 2, INK)
  ring(0, 3, 17, 3, INK, PANE)
  line(0, 3, 6, -4, 1.5, ACC)
end
