#!/bin/sh
# The checks on the Mac, no watch needed: ./tools/host/run.sh   (pictures of the screens: tools/host/out/*.png)
cd "$(dirname "$0")" || exit 1
W=../../OrbitWatch; O=out; mkdir -p $O/lua $O/pk $O/sketch
CF="-g -O1 -fsanitize=address,undefined -fno-sanitize-recover=undefined -w"
for f in $W/src/lua/*.c; do
  o=$O/lua/$(basename "$f" .c).o
  [ "$o" -nt "$f" ] && [ "$o" -nt $W/src/lua/luaconf.h ] || clang $CF -DLUAI_ASSERT -c "$f" -o "$o" &
done; wait
for f in digital dial; do python3 ../orbit.py pack ../../faces/$f -o $O/pk/$f.owp >/dev/null || exit 1; done
for f in t1 t2 t3 broken; do
  mkdir -p $O/pk/$f
  echo "{\"id\": \"$f\", \"name\": \"Test face $f WWW\", \"version\": 1, \"type\": \"face\", \"engine\": 1}" > $O/pk/$f/manifest.json
  echo "local n = 0 function draw(w) n = n + 1 if '$f' == 'broken' and n > 1 then error('late') end text('mid', '$f', 205, 251, 0xFFFFFF) end function preview(w) text('mid', '$f', 0, 0, 0xFFFFFF) end" > $O/pk/$f/main.lua
  python3 ../orbit.py pack $O/pk/$f -o $O/pk/$f.owp >/dev/null || exit 1
done
# The sketch's files with bt.h and link.h of stub/; step 07's drawing of its two faces
cp $W/*.h $W/*.ino $O/sketch/ && cp stub/*.h $O/sketch/ && cp -R $W/src $O/sketch/
awk '/^static void draw_digital\(\)/{p=1} /^\/\/ The faces\. One more/{p=0} /^static void mini_digital/{p=1} /^static const Face FACES/{p=0} p' ../../../07-faces/OrbitWatch/OrbitWatch.ino > $O/old_faces.h
CPP="clang++ -std=gnu++20 $CF -DORBIT_HOST -Iinc -I. -I$O -I$O/sketch"
$CPP store.cpp $O/lua/*.o -o $O/store & a=$!
$CPP ui.cpp $O/lua/*.o -o $O/ui & b=$!
$CPP haptics.cpp $O/lua/*.o -o $O/haptics & d=$!
$CPP watch.cpp $O/lua/*.o -o $O/watch & c=$!
for f in $W/src/lua/*.c; do  # (as the watch's: small, no sanitizers — for the stack)
  o=$O/lua2/$(basename "$f" .c).o; mkdir -p $O/lua2
  [ "$o" -nt "$f" ] && [ "$o" -nt $W/src/lua/luaconf.h ] || clang -Os -w -c "$f" -o "$o"
done
clang++ -std=gnu++20 -Os -w -DORBIT_HOST -Iinc -I. -I$O/sketch stack.cpp $O/lua2/*.o -o $O/deepest || exit 1
wait $a && wait $b && wait $c && wait $d || exit 1
r=0
$O/deepest | tail -1; $O/deepest >/dev/null || r=1
$O/store $O/pk & a=$!
$O/ui $O/pk $O & b=$!
python3 test_link.py & c=$!
$O/haptics $O/pk $O & d=$!
wait $a || r=1; wait $b || r=1; wait $c || r=1; wait $d || r=1
python3 - $O <<'P'
import glob, sys
from PIL import Image
for f in glob.glob(sys.argv[1] + "/*.ppm"): Image.open(f).save(f[:-3] + "png")
P
[ $r = 0 ] && echo "all passed" || echo "FAILED"; exit $r
