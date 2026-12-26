#!/bin/sh
cd "$(dirname "$0")" || exit 1
R=../..; O=out; TO=$R/themes/theme-orbit; PY=$R/tools/venv/bin/python; [ -x $PY ] || PY=python3
[ -d $O/sketch ] || { echo "run.sh first"; exit 1; }
rm -f $O/list_screen_*
A=$R/android/app/src/main/res; W=$A/raw/watch.txt; L=en; [ "$1" = ru ] && W=$A/raw-ru/watch.txt && L=ru
clang++ -std=gnu++20 -g -O1 -w -fsanitize=address,undefined -DORBIT_HOST -Iinc -I. -I$O/sketch screens.cpp $O/lua/*.o -o $O/screens && $O/screens $O $O/pk $W $L || exit 1
D=$TO/screens; [ $L = ru ] && D=$O/screens-ru
rm -rf $D && mkdir -p $D
$PY - $O $D <<'P'
import glob, os, sys
from PIL import Image
all_ = [(os.path.basename(f)[12:-4], Image.open(f)) for f in sorted(glob.glob(sys.argv[1] + "/list_screen_*.ppm"))]
for n, im in all_: im.save(f"{sys.argv[2]}/{n}.png")
cols, rows = 8, -(-len(all_) // 8)
sheet = Image.new("RGB", (cols * 430 + 20, rows * 522 + 20), (52, 54, 60))
for i, (_, im) in enumerate(all_): sheet.paste(im, (20 + i % cols * 430, 20 + i // cols * 522))
sheet.save(f"{sys.argv[2]}/00-all.png")
P
python3 $R/tools/orbit.py pack $TO -o $TO/theme-orbit.owp
