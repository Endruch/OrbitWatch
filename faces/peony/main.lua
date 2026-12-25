local BG, OUTER, MIDDLE, INNER, HEART, DOTS = color("background", 0x330E28), color("flower", 0xFF8399), color("flower.2", 0xD22C62), color("flower.3", 0x961144), color("flower.4", 0x5E103D), color("flower.dots", 0x701441)
local HOUR, MIN, SECS = color("hands.hour", 0xFFE5C3), color("hands.minute", 0xFFFFFF), color("seconds", 0xF9C144)
local function bg(c) rect(0,0,410,502,0,c) end
local function ray(x,y,t,a,b,d,c)
  local u,v=math.sin(t*6.2831853),-math.cos(t*6.2831853)
  line(x+a*u,y+a*v,x+b*u,y+b*v,d,c)
end
local function dot(x,y,t,r,d,c)
  circle(x+r*math.sin(t*6.2831853),y-r*math.cos(t*6.2831853),d,c)
end
local function hands(w,x,y,r,c,m,s)
  part("hands",x,y)
  ray(x,y,(w.hour+w.min/60)/12,-r*.1,r*.54,r*.042,c)
  ray(x,y,w.min/60,-r*.12,r*.82,r*.026,m)
  part("seconds",x,y)
  if w.secs then ray(x,y,w.sec/60,-r*.17,r*.92,1.5,s) end
  part("hands",x,y)
  circle(x,y,r*.06,s)
  part()
end
function draw(w)
  bg(BG)
  part("flower",205,251)
  for i=1,12 do
    dot(205,251,i/12,135,53,OUTER)
    dot(205,251,i/12,158,8,DOTS)
  end
  for i=1,12 do dot(205,251,(i+.5)/12,91,43,MIDDLE) end
  for i=1,12 do dot(205,251,i/12,55,31,INNER) end
  circle(205,251,59,HEART)
  part()
  hands(w,205,251,174,HOUR,MIN,SECS)
end

function preview(w)
  rect(-78,-94,156,188,28,BG)
  for i=1,12 do dot(0,0,i/12,43,18,OUTER) end circle(0,0,40,INNER)
  for i=1,12 do dot(0,0,i/12,64,2,MIN) end
  hands(w,0,0,65,MIN,MIN,SECS)
end
