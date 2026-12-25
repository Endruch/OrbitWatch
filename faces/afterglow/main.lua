local SKY, STARS, SUN, TIME = color("sky", 0x190D40), color("stars", 0xAA9DE1), color("sun", 0xFFBE26), color("time", 0xFFF7FC)
local HILLS, GROUND, GRID, GRID2, DATE, BACK = color("hills", 0x351166), color("ground", 0x120B29), color("grid", 0x9B42F7), color("grid.2", 0xDF41EF), color("date", 0xFF97E6), color("date.back", 0x190D40)
local function two(n) return string.format("%02d",n) end
local function hour(w) return w.h24 and w.hour or (w.hour+11)%12+1 end
local function time(w) return two(hour(w))..":"..two(w.min) end
local function date(w) return ({"SUN","MON","TUE","WED","THU","FRI","SAT"})[w.wday].." "..two(w.day) end
local function bg(c) rect(0,0,410,502,0,c) end
local function sun(i)
  local r, g, b = SUN >> 16, (SUN >> 8 & 255) - i, (SUN & 255) + math.floor(i * 1.2)
  return r << 16 | math.max(0, g) << 8 | math.min(255, b)
end
function draw(w)
  bg(SKY)
  for i=1,36 do circle((i*133)%410,(i*i*23)%235,i%3==0 and 2 or 1,STARS) end
  part("sun",205,270)
  for i=0,100 do
   local d=math.sqrt(10000-(i*2-100)^2)
   if i<45 or i%8<5 then rect(205-d,188+i*1.65,2*d,3,0,sun(i)) end
  end
  part("time",205,109)
  text("clock",time(w),205,109,TIME)
  part()
  for i=0,81 do
   local h=math.max(2,math.abs(41-i)*2.7+13*math.sin(i*.42)+7*math.sin(i*.95))
   rect(i*5,337-h,5,h+2,0,HILLS)
  end
  rect(0,338,410,164,0,GROUND)
  for i=-8,8 do line(205+i*16,338,205+i*76,502,1,GRID) end
  for i=0,8 do rect(0,338+i*i*2.4,410,2,0,GRID2) end
  part("date",205,410)
  rect(134,385,142,49,24,BACK)
  text("small",date(w),205,410,DATE)
end

function preview(w)
  rect(-78,-94,156,188,28,SKY)
  circle(0,41,26,SUN == 0xFFBE26 and 0xFF7755 or SUN) for i=1,4 do rect(-44,34+i*7,88,3,0,SKY) end
  text("mid",time(w),0,0,TIME)
end
