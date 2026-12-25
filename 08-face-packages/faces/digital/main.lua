-- Digital: the time in large digits, the date, the phone's player keys while it is connected
local INK, DIM, ACC, OFFC, PANE, OK = 0xFFFFFF, 0x8A8F98, 0x4C8DFF, 0x3A3C42, 0x1C1E22, 0x34C759
local WDAY = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"}
local MONTH = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"}
local BT = {connected = ACC, on = DIM, off = OFFC}

local function clock(w)
  if w.h24 then return string.format("%02d:%02d", w.hour, w.min) end
  return string.format("%d:%02d", (w.hour + 11) % 12 + 1, w.min)
end

function draw(w)
  local c = w.charging and OK or DIM
  icon("bluetooth", 170, 46, BT[w.bluetooth])
  icon("battery", 214, 46, c, 0x000000, w.battery)
  text("small", w.battery < 0 and "--" or w.battery .. "%", 236, 46, c, "left")
  text("clock", clock(w), 205, 200, INK)
  local half = w.h24 and "" or w.hour < 12 and "  AM" or "  PM"
  text("mid", WDAY[w.wday] .. " " .. w.day .. " " .. MONTH[w.mon] .. half, 205, 318, DIM)
  if w.secs then text("mid", string.format("%02d", w.sec), 205, 368, ACC) end
  if w.bluetooth == "connected" then
    rect(45, 408, 100, 64, 32, PANE) text("mid", "|<", 95, 440, INK)
    rect(155, 408, 100, 64, 32, ACC) text("mid", "II", 205, 440, 0x000000)
    rect(265, 408, 100, 64, 32, PANE) text("mid", ">|", 315, 440, INK)
    key("prev", 0, 401, 150, 101)
    key("play", 150, 401, 110, 101)
    key("next", 260, 401, 150, 101)
  end
end

function preview(w)
  text("dial", clock(w), 0, 0, INK)
end
