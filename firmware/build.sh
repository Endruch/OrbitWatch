#!/bin/sh
cd "$(dirname "$0")" || exit 1
CLI=~/PopkaStudio/.tools/bin/arduino-cli
command -v arduino-cli >/dev/null && CLI=arduino-cli
MAP="-ffile-prefix-map=$HOME=."
CPP="$MAP${CALLS_DEMO:+ -DCALLS_DEMO}"
"$CLI" compile --fqbn "$(cat fqbn.txt)" --build-path build \
  --build-property "compiler.c.extra_flags=$MAP" \
  --build-property "compiler.cpp.extra_flags=$CPP" \
  --build-property "compiler.S.extra_flags=$MAP" OrbitWatch || exit 1
[ -z "$1" ] || "$CLI" upload --fqbn "$(cat fqbn.txt)" -p "$1" --input-dir build OrbitWatch
