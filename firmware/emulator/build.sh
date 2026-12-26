#!/bin/sh
cd "$(dirname "$0")" || exit 1
S=../OrbitWatch; O=build; A="$O/OrbitWatch.app/Contents"; mkdir -p $O/lua "$A/MacOS" "$A/Resources"
CF="-g -O2 -w -ffile-prefix-map=$HOME=."
P=
for f in $S/src/lua/*.c; do
  n=$O/lua/$(basename "$f" .c).o
  [ "$n" -nt "$f" ] && [ "$n" -nt $S/src/lua/luaconf.h ] || { clang $CF -c "$f" -o "$n" & P="$P $!"; }
done
clang++ -std=gnu++20 $CF -fno-omit-frame-pointer -Iinc -I. -I$S -c firmware.cpp -o $O/firmware.o & P="$P $!"
clang++ -std=gnu++20 $CF -fobjc-arc -c window.mm -o $O/window.o & P="$P $!"
for p in $P; do wait $p || exit 1; done
clang++ $O/firmware.o $O/window.o $O/lua/*.o -framework Cocoa -framework QuartzCore -o "$A/MacOS/OrbitWatch" || exit 1
cp radio.py "$A/Resources/" && cat > "$A/Info.plist" <<'P'
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict>
<key>CFBundleExecutable</key><string>OrbitWatch</string>
<key>CFBundleIdentifier</key><string>com.orbitwatch.emulator</string>
<key>CFBundleName</key><string>OrbitWatch</string>
<key>CFBundlePackageType</key><string>APPL</string>
<key>NSHighResolutionCapable</key><true/>
</dict></plist>
P
codesign -s - -f "$O/OrbitWatch.app" 2>/dev/null
echo "built $(pwd)/$O/OrbitWatch.app"
