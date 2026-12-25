local BG, TITLE, HOUR, HOUR2, MINUTE, MINUTE2 = color("background", 0xFF5825), color("title", 0x240F11), color("words", 0x210E15), color("words.ink", 0xFFFFFF), color("words.2", 0xFFE2B5), color("words.ink2", 0x210E15)
local HALF, DATE = color("half", 0x220D10), color("date", 0x220D10)
local function two(n) return string.format("%02d",n) end
local function hour(w) return w.h24 and w.hour or (w.hour+11)%12+1 end
local function time(w) return two(hour(w))..":"..two(w.min) end
local function date(w) return ({"SUN","MON","TUE","WED","THU","FRI","SAT"})[w.wday].." "..two(w.day) end
local function bg(c) rect(0,0,410,502,0,c) end
function draw(w)
  bg(BG)
  local nums={"ONE","TWO","THREE","FOUR","FIVE","SIX","SEVEN","EIGHT","NINE","TEN","ELEVEN","TWELVE","THIRTEEN","FOURTEEN","FIFTEEN","SIXTEEN","SEVENTEEN","EIGHTEEN","NINETEEN"}
  local h=nums[(w.hour+11)%12+1]
  local a,b="",""
  if w.min==0 then a="O'CLOCK"
  elseif w.min<10 then a="OH" b=nums[w.min]
  elseif w.min<20 then a=nums[w.min]
  else a=({"TWENTY","THIRTY","FORTY","FIFTY"})[w.min//10-1] b=nums[w.min%10] or "" end
  part("title",60,77)
  text("small","IT IS",60,77,TITLE,"left")
  part("words",205,253)
  for i,n in ipairs({h,a,b}) do
   local y=i*95+63
   if n~="" then
    rect(43,y-39,width("mid",n)+44,78,8,i==1 and HOUR or MINUTE)
    text("mid",n,65,y,i==1 and HOUR2 or MINUTE2,"left")
   end
  end
  part("half",335,428)
  text("tile",w.hour<12 and "AM" or "PM",335,428,HALF)
  part("date",65,428)
  text("tile",date(w),65,428,DATE,"left")
end

function preview(w)
  rect(-78,-94,156,188,28,BG)
  text("small","IT IS",0,-48,TITLE == 0x240F11 and 0x210E15 or TITLE)
  text("mid",time(w),0,0,HOUR)
end
