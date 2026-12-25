local BG, MARKS, TITLE, DATE, BACK = color("background", 0xFAF9F3), color("marks", 0x181D20), color("title", 0x222222), color("date", 0xFFFFFF), color("date.back", 0x202326)
local HANDS, HUB, SECS = color("hands", 0x161719), color("hands.hub", 0xE72C19), color("seconds", 0xEB281B)
local function two(n) return string.format("%02d",n) end
local function bg(c) rect(0,0,410,502,0,c) end
local function ray(x,y,t,a,b,d,c)
  local u,v=math.sin(t*6.2831853),-math.cos(t*6.2831853)
  line(x+a*u,y+a*v,x+b*u,y+b*v,d,c)
end
local function dot(x,y,t,r,d,c)
  circle(x+r*math.sin(t*6.2831853),y-r*math.cos(t*6.2831853),d,c)
end
local function hands(w,x,y,r,c,m,s)
  ray(x,y,(w.hour+w.min/60)/12,-r*.1,r*.54,r*.042,c)
  ray(x,y,w.min/60,-r*.12,r*.82,r*.026,m)
  if w.secs then ray(x,y,w.sec/60,-r*.17,r*.92,1.5,s) end
  circle(x,y,r*.06,s)
end
function draw(w)
  bg(BG)
  part("marks",205,251)
  for i=1,60 do ray(205,251,i/60,i%5==0 and 142 or 173,187,i%5==0 and 7 or 2,MARKS) end
  part("title",205,154)
  text("small","O R B I T",205,154,TITLE)
  part("date",205,347)
  rect(167,323,76,48,5,BACK)
  text("tile",two(w.day),205,347,DATE)
  part("hands",205,251)
  ray(205,251,(w.hour+w.min/60)/12,-24,104,12,HANDS)
  ray(205,251,w.min/60,-28,146,8,HANDS)
  part("seconds",205,251)
  if w.secs then ray(205,251,w.sec/60,-42,144,3,SECS) dot(205,251,w.sec/60,140,14,SECS) end
  part("hands",205,251)
  circle(205,251,13,HUB)
end

function preview(w)
  rect(-78,-94,156,188,28,BG)
  for i=1,12 do ray(0,0,i/12,50,65,3,MARKS) end
  for i=1,12 do dot(0,0,i/12,64,2,MARKS) end
  hands(w,0,0,65,HANDS,HANDS,SECS)
end
