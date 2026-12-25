local function two(n) return string.format("%02d",n) end
local function hour(w) return w.h24 and w.hour or (w.hour+11)%12+1 end
local function date(w) return ({"SUN","MON","TUE","WED","THU","FRI","SAT"})[w.wday].." "..two(w.day) end
function draw(w)
  local y=0
  for _,n in ipairs({hour(w),w.min}) do
    rect(24,36+y,362,209,27,0x252729)
    text("clock",two(n),205,141+y,y==0 and 0xFFF4DA or 0xFFC343)
    rect(24,139+y,362,5,0,0)
    for _,x in ipairs({32,366}) do rect(x,122+y,12,37,4,0x555657) end
    y=y+217
  end
  text("small",date(w),205,483,0xC4C3BC)
end

function preview(w)
  for i=0,1 do rect(-70,-85+i*87,140,83,10,0x282828) text("dial",two(i==0 and hour(w) or w.min),0,-44+i*87,i==0 and 0xFFFFFF or 0xFFC343) rect(-70,-45+i*87,140,2,0,0) end
end
