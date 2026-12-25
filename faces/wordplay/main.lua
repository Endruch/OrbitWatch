local function two(n) return string.format("%02d",n) end
local function hour(w) return w.h24 and w.hour or (w.hour+11)%12+1 end
local function time(w) return two(hour(w))..":"..two(w.min) end
local function date(w) return ({"SUN","MON","TUE","WED","THU","FRI","SAT"})[w.wday].." "..two(w.day) end
local function bg(c) rect(0,0,410,502,0,c) end
function draw(w)
  bg(0xFF5825)
  local nums={"ONE","TWO","THREE","FOUR","FIVE","SIX","SEVEN","EIGHT","NINE","TEN","ELEVEN","TWELVE","THIRTEEN","FOURTEEN","FIFTEEN","SIXTEEN","SEVENTEEN","EIGHTEEN","NINETEEN"}
  local h=nums[(w.hour+11)%12+1]
  local a,b="",""
  if w.min==0 then a="O'CLOCK"
  elseif w.min<10 then a="OH" b=nums[w.min]
  elseif w.min<20 then a=nums[w.min]
  else a=({"TWENTY","THIRTY","FORTY","FIFTY"})[w.min//10-1] b=nums[w.min%10] or "" end
  text("small","IT IS",60,77,0x240F11,"left")
  for i,n in ipairs({h,a,b}) do
   local y=i*95+63
   if n~="" then
    rect(43,y-39,width("mid",n)+44,78,8,i==1 and 0x210E15 or 0xFFE2B5)
    text("mid",n,65,y,i==1 and 0xFFFFFF or 0x210E15,"left")
   end
  end
  text("tile",w.hour<12 and "AM" or "PM",335,428,0x220D10)
  text("tile",date(w),65,428,0x220D10,"left")
end

function preview(w)
  rect(-78,-94,156,188,28,0xFF5825)
  text("small","IT IS",0,-48,0x210E15)
  text("mid",time(w),0,0,0x210E15)
end
