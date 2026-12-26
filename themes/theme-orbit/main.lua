local INK, DIM, BLUE, ACTION, ORANGE = 0xF1F4EF, 0xA0AABA, 0x4C8DFF, 0x73AAFF, 0xFF9F43
local DOT = 0x9AA0AA
local STEP = 126

local function dark(c, k)
  return (math.floor((c >> 16) * k) << 16) | (math.floor((c >> 8 & 255) * k) << 8) | math.floor((c & 255) * k)
end

local function pen(x, y, k, light)
  local p = {}
  function p.line(c, hw, ...)
    local v = {...}
    for i = 1, #v - 3, 2 do
      line(x + v[i] * k, y + v[i + 1] * k, x + v[i + 2] * k, y + v[i + 3] * k, hw * k, dark(c, light))
    end
  end
  function p.arc(c, hw, cx, cy, r, from, to) arc(x + cx * k, y + cy * k, r * k, hw * k, from, to, dark(c, light)) end
  function p.dot(c, cx, cy, r) line(x + cx * k, y + cy * k, x + cx * k, y + cy * k, r * k, dark(c, light)) end
  return p
end

local ICONS = {}

function ICONS.stocks(p)
  p.line(INK, 6, -74, 8, -31, -33, 0, -11, 43, -55)
  for i, top in ipairs {41, 22, 47, 29, -2} do p.line(BLUE, 6, -102 + i * 34, top, -102 + i * 34, 66) end
  p.dot(ORANGE, 65, -70, 14)
end
function ICONS.workout(p)
  p.line(BLUE, 6, 18, -21, 40, 1, 78, -21)
  p.line(BLUE, 6, -87, 54, -53, 54, -31, 29)
  p.line(INK, 6, -81, -21, -31, -43, 13, -33, -21, 10, 19, 26, 37, 72)
  p.dot(ORANGE, 28, -67, 15.5)
end
function ICONS.timers(p)
  p.line(INK, 5, -72, -70, 69, -70)
  p.line(INK, 5, -72, 67, 69, 67)
  p.line(BLUE, 6, -50, -49, 0, 0, 50, -49)
  p.line(BLUE, 6, -50, 45, -18, 16)
  p.line(BLUE, 6, 18, 16, 50, 45)
  p.dot(ORANGE, 0, -33, 13)
  p.dot(INK, 0, 35, 7)
end
function ICONS.sleep(p)
  p.arc(INK, 6, 0, -1, 71, 82, 335)
  p.arc(BLUE, 6, 41, -41, 62, 180, 277)
  p.dot(ORANGE, 37, -40, 15.5)
end
function ICONS.stopwatch(p)
  p.arc(INK, 6, 0, 11, 62, 35, 325)
  p.line(BLUE, 6, 0, -70, 0, -42)
  p.line(ORANGE, 4.5, 0, 11, 31, -20)
  p.dot(ORANGE, 0, 11, 12.5)
end
function ICONS.recognition(p)
  p.arc(BLUE, 6, 0, 0, 74, 212, 341)
  p.arc(INK, 6, 0, 0, 74, 32, 161)
  p.line(INK, 6, -31, -19, -31, 19)
  p.line(INK, 6, 0, -44, 0, 44)
  p.line(INK, 6, 31, -25, 31, 25)
  p.dot(ORANGE, 0, -71, 12.5)
end
function ICONS.weather(p)
  p.arc(ORANGE, 4, 36, -28, 53, 263, 446)
  p.dot(ORANGE, 36, -28, 28)
  p.arc(INK, 6, -26, 30, 32, 294, 426)
  p.line(INK, 6, -79, 18, -56, 18)
  p.line(INK, 6, 4, 18, 30, 18)
  p.arc(INK, 6, 30, 43, 25, 0, 180)
  p.line(INK, 6, 30, 68, 14, 68)
  p.line(BLUE, 5.5, -81, 46, -13, 46)
  p.dot(BLUE, -47, 71, 6.5)
end
function ICONS.devices(p)
  p.arc(INK, 5.5, 0, 0, 71, 73, 385)
  p.arc(BLUE, 5.5, 0, 0, 40, 88, 366)
  p.dot(INK, 0, 0, 12.5)
  p.dot(ORANGE, 52, -37, 15.5)
end
function ICONS.music(p)
  local bars = {{-78, -7, 28, INK}, {-50, -44, 50, BLUE}, {-22, -75, 19, INK}, {6, -31, 69, INK}, {34, -53, 31, BLUE}, {61, -19, 12, INK}, {89, -3, 19, INK}}
  for _, b in ipairs(bars) do p.line(b[4], 6, b[1] - 5, b[2], b[1] - 5, b[3]) end
  p.dot(ORANGE, -27, 53, 13.5)
end
function ICONS.world(p)
  p.arc(INK, 5.5, 0, 0, 71, 74, 364)
  local n = 28
  for i = 0, n - 1 do
    local a, b = i * 2 * math.pi / n, (i + 1) * 2 * math.pi / n
    p.line(BLUE, 5, math.sin(a) * 31, -math.cos(a) * 71, math.sin(b) * 31, -math.cos(b) * 71)
  end
  p.arc(INK, 5, 0, -123, 130, 149, 211)
  p.dot(ORANGE, 59, -43, 14)
end
function ICONS.maps(p)
  p.line(INK, 5.5, -28, -65, -71, -43, -71, 66, -28, 45, 22, 66, 68, 45, 68, -15)
  p.line(INK, 5.5, -28, -36, -28, 45)
  p.arc(BLUE, 5.5, 28, -30, 31, 262, 458)
  p.line(BLUE, 5.5, -3, -26, 6, -2, 28, 25, 50, -2, 59, -26)
  p.dot(ORANGE, 28, -30, 12.5)
end
function ICONS.calendar(p)
  p.line(INK, 5.5, -65, -40, -65, 57, -55, 68, 58, 68, 68, 57, 68, -40)
  p.line(INK, 5.5, -65, -18, 68, -18)
  p.line(BLUE, 6, -37, -69, -37, -39)
  p.line(BLUE, 6, 37, -69, 37, -39)
  p.dot(INK, -34, 25, 7)
  p.dot(INK, 34, 25, 7)
  p.dot(ORANGE, 0, 25, 12.5)
end
function ICONS.recorder(p)
  p.arc(BLUE, 6, 0, -5, 53, 90, 270)
  p.arc(INK, 5.5, 0, -42, 28, 270, 450)
  p.arc(INK, 5.5, 0, -5, 28, 90, 270)
  p.line(INK, 5.5, -28, -42, -28, -5)
  p.line(INK, 5.5, 28, -42, 28, -5)
  p.line(INK, 6, 0, 47, 0, 72)
  p.dot(ORANGE, 0, -30, 12.5)
end
function ICONS.alarms(p)
  p.arc(INK, 5.5, 0, 7, 56, 0, 360)
  p.arc(ORANGE, 6, 0, 7, 80, 305, 335)
  p.arc(ORANGE, 6, 0, 7, 80, 25, 55)
  p.line(BLUE, 6, 0, -28, 0, 7, 28, 23)
end
function ICONS.activity(p)
  p.arc(INK, 6, 0, 0, 74, 212, 437)
  p.arc(BLUE, 6, 0, 0, 50, 212, 382)
  p.arc(INK, 6, 0, 0, 25, 212, 322)
  p.dot(ORANGE, 68, 16, 13.5)
end
function ICONS.settings(p)
  p.arc(INK, 5, 0, 0, 46, 0, 360)
  p.dot(ORANGE, 0, 0, 16)
  for i = 0, 7 do
    local a = i * math.pi / 4
    p.dot(BLUE, math.sin(a) * 71, -math.cos(a) * 71, 7)
  end
end

local function icon(id, name, x, y, k, light)
  if ICONS[id] then return ICONS[id](pen(x, y, k, light)) end
  if appicon(id, x, y, k * 3.2, light) then return end
  arc(x, y, 60 * k, 5 * k, 0, 360, dark(INK, light))
  text("title", name:sub(1, 1), math.floor(x), math.floor(y), dark(INK, light), "center", 2 * k)
end

local function near(d, a, b, c, e)
  if d <= 1 then return a + (b - a) * d end
  if d <= 2 then return b + (c - b) * (d - 1) end
  return e
end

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

local editing, asked

function act(name, arg)
  if name == "edit" then editing = true
  elseif name == "done" then editing = false
  elseif name == "ask" then asked = arg
  elseif name == "no" then asked = nil end
end

local function ask(app)
  for i = 0, 35 do
    local a = i * math.pi / 18
    local x, y = 205 + math.sin(a) * 62, 172 - math.cos(a) * 62
    line(x, y, x, y, 1.6, 0x5C4A38)
  end
  line(185, 152, 225, 192, 1.5, ORANGE)
  line(225, 152, 185, 192, 1.5, ORANGE)
  local s, k = fit("title", app.name, 300)
  text("title", s, 205, 285, INK, "center", k)
  rect(36, 380, 338, 2, 0, 0x23262D)
  rect(204, 404, 2, 46, 0, 0x23262D)
  text("body", word("cancel"), 117, 427, INK)
  text("body", word("remove"), 293, 427, ACTION)
  zone("no", 20, 384, 184, 100)
  zone("remove", 206, 384, 184, 100, app.id)
end

local function wheel(v, at, sizes, picture, mark)
  local n = #v.items
  if asked then
    for _, item in ipairs(v.items) do
      if item.id == asked then return ask(item) end
    end
    asked = nil
  end
  local now = math.min(n, math.max(1, math.floor(at + 1.5)))
  local order = {now}
  for i = 1, n do
    if i ~= now then order[#order + 1] = i end
  end
  for _, i in ipairs(order) do
    local d = i - 1 - at
    local far = math.abs(d)
    if far < 2.6 then
      local a = math.rad(d * 24.8)
      local x, y = 1 + 300 * math.cos(a), 251 + 300 * math.sin(a)
      picture(v.items[i], x, y, near(far, sizes[1], sizes[2], sizes[3], sizes[3]), near(far, 1, 0.72, 0.42, 0.42))
      if i ~= now then zone("scroll", math.floor(x) - 60, math.floor(y) - 50, 120, 100, (i - 1) * STEP) end
    end
    local t = d * 5.6
    if math.abs(t) < 33 then
      local b = math.rad(t)
      local c = far < 0.5 and ORANGE or dark(DOT, 1 - math.abs(t) / 38)
      local size = 1.8 + 3.2 * math.max(0, 1 - far)
      local x, y = 142 + 244 * math.cos(b), 251 + 244 * math.sin(b)
      line(x, y, x, y, size, c)
    end
  end
  local item = v.items[now]
  local off = math.abs(at - (now - 1)) * 2
  local s, k = fit("title", item.name, 142)
  text("title", s, 76, 254, dark(INK, 1 - off * 0.8), "left", k)
  if mark and item.now then
    local c = dark(BLUE, 1 - off)
    line(78, 208, 86, 216, 2.5, c)
    line(86, 216, 101, 200, 2.5, c)
  end
  zone("open", 60, 186, 330, 130, item.id)
  if editing and item.removable then
    text("body", word("remove"), 76, 300, dark(ORANGE, 1 - off), "left")
    zone("ask", 40, 276, 180, 60, item.id)
  end
  hold(editing and "done" or "edit", 0, 100, 410, 302)
end

function menu(w, v)
  if v.fresh then editing, asked = false, nil end
  scroll((#v.items - 1) * STEP, STEP)
  wheel(v, v.at / STEP, {0.84, 0.45, 0.36}, function(app, x, y, k, light) icon(app.id, app.name, x, y, k, light) end)
end

function faces(w, v)
  local at = v.at / STEP
  local last = math.max(0, #v.items - 1) * STEP
  if v.fresh then
    editing, asked = false, nil
    for i, face in ipairs(v.items) do
      if face.now then at = i - 1 end
    end
    scroll(last, STEP, at * STEP)
  else
    scroll(last, STEP)
  end
  if #v.items == 0 then return end
  wheel(v, at, {0.76, 0.42, 0.34}, function(face, x, y, k, light)
    if not faceicon(face.id, x, y, k, light) then icon("", face.name, x, y, k, light) end
  end, true)
end
