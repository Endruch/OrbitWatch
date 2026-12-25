local function two(n) return string.format("%02d",n) end
local function hour(w) return w.h24 and w.hour or (w.hour+11)%12+1 end
local function time(w) return two(hour(w))..":"..two(w.min) end
local function date(w) return ({"SUN","MON","TUE","WED","THU","FRI","SAT"})[w.wday].." "..two(w.day) end
local function bg(c) rect(0,0,410,502,0,c) end
local function dot(x,y,t,r,d,c)
  circle(x+r*math.sin(t*6.2831853),y-r*math.cos(t*6.2831853),d,c)
end
function draw(w)
  bg(0xB397FF)
  text("small",date(w),205,56,0x291750)
  for _,x in ipairs({132,278}) do
   rect(x-66,108,132,164,66,0xFFFBEA)
   if w.secs and w.sec%10==9 then rect(x-43,186,86,10,5,0x241443)
   else
    dot(x,190,w.min/60,20,40,0x241443)
    dot(x-13,179,w.min/60,20,9,0xFFFFFF)
   end
  end
  for i=-10,10 do dot(205,236,.5+i/100,68,6,0x241443) end
  for _,x in ipairs({89,321}) do rect(x-23,284,46,18,9,0xFF799B) end
  text("clock",time(w),205,391,0x241443)
end

function preview(w)
  rect(-78,-94,156,188,28,0xB397FF)
  for _,x in ipairs({-30,30}) do circle(x,-48,24,0xFFFBEA) circle(x+4,-46,14,0x241443) end
  text("mid",time(w),0,0,0x241443)
end
