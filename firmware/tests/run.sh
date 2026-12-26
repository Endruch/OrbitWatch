#!/bin/sh
cd "$(dirname "$0")" || exit 1
R=../..; W=../OrbitWatch; O=out; mkdir -p $O/lua $O/lua2 $O/pk $O/sketch
CF="-g -O1 -fsanitize=address,undefined -fno-sanitize-recover=undefined -w"
for f in $W/src/lua/*.c; do
  n=$(basename "$f" .c).o
  [ "$O/lua/$n" -nt "$f" ] && [ "$O/lua/$n" -nt $W/src/lua/luaconf.h ] || clang $CF -DLUAI_ASSERT -c "$f" -o "$O/lua/$n" &
  [ "$O/lua2/$n" -nt "$f" ] && [ "$O/lua2/$n" -nt $W/src/lua/luaconf.h ] || clang -Os -w -c "$f" -o "$O/lua2/$n" &
done; wait
for f in faces/digital faces/dial faces/orbit faces/afterglow faces/bauhaus faces/fuji faces/matrix faces/redline faces/eclipse faces/blank apps/stopwatch apps/batterylog apps/music $(cd $R; ls -d themes/*/manifest.json firmware/tests/themes/*/manifest.json); do f=${f%/manifest.json}; python3 $R/tools/orbit.py pack $R/$f -o $O/pk/$(basename $f).owp >/dev/null || exit 1; done
for f in t1 t2 t3 broken; do
  mkdir -p $O/pk/$f
  echo "{\"id\": \"$f\", \"name\": \"Test face $f WWW\", \"version\": 1, \"type\": \"face\", \"engine\": 1}" > $O/pk/$f/manifest.json
  echo "local n = 0 function draw(w) n = n + 1 if '$f' == 'broken' and n > 1 then error('late') end text('mid', '$f', 205, 251, 0xFFFFFF) end function preview(w) text('mid', '$f', 0, 0, 0xFFFFFF) end" > $O/pk/$f/main.lua
  python3 $R/tools/orbit.py pack $O/pk/$f -o $O/pk/$f.owp >/dev/null || exit 1
done
rm -rf $O/sketch && cp -R $W $O/sketch && cp stub/*.h $O/sketch/src/link/ || exit 1
CPP="clang++ -std=gnu++20 $CF -DORBIT_HOST -Iinc -I. -I$O/sketch"
P=
for t in store ui haptics watch; do $CPP $t.cpp $O/lua/*.o -o $O/$t & P="$P $!"; done
for t in calls clock aod style theme lang notes skin list free live cardlog player; do $CPP $t.cpp $O/lua/*.o -o $O/$t & P="$P $!"; done
clang++ -std=gnu++20 $CF -DORBIT_HOST -Iinc -Ible -I. pairing.cpp -o $O/pairing & P="$P $!"
clang++ -std=gnu++20 $CF -DORBIT_HOST -Iinc -I. touch.cpp -o $O/touch & P="$P $!"
clang++ -std=gnu++20 $CF -DORBIT_HOST -Iinc -I. drain.cpp -o $O/drain & P="$P $!"
clang++ -std=gnu++20 -Os -w -DORBIT_HOST -Iinc -I. -I$O/sketch stack.cpp $O/lua2/*.o -o $O/deepest & P="$P $!"
for p in $P; do wait $p || exit 1; done
r=0; P=
$O/deepest > $O/deepest.txt & P="$P $!"
$O/store $O/pk & P="$P $!"
$O/ui $O/pk $O & P="$P $!"
$O/haptics $O/pk $O & P="$P $!"
$O/calls $O & P="$P $!"
$O/notes $O & P="$P $!"
$O/clock $O & P="$P $!"
$O/style & P="$P $!"
$O/aod $O $O/pk & P="$P $!"
$O/theme $O $O/pk & P="$P $!"
$O/skin $O $O/pk & P="$P $!"
$O/free $O $O/pk & P="$P $!"
$O/cardlog $O $O/pk & P="$P $!"
$O/player $O $O/pk & P="$P $!"
$O/list $O $O/pk $R/android/app/src/main/res/raw/watch.txt $R/android/app/src/main/res/raw-ru/watch.txt & P="$P $!"
A=$R/android/app/src/main/res; $O/lang $O $A/raw/watch.txt $A/raw-ru/watch.txt & P="$P $!"
$O/pairing & P="$P $!"
$O/touch & P="$P $!"
$O/drain & P="$P $!"
python3 test_link.py & P="$P $!"
python3 test_calls.py & P="$P $!"
for p in $P; do wait $p || r=1; done
tail -1 $O/deepest.txt
python3 - $O <<'P'
import glob, sys
from PIL import Image
for f in glob.glob(sys.argv[1] + "/*.ppm"): Image.open(f).save(f[:-3] + "png")
P
[ $r = 0 ] && echo "all passed" || echo "FAILED"; exit $r
