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
local card, shift, held = nil, 0, false

function act(name, arg)
  if name == "edit" then editing = true
  elseif name == "done" then editing = false
  elseif name == "ask" then asked = arg
  elseif name == "no" then asked = nil end
end

local LINE, OFF, SMALL = 0x23262D, 0x5A606C, 0.86

local function put(font, s, x, y, c, align, room, k)
  k = k or 1
  local cut, less = fit(font, s, room / k)
  text(font, cut, math.floor(x), math.floor(y), c, align or "center", k * less)
  return width(font, cut) * k * less
end

local function dot(x, y, r, c) line(x, y, x, y, r, c) end

local function orbit(x, y, r, n, c, size)
  for i = 0, n - 1 do
    local a = i * 2 * math.pi / n
    dot(x + math.sin(a) * r, y - math.cos(a) * r, size or 1.6, c)
  end
end

local function comet(x, y, r, degrees, c, size)
  for i = 8, 0, -1 do
    local a = math.rad(degrees - i * size * 26 / r)
    dot(x + math.sin(a) * r, y - math.cos(a) * r, size * (1 - i * 0.07), dark(c, (1 - i / 9) ^ 1.6))
  end
end

local turned = 0
local function around(v, x, y, r, c, size)
  turned = v.up and v.up % 6000 * 0.06 or (turned + 3) % 360
  comet(x, y, r, (47 + turned) % 360, c, size)
  wake(40)
end

local function rune(x, y, k, c, hw)
  line(x, y - 42 * k, x, y + 42 * k, hw, c)
  line(x, y - 42 * k, x + 25 * k, y - 21 * k, hw, c)
  line(x + 25 * k, y - 21 * k, x - 23 * k, y + 21 * k, hw, c)
  line(x, y + 42 * k, x + 25 * k, y + 21 * k, hw, c)
  line(x + 25 * k, y + 21 * k, x - 23 * k, y - 21 * k, hw, c)
end

local function handset(x, y, k, c)
  local v = {-27, -30, -16, -32, -7, -13, -14, -5, -6, 8, 7, 16, 15, 9, 33, 19, 31, 30, 20, 35, 3, 30, -18, 12, -30, -13, -27, -30}
  for i = 1, #v - 3, 2 do line(x + v[i] * k, y + v[i + 1] * k, x + v[i + 2] * k, y + v[i + 3] * k, 2.2, c) end
end

local function hung(x, y, k, c)
  local v = {-27, -30, -16, -32, -7, -13, -14, -5, -6, 8, 7, 16, 15, 9, 33, 19, 31, 30, 20, 35, 3, 30, -18, 12, -30, -13, -27, -30}
  local function at(i) return x - (v[i] + v[i + 1]) * 0.7071 * k, y + (v[i] - v[i + 1]) * 0.7071 * k end
  for i = 1, #v - 3, 2 do
    local x0, y0 = at(i)
    local x1, y1 = at(i + 2)
    line(x0, y0, x1, y1, 2.2, c)
  end
end

local function grip(y) rect(179, y, 52, 4, 2, DIM) end

local function side_grip(x)
  rect(x, 225, 4, 52, 2, DIM)
  zone("back", x < 205 and 0 or 386, 191, 24, 120)
end

local function chevron(x, y, d, c)
  line(x + 5 * d, y - 9, x - 4 * d, y, 2, c)
  line(x - 4 * d, y, x + 5 * d, y + 9, 2, c)
end

local function header(s)
  line(60, 44, 49, 55, 2.4, BLUE)
  line(49, 55, 60, 66, 2.4, BLUE)
  put("title", s, 205, 57, INK, "center", 220)
  zone("back", 0, 0, 410, 96)
end

local function rule(y) rect(36, math.floor(y), 338, 2, 0, LINE) end

local function switch(y, label, on, name)
  put("body", label, 38, y, INK, "left", 250)
  line(319, y, 363, y, 2.6, on and BLUE or OFF)
  dot(on and 360 or 319, y, 12, on and INK or DIM)
  zone("set", 20, math.floor(y) - 32, 370, 64, name)
end

local function value(y, label, s, c)
  local w = put("body", s, 372, y, c or INK, "right", 200)
  put("body", label, 38, y, INK, "left", 322 - w)
end

local function level(v, key)
  if not v.up then return v[key .. "_word"] end
  return v[key] > 0 and v[key] .. "%" or word("off")
end

local function scale(v, y, label, key)
  local percent = v.up and v[key] or v[key] * 100 / 3
  value(y, label, level(v, key), ACTION)
  local at = math.floor(percent * 0.33 + 0.5)
  for i = 0, 33 do
    local x = 40 + i * 10
    if i == at then line(x, y + 25, x, y + 55, 2.6, ORANGE) else line(x, y + 32, x, y + 48, 1.7, i < at and BLUE or 0x2C3038) end
  end
  if v.up then return zone("slide", 40, y - 24, 330, 100, key) end
  for i = 0, 3 do zone("set", 20 + i * 93, y - 24, 93, 100, key .. "=" .. i) end
end

local function choice(x, y, w, s, on, arg)
  put("body", s, x, y, on and INK or DIM, "center", w - 6, SMALL)
  if on then
    line(x - 18, y + 20, x + 18, y + 20, 1.4, BLUE)
    dot(x, y + 20, 3.2, ORANGE)
  end
  zone("set", math.floor(x - w / 2), math.floor(y) - 27, math.floor(w), 54, arg)
end

local MONTHS = {"jan", "feb", "mar", "apr", "may", "jun", "jul", "aug", "sep", "oct", "nov", "dec"}
local function hours(w)
  if w.h24 then return string.format("%02d:%02d", w.hour, w.min) end
  return string.format("%d:%02d %s", (w.hour + 11) % 12 + 1, w.min, w.hour < 12 and "AM" or "PM")
end

local function stepper(y, label, s, key)
  put("body", label, 38, y, INK, "left", 145)
  put("body", s, 278, y, INK, "center", 84)
  line(196, y, 218, y, 1.6, ACTION)
  line(340, y, 362, y, 1.6, ACTION)
  line(351, y - 11, 351, y + 11, 1.6, ACTION)
  zone("step", 172, math.floor(y) - 32, 70, 64, key .. "=-1")
  zone("step", 314, math.floor(y) - 32, 76, 64, key .. "=1")
end

local function two(no, yes, what, arg, off)
  rule(380)
  rect(204, 404, 2, 46, 0, LINE)
  put("body", no, 117, 427, INK, "center", 158)
  put("body", yes, 293, 427, ACTION, "center", 158)
  zone(off or "no", 20, 384, 184, 100)
  zone(what, 206, 384, 184, 100, arg)
end

local function button(y, s, c, what, arg)
  put("body", s, 205, y, c, "center", 300)
  zone(what, 40, math.floor(y) - 28, 330, 56, arg)
end

local function crossed(v, y, r)
  orbit(205, y, r, 36, 0x5C4A38)
  around(v, 205, y, r, ORANGE, r / 10)
  line(185, y - 20, 225, y + 20, 1.5, ORANGE)
  line(225, y - 20, 185, y + 20, 1.5, ORANGE)
end

local function ask(v, app)
  crossed(v, 172, 62)
  put("title", app.name, 205, 285, INK, "center", 300)
  two(word("cancel"), word("remove"), "remove", app.id)
end

local function nothing(v, s, y)
  orbit(205, 230, 90, 48, 0x4A5162)
  around(v, 205, 230, 90, BLUE, 9)
  if y then put("body", s, 205, y, DIM, "center", 320) else put("body", s, 205, 230, INK, "center", 138) end
end

local function fresh(v)
  if v.fresh then editing, asked = false, nil end
end

local function wheel(v, at, sizes, picture, mark)
  local n = #v.items
  if asked then
    for _, item in ipairs(v.items) do
      if item.id == asked then return ask(v, item) end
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
  if asked then return end
  rect(150, 0, 110, 26, 0, 0)
  grip(14)
  zone("back", 0, 0, 410, 40)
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

function settings(w, v)
  header(word("settings"))
  local rows = {
    {"display", "display", level(v, "bright")}, {"bluetooth", "bluetooth", v.bt_word}, {"clock", "clock", word(v.h24 and "hours_24" or "hours_12")},
    {"system", "system", w.battery < 0 and "--" or w.battery .. "%"}, {"haptics", "haptics", level(v, "haptic")}, {"callset", "calls", v.log_word},
  }
  for i, r in ipairs(rows) do
    local y = 70 + i * 61
    if i > 1 then rule(y - 31) end
    dot(45, y, 5, i == 2 and v.connected and ORANGE or BLUE)
    chevron(367, y, -1, ACTION)
    local wide = put("body", r[3], 350, y, DIM, "right", 150, SMALL)
    put("body", word(r[2]), 64, y, INK, "left", 272 - wide)
    zone("go", 20, y - 30, 370, 61, r[1])
  end
end

function display(w, v)
  header(word("display"))
  scale(v, 122, word("brightness"), "bright")
  put("body", word("screen_off_after"), 38, 228, DIM, "left", 330, SMALL)
  local times = {"10 " .. word("sec"), "15 " .. word("sec"), "30 " .. word("sec"), "1 " .. word("min"), "5 " .. word("min"), word("never")}
  for i, s in ipairs(times) do
    choice(90 + (i - 1) % 3 * 115, i < 4 and 268 or 322, 115, s, v.sleep == i - 1, "sleep=" .. i - 1)
  end
  switch(384, word("always_on"), v.aod, "aod")
  switch(440, word("cover_to_sleep"), v.palm, "palm")
end

function haptics(w, v)
  header(word("haptics"))
  scale(v, 130, word("touch"), "haptic")
end

function clock(w, v)
  header(word("clock"))
  switch(130, word("phone_sync"), v.sync, "sync")
  switch(194, word("hours_24"), v.h24, "h24")
  switch(258, word("seconds"), v.secs, "secs")
  rule(296)
  if v.sync then return value(334, word("synced"), v.synced or word("not_yet"), DIM) end
  value(334, word("time"), hours(w), ACTION)
  zone("go", 20, 302, 370, 62, "time")
  value(398, word("date"), w.day .. " " .. word(MONTHS[w.mon]) .. " " .. w.year, ACTION)
  zone("go", 20, 366, 370, 62, "date")
end

function time(w, v)
  header(word("time"))
  text("title", hours(w), 205, 160, INK, "center", 1.4)
  stepper(255, word("hour"), string.format("%02d", w.hour), "hour")
  stepper(332, word("minute"), string.format("%02d", w.min), "min")
end

function date(w, v)
  header(word("date"))
  text("title", string.format("%02d.%02d.%d", w.day, w.mon, w.year), 205, 154, INK, "center", 1.3)
  stepper(240, word("day"), "" .. w.day, "day")
  stepper(317, word("month"), word(MONTHS[w.mon]), "mon")
  stepper(394, word("year"), "" .. w.year, "year")
end

function callset(w, v)
  header(word("calls"))
  switch(130, word("call_log"), v.log, "log")
  switch(194, word("calling"), v.dial, "dial")
  rule(226)
  switch(258, word("cover_silence"), v.cover, "cover")
  switch(322, word("call_reply"), v.reply, "reply")
  handset(205, 410, 0.8, ACTION)
end

function system(w, v)
  fresh(v)
  header(word("system"))
  if asked == "restart" then
    arc(205, 172, 42, 2.4, 32, 328, BLUE)
    line(205, 108, 205, 160, 2.4, ORANGE)
    put("body", word("restart"), 205, 285, INK, "center", 320, 1.1)
    return two(word("cancel"), word("yes"), "restart")
  end
  value(130, word("battery"), w.battery < 0 and "--" or w.battery .. "%", ACTION)
  for i = 0, 33 do line(40 + i * 10, 162, 40 + i * 10, 178, 1.7, i * 100 < w.battery * 34 and BLUE or 0x2C3038) end
  value(222, word("power"), w.charging and word("charging") or v.usb and "USB" or word("battery"))
  value(284, word("uptime"), v.uptime // 60 .. " " .. word("hour_short") .. " " .. v.uptime % 60 .. " " .. word("min"))
  value(346, word("firmware"), v.firmware)
  rule(384)
  button(424, word("restart"), ACTION, "ask", "restart")
end

function bluetooth(w, v)
  fresh(v)
  header(word("bluetooth"))
  if asked and v.paired then
    orbit(205, 169, 62, 36, 0x5C4A38)
    around(v, 205, 169, 62, ORANGE, 6)
    rune(205, 169, 1, BLUE, 4)
    put("body", word(asked == "pair" and "pair_new_phone" or "forget_phone"), 205, 285, INK, "center", 330, 1.1)
    return two(word("cancel"), word("yes"), asked)
  end
  asked = nil
  switch(130, word("bluetooth"), v.bt, "bt")
  if not v.bt then
    rune(205, 268, 1, BLUE, 4)
    line(162, 226, 250, 312, 6, 0)
    line(162, 226, 250, 312, 2.4, DIM)
    return
  end
  if v.paired then
    rune(205, 216, 0.8, v.connected and BLUE or OFF, 3.6)
    put("body", v.phone ~= "" and v.phone or word("phone_paired"), 205, 286, INK, "center", 330)
    put("body", v.bt_word, 205, 322, v.connected and ACTION or DIM, "center", 330, SMALL)
    rule(350)
    button(388, word("pair_new_phone"), INK, "ask", "pair")
    button(438, word("forget_phone"), ORANGE, "ask", "forget")
  else
    orbit(205, 256, 69, 38, 0x4A5162)
    around(v, 205, 256, 69, BLUE, 7)
    rune(205, 256, 0.86, BLUE, 3.6)
    put("body", word("no_phone_paired"), 205, 361, DIM, "center", 330, SMALL)
    button(428, word("pair_phone"), ACTION, "pair")
  end
end

local function direction(x, y, kind, c)
  if kind == 2 then
    line(x - 6, y + 6, x + 6, y - 6, 1.4, c)
    line(x - 4, y - 6, x + 6, y - 6, 1.4, c)
    line(x + 6, y - 6, x + 6, y + 4, 1.4, c)
  elseif kind == 4 then
    line(x - 6, y - 6, x + 6, y + 6, 1.4, c)
    line(x + 6, y - 6, x - 6, y + 6, 1.4, c)
  else
    line(x + 6, y - 6, x - 6, y + 6, 1.4, c)
    line(x - 6, y - 4, x - 6, y + 6, 1.4, c)
    line(x - 6, y + 6, x + 4, y + 6, 1.4, c)
  end
end

function calls(w, v)
  local n, tall = #v.items, 87
  side_grip(392)
  if n == 0 then
    header(word("calls"))
    orbit(205, 230, 90, 48, 0x4A5162)
    around(v, 205, 230, 90, BLUE, 9)
    handset(205, 230, 1, INK)
    return put("body", v.none, 205, 381, DIM, "center", 330)
  end
  scroll(math.max(0, 100 + n * tall - 452))
  for i, c in ipairs(v.items) do
    local top = 96 + (i - 1) * tall - v.at
    if top > 40 and top < 502 then
      local missed = c.kind == 3
      if i > 1 then rule(top) end
      local many = c.count > 1 and " (" .. c.count .. ")" or ""
      local room = width("body", many)
      local wide = put("body", c.name, 45, top + 29, missed and ORANGE or INK, "left", 290 - room)
      if many ~= "" then text("body", many, math.floor(46 + wide), math.floor(top + 29), DIM, "left") end
      direction(55, top + 61, c.kind, missed and ORANGE or c.kind == 2 and ACTION or c.kind == 4 and DIM or INK)
      put("body", c.more, 80, top + 61, DIM, "left", 250, SMALL)
      if c.now then
        chevron(367, top + 43, -1, DIM)
        if top + tall > 100 then zone("call", 20, math.floor(math.max(100, top)), 370, math.floor(math.min(tall, top + tall - 100)), "" .. i - 1) end
      end
    end
  end
  rect(0, 0, 410, 96, 0, 0)
  header(word("calls"))
end

function call(w, v)
  header(word("call"))
  handset(205, 150, 1, v.failed and DIM or ACTION)
  if v.failed then
    line(230, 107, 246, 123, 1.6, ORANGE)
    line(246, 107, 230, 123, 1.6, ORANGE)
  end
  put("title", v.name, 205, 238, INK, "center", 330)
  put("body", v.number, 205, 286, DIM, "center", 330, SMALL)
  put("body", v.status, 205, 332, v.failed and ORANGE or v.taken and ACTION or DIM, "center", 340, SMALL)
  if v.may then return two(word("cancel"), word("call"), "dial", nil, "back") end
  rule(380)
  button(427, word("close"), ACTION, "back")
end

function talk(w, v)
  header("")
  orbit(205, 142, 62, 36, 0x4A5162)
  if v.state == "dialing" then around(v, 205, 142, 62, BLUE, 7) end
  handset(205, 142, 0.9, ACTION)
  put("title", v.name, 205, 246, INK, "center", 330)
  put("body", v.failed and v.status or v.number, 205, 290, v.failed and ORANGE or DIM, "center", 330, SMALL)
  if v.time ~= "" then put("title", v.time, 205, 338, INK, "center", 300) end
  dot(205, 423, 44, v.ending and OFF or 0xE5372C)
  hung(205, 423, 0.75, INK)
  zone("hangup", 145, 370, 120, 110)
end

function opened(w, v)
  header(word("open_apps"))
  side_grip(14)
  if #v.items == 0 then return nothing(v, word("no_open_apps")) end
  for i, app in ipairs(v.items) do
    local y = 66 + i * 86
    if i > 1 then rule(y - 43) end
    icon(app.id, app.name, 72, y, 0.34, 1)
    put("body", app.name, 126, app.more ~= "" and y - 14 or y, INK, "left", 180)
    if app.more ~= "" then put("body", app.more, 126, y + 17, DIM, "left", 180, SMALL) end
    arc(342, y, 19, 0.9, 0, 360, 0x3A3F4A)
    line(335, y - 7, 349, y + 7, 1.5, INK)
    line(349, y - 7, 335, y + 7, 1.5, INK)
    zone("resume", 20, y - 42, 280, 84, "" .. i - 1)
    zone("shut", 302, y - 42, 88, 84, "" .. i - 1)
  end
end

function pairing(w, v)
  if v.state == "confirm" then
    put("title", word("pairing"), 205, 57, INK, "center", 260)
    rune(205, 145, 0.76, BLUE, 3.6)
    text("title", v.code:sub(1, 3) .. " " .. v.code:sub(4), 205, 240, INK, "center", 1.5)
    put("body", word("pair_question"), 205, 318, DIM, "center", 330, SMALL)
    return two(word("no"), word("yes"), "answer", "yes", "answer")
  end
  put("title", word(v.state == "failed" and "not_paired" or "pairing"), 205, 57, INK, "center", 260)
  if v.state == "failed" then return crossed(v, 230, 88) end
  orbit(205, 220, 108, 60, 0x4A5162)
  local part = math.min(1, v.left / 120) * 360
  if part > 1 then arc(205, 220, 108, 1.8, 0, part, BLUE) end
  around(v, 205, 220, 108, ORANGE, 8)
  text("title", string.format("%d:%02d", v.left // 60, v.left % 60), 205, 220, INK, "center", 1.4)
  button(432, word("cancel"), ACTION, "answer", "no")
end

local function badge_of(id, name, color, x, y, k)
  if badge(id, x, y, k) then return end
  dot(x, y, 22 * k, color ~= 0 and color or OFF)
  local b = name:byte(1) or 32
  text("body", name:sub(1, b < 128 and 1 or b < 224 and 2 or b < 240 and 3 or 4), math.floor(x), math.floor(y), INK, "center", k)
end

local ROOM = 334
local function tall_of(n)
  local lead = math.min(2, lines("brief", n.id, 1, "body", ROOM))
  local head = math.min(1, lines("title", n.id, 1, "body", ROOM))
  return 62 + head * 34 + lead * 31 + 12, head, lead
end

local function note_row(n, y, tall, head)
  local off = card == n.id and shift or 0
  local x = 38 + off
  if off ~= 0 then alpha(math.max(0, 1 - math.abs(off) / 380)) end
  badge_of(n.id, n.name, n.color, x + 18, y + 32, 0.82)
  local wide = put("body", n.more, x + ROOM, y + 32, DIM, "right", 130, SMALL)
  put("body", n.name, x + 50, y + 32, ACTION, "left", ROOM - 64 - wide, SMALL)
  local at = y + 78
  if head > 0 then
    words("title", n.id, 1, "body", x, at, INK, ROOM, 1)
    at = at + 34
  end
  words("brief", n.id, 1, "body", x, at, head > 0 and DIM or INK, ROOM, 2, 1, 31)
  alpha()
end

function moved(name, arg, m)
  if name ~= "swipe" then return end
  if m.phase == "start" or m.phase == "move" then card, shift, held = arg, m.dx, true return end
  held = false
  if m.phase == "end" and (math.abs(m.dx) > 120 or (math.abs(m.vx) > 500 and m.vx * m.dx > 0)) then
    run("clear", arg)
    run("buzz")
    card, shift = nil, 0
  end
end

local function settle()
  if not card or held then return end
  shift = shift * 0.65
  if math.abs(shift) < 2 then card, shift = nil, 0 else wake(16) end
end

local function bell(x, y, c)
  arc(x, y - 7, 27.6, 2.2, 270, 450, c)
  path(2.2, c, {x - 27.6, y - 7, x - 27.6, y + 11, x - 37, y + 24.5, x + 37, y + 24.5, x + 27.6, y + 11, x + 27.6, y - 7})
  arc(x, y + 29.5, 12, 2.6, 107, 253, BLUE)
end

function notes(w, v)
  fresh(v)
  if v.fresh then card, shift, held = nil, 0, false end
  local n = #v.items
  if n == 0 then
    orbit(205, 218, 89, 60, 0x4A5162, 1.7)
    orbit(205, 218, 89, 12, 0x8792A6, 2.5)
    around(v, 205, 218, 89, ORANGE, 7.4)
    bell(205, 218, INK)
    put("body", word("no_notifications"), 205, 383, INK, "center", 330)
    grip(467)
    return zone("back", 0, 462, 410, 40)
  end
  settle()
  local y = 40 - v.at
  for i, item in ipairs(v.items) do
    local tall, head = tall_of(item)
    if y < 502 and y + tall > 0 then
      if i > 1 then rule(y) end
      note_row(item, y, tall, head)
      if y < 462 then
        zone("note", 0, y, 410, tall, item.id)
        if item.removable then pull("swipe", 0, y, 410, tall, item.id, "x") end
      end
    end
    y = y + tall
  end
  if v.clearable then
    rule(y)
    if y < 462 then button(y + 40, word(asked == "clear" and "tap_again" or "clear"), ORANGE, asked == "clear" and "clear" or "ask", asked == "clear" and "all" or "clear") end
    y = y + 76
  end
  scroll(math.max(0, y + v.at - 456))
  rect(0, 460, 410, 42, 0, 0)
  grip(467)
  zone("back", 0, 462, 410, 40)
end

function peek(w, v)
  local n = v.items[1]
  if not n then return end
  if v.fresh then card, shift, held = nil, 0, false end
  settle()
  local tall, head = tall_of(n)
  size(tall + 62)
  rect(0, -48, 410, tall + 110, 44, LINE)
  rect(0, -50, 410, tall + 110, 44, 0)
  note_row(n, 32, tall, head)
  grip(tall + 42)
  zone("note", 0, 0, 410, tall + 40, n.id)
  if n.removable then pull("swipe", 0, 0, 410, tall + 40, n.id, "x") end
end

function note(w, v)
  if not v.app then return header("") end
  local y = 136 - v.at
  badge_of(v.id, v.app, v.color, 60, y, 1)
  put("body", v.when, 96, y, DIM, "left", 270, SMALL)
  y = y + 50
  local n = math.min(3, lines("title", v.id, 1, "body", ROOM))
  words("title", v.id, 1, "body", 38, y, INK, ROOM, 3, 1, 34)
  y = y + n * 34 + (n > 0 and 6 or 0)
  local all = lines("text", v.id, 1, "body", ROOM)
  local skip = math.max(0, math.floor((40 - y) / 32))
  words("text", v.id, 1, "body", 38, y + skip * 32, n > 0 and DIM or INK, ROOM, 16, skip + 1, 32)
  y = y + all * 32 + 6
  for i, a in ipairs(v.items) do
    local why = a.more == "failed"
    rule(y)
    local c = why and ORANGE or a.more == "taken" and BLUE or a.more == "wait" and DIM or ACTION
    put("body", why and v.why or a.name, 205, y + 36, c, "center", 320)
    if a.more == "wait" then around(v, 205, y + 36, 24, BLUE, 3) end
    if y > 40 and y < 500 then zone("press", 20, y, 370, 72, "" .. i) end
    y = y + 72
  end
  if v.clearable then
    rule(y)
    put("body", word("clear"), 205, y + 36, ORANGE, "center", 320)
    if y > 40 and y < 500 then zone("clear", 20, y, 370, 72) end
    y = y + 72
  end
  scroll(math.max(0, y + v.at - 452))
  rect(0, 0, 410, 96, 0, 0)
  header(v.app)
end

function reply(w, v)
  for i = 1, v.phrases or 0 do
    local y = 60 + i * 72 - v.at
    if y > 40 and y < 540 then
      if i > 1 then rule(y - 36) end
      words("phrase", "", i, "body", 38, y, INK, ROOM, 1)
      zone("say", 20, y - 36, 370, 72, "" .. i)
    end
  end
  scroll(math.max(0, 60 + (v.phrases or 0) * 72 + 36 - 452))
  rect(0, 0, 410, 96, 0, 0)
  header(v.action or "")
end

local function long(m)
  local h = m // 60
  if h == 0 then return m .. " " .. word("min") end
  if m % 60 == 0 then return h .. " " .. word("hour_short") end
  return h .. " " .. word("hour_short") .. " " .. m % 60 .. " " .. word("min")
end
function charge(w, v)
  local x, y, part = 205, 243.5, math.max(0, w.battery) * 3.6
  put("body", hours(w), x, 59, DIM, "center", 200, 0.86)
  for i = 0, 71 do
    local a = math.rad(i * 5)
    local c, s = math.sin(a), -math.cos(a)
    line(x + c * 135.5, y + s * 135.5, x + c * 153, y + s * 153, 2.6, i * 5 < part and BLUE or 0x293546)
  end
  if w.battery >= 0 then
    local a = math.rad(part)
    dot(x + math.sin(a) * 145, y - math.cos(a) * 145, 7.8, ORANGE)
    text("big", w.battery .. "%", x, 271, INK)
  end
  poly(w.charging and ORANGE or OFF, {208, 165.8, 210, 166.2, 208.5, 183.2, 220, 183.5, 220.2, 185, 201, 212, 198.8, 211.6, 201.5, 193, 190.2, 193, 190, 191.5})
  if v.left and v.left > 0 then put("body", word("to_full") .. " · " .. long(v.left), x, 449, DIM, "center", 300, 0.81) end
end
