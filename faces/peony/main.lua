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
  bg(0x330E28)
  for i=1,12 do
    dot(205,251,i/12,135,53,0xFF8399)
    dot(205,251,i/12,158,8,0x701441)
  end
  for i=1,12 do dot(205,251,(i+.5)/12,91,43,0xD22C62) end
  for i=1,12 do dot(205,251,i/12,55,31,0x961144) end
  circle(205,251,59,0x5E103D)
  hands(w,205,251,174,0xFFE5C3,0xFFFFFF,0xF9C144)
end

function preview(w)
  rect(-78,-94,156,188,28,0x330E28)
  for i=1,12 do dot(0,0,i/12,43,18,0xFF8399) end circle(0,0,40,0x961144)
  for i=1,12 do dot(0,0,i/12,64,2,0xFFFFFF) end
  hands(w,0,0,65,0xFFFFFF,0xFFFFFF,0xF9C144)
end
