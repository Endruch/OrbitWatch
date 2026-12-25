local BG, RED, BLUE, YELLOW = color("background", 0xF6EBD4), color("circle", 0xEF4125), color("square", 0x1848B7), color("disc", 0xFFBD12)
local MARKS, HANDS, SECS = color("marks", 0x181716), color("hands", 0x161514), color("seconds", 0x181818)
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
  part("circle",205,125)
  circle(205,125,81,RED)
  part("square",128,326)
  rect(53,251,151,151,0,BLUE)
  part("disc",286,335)
  circle(286,335,72,YELLOW)
  part("marks",205,251)
  for i=1,12 do ray(205,251,i/12,177,192,4,MARKS) end
  part()
  hands(w,205,251,190,HANDS,HANDS,SECS)
  part("hands",205,251)
  circle(205,251,5,BG)
end

function preview(w)
  rect(-78,-94,156,188,28,BG)
  circle(0,-39,26,RED) rect(-48,0,48,48,0,BLUE) circle(27,27,22,YELLOW)
  for i=1,12 do dot(0,0,i/12,64,2,MARKS) end
  hands(w,0,0,65,HANDS,HANDS,SECS)
end
