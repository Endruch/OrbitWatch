local BG, PINK, STRIPES, DISC, TIME, BACK = color("background", 0x5325CE), color("circle", 0xFF79BD), color("stripes", 0x2FE9C3), color("disc", 0xFFCF23), color("time", 0xFFFFFF), color("time.back", 0x100A25)
local ZIGZAG, CORNER, DOTS, DATE = color("zigzag", 0xFFCE11), color("corner", 0x2FE9C3), color("dots", 0x19113D), color("date", 0xFFFFFF)
local function two(n) return string.format("%02d",n) end
local function hour(w) return w.h24 and w.hour or (w.hour+11)%12+1 end
local function time(w) return two(hour(w))..":"..two(w.min) end
local function date(w) return ({"SUN","MON","TUE","WED","THU","FRI","SAT"})[w.wday].." "..two(w.day) end
local function bg(c) rect(0,0,410,502,0,c) end
function draw(w)
  bg(BG)
  part("circle",50,51)
  circle(50,51,104,PINK)
  part("stripes",156,64)
  for i=0,6 do line(176+28*i,10,109+28*i,118,6,STRIPES) end
  part("disc",329,154)
  circle(329,154,57,DISC)
  part("time",205,251)
  rect(21,169,368,165,80,BACK)
  text("clock",time(w),205,249,TIME)
  part("zigzag",104,371)
  for i=0,3 do
   line(14+i*45,389,36+i*45,353,7,ZIGZAG)
   line(36+i*45,353,59+i*45,389,7,ZIGZAG)
  end
  part("corner",344,460)
  circle(344,460,100,CORNER)
  part("dots",316,406)
  for i=0,4 do for j=0,3 do circle(260+i*28,358+j*32,5,DOTS) end end
  part("date",147,445)
  text("tile",date(w),147,445,DATE)
end

function preview(w)
  rect(-78,-94,156,188,28,BG)
  circle(-39,-51,27,PINK) circle(39,46,25,CORNER) rect(-70,-22,140,44,22,BACK)
  text("mid",time(w),0,0,TIME)
end
