#!/bin/sh
# Builds the mod and makes dist/BodySurgery.2.0.1.zip, ready to attach to a release.
set -e
cd "$(dirname "$0")"
sh build.sh
V="$(sed -n 's/^\/\/ BodySurgery \([0-9][0-9.]*\) .*/\1/p' src/BodySurgery.cpp | head -1)"
[ -n "$V" ]
python3 - "$V" <<'P'
import sys, zipfile
files = [
    ("README.md", "README.md"),
    ("LICENSE", "LICENSE"),
    ("CREDITS.md", "CREDITS.md"),
    ("dist/plugins/BodySurgery.asi", "plugins/BodySurgery.asi"),
]
archive = f"dist/BodySurgery.{sys.argv[1]}.zip"
with zipfile.ZipFile(archive, "w", zipfile.ZIP_DEFLATED) as z:
    for source, name in files:
        z.write(source, name)
P
echo "dist/BodySurgery.$V.zip"
