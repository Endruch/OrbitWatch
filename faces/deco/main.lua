local BG, FRAME, RAYS, MARKS = color("background", 0x072D2D), color("frame", 0xE7C282), color("rays", 0xBA985C), color("marks", 0xE7C282)
local NUMBERS, HOUR, MIN, SECS = color("numbers", 0xE7C282), color("hands.hour", 0xFFEEBB), color("hands.minute", 0xE7C282), color("seconds", 0xF9AD53)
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
  for i=0,3 do
   local x=24+i*11
   rect(x,105-i*14,410-2*x,292+28*i,12,FRAME)
   rect(x+2,107-i*14,406-2*x,288+28*i,10,BG)
  end
  part("rays",205,251)
  for i=-10,10 do
   line(205,170,205+i*11,68+math.abs(i)*5,1,RAYS)
   line(205,332,205+i*11,434-math.abs(i)*5,1,RAYS)
  end
  part("marks",205,251)
  ring(205,251,145,3,MARKS,BG)
  for i=1,12 do ray(205,251,i/12,117,135,2,MARKS) end
  part("numbers",205,251)
  for i,n in ipairs({"III","VI","IX","XII"}) do text("small",n,205+92*math.sin(i*1.5708),251-92*math.cos(i*1.5708),NUMBERS) end
  hands(w,205,251,132,HOUR,MIN,SECS)
end

function preview(w)
  rect(-78,-94,156,188,28,BG)
  ring(0,0,69,2,MARKS,BG)
  for i=1,12 do dot(0,0,i/12,64,2,MARKS) end
  hands(w,0,0,65,MIN,MIN,HOUR)
end
