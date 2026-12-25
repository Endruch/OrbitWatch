local SKY, SUN, TIME, SAIL, BOAT, DATE = color("sky", 0x97E1E0), color("sun", 0xFF7144), color("time", 0x003E56), color("boat.sail", 0xFFFAE7), color("boat", 0x132D4E), color("date", 0xBDFBFA)
local WATER = {color("water", 0x22B6C4), color("water.2", 0x008899), color("water.3", 0x07567B), color("water.4", 0x0F325B)}
local function two(n) return string.format("%02d",n) end
local function hour(w) return w.h24 and w.hour or (w.hour+11)%12+1 end
local function time(w) return two(hour(w))..":"..two(w.min) end
local function date(w) return ({"SUN","MON","TUE","WED","THU","FRI","SAT"})[w.wday].." "..two(w.day) end
local function bg(c) rect(0,0,410,502,0,c) end
function draw(w)
  bg(SKY)
  part("sun",307,249)
  circle(307,249,53,SUN)
  part("time",205,117)
  text("clock",time(w),205,117,TIME)
  local x=62+4.7*w.min
  part("boat",x,280)
  for i=0,30 do rect(x-i,218+i*2,1.5*i+1,3,0,SAIL) end
  rect(x-35,280,66,16,8,BOAT)
  part()
  for j,c in ipairs(WATER) do
   rect(0,265+j*39,410,120,0,c)
   for i=0,21 do circle(i*20,267+j*39+14*math.sin(i*.43+j+w.min*.1),25,c) end
  end
  part("date",205,444)
  text("tile",date(w),205,444,DATE)
end

function preview(w)
  rect(-78,-94,156,188,28,SKY)
  circle(31,39,19,SUN) for i=0,6 do circle(-60+20*i,59,14,WATER[3]) end
  text("mid",time(w),0,0,TIME)
end
