#!/usr/bin/env python3
"""Writes the plugin's patches as MPC preset files (.xpl) into <plugin folder>/Presets/.

The MPC shows these under Sounds > Instruments > (the plugin's tile). A file named
"NNNN-Category-Name.xpl" is shown inside a folder named Category; the number only
orders them. A file without a category would be shown at the top, outside the folders.
This is how the MPC's own instruments ship their presets. The same layout works
for an external VST2 plugin when the plugin reports no VST programs: Millstone
(github.com/dominikglaser/millstone-mpc, MIT) found this and ships it so.

An .xpl is the MPC's <pluginstate> XML: the plugin's description and a <state>.
The state is a VST2 chunk set ("CcnK" / "FBCh", uid, version, program count,
128 zero bytes, chunk size, chunk) written in JUCE's own base64 variant. The chunk
is exactly what the plugin returns from effGetChunk (tools/xpl_states.cpp).

    python3 tools/make_xpl.py <states.txt> <out folder> [--folders]
      --folders  one subfolder per bank, files named "NNN Name.xpl", for the user's
                 MPC Documents/Plugin Presets/Instruments/<plugin folder>/, which the
                 folder icon beside the preset name opens as a file browser.
"""
import datetime
import json
import os
import shutil
import struct
import sys
from xml.sax.saxutils import escape, quoteattr

HERE = os.path.dirname(os.path.abspath(__file__))
PROJECT = os.path.dirname(HERE)
# Characters the MPC cannot have in a file name, and "-", which separates the parts.
ILLEGAL = '"#@,;:<>*^|?\\/-'
ALPHABET = ".ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/"


def juce_base64(data):
    """JUCE MemoryBlock::toBase64Encoding: "<size>." then 6-bit groups, lowest bits first."""
    bits = int.from_bytes(data, "little")
    groups = (len(data) * 8 + 5) // 6
    return "%d.%s" % (len(data), "".join(ALPHABET[(bits >> (6 * i)) & 63] for i in range(groups)))


def chunk_set(uid, version, chunk, programs):
    return (b"CcnK" + struct.pack(">i", 0) + b"FBCh" + struct.pack(">iiii", 1, uid, version, programs)
            + bytes(128) + struct.pack(">i", len(chunk)) + chunk)


def clean(text):
    return " ".join("".join(" " if c in ILLEGAL else c for c in text).split())


def main():
    args = [a for a in sys.argv[1:] if a != "--folders"]
    folders = "--folders" in sys.argv[1:]
    if len(args) != 2:
        sys.exit(__doc__)
    states, out = args
    manifest = json.load(open(os.path.join(PROJECT, "plugin.json")))
    folder = "%s - VST - %s" % (manifest["manufacturer"], manifest["name"])
    so = "/storage/VST2 Plugins/%s/%s" % (folder, manifest["file32"])
    uid = int.from_bytes(manifest["uid"].encode(), "big")
    major, minor, patch = (int(x) for x in manifest["version"].split("."))
    version = major * 1000 + minor * 100 + patch * 10
    date = datetime.datetime.now().strftime("%Y-%m-%d-%H-%M")

    lines = [l.rstrip("\n").split("\t") for l in open(states, encoding="utf-8")]
    if os.path.isdir(out):
        shutil.rmtree(out)        # a fresh set each time: removed patches must not stay
    os.makedirs(out)
    number, per_bank, seen = 0, {}, set()
    for bank, bank_name, patch, name, hexstate in lines:
        if folders:
            sub = os.path.join(out, clean(bank_name) or "Bank")
            os.makedirs(sub, exist_ok=True)
            base = os.path.join(clean(bank_name) or "Bank", "%03d %s" % (int(patch) + 1, clean(name) or "Untitled"))
        elif bank_name == "Init":
            base = "%04d-%s" % (number, clean(name))           # only when there are no patch files
        else:
            base = "%04d-%s-%s" % (number, clean(bank_name), clean(name) or "Untitled")
        if base.lower() in seen:
            sys.exit("two presets would get the file name %s" % base)
        seen.add(base.lower())
        state = juce_base64(chunk_set(uid, version, bytes.fromhex(hexstate), len(lines)))
        text = ('<?xml version="1.0" encoding="UTF-8"?>\n\n<pluginstate>\n'
                '  <version file="1" date="%s"/>\n'
                '  <PLUGIN name=%s format="VST" category=%s manufacturer=%s\n'
                '          version=%s file=%s uid="%08x" isInstrument="1" fileTime="0"\n'
                '          infoUpdateTime="0" numInputs="0" numOutputs="2" isShell="0"/>\n'
                '  <preset>%s</preset>\n  <state>%s</state>\n</pluginstate>\n'
                % (date, quoteattr(manifest["name"]), quoteattr(manifest["category"]),
                   quoteattr(manifest["manufacturer"]), quoteattr("%s.0" % manifest["version"]), quoteattr(so),
                   uid, escape(name), state))
        with open(os.path.join(out, base + ".xpl"), "w", encoding="utf-8") as f:
            f.write(text)
        per_bank[bank_name] = per_bank.get(bank_name, 0) + 1
        number += 1
    print("wrote %d presets to %s: %s" % (number, out, ", ".join("%s %d" % kv for kv in per_bank.items())))


if __name__ == "__main__":
    main()
