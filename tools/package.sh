#!/bin/sh
# Builds the plugin for the MPC. Run from anywhere.
set -e
cd "$(dirname "$0")/.."
python3 art/make_tile.py > /dev/null
python3 ../sdk/tools/build.py .
python3 ../sdk/tools/package.py .
# The MIT texts go at the top of the zip, next to INSTALL.txt
# (the SDK's package.py does not add them).
version=$(python3 -c 'import json;print(json.load(open("plugin.json"))["version"])')
zip="dist/khaki-synth-$version-mpc.zip"
tmp=$(mktemp -d)
cp LICENSE "$tmp/LICENSE.txt"
cp src/engine/LICENSE "$tmp/LICENSE-Oxo-Synth2-engine.txt"
(cd "$tmp" && zip -X -q "$OLDPWD/$zip" LICENSE.txt LICENSE-Oxo-Synth2-engine.txt)
rm -rf "$tmp"
echo "Packaged: $zip"
# The .xpl preset files (tools/make_xpl.py) are not shipped: on the MPC One
# (OS 3.10.1) the MPC did not read them, and without VST programs the PRESET
# menu showed only "Default" (tested 2026-12-09).
