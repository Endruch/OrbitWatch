local function two(n) return string.format("%02d",n) end
local function hour(w) return w.h24 and w.hour or (w.hour+11)%12+1 end
local function time(w) return two(hour(w))..":"..two(w.min) end
local function date(w) return ({"SUN","MON","TUE","WED","THU","FRI","SAT"})[w.wday].." "..two(w.day) end
local function bg(c) rect(0,0,410,502,0,c) end
function draw(w)
  bg(0x5325CE)
  circle(50,51,104,0xFF79BD)
  for i=0,6 do line(176+28*i,10,109+28*i,118,6,0x2FE9C3) end
  circle(329,154,57,0xFFCF23)
  rect(21,169,368,165,80,0x100A25)
  text("clock",time(w),205,249,0xFFFFFF)
  for i=0,3 do
   line(14+i*45,389,36+i*45,353,7,0xFFCE11)
   line(36+i*45,353,59+i*45,389,7,0xFFCE11)
  end
  circle(344,460,100,0x2FE9C3)
  for i=0,4 do for j=0,3 do circle(260+i*28,358+j*32,5,0x19113D) end end
  text("tile",date(w),147,445,0xFFFFFF)
end

function preview(w)
  rect(-78,-94,156,188,28,0x5325CE)
  circle(-39,-51,27,0xFF79BD) circle(39,46,25,0x2FE9C3) rect(-70,-22,140,44,22,0x100A25)
  text("mid",time(w),0,0,0xFFFFFF)
end
