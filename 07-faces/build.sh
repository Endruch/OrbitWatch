#!/bin/sh
# Builds this step; with a port also flashes it:  ./build.sh   or   ./build.sh /dev/cu.usbmodem1101
cd "$(dirname "$0")"
CLI=~/PopkaStudio/.tools/bin/arduino-cli
command -v arduino-cli >/dev/null && CLI=arduino-cli
"$CLI" compile --fqbn "$(cat fqbn.txt)" --build-path build OrbitWatch || exit 1
[ -n "$1" ] && "$CLI" upload --fqbn "$(cat fqbn.txt)" -p "$1" --input-dir build OrbitWatch
