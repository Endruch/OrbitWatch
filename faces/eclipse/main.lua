local function two(n) return string.format("%02d",n) end
local function hour(w) return w.h24 and w.hour or (w.hour+11)%12+1 end
local function time(w) return two(hour(w))..":"..two(w.min) end
local function date(w) return ({"SUN","MON","TUE","WED","THU","FRI","SAT"})[w.wday].." "..two(w.day) end
local function dot(x,y,t,r,d,c)
  circle(x+r*math.sin(t*6.2831853),y-r*math.cos(t*6.2831853),d,c)
end
function draw(w)
  for i=0,20 do
   local k=math.floor(230*(i/20)^3)
   circle(205,251,200-i*2,(k<<16)+(math.floor(k*.72)<<8)+math.floor(k*.34))
  end
  circle(205,251,156,0)
  for i=0,11 do dot(205,251,i/12,140,2,0xECC594) end
  dot(205,251,(w.hour+w.min/60)/12,141,13,0xFBB85C)
  dot(205,251,w.min/60,164,8,0xFFFFFF)
  text("dial",time(w),205,238,0xFFE4BB)
  text("small",date(w),205,307,0xB59C7A)
end

function preview(w)
  rect(-78,-94,156,188,28,0)
  ring(0,0,64,3,0xE2994C,0) dot(0,0,w.min/60,64,5,0xFFFFFF)
  text("mid",time(w),0,0,0xFFE4BB)
end
