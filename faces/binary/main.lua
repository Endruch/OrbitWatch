local BG, TITLE, TIME, ON, OFF, LABEL, NUMBERS, DATE = color("background", 0x071912), color("title", 0x79FFB5), color("time", 0xBBFFDE), color("bits", 0x50FF92), color("bits.off", 0x193D2B), color("bits.label", 0x86DEAB), color("bits.numbers", 0x6DA489), color("date", 0x79FFB5)
local function two(n) return string.format("%02d",n) end
local function hour(w) return w.h24 and w.hour or (w.hour+11)%12+1 end
local function time(w) return two(hour(w))..":"..two(w.min) end
local function date(w) return ({"SUN","MON","TUE","WED","THU","FRI","SAT"})[w.wday].." "..two(w.day) end
local function power(w) return w.battery<0 and "--" or w.battery.."%" end
local function bg(c) rect(0,0,410,502,0,c) end
function draw(w)
  bg(BG)
  part("title",205,58)
  text("small","B I N A R Y",205,58,TITLE)
  part("time",205,155)
  text("dial",time(w),205,155,TIME)
  part("bits",205,350)
  for i=0,5 do text("small",tostring(1<<(5-i)),79+48*i,246,NUMBERS) end
  for j,n in ipairs({hour(w),w.min,w.secs and w.sec or nil}) do
    local y=244+j*53
    text("small",({"H","M","S"})[j],33,y,LABEL)
    for i=0,5 do rect(60+48*i,y-19,38,38,8,n & (1<<(5-i))~=0 and ON or OFF) end
  end
  part("date",205,461)
  text("small",date(w).."  /  "..power(w),205,461,DATE)
end

function preview(w)
  rect(-78,-94,156,188,28,BG)
  for i=1,6 do rect(i*20-77,38,14,14,3,i%3==0 and ON or OFF) end
  text("mid",time(w),0,0,TIME)
end
