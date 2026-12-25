local function two(n) return string.format("%02d",n) end
local function hour(w) return w.h24 and w.hour or (w.hour+11)%12+1 end
local function time(w) return two(hour(w))..":"..two(w.min) end
local function date(w) return ({"SUN","MON","TUE","WED","THU","FRI","SAT"})[w.wday].." "..two(w.day) end
local function bg(c) rect(0,0,410,502,0,c) end
local function dot(x,y,t,r,d,c)
  circle(x+r*math.sin(t*6.2831853),y-r*math.cos(t*6.2831853),d,c)
end
function draw(w)
  bg(0x0B0A16)
  for j,v in ipairs({(w.hour%12+w.min/60)/12,w.min/60,w.secs and w.sec/60 or 0}) do
   local r=183-(j-1)*29
   local c=({0xFF397D,0xFFB834,0x49EADC})[j]
   if j<3 or w.secs then
    ring(205,251,r+11,22,({0x401129,0x392A1A,0x103030})[j],0x0B0A16)
    for i=0,math.floor(v*100) do
     local a=i*.06283185
     line(205+r*math.sin(a),251-r*math.cos(a),205+r*math.sin(a+.0628),251-r*math.cos(a+.0628),10,c)
    end
    dot(205,251,v,r,6,0xFFFFFF)
   end
  end
  text("dial",time(w),205,238,0xFFFFFF)
  text("small",date(w),205,300,0xBFBCCF)
end

function preview(w)
  rect(-78,-94,156,188,28,0x0B0A16)
  ring(0,0,73,6,0xFF397D,0) ring(0,0,63,5,0x49EADC,0)
  text("mid",time(w),0,0,0xFFFFFF)
end
