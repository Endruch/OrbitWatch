local BG, LABEL, HOURS, MINUTES, INK, NEAR, FAR = color("background", 0x16191F), color("label", 0xACB4C2), color("hours", 0xC3FF58), color("minutes", 0xFFFFFF), color("numbers", 0x101218), color("numbers.2", 0x929AA4), color("numbers.3", 0x545961)
local MARKS, COLON, DATE = color("marks", 0x8791A0), color("marks.colon", 0xFFFFFF), color("date", 0xC3FF58)
local function two(n) return string.format("%02d",n) end
local function hour(w) return w.h24 and w.hour or (w.hour+11)%12+1 end
local function time(w) return two(hour(w))..":"..two(w.min) end
local function date(w) return ({"SUN","MON","TUE","WED","THU","FRI","SAT"})[w.wday].." "..two(w.day) end
local function bg(c) rect(0,0,410,502,0,c) end
function draw(w)
  bg(BG)
  part("label",205,50)
  text("small","HRS",113,50,LABEL)
  text("small","MIN",297,50,LABEL)
  for j=1,2 do
   local x=113+(j-1)*184
   part(j==1 and "hours" or "minutes",x,251)
   for i=-2,2 do
    local n=j==1 and (w.h24 and (w.hour+i)%24 or (w.hour+i-1)%12+1) or (w.min+i)%60
    local y=251+i*81
    if i==0 then rect(x-82,y-46,164,92,14,j==1 and HOURS or MINUTES) end
    text(i==0 and "big" or "mid",two(n),x,y,i==0 and INK or math.abs(i)==1 and NEAR or FAR)
   end
  end
  part("marks",205,251)
  for i=-19,19 do
   if math.abs(i)>5 then rect(205-(i%4==0 and 14 or 6),250+i*10,i%4==0 and 28 or 12,2,0,MARKS) end
  end
  circle(205,239,4,COLON) circle(205,263,4,COLON)
  part("date",205,452)
  text("small",date(w),205,452,DATE)
end

function preview(w)
  rect(-78,-94,156,188,28,BG)
  rect(-70,-24,140,48,8,HOURS) text("small",two((w.min+1)%60),36,54,NEAR == 0x929AA4 and 0x888888 or NEAR)
  text("mid",time(w),0,0,INK == 0x101218 and 0x16191F or INK)
end
