#!/usr/bin/env python3
"""Tests the user's own banks on this computer (no MPC needed).

It builds a fake MPC drive in a temporary folder:
    <drive>/VST2 Plugins/veltrea - VST - Khaki Synth/   (the native build + Content)
    <drive>/VST2 Plugins/Presets/veltrea - VST - Khaki Synth/<bank>/*.sy1   (the user's banks)
    <drive>/MPC Documents/                                  (so the plugin writes .xpl files)
then loads the plugin with tools/xpl_states (build/xpl/xpl_states) and checks:
  - every user bank shows on the Bank knob, with its patches on the Patch knob
  - one .xpl per patch, in a folder named after the bank, with the same state
    the plugin has when the patch is picked with the knobs
  - the limits (128 banks, 1024 patches), broken and odd files, adding and
    removing banks, the user's own .xpl files left alone

    python3 tools/test_user_banks.py
"""
import os
import re
import shutil
import subprocess
import sys
import tempfile
import time

HERE = os.path.dirname(os.path.abspath(__file__))
PROJECT = os.path.dirname(HERE)
FOLDER = "veltrea - VST - Khaki Synth"
DYLIB = os.path.join(PROJECT, "build", "native", "khaki-synth.dylib")
TOOL = os.path.join(PROJECT, "build", "xpl", "xpl_states")
FACTORY = os.path.join(PROJECT, "Content", "Presets")

failures = []


def check(ok, what):
    print(("  ok    " if ok else "  FAIL  ") + what)
    if not ok:
        failures.append(what)


def factory_patches():
    """All factory .sy1 texts (bytes), in a stable order."""
    out = []
    for bank in sorted(os.listdir(FACTORY)):
        d = os.path.join(FACTORY, bank)
        for f in sorted(os.listdir(d)):
            if f.endswith(".sy1"):
                out.append(open(os.path.join(d, f), "rb").read())
    return out


def with_name(sy1, name_bytes):
    """The same patch with another name (the first line of an .sy1 is its name)."""
    lines = sy1.split(b"\n")
    lines[0] = name_bytes
    return b"\n".join(lines)


class Drive:
    def __init__(self):
        self.root = tempfile.mkdtemp(prefix="oxo-drive-")
        self.plugin = os.path.join(self.root, "VST2 Plugins", FOLDER)
        self.user = os.path.join(self.root, "VST2 Plugins", "Presets", FOLDER)
        self.xpl = os.path.join(self.root, "MPC Documents", "Plugin Presets", "Instruments", FOLDER)
        os.makedirs(os.path.join(self.plugin, "VST"))
        os.makedirs(os.path.join(self.root, "MPC Documents"))
        os.makedirs(self.user)
        shutil.copy(DYLIB, os.path.join(self.plugin, "VST"))
        shutil.copytree(os.path.join(PROJECT, "Content"), os.path.join(self.plugin, "Content"))

    def add(self, bank, name, data):
        d = os.path.join(self.user, bank) if bank else self.user
        os.makedirs(d, exist_ok=True)
        with open(os.path.join(d, name), "wb") as f:
            f.write(data)

    def load(self):
        """Loads the plugin once. Returns (banks, seconds, log): banks = [(name, [(patch, hexstate)])]."""
        t = time.time()
        p = subprocess.run([TOOL, os.path.join(self.plugin, "VST", os.path.basename(DYLIB))],
                           stdout=subprocess.PIPE, stderr=subprocess.PIPE)
        sec = time.time() - t
        if p.returncode != 0:
            check(False, "xpl_states ran (%s)" % p.stderr.decode(errors="replace").strip())
            return [], sec, ""
        banks = []
        for line in p.stdout.decode("utf-8", errors="replace").splitlines():
            b, bname, k, pname, state = line.split("\t")
            if int(b) == len(banks):
                banks.append((bname, []))
            banks[int(b)][1].append((pname, state))
        return banks, sec, p.stderr.decode(errors="replace")

    def xpl_files(self):
        out = {}
        for dirpath, _, files in os.walk(self.xpl):
            for f in files:
                if f.endswith(".xpl"):
                    out[os.path.relpath(os.path.join(dirpath, f), self.xpl)] = os.path.join(dirpath, f)
        return out

    def remove(self):
        shutil.rmtree(self.root)


def xpl_state_hex(path):
    """The plugin chunk inside an .xpl (JUCE base64 of the VST2 chunk set)."""
    text = open(path, encoding="utf-8").read()
    m = re.search(r"<state>(\d+)\.([^<]*)</state>", text)
    size, enc = int(m.group(1)), m.group(2)
    abc = ".ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/"
    bits = 0
    for i, c in enumerate(enc):
        bits |= abc.index(c) << (6 * i)
    data = bits.to_bytes((len(enc) * 6 + 7) // 8, "little")[:size]
    chunk_size = int.from_bytes(data[156:160], "big")
    return data[160:160 + chunk_size].hex(), re.search(r"<preset>(.*)</preset>", text).group(1)


def xpl_name(number, name):
    bad = '"#@,;:<>*^|?\\/-'
    s = " ".join("".join(" " if c in bad else c for c in name).split()).lstrip(". ")
    return "%03d %s.xpl" % (number, s or "Untitled")


def folder_name(name):
    bad = '"#@,;:<>*^|?\\/-'
    s = " ".join("".join(" " if c in bad else c for c in name).split()).lstrip(". ")
    return s or "Bank"


def check_xpl_match(drive, banks, label):
    """Every patch has its .xpl, with the knob state, and no other file of ours exists."""
    files = drive.xpl_files()
    want = {}
    for bname, patches in banks:
        for k, (pname, state) in enumerate(patches):
            want[os.path.join(folder_name(bname), xpl_name(k + 1, pname))] = (pname, state)
    missing = [r for r in want if r not in files]
    wrong = []
    for rel, (pname, state) in want.items():
        if rel in files:
            got_state, got_name = xpl_state_hex(files[rel])
            if got_state != state:
                wrong.append(rel)
    check(not missing, "%s: every patch has an .xpl file (%d patches, %d missing%s)"
          % (label, len(want), len(missing), (": " + missing[0]) if missing else ""))
    check(not wrong, "%s: every .xpl holds the same state as picking the patch with the knobs (%d differ)"
          % (label, len(wrong)))
    return files, want


def main():
    for f in (DYLIB, TOOL):
        if not os.path.exists(f):
            sys.exit("missing %s: build first (build.py --target native; clang++ tools/xpl_states.cpp)" % f)
    pool = factory_patches()
    print("factory patches available as test material: %d" % len(pool))

    # ---- 1. The user's own banks ------------------------------------------------------------
    print("\n1. The user's own banks")
    d = Drive()
    for i in range(5):
        d.add("My Bank", "%02d.sy1" % i, with_name(pool[i], b"My Patch %d" % (i + 1)))
    d.add(None, "loose.sy1", with_name(pool[10], b"Loose Patch"))            # no folder: bank "User"
    d.add("自作 ベース", "a.sy1", with_name(pool[20], "太いベース".encode("utf-8")))
    d.add("Lead: Pad #1", "a.sy1", with_name(pool[21], b"Lead/Pad - Mix"))   # characters the MPC cannot have
    d.add("SJIS", "sjis name.sy1", with_name(pool[22], "日本語".encode("cp932")))  # Shift_JIS: file name is used
    d.add("Dup", "a.sy1", with_name(pool[23], b"Same"))
    d.add("Dup", "b.sy1", with_name(pool[24], b"Same"))
    d.add("Broken", "empty.sy1", b"")
    d.add("Broken", "junk.sy1", os.urandom(300))
    d.add("Broken", "good.sy1", with_name(pool[25], b"Good One"))
    d.add("Hidden", "._x.sy1", b"\x00\x05\x16\x07")                         # macOS leftovers: skipped
    d.add("Empty Folder", "readme.txt", b"not a patch")
    banks, sec, log = d.load()
    names = [b for b, _ in banks]
    print("  banks: " + ", ".join("%s (%d)" % (b, len(p)) for b, p in banks))
    check(names[:2] == ["Madame Eljay", "Synth2 Factory"], "the factory banks come first")
    user = dict(banks)
    check(user.get("My Bank") and [p for p, _ in user["My Bank"]] == ["My Patch %d" % i for i in range(1, 6)],
          "a folder becomes a bank, its files the patches, in file-name order")
    check(user.get("User") and [p for p, _ in user["User"]] == ["Loose Patch"], "loose files form the bank \"User\"")
    check(user.get("自作 ベース") and user["自作 ベース"][0][0] == "太いベース", "a Japanese (UTF-8) bank and patch name")
    check(user.get("SJIS") and user["SJIS"][0][0] == "sjis name", "a Shift_JIS patch name is replaced by the file name")
    check(user.get("Dup") and [p for p, _ in user["Dup"]] == ["Same", "Same"], "two patches with the same name both load")
    check("Hidden" not in user and "Empty Folder" not in user, "folders without .sy1 files make no bank")
    check(user.get("Broken") is not None, "a bank with broken files still loads (patches: %s)"
          % [p for p, _ in user.get("Broken", [])])
    # the patch values: a user patch equals the factory patch it was copied from
    def engine_part(state):       # everything after the bank and patch values (they differ by position)
        raw = bytes.fromhex(state)
        pos, out = 12, b""
        n = int.from_bytes(raw[8:12], "little")
        for _ in range(n):
            l = raw[pos]; pid = raw[pos + 1:pos + 1 + l]; val = raw[pos + 1 + l:pos + 9 + l]; pos += 9 + l
            if pid not in (b"bank", b"patch"):
                out += pid + val
        return out
    factory_engine = [engine_part(s) for _, p in banks[:2] for _, s in p]
    check(engine_part(user["My Bank"][0][1]) == factory_engine[0]
          and engine_part(user["My Bank"][4][1]) == factory_engine[4],
          "a user patch has the same sound values as the patch it was copied from")
    files, want = check_xpl_match(d, banks, "user banks")
    check(os.path.join("Lead Pad 1", "001 Lead Pad Mix.xpl") in files,
          "characters the MPC cannot have are removed from folder and file names")
    check(os.path.join("Dup", "001 Same.xpl") in files and os.path.join("Dup", "002 Same.xpl") in files,
          "two patches with the same name get two files (the number differs)")
    print("  load with %d patches: %.2f s (first load, writes every .xpl)" % (len(want), sec))
    _, sec2, log2 = d.load()
    check("preset files" not in log2, "the second load writes nothing")
    print("  second load: %.2f s" % sec2)

    # ---- 2. Adding and removing -------------------------------------------------------------
    print("\n2. Adding and removing")
    with open(os.path.join(d.xpl, "My Bank", "my saved sound.xpl"), "w") as f:
        f.write("<pluginstate/>")                                   # a preset the user saved on the MPC
    d.add("My Bank", "05.sy1", with_name(pool[30], b"Added Later"))
    banks, _, log = d.load()
    files, _ = check_xpl_match(d, banks, "after adding a patch")
    check(os.path.join("My Bank", "006 Added Later.xpl") in files, "the added patch gets its file")
    shutil.rmtree(os.path.join(d.user, "Dup"))
    banks, _, log = d.load()
    files, want = check_xpl_match(d, banks, "after removing a bank")
    check(not os.path.exists(os.path.join(d.xpl, "Dup")), "the removed bank's files and folder are gone")
    check(os.path.exists(os.path.join(d.xpl, "My Bank", "my saved sound.xpl")), "the user's own .xpl is kept")
    ours = set(want)
    extra = [r for r in files if r not in ours and not r.endswith("my saved sound.xpl")]
    check(not extra, "no leftover files (%s)" % (extra[:3] if extra else "none"))
    os.remove(os.path.join(d.user, "My Bank", "00.sy1"))          # the numbers of the other patches move up
    banks, _, log = d.load()
    files, want = check_xpl_match(d, banks, "after removing the first patch of a bank")
    extra = [r for r in files if r not in set(want) and not r.endswith("my saved sound.xpl")]
    check(not extra, "renumbered files leave nothing behind (%s)" % (extra[:3] if extra else "none"))
    print("  log: " + " / ".join(l for l in log.splitlines() if "preset files" in l))
    d.remove()

    # ---- 3. Many patches --------------------------------------------------------------------
    print("\n3. Many patches: 30 banks x 25 patches = 750 user patches")
    d = Drive()
    for b in range(30):
        for k in range(25):
            d.add("Bank %02d" % (b + 1), "%03d.sy1" % k, with_name(pool[(b * 25 + k) % len(pool)], b"P%02d-%02d" % (b + 1, k + 1)))
    banks, sec, log = d.load()
    total = sum(len(p) for _, p in banks)
    check(len(banks) == 32 and total == 186 + 750, "32 banks, %d patches (found %d banks, %d patches)" % (186 + 750, len(banks), total))
    check_xpl_match(d, banks, "750 user patches")
    print("  first load: %.2f s, then: %.2f s" % (sec, d.load()[1]))
    d.remove()

    # ---- 4. Over the limits -----------------------------------------------------------------
    print("\n4. Over the limits: 200 banks x 10 patches = 2000 user patches")
    d = Drive()
    for b in range(200):
        for k in range(10):
            d.add("B%03d" % b, "%02d.sy1" % k, with_name(pool[(b * 10 + k) % len(pool)], b"X%03d-%02d" % (b, k)))
    banks, sec, log = d.load()
    total = sum(len(p) for _, p in banks)
    print("  %d banks, %d patches, %.2f s" % (len(banks), total, sec))
    check(len(banks) <= 128 and total <= 1024, "at most 128 banks and 1024 patches")
    check(total == 1024, "the patches fill up to the limit of 1024")
    check_xpl_match(d, banks, "at the limit")
    d.remove()

    print("\n%s" % ("ALL OK" if not failures else "%d FAILED:\n  " % len(failures) + "\n  ".join(failures)))
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
