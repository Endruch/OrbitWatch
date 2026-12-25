local function two(n) return string.format("%02d",n) end
local function hour(w) return w.h24 and w.hour or (w.hour+11)%12+1 end
local function time(w) return two(hour(w))..":"..two(w.min) end
local function date(w) return ({"SUN","MON","TUE","WED","THU","FRI","SAT"})[w.wday].." "..two(w.day) end
local function power(w) return w.battery<0 and "--" or w.battery.."%" end
local function bg(c) rect(0,0,410,502,0,c) end
function draw(w)
  bg(0x071912)
  text("small","B I N A R Y",205,58,0x79FFB5)
  text("dial",time(w),205,155,0xBBFFDE)
  for i=0,5 do text("small",tostring(1<<(5-i)),79+48*i,246,0x6DA489) end
  for j,n in ipairs({hour(w),w.min,w.secs and w.sec or nil}) do
    local y=244+j*53
    text("small",({"H","M","S"})[j],33,y,0x86DEAB)
    for i=0,5 do rect(60+48*i,y-19,38,38,8,n & (1<<(5-i))~=0 and 0x50FF92 or 0x193D2B) end
  end
  text("small",date(w).."  /  "..power(w),205,461,0x79FFB5)
end

function preview(w)
  rect(-78,-94,156,188,28,0x071912)
  for i=1,6 do rect(i*20-77,38,14,14,3,i%3==0 and 0x50FF92 or 0x193D2B) end
  text("mid",time(w),0,0,0xBBFFDE)
end
