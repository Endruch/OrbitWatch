local SKY, STARS, LINES, BRIGHT, MARKS = color("sky", 0x091432), color("sky.stars", 0xABBEE9), color("stars.lines", 0x617CB0), color("stars", 0xFFFFFF), color("marks", 0x859ED3)
local HOURS, NORTH, TIME, DATE = color("hours", 0xFFE39A), color("north", 0xFFE39A), color("time", 0xFFEBBE), color("date", 0xD3DFFF)
local function two(n) return string.format("%02d",n) end
local function hour(w) return w.h24 and w.hour or (w.hour+11)%12+1 end
local function time(w) return two(hour(w))..":"..two(w.min) end
local function date(w) return ({"SUN","MON","TUE","WED","THU","FRI","SAT"})[w.wday].." "..two(w.day) end
local function bg(c) rect(0,0,410,502,0,c) end
local function ray(x,y,t,a,b,d,c)
  local u,v=math.sin(t*6.2831853),-math.cos(t*6.2831853)
  line(x+a*u,y+a*v,x+b*u,y+b*v,d,c)
end
function draw(w)
  bg(SKY)
  for i=1,108 do
   circle((i*79)%410,(i*i*13+i*31)%502,i%11==0 and 2 or 1,STARS)
  end
  part("stars",205,290)
  for _,p in ipairs({{44,213,86,158,118,201,152,177,171,114},{213,348,267,379,288,313,354,309,373,246},{40,282,84,299,96,361,166,397}}) do
   for i=1,#p,2 do
    if i>1 then line(p[i-2],p[i-1],p[i],p[i+1],1,LINES) end
   end
   for i=1,#p,2 do circle(p[i],p[i+1],4,BRIGHT) end
  end
  part("marks",205,251)
  for i=1,24 do ray(205,251,i/24,180,188,2,MARKS) end
  part("hours",205,251)
  local a=(w.hour+w.min/60)/24*6.283
  local x,y=205+181*math.sin(a),251-181*math.cos(a)
  for i=1,8 do ray(x,y,i/8,0,i%2==0 and 17 or 8,1.5,HOURS) end
  circle(x,y,5,HOURS == 0xFFE39A and 0xFFF4B9 or HOURS)
  part("north",205,37)
  text("small","N",205,37,NORTH)
  part("time",205,251)
  text("dial",time(w),205,251,TIME)
  part("date",205,458)
  text("small",date(w),205,458,DATE)
end

function preview(w)
  rect(-78,-94,156,188,28,SKY)
  for i=1,36 do circle(i*41%130-65,i*i*13%145-72,1,MARKS) end
  text("mid",time(w),0,0,TIME)
end
