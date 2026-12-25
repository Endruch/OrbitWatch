local BG, HOURS, HOURS2, MINUTES, MINUTES2 = color("background", 0x0B0A16), color("hours", 0xFF397D), color("hours.track", 0x401129), color("minutes", 0xFFB834), color("minutes.track", 0x392A1A)
local SECS, SECS2, TIME, DATE = color("seconds", 0x49EADC), color("seconds.track", 0x103030), color("time", 0xFFFFFF), color("date", 0xBFBCCF)
local function two(n) return string.format("%02d",n) end
local function hour(w) return w.h24 and w.hour or (w.hour+11)%12+1 end
local function time(w) return two(hour(w))..":"..two(w.min) end
local function date(w) return ({"SUN","MON","TUE","WED","THU","FRI","SAT"})[w.wday].." "..two(w.day) end
local function bg(c) rect(0,0,410,502,0,c) end
local function dot(x,y,t,r,d,c)
  circle(x+r*math.sin(t*6.2831853),y-r*math.cos(t*6.2831853),d,c)
end
function draw(w)
  bg(BG)
  for j,v in ipairs({(w.hour%12+w.min/60)/12,w.min/60,w.secs and w.sec/60 or 0}) do
   local r=183-(j-1)*29
   local c=({HOURS,MINUTES,SECS})[j]
   part(({"hours","minutes","seconds"})[j],205,251)
   if j<3 or w.secs then
    ring(205,251,r+11,22,({HOURS2,MINUTES2,SECS2})[j],BG)
    for i=0,math.floor(v*100) do
     local a=i*.06283185
     line(205+r*math.sin(a),251-r*math.cos(a),205+r*math.sin(a+.0628),251-r*math.cos(a+.0628),10,c)
    end
    dot(205,251,v,r,6,0xFFFFFF)
   end
  end
  part("time",205,238)
  text("dial",time(w),205,238,TIME)
  part("date",205,300)
  text("small",date(w),205,300,DATE)
end

function preview(w)
  rect(-78,-94,156,188,28,BG)
  ring(0,0,73,6,HOURS,0) ring(0,0,63,5,SECS,0)
  text("mid",time(w),0,0,TIME)
end
