#!/bin/sh
# Builds the plugin for the MPC. Run from anywhere.
set -e
cd "$(dirname "$0")/.."
python3 art/make_tile.py > /dev/null
python3 ../sdk/tools/build.py .
# The .xpl preset files (tools/make_xpl.py) are not shipped: on the MPC One
# (OS 3.10.1) the MPC did not read them, and without VST programs the PRESET
# menu showed only "Default" (tested 2026-12-09).
