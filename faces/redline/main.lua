local BG, MARKS, RED, NUMBERS, NEEDLE = color("background", 0x101214), color("marks", 0xE6E8E7), color("marks.red", 0xFF4027), color("marks.numbers", 0xFFFFFF), color("minutes", 0xFF4323)
local LABEL, TIME, BAT, OFF = color("label", 0xB4BBBF), color("time", 0xFFFFFF), color("battery", 0xFF4323), color("battery.off", 0x414448)
local function two(n) return string.format("%02d",n) end
local function hour(w) return w.h24 and w.hour or (w.hour+11)%12+1 end
local function time(w) return two(hour(w))..":"..two(w.min) end
local function bg(c) rect(0,0,410,502,0,c) end
local function ray(x,y,t,a,b,d,c)
  local u,v=math.sin(t*6.2831853),-math.cos(t*6.2831853)
  line(x+a*u,y+a*v,x+b*u,y+b*v,d,c)
end
local function dot(x,y,t,r,d,c)
  circle(x+r*math.sin(t*6.2831853),y-r*math.cos(t*6.2831853),d,c)
end
function draw(w)
  bg(BG)
  part("marks",205,236)
  for i=0,60 do
    local t=(i-30)/80
    ray(205,236,t,i%5==0 and 149 or 168,184,i%5==0 and 4 or 2,i>=48 and RED or MARKS)
    if i%10==0 then text("tile",two(i),205+125*math.sin(t*6.283),236-125*math.cos(t*6.283),NUMBERS) end
  end
  part("minutes",205,236)
  ray(205,236,(w.min-30)/80,-29,153,4,NEEDLE)
  ring(205,236,20,5,NEEDLE,BG == 0x101214 and 0x111111 or BG)
  part("label",205,300)
  text("small","MIN",205,300,LABEL)
  part("time",205,392)
  text("dial",time(w),205,392,TIME)
  part("battery",205,460)
  for i=0,7 do rect(135+i*18,457,14,7,1,i<math.floor(w.battery*.08+.5) and BAT or OFF) end
end

function preview(w)
  rect(-78,-94,156,188,28,BG)
  for i=1,42 do ray(0,0,(i-21)/56,50,60,1,i>34 and RED or MARKS) end
  for i=1,12 do dot(0,0,i/12,64,2,MARKS) end
  ray(0,0,(w.min-30)/80,0,55,2,NEEDLE) text("small",time(w),0,36,TIME)
end
