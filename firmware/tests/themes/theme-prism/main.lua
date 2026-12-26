local INK, DIM, DEEP = 0xFFF4E6, 0xC9A7D8, 0x12061F
local PAIRS = {{0xFF4F8B, 0xFFB347}, {0x7A5CFF, 0x2BD9FE}, {0x18C964, 0xD7F75B}, {0xFF6A3D, 0xB5179E}, {0x2BD9FE, 0x18C964}, {0xFFB347, 0xFF4F8B}}

motion = {
  notes = {ms = 380, clear = true, {new = {x = 410, alpha = 0}, old = {}}, {new = {}, old = {scale = 0.82, alpha = 0.25, corner = 90}}},
  apps = {ms = 380, {new = {scale = 0.4, alpha = 0, corner = 180}, old = {}}, {at = 0.5, new = {scale = 0.8, alpha = 0.7, corner = 90}, old = {scale = 1.2, alpha = 0.4}}, {new = {}, old = {scale = 1.5, alpha = 0}}},
  calls = {ms = 300, {new = {x = 410, corner = 114}, old = {}}, {new = {}, old = {x = -200, scale = 0.7}}},
  open = {ms = 420, ease = "back", {new = {y = 502, corner = 114}, old = {}}, {new = {}, old = {scale = 0.8, alpha = 0}}},
  back = {ms = 320, ease = "in", over = true, {new = {scale = 0.8, alpha = 0.3}, old = {}}, {new = {}, old = {y = 502, corner = 114}}},
  peek = {ms = 400, {new = {y = 300, alpha = 0}, old = {}}, {new = {}, old = {alpha = 0.35}}},
}

local function pair(i) return PAIRS[(i - 1) % #PAIRS + 1] end
local function ground()
  gradient(0x3A0F52, 0, 0, 410, 502)
  rect(0, 0, 410, 502, 0, DEEP)
  gradient()
end
local function pill(x, y, w, h, r, i)
  gradient(pair(i)[2], x, y, x + w, y + h)
  rect(x, y, w, h, r, pair(i)[1])
  gradient()
end
local function title(s)
  text("tile", s, 205, 60, INK)
  poly(INK, {70, 60, 84, 50, 84, 70})
  zone("back", 0, 0, 410, 96)
end
local function cut(s, w)
  if width("small", s) <= w then return s end
  while #s > 0 and width("small", s .. "…") > w do
    local last = s:byte(-1)
    s = s:sub(1, -2)
    while last >= 128 and last < 192 do last, s = s:byte(-1), s:sub(1, -2) end
  end
  return s .. "…"
end
local function row(i, y, label, more, name, arg)
  if y < 60 or y > 520 then return end
  label = cut(label, 292)
  pill(30 + i % 2 * 14, y - 26, 336, 54, 20, i)
  text("small", label, 60 + i % 2 * 14, y, DEEP, "left")
  if more and more ~= "" and width("small", label) + width("small", more) < 260 then text("small", more, 346 + i % 2 * 14, y, DEEP, "right") end
  if name then zone(name, 20, y - 28, 370, 56, arg) end
end
local function list(v, name, rows)
  ground()
  scroll(math.max(0, 80 + #rows * 64 - 440))
  for i, r in ipairs(rows) do row(i, 80 + i * 64 - (v.at or 0), r[1], r[2], r[3], r[4]) end
  gradient(0x1A0A2A, 0, 60, 0, 96)
  title(name)
  gradient()
end

local deck, held, spin, speed = 0, false, 0, 0
function act(name, arg) end
function moved(name, arg, m)
  if name == "deck" then
    if m.phase == "start" then held = true
    elseif m.phase == "move" then spin = m.dx
    else
      held = false
      local by = math.floor(-(m.dx + m.vx * 0.12) / 170 + 0.5)
      spin = spin + by * 170
      deck = deck + by
      run("buzz", "30")
    end
  elseif name == "knob" then
    local a = math.deg(math.atan(m.x - 205, 290 - m.y))
    if m.phase ~= "cancel" then run("set", "bright=" .. math.max(1, math.min(100, math.floor((a + 150) / 3)))) end
  elseif name == "fling" then
    if m.phase == "end" and m.dy < -80 then run("clear", arg) end
  elseif name == "leave" then
    if m.phase == "end" and m.dy > 120 then run("back") end
  end
end

function menu(w, v)
  ground()
  local n = #v.items
  if v.fresh then deck, spin = 0, 0 end
  if deck < 0 then deck = 0 elseif deck > n - 1 then deck = n - 1 end
  if not held and spin ~= 0 then
    spin = math.abs(spin) < 2 and 0 or spin * 0.75
    wake(16)
  end
  for i = n, 1, -1 do
    local d = i - 1 - deck + spin / 170
    if math.abs(d) < 1.9 then
      local x, k = 205 + d * 170, 1 - math.abs(d) * 0.25
      alpha(1 - math.abs(d) * 0.4)
      pill(math.floor(x - 85 * k), math.floor(240 - 130 * k), math.floor(170 * k), math.floor(260 * k), math.floor(40 * k), i)
      alpha()
      if not appicon(v.items[i].id, x, 200, 1.8 * k, 1) then text("big", v.items[i].name:sub(1, 1), math.floor(x), 200, DEEP, "center", 0.8 * k, d * 25) end
      text("small", v.items[i].name, math.floor(x), math.floor(240 + 90 * k), DEEP, "center", k)
    end
  end
  if n > 0 then zone("open", 110, 110, 190, 270, v.items[deck + 1].id) end
  pull("deck", 0, 90, 410, 330, "", "x")
  zone("back", 0, 0, 410, 60)
end
function faces(w, v)
  local rows = {}
  for i, f in ipairs(v.items) do rows[i] = {f.name, f.now and word("yes") or "", "open", f.id} end
  list(v, word("faces"), rows)
end
function settings(w, v)
  list(v, word("settings"), {{word("display"), v.bright .. "%", "go", "display"}, {word("bluetooth"), v.bt_word, "go", "bluetooth"}, {word("clock"), "", "go", "clock"},
    {word("system"), "", "go", "system"}, {word("haptics"), v.haptic .. "%", "go", "haptics"}, {word("calls"), v.log_word, "go", "callset"}})
  pull("leave", 60, 96, 290, 380, "", "y")
end
function display(w, v)
  ground()
  title(word("display"))
  arc(205, 290, 120, 14, -150, 150, 0x3A1B55)
  gradient(0xFFB347, 85, 290, 325, 290)
  arc(205, 290, 120, 14, -150, -150 + v.bright * 3, 0xFF4F8B)
  gradient()
  local a = math.rad(-150 + v.bright * 3)
  path(6, INK, {205 + math.sin(a) * 60, 290 - math.cos(a) * 60, 205 + math.sin(a) * 96, 290 - math.cos(a) * 96})
  text("mid", v.bright .. "%", 205, 290, INK)
  pull("knob", 60, 140, 290, 300, "", "now")
end
local function flags(name, keys)
  return function(w, v)
    local rows = {}
    for i, k in ipairs(keys) do rows[i] = {word(k[1]), word(v[k[2]] and "on" or "off"), "set", k[2]} end
    list(v, word(name), rows)
  end
end
bluetooth = flags("bluetooth", {{"bluetooth", "bt"}})
clock = flags("clock", {{"phone_sync", "sync"}, {"hours_24", "h24"}, {"seconds", "secs"}})
callset = flags("calls", {{"call_log", "log"}, {"calling", "dial"}})
function haptics(w, v) list(v, word("haptics"), {{word("touch"), v.haptic .. "%", "set", "haptic=" .. (v.haptic + 25) % 125}}) end
function system(w, v) list(v, word("system"), {{word("battery"), w.battery .. "%"}, {word("firmware"), v.firmware}}) end
function calls(w, v)
  local rows = {}
  for i, c in ipairs(v.items) do rows[i] = {c.name, c.more, "call", "" .. i - 1} end
  if #rows == 0 then rows[1] = {v.none} end
  list(v, word("calls"), rows)
end

local function card(n, i, y)
  gradient(pair(i)[2], 40, y, 370, y + 120)
  alpha(0.9)
  poly(pair(i)[1], {40, y + 20, 60, y, 380, y, 380, y + 100, 360, y + 120, 40, y + 120})
  gradient()
  alpha()
  if not badge(n.id, 74, y + 32, 0.7) then line(74, y + 32, 74, y + 32, 16, DEEP) end
  text("small", n.name, 100, y + 32, DEEP, "left")
  words("title", n.id, 1, "tile", 60, y + 66, DEEP, 300, 1)
  words("brief", n.id, 1, "small", 60, y + 96, DEEP, 300, 1)
end
function notes(w, v)
  if #v.items == 0 then text("mid", word("no_notifications"), 205, 251, INK, "center", 0.8, -90) end
  scroll(math.max(0, #v.items * 136 - 380))
  for i, n in ipairs(v.items) do
    local y = math.floor(i * 136 - 90 - v.at)
    if y > -120 and y < 502 then
      card(n, i, y)
      zone("note", 40, y, 340, 120, n.id)
    end
  end
  zone("close", 0, 460, 410, 42)
end
function peek(w, v)
  if not v.items[1] then return end
  size(502)
  card(v.items[1], 1, 190)
  zone("note", 40, 190, 340, 120, v.items[1].id)
  zone("close", 0, 330, 410, 172)
  pull("fling", 40, 190, 340, 120, v.items[1].id, "y")
end
function note(w, v)
  ground()
  if not v.app then return end
  title(v.app)
  words("title", v.id, 1, "tile", 205, 120, INK, 330, 1, 1, 34, "center")
  local n = words("text", v.id, 1, "small", 205, 160, DIM, 330, 5, 1, 32, "center")
  for i, a in ipairs(v.items) do row(i, 160 + n * 32 + i * 62 - 20, a.name, a.more, "press", "" .. i) end
end
function reply(w, v)
  ground()
  title(v.action or "")
  for i = 1, v.phrases or 0 do
    pill(40, 60 + i * 66, 330, 54, 27, i)
    words("phrase", "", i, "small", 205, 87 + i * 66, DEEP, 290, 1, 1, 30, "center")
    zone("say", 40, 60 + i * 66, 330, 54, "" .. i)
  end
end
function charge(w, v)
  local top = 502 - math.floor(502 * math.max(0, w.battery) / 100)
  local p = {410, 502, 0, 502}
  for i = 0, 20 do p[#p + 1], p[#p + 2] = i * 20.5, top + 10 * math.sin(i * 0.6 + v.up / 200) end
  gradient(0x18C964, 0, 502, 0, 0)
  poly(0x0B5D3B, p)
  gradient()
  text("big", w.battery .. "%", 205, 251, INK, "center", 1.2, 8 * math.sin(v.up / 500))
  wake(33)
end
