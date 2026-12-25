local function two(n) return string.format("%02d",n) end
local function hour(w) return w.h24 and w.hour or (w.hour+11)%12+1 end
local function time(w) return two(hour(w))..":"..two(w.min) end
local function date(w) return ({"SUN","MON","TUE","WED","THU","FRI","SAT"})[w.wday].." "..two(w.day) end
local function bg(c) rect(0,0,410,502,0,c) end
function draw(w)
  bg(0xDBE4D7)
  circle(121,214,54,0xFFF7D9)
  text("dial",time(w),205,96,0x183D36)
  for j,c in ipairs({0x9EB9A8,0x628D7E,0x2C6257,0x103D38}) do
   for i=0,41 do
    local y=207+53*j+28*math.sin(i*.13+j*2)
    rect(i*10,y,10,502-y,0,c)
    if i%3==0 then
     local h=22+j*(9+6*math.sin(i*5+j))
     line(i*10,y-h,i*10,y+8,2,c)
     for k=1,2 do
      local a=i*10
      line(a,y-h*k*.44,a-4-j*2,y-h*k*.44+h*.54,j+1,c)
      line(a,y-h*k*.44,a+4+j*2,y-h*k*.44+h*.54,j+1,c)
     end
    end
   end
  end
  text("tile",date(w),205,450,0xE0ECD5)
end

function preview(w)
  rect(-78,-94,156,188,28,0xDBE4D7)
  for i=0,12 do rect(-68+i*10,34+9*math.sin(i*.5),11,40,0,0x2C6257) end
  text("mid",time(w),0,0,0x183D36)
end
