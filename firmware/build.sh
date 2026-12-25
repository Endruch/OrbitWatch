#!/bin/sh
cd "$(dirname "$0")" || exit 1
CLI=~/PopkaStudio/.tools/bin/arduino-cli
command -v arduino-cli >/dev/null && CLI=arduino-cli
"$CLI" compile --fqbn "$(cat fqbn.txt)" --build-path build OrbitWatch || exit 1
[ -z "$1" ] || "$CLI" upload --fqbn "$(cat fqbn.txt)" -p "$1" --input-dir build OrbitWatch
