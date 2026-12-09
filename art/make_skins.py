#!/usr/bin/env python3
"""Makes skins/ from ui.json, with the 10 pages on the MPC's 6 function keys.

The SDK's generator (tools/gen_ui.py) puts every page on its own function key.
The MPC has six, so pages 7-10 could not be opened. The MPC's skin format has
sub-tabs for this: pressing the same function key again shows the next page
of that key (at most 8 per key; docs/ui-reference.md, "fnKeySubIndex").

This script runs the generator into skins/, then moves the pages onto the
keys below by rewriting fnKeyIndex / fnKeySubIndex in TUI.json and Tab /
SubTab in Q-Links.json. It edits the text and does not re-serialise the JSON:
the MPC's parser cares about key order and some duplicate keys.

When skins/ exists, tools/build.py copies it as it is and does not run the
generator. So after changing ui.json or the art, run, in this order:

    python3 art/make_art.py
    python3 art/make_skins.py
    python3 <sdk>/tools/build.py <this project>

build/params.json must exist (any earlier build makes it).
"""

import os
import re
import shutil
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
PROJECT = os.path.dirname(HERE)
SDK = os.path.join(os.path.dirname(PROJECT), "sdk")

# Function key (0-based) and sub-tab (0-based) of each ui.json page, in page order.
KEYS = {
    "PATCH": (0, 0),
    "OSC": (1, 0), "OSC MOD": (1, 1),
    "FILTER": (2, 0), "AMP": (2, 1),
    "LFO": (3, 0),
    "FX/EQ": (4, 0), "DLY/CHO": (4, 1),
    "VOICE": (5, 0), "ARP/MIDI": (5, 1),
}


def main():
    import json
    with open(os.path.join(PROJECT, "ui.json")) as fh:
        names = [p["name"] for p in json.load(fh)["pages"]]
    missing = [n for n in names if n not in KEYS]
    if missing:
        sys.exit("make_skins: no function key for page(s) %s: add them to KEYS" % missing)
    order = [KEYS[n] for n in names]
    if order != sorted(order):
        sys.exit("make_skins: ui.json pages must be in function-key order: %s" % names)

    params = os.path.join(PROJECT, "build", "params.json")
    if not os.path.isfile(params):
        sys.exit("make_skins: build/params.json is missing: build once first")
    skins = os.path.join(PROJECT, "skins")
    if os.path.isdir(skins):
        shutil.rmtree(skins)
    argv = [sys.executable, os.path.join(SDK, "tools", "gen_ui.py"), "--params", params,
            "--ui", os.path.join(PROJECT, "ui.json"), "--out", skins,
            "--kit-cache", os.path.join(PROJECT, "build"), "--assets-dir", os.path.join(PROJECT, "assets")]
    r = subprocess.run(argv, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    for line in r.stdout.splitlines():
        if "tabs beyond the sixth" not in line:   # handled here
            print(line)
    if r.returncode != 0:
        sys.exit("make_skins: gen_ui.py failed")

    # TUI.json: the tabs appear in page order.
    tui_path = os.path.join(skins, "TUI.json")
    text = open(tui_path, encoding="utf-8").read()
    it = iter(order)
    count = [0]

    def tab(m):
        key, sub = next(it)
        count[0] += 1
        return '"fnKeyIndex": %d,%s"fnKeySubIndex": %d' % (key, m.group(2), sub)

    text = re.sub(r'"fnKeyIndex":\s*(\d+),(\s*)"fnKeySubIndex":\s*0', tab, text)
    if count[0] != len(order):
        sys.exit("make_skins: found %d tabs in TUI.json, expected %d" % (count[0], len(order)))
    open(tui_path, "w", encoding="utf-8").write(text)

    # Q-Links.json: one map entry per page, Tab = page number (1-based) from gen_ui.
    q_path = os.path.join(skins, "Q-Links.json")
    text = open(q_path, encoding="utf-8").read()
    count[0] = 0

    def qtab(m):
        key, sub = order[int(m.group(1)) - 1]
        count[0] += 1
        return '"Tab": %d,%s"SubTab": %d' % (key + 1, m.group(2), sub + 1)

    text = re.sub(r'"Tab":\s*(\d+),(\s*)"SubTab":\s*1', qtab, text)
    if count[0] != len(order):
        sys.exit("make_skins: found %d Q-Link maps, expected %d" % (count[0], len(order)))
    open(q_path, "w", encoding="utf-8").write(text)

    # build.py copies assets/ in itself; the generator's copies would be duplicates.
    for f in os.listdir(os.path.join(PROJECT, "assets")):
        p = os.path.join(skins, f)
        if os.path.isfile(p):
            os.remove(p)
    for n, (key, sub) in zip(names, order):
        print("  F%d%s  %s" % (key + 1, "" if sub == 0 else " (press again x%d)" % sub, n))
    print("wrote skins/")


if __name__ == "__main__":
    main()
