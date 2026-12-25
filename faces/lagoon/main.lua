local function two(n) return string.format("%02d",n) end
local function hour(w) return w.h24 and w.hour or (w.hour+11)%12+1 end
local function time(w) return two(hour(w))..":"..two(w.min) end
local function date(w) return ({"SUN","MON","TUE","WED","THU","FRI","SAT"})[w.wday].." "..two(w.day) end
local function bg(c) rect(0,0,410,502,0,c) end
function draw(w)
  bg(0x97E1E0)
  circle(307,249,53,0xFF7144)
  text("clock",time(w),205,117,0x003E56)
  local x=62+4.7*w.min
  for i=0,30 do rect(x-i,218+i*2,1.5*i+1,3,0,0xFFFAE7) end
  rect(x-35,280,66,16,8,0x132D4E)
  for j,c in ipairs({0x22B6C4,0x008899,0x07567B,0x0F325B}) do
   rect(0,265+j*39,410,120,0,c)
   for i=0,21 do circle(i*20,267+j*39+14*math.sin(i*.43+j+w.min*.1),25,c) end
  end
  text("tile",date(w),205,444,0xBDFBFA)
end

function preview(w)
  rect(-78,-94,156,188,28,0x97E1E0)
  circle(31,39,19,0xFF7144) for i=0,6 do circle(-60+20*i,59,14,0x07567B) end
  text("mid",time(w),0,0,0x003E56)
end
