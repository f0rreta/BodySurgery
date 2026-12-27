#!/bin/sh
set -e
cd "$(dirname "$0")"; rm -rf out; mkdir out
Z="python3 -m ziglang c++ -target x86_64-windows-gnu -std=c++20 -O1 -fno-sanitize=all -I../sdk"
$Z host.cpp -o out/host.exe; $Z -shared menu.cpp -o out/vise-menu.asi
echo 'extern "C" int modmee_fake(){return 1;}' > out/m.cpp; $Z -shared out/m.cpp -o out/modmee.asi
$Z -shared out/m.cpp -o out/corpo_leve.asi; cp ../dist/plugins/BodySurgery.asi corpo_leve.ini out/; cd out; env -i HOME="$HOME" PATH="$PATH" WINEPREFIX="${WINEPREFIX:-/tmp/wp}" WINEDEBUG=-all wine host.exe BodySurgery.asi; echo "--- ini final"; cat BodySurgery.ini
