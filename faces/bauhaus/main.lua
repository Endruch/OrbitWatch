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
  bg(0xF6EBD4)
  circle(205,125,81,0xEF4125)
  rect(53,251,151,151,0,0x1848B7)
  circle(286,335,72,0xFFBD12)
  for i=1,12 do ray(205,251,i/12,177,192,4,0x181716) end
  hands(w,205,251,190,0x161514,0x161514,0x181818)
  circle(205,251,5,0xF6EBD4)
end

function preview(w)
  rect(-78,-94,156,188,28,0xF6EBD4)
  circle(0,-39,26,0xEF4125) rect(-48,0,48,48,0,0x1848B7) circle(27,27,22,0xFFBD12)
  for i=1,12 do dot(0,0,i/12,64,2,0x111111) end
  hands(w,0,0,65,0x111111,0x111111,0x111111)
end
