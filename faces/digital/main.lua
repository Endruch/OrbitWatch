local OFFC, OK = 0x3A3C42, 0x34C759
local TIME, DATE, SECS, BAT = color("time", 0xFFFFFF), color("date", 0x8A8F98), color("seconds", 0x4C8DFF), color("battery", 0x8A8F98)
local BLUE, PLAY, SIDE, SIGN = color("bluetooth", 0x4C8DFF), color("player", 0x4C8DFF), color("player.side", 0x1C1E22), color("player.sign", 0xFFFFFF)
local WDAY = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"}
local MONTH = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"}
local BT = {connected = BLUE, on = 0x8A8F98, off = OFFC}

local function clock(w)
  if w.h24 then return string.format("%02d:%02d", w.hour, w.min) end
  return string.format("%d:%02d", (w.hour + 11) % 12 + 1, w.min)
end

function draw(w)
  local c = w.charging and OK or BAT
  part("bluetooth", 170, 46)
  icon("bluetooth", 170, 46, BT[w.bluetooth])
  part("battery", 232, 46)
  icon("battery", 214, 46, c, 0x000000, w.battery)
  text("small", w.battery < 0 and "--" or w.battery .. "%", 236, 46, c, "left")
  part("time", 205, 200)
  text("clock", clock(w), 205, 200, TIME)
  local half = w.h24 and "" or w.hour < 12 and "  AM" or "  PM"
  part("date", 205, 318)
  text("mid", WDAY[w.wday] .. " " .. w.day .. " " .. MONTH[w.mon] .. half, 205, 318, DATE)
  part("seconds", 205, 368)
  if w.secs then text("mid", string.format("%02d", w.sec), 205, 368, SECS) end
  part("player", 205, 440)
  if w.bluetooth == "connected" then
    rect(45, 408, 100, 64, 32, SIDE) text("mid", "|<", 95, 440, SIGN)
    rect(155, 408, 100, 64, 32, PLAY) text("mid", "II", 205, 440, 0x000000)
    rect(265, 408, 100, 64, 32, SIDE) text("mid", ">|", 315, 440, SIGN)
    key("prev", 0, 401, 150, 101)
    key("play", 150, 401, 110, 101)
    key("next", 260, 401, 150, 101)
  end
end

function preview(w)
  text("dial", clock(w), 0, 0, TIME)
end
