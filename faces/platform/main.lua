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
  bg(0xFAF9F3)
  for i=1,60 do ray(205,251,i/60,i%5==0 and 142 or 173,187,i%5==0 and 7 or 2,0x181D20) end
  text("small","O R B I T",205,154,0x222222)
  rect(167,323,76,48,5,0x202326)
  text("tile",two(w.day),205,347,0xFFFFFF)
  ray(205,251,(w.hour+w.min/60)/12,-24,104,12,0x161719)
  ray(205,251,w.min/60,-28,146,8,0x161719)
  if w.secs then ray(205,251,w.sec/60,-42,144,3,0xEB281B) dot(205,251,w.sec/60,140,14,0xEB281B) end
  circle(205,251,13,0xE72C19)
end

function preview(w)
  rect(-78,-94,156,188,28,0xFAF9F3)
  for i=1,12 do ray(0,0,i/12,50,65,3,0x161719) end
  for i=1,12 do dot(0,0,i/12,64,2,0x111111) end
  hands(w,0,0,65,0x111111,0x111111,0xEB281B)
end
