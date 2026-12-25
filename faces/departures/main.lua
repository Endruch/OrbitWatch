local PANEL, HINGE, HOURS, MINUTES, DATE = color("panel", 0x252729), color("panel.hinge", 0x555657), color("hours", 0xFFF4DA), color("minutes", 0xFFC343), color("date", 0xC4C3BC)
local function two(n) return string.format("%02d",n) end
local function hour(w) return w.h24 and w.hour or (w.hour+11)%12+1 end
local function date(w) return ({"SUN","MON","TUE","WED","THU","FRI","SAT"})[w.wday].." "..two(w.day) end
function draw(w)
  local y=0
  for _,n in ipairs({hour(w),w.min}) do
    part(y==0 and "hours" or "minutes",205,141+y)
    rect(24,36+y,362,209,27,PANEL)
    text("clock",two(n),205,141+y,y==0 and HOURS or MINUTES)
    rect(24,139+y,362,5,0,0)
    for _,x in ipairs({32,366}) do rect(x,122+y,12,37,4,HINGE) end
    y=y+217
  end
  part("date",205,483)
  text("small",date(w),205,483,DATE)
end

function preview(w)
  for i=0,1 do rect(-70,-85+i*87,140,83,10,PANEL) text("dial",two(i==0 and hour(w) or w.min),0,-44+i*87,i==0 and HOURS or MINUTES) rect(-70,-45+i*87,140,2,0,0) end
end
