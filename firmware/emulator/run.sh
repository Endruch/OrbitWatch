#!/bin/sh
cd "$(dirname "$0")" || exit 1
D="$HOME/Library/Application Support/OrbitWatch"
SDK="${ANDROID_HOME:-$HOME/Library/Android/sdk}"
AVD="${ORBIT_AVD:-OrbitWatch_35}"
mkdir -p "$D"
"$D/venv/bin/python" -c "import bumble, grpc" 2>/dev/null ||
  { python3 -m venv "$D/venv" && "$D/venv/bin/pip" install -q "bumble==0.0.236" "grpcio==1.86.1" "protobuf==7.37.1"; } || exit 1
./build.sh || exit 1
if [ "$1" != "--alone" ] && ! "$SDK/platform-tools/adb" devices | grep -q '^emulator-'; then
  nohup "$SDK/emulator/emulator" -avd "$AVD" >/dev/null 2>&1 &
fi
open build/OrbitWatch.app
