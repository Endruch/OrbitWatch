local HOURS, MINUTES, OFF = color("hours", 0xDFFF54), color("minutes", 0xEEFCFF), color("off", 0x1D231E)
local function two(n) return string.format("%02d",n) end
local function hour(w) return w.h24 and w.hour or (w.hour+11)%12+1 end
local function time(w) return two(hour(w))..":"..two(w.min) end
function draw(w)
  local bits={31599,11415,29671,29647,23497,31183,31215,29257,31727,31695}
  for j,n in ipairs({hour(w),w.min}) do
   part(j==1 and "hours" or "minutes",205,152+(j-1)*204)
   for k=0,1 do
    local glyph=bits[(k==0 and n//10 or n%10)+1]
    for i=0,14 do
     local lit=glyph&(1<<(14-i))~=0
     circle(91+k*152+i%3*38,76+(j-1)*204+i//3*38,16,lit and (j==1 and HOURS or MINUTES) or OFF)
    end
   end
  end
end

function preview(w)
  rect(-78,-94,156,188,28,0)
  for i=0,6 do circle(-48+i*16,40,5,MINUTES) end
  text("mid",time(w),0,0,HOURS)
end
