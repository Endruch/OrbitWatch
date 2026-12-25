local BG, PANEL, INK, OFF, TITLE, LABEL = color("background", 0x222923), color("panel", 0xA8B68C), color("ink", 0x1D2A1C), color("ink.off", 0x9FAA82), color("title", 0xE9E6CE), color("label", 0xF1AB55)
local function two(n) return string.format("%02d",n) end
local function hour(w) return w.h24 and w.hour or (w.hour+11)%12+1 end
local function time(w) return two(hour(w))..":"..two(w.min) end
local function date(w) return ({"SUN","MON","TUE","WED","THU","FRI","SAT"})[w.wday].." "..two(w.day) end
local function power(w) return w.battery<0 and "--" or w.battery.."%" end
local function bg(c) rect(0,0,410,502,0,c) end
function draw(w)
  bg(BG)
  rect(18,87,374,321,37,PANEL)
  part("title",205,54)
  text("small","O R B I T    /    Q U A R T Z",205,54,TITLE)
  part("date",98,135)
  text("tile",date(w),98,135,INK)
  part("battery",310,135)
  text("tile",power(w),310,135,INK)
  part()
  rect(40,163,330,3,0,INK)
  part("time",206,254)
  local masks={63,6,91,79,102,109,125,7,127,111}
  for i=1,5 do
   if i~=3 then
    local n=tonumber(time(w):sub(i,i))
    local x=44+(i-1)*75-(i>3 and 41 or 0)
    for j,p in ipairs({{8,0,49,10},{55,8,10,56},{55,72,10,56},{8,126,49,10},{0,72,10,56},{0,8,10,56},{8,63,49,10}}) do
     rect(x+p[1],185+p[2],p[3],p[4],4,masks[n+1]&(1<<(j-1))~=0 and INK or OFF)
    end
   end
  end
  circle(205,230,6,INK) circle(205,279,6,INK)
  part("seconds",204,359)
  for i=0,29 do rect(41+i*11,349,8,20,1,w.secs and i*2<=w.sec and INK or OFF) end
  part("label",205,449)
  text("small",w.secs and two(w.sec).." SEC" or "TIME",205,449,LABEL)
end

function preview(w)
  rect(-78,-94,156,188,28,PANEL)
  for i=1,12 do rect(-66+i*10,39,7,10,1,INK) end
  text("mid",time(w),0,0,INK)
end
