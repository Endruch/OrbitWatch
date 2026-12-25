local CORONA, MARKS, HOURS, MINUTES, TIME, DATE = color("corona", 0xE6A54E), color("marks", 0xECC594), color("hours", 0xFBB85C), color("minutes", 0xFFFFFF), color("time", 0xFFE4BB), color("date", 0xB59C7A)
local function two(n) return string.format("%02d",n) end
local function hour(w) return w.h24 and w.hour or (w.hour+11)%12+1 end
local function time(w) return two(hour(w))..":"..two(w.min) end
local function date(w) return ({"SUN","MON","TUE","WED","THU","FRI","SAT"})[w.wday].." "..two(w.day) end
local function dot(x,y,t,r,d,c)
  circle(x+r*math.sin(t*6.2831853),y-r*math.cos(t*6.2831853),d,c)
end
function draw(w)
  part("corona",205,251)
  for i=0,20 do
   local k=(i/20)^3
   circle(205,251,200-i*2,math.floor((CORONA>>16)*k)<<16|math.floor((CORONA>>8&255)*k)<<8|math.floor((CORONA&255)*k))
  end
  circle(205,251,156,0)
  part("marks",205,251)
  for i=0,11 do dot(205,251,i/12,140,2,MARKS) end
  part("hours",205,251)
  dot(205,251,(w.hour+w.min/60)/12,141,13,HOURS)
  part("minutes",205,251)
  dot(205,251,w.min/60,164,8,MINUTES)
  part("time",205,238)
  text("dial",time(w),205,238,TIME)
  part("date",205,307)
  text("small",date(w),205,307,DATE)
end

function preview(w)
  rect(-78,-94,156,188,28,0)
  ring(0,0,64,3,CORONA == 0xE6A54E and 0xE2994C or CORONA,0) dot(0,0,w.min/60,64,5,MINUTES)
  text("mid",time(w),0,0,TIME)
end
