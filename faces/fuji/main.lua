local SKY, TIME, SUN, SNOW, MOUNTAIN = color("sky", 0xFFE4C4), color("time", 0x222941), color("sun", 0xF24938), color("snow", 0xFFF7E4), color("mountain", 0x243454)
local WATER, GLOW, DATE = color("water", 0x426889), color("glow", 0xFFC49B), color("date", 0xFFFFFF)
local function two(n) return string.format("%02d",n) end
local function hour(w) return w.h24 and w.hour or (w.hour+11)%12+1 end
local function time(w) return two(hour(w))..":"..two(w.min) end
local function date(w) return ({"SUN","MON","TUE","WED","THU","FRI","SAT"})[w.wday].." "..two(w.day) end
local function bg(c) rect(0,0,410,502,0,c) end
function draw(w)
  bg(SKY)
  part("time",205,100)
  text("dial",time(w),205,100,TIME)
  part("sun",277,252)
  circle(277,252,87,SUN)
  part()
  for i=0,98 do
    local x=151-i*1.67
    rect(x,222+i*1.55,40+i*3.78,3,0,i<22+6*math.sin(i/4) and SNOW or MOUNTAIN)
  end
  for i=0,58 do
    local y=268+math.abs(i-41)*1.7+7*math.sin(i*.6)
    rect(i*4-6,y,5,370-y,0,MOUNTAIN)
  end
  rect(0,358,410,145,0,WATER)
  for i=1,34 do rect(274+19*math.sin(i*7)-i,356+i*4,15+i*1.3,2,1,GLOW) end
  for i=1,15 do rect(12+53*math.sin(i*4),356+i*5,135-i*5,2,1,MOUNTAIN) end
  part("date",205,451)
  text("small",date(w),205,451,DATE)
end

function preview(w)
  rect(-78,-94,156,188,28,SKY)
  circle(38,42,21,SUN) for i=0,29 do rect(-24-i,32+i,12+i*2,2,0,MOUNTAIN) end
  text("mid",time(w),0,0,TIME)
end
