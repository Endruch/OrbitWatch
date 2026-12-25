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
  bg(0x072D2D)
  local gold=0xE7C282
  for i=0,3 do
   local x=24+i*11
   rect(x,105-i*14,410-2*x,292+28*i,12,gold)
   rect(x+2,107-i*14,406-2*x,288+28*i,10,0x072D2D)
  end
  for i=-10,10 do
   line(205,170,205+i*11,68+math.abs(i)*5,1,0xBA985C)
   line(205,332,205+i*11,434-math.abs(i)*5,1,0xBA985C)
  end
  ring(205,251,145,3,gold,0x072D2D)
  for i=1,12 do ray(205,251,i/12,117,135,2,gold) end
  for i,n in ipairs({"III","VI","IX","XII"}) do text("small",n,205+92*math.sin(i*1.5708),251-92*math.cos(i*1.5708),gold) end
  hands(w,205,251,132,0xFFEEBB,gold,0xF9AD53)
end

function preview(w)
  rect(-78,-94,156,188,28,0x072D2D)
  ring(0,0,69,2,0xE7C282,0x072D2D)
  for i=1,12 do dot(0,0,i/12,64,2,0xE7C282) end
  hands(w,0,0,65,0xE7C282,0xE7C282,0xFFEEBB)
end
