#!/bin/sh
# Builds the mod and makes dist/BodySurgery-<version>.zip, ready to attach to a release.
set -e
cd "$(dirname "$0")"
sh build.sh
V="$(sed -n 's/^\/\/ BodySurgery \([0-9][0-9.]*\) .*/\1/p' src/BodySurgery.cpp | head -1)"
[ -n "$V" ]
cp README.md README.pt.md CREDITS.md CHANGELOG.md NOTICE-Z-ROX.md dist/
cp LICENSE dist/LICENSE.txt
python3 - "$V" <<'P'
import sys, zipfile
names = ["plugins/BodySurgery.asi", "README.md", "README.pt.md", "CREDITS.md", "CHANGELOG.md", "NOTICE-Z-ROX.md", "LICENSE.txt"]
with zipfile.ZipFile(f"dist/BodySurgery-{sys.argv[1]}.zip", "w", zipfile.ZIP_DEFLATED) as z:
    for n in names: z.write("dist/" + n, n)
P
echo "dist/BodySurgery-$V.zip"
