#!/usr/bin/env python3
"""Prints the plugin chunk inside each .xpl file as one hex line (for xpl_states --check)."""
import re
import struct
import sys

ALPHABET = ".ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/"


def juce_base64_decode(text):
    size, _, body = text.strip().partition(".")
    bits = 0
    for i, c in enumerate(body):
        bits |= ALPHABET.index(c) << (6 * i)
    return (bits & ((1 << (8 * int(size))) - 1)).to_bytes(int(size), "little")


for path in sys.argv[1:]:
    blob = juce_base64_decode(re.search(r"<state>(.*?)</state>", open(path, encoding="utf-8").read(), re.S).group(1))
    assert blob[:4] == b"CcnK" and blob[8:12] == b"FBCh", path
    size = struct.unpack(">i", blob[156:160])[0]
    print(blob[160:160 + size].hex())
