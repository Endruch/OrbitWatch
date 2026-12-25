local function two(n) return string.format("%02d",n) end
local function hour(w) return w.h24 and w.hour or (w.hour+11)%12+1 end
local function time(w) return two(hour(w))..":"..two(w.min) end
local function date(w) return ({"SUN","MON","TUE","WED","THU","FRI","SAT"})[w.wday].." "..two(w.day) end
local function power(w) return w.battery<0 and "--" or w.battery.."%" end
local function bg(c) rect(0,0,410,502,0,c) end
function draw(w)
  bg(0x222923)
  rect(18,87,374,321,37,0xA8B68C)
  local ink=0x1D2A1C
  text("small","O R B I T    /    Q U A R T Z",205,54,0xE9E6CE)
  text("tile",date(w),98,135,ink)
  text("tile",power(w),310,135,ink)
  rect(40,163,330,3,0,ink)
  local masks={63,6,91,79,102,109,125,7,127,111}
  for i=1,5 do
   if i~=3 then
    local n=tonumber(time(w):sub(i,i))
    local x=44+(i-1)*75-(i>3 and 41 or 0)
    for j,p in ipairs({{8,0,49,10},{55,8,10,56},{55,72,10,56},{8,126,49,10},{0,72,10,56},{0,8,10,56},{8,63,49,10}}) do
     rect(x+p[1],185+p[2],p[3],p[4],4,masks[n+1]&(1<<(j-1))~=0 and ink or 0x9FAA82)
    end
   end
  end
  circle(205,230,6,ink) circle(205,279,6,ink)
  for i=0,29 do rect(41+i*11,349,8,20,1,w.secs and i*2<=w.sec and ink or 0x909C74) end
  text("small",w.secs and two(w.sec).." SEC" or "TIME",205,449,0xF1AB55)
end

function preview(w)
  rect(-78,-94,156,188,28,0xA8B68C)
  for i=1,12 do rect(-66+i*10,39,7,10,1,0x1D2A1C) end
  text("mid",time(w),0,0,0x1D2A1C)
end
