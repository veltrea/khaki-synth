#!/usr/bin/env python3
"""Draws the Khaki Synth MPC panel art and writes ui.json from one page table.

The look follows the Oxo Synth2 editor (khaki panel, dark section header bars
with white titles, black knobs with a red pointer, a dark green LCD with cyan
text). Nothing is copied from its screenshots: every picture is drawn here.

Run from anywhere:  python3 art/make_art.py
Writes:
  assets/knob.png        127-frame film strip, 77 x 77 (the size gen_ui.py uses for knobImage)
  assets/page_*.png      one 1280 x 628 background per page
  ui.json                the page / control layout (Q-Link groups are rows of four)
  art/preview.png        all pages with the controls drawn roughly where the MPC puts them

The grid geometry comes from the SDK's tools/gen_ui.py (SLOT_X / SLOT_Y / SLOT_W / SLOT_H):
keep the two in step if the SDK changes it.
"""

import json
import math
import os

from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
PROJECT = os.path.dirname(HERE)
ASSETS = os.path.join(PROJECT, "assets")

# ---- the SDK grid (tools/gen_ui.py) -------------------------------------------------
SLOT_X = [23, 343, 663, 983]
SLOT_Y = [45, 196, 346, 497]
SLOT_W, SLOT_H = 278, 107
QLINK_PAD = 10
W, H = 1280, 628
KNOB = 77

# ---- colours (RGB) -------------------------------------------------------------------
PANEL = (204, 199, 139)        # the khaki panel
SECTION = (196, 191, 131)      # a section's area, a little darker
EDGE = (62, 62, 60)            # section outline
BAR = (74, 74, 72)             # header bar
BAR_TEXT = (250, 250, 246)
LCD = (14, 40, 44)
LCD_EDGE = (34, 34, 34)
CYAN = (130, 232, 244)
RED = (196, 28, 28)

FONT_BOLD = "/System/Library/Fonts/Supplemental/Arial Bold.ttf"
FONT = "/System/Library/Fonts/Supplemental/Arial.ttf"


def font(size, bold=True):
    return ImageFont.truetype(FONT_BOLD if bold else FONT, size)


def argb(rgb):
    return "ff%02x%02x%02x" % rgb


# ---- the pages ----------------------------------------------------------------------
# Each page: name (function key, <= 8 chars), file, rows. A row is
# (header or None, [4 controls]). header None = this row continues the
# section above (no bar). A control: (param name, widget[, options]) or None.
K = "knob"
S = "switch"
M = "menu"      # a knob with a menu overlay (long choice lists)
BI = "bipolar"

PAGES = [
    ("OSC", "page_osc.png", [
        ("Oscillators 1/2  -  Osc 1", [("Osc1 Wave", S), ("Osc1 Det", K), ("Osc1 FM", K), ("Tune", K, BI)]),
        ("Sub Oscillator  /  Key Shift", [("Sub Wave", S), ("Sub Level", K), ("Sub Oct", S), ("Key Shift", K, BI)]),
        ("Osc 2", [("Osc2 Wave", S), ("Osc2 Pitch", K, BI), ("Osc2 Fine", K, BI), ("Osc2 Track", S)]),
        ("Mix  /  Pulse Width  /  Ring  /  Sync", [("Osc Mix", K), ("P/W", K), ("Ring", S), ("Sync", S)]),
    ]),
    ("OSC MOD", "page_oscmod.png", [
        ("Oscillators 2/2  -  Mod Envelope", [("M.Env", S), ("M.Env A", K), ("M.Env D", K), ("M.Env Amt", K, BI)]),
        (None, [("M.Env Dest", S), ("Osc Phase", K), None, None]),
    ]),
    ("FILTER", "page_filter.png", [
        ("Filter", [("Cutoff", K), ("Reso", K), ("Sat", K), ("Flt Track", K, BI)]),
        (None, [("Flt Type", M), ("Flt Amt", K, BI), ("Flt Vel", S), None]),
        ("Filter Envelope", [("Flt A", K), ("Flt D", K), ("Flt S", K), ("Flt R", K)]),
    ]),
    ("AMP", "page_amp.png", [
        ("Amplifier", [("Amp A", K), ("Amp D", K), ("Amp S", K), ("Amp R", K)]),
        (None, [("Gain", K), ("Amp Vel", K), None, None]),
    ]),
    ("LFO", "page_lfo.png", [
        ("LFO 1", [("LFO1", S), ("LFO1 Wave", M), ("LFO1 Speed", K), ("LFO1 Amt", K)]),
        (None, [("LFO1 Dest", M), ("LFO1 Tempo", S), ("LFO1 Key", S), None]),
        ("LFO 2", [("LFO2", S), ("LFO2 Wave", M), ("LFO2 Speed", K), ("LFO2 Amt", K)]),
        (None, [("LFO2 Dest", M), ("LFO2 Tempo", S), ("LFO2 Key", S), None]),
    ]),
    ("FX/EQ", "page_fxeq.png", [
        ("Effect", [("Effect", S), ("FX Type", M), ("FX Ctrl1", K), ("FX Ctrl2", K)]),
        (None, [("FX Level", K), None, None, None]),
        ("Equalizer  /  Pan", [("EQ Freq", K), ("EQ Level", K, BI), ("EQ Q", K), ("EQ Tone", K, BI)]),
        (None, [("Pan", K, BI), None, None, None]),
    ]),
    ("DLY/CHO", "page_dlycho.png", [
        ("Tempo Delay", [("Delay", S), ("Dly Type", S), ("Dly Time", M), ("Dly Spread", K, BI)]),
        (None, [("Dly Fdbk", K), ("Dly Tone", K, BI), ("Dly D/W", K), None]),
        ("Chorus  /  Flanger", [("Chorus", S), ("Cho Type", S), ("Cho Time", K), ("Cho Depth", K)]),
        (None, [("Cho Rate", K), ("Cho Fdbk", K, BI), ("Cho Level", K), None]),
    ]),
    ("VOICE", "page_voice.png", [
        ("Voice", [("Play Mode", S), ("Poly", K), ("Porta", K), ("Porta Auto", S)]),
        ("Unison", [("Unison", S), ("Uni Voices", K), ("Uni Detune", K), ("Uni Phase", K)]),
        (None, [("Uni Spread", K, BI), ("Uni Pitch", K, BI), None, None]),
    ]),
    ("ARP/MIDI", "page_arpmidi.png", [
        ("Arpeggiator", [("Arp", S), ("Arp Type", S), ("Arp Range", S), ("Arp Beat", M)]),
        (None, [("Arp Gate", K), None, None, None]),
        ("Wheel  /  MIDI", [("Src1", M), ("Assign1", M), ("Sens1", K, BI), ("Bend Range", K)]),
        (None, [("Src2", M), ("Assign2", M), ("Sens2", K, BI), None]),
    ]),
]

# The PATCH page (free layout): the LCD with the bank and patch names, and the volume.
LCD_BOX = (330, 92, 1252, 588)            # x0, y0, x1, y1 of the LCD window
BANK_DISPLAY = (360, 150, 862, 110)       # x, y, w, h
PATCH_DISPLAY = (360, 360, 862, 130)
VOLUME_KNOB = (23, 300)                   # top left of the knob widget (a 278 x 107 slot)


# ---- drawing ------------------------------------------------------------------------
def draw_knob_frame(value):
    """One frame: a black knob with a red pointer and a ring of tick dots (value 0..1)."""
    s = 4                                  # supersampling
    n = KNOB * s
    img = Image.new("RGBA", (n, n), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    c = n / 2
    sweep, start = 270.0, 135.0            # degrees, 0 = right, clockwise in screen space
    # tick dots
    for k in range(11):
        a = math.radians(start + sweep * k / 10)
        r = n * 0.47
        x, y = c + r * math.cos(a), c + r * math.sin(a)
        rr = n * 0.018
        d.ellipse((x - rr, y - rr, x + rr, y + rr), fill=(60, 60, 58, 255))
    # body: a dark rim and a slightly lighter top
    rb = n * 0.40
    d.ellipse((c - rb, c - rb, c + rb, c + rb), fill=(12, 12, 12, 255))
    rt = n * 0.35
    for i in range(12):                     # soft top light
        t = i / 11
        r = rt * (1 - 0.25 * t)
        g = int(30 + 22 * t)
        d.ellipse((c - r, c - r - n * 0.01 * t, c + r, c + r - n * 0.01 * t), fill=(g, g, g, 255))
    # pointer
    a = math.radians(start + sweep * value)
    r0, r1 = n * 0.12, n * 0.39
    d.line((c + r0 * math.cos(a), c + r0 * math.sin(a), c + r1 * math.cos(a), c + r1 * math.sin(a)),
           fill=(226, 40, 36, 255), width=int(n * 0.055))
    return img.resize((KNOB, KNOB), Image.LANCZOS)


def make_knob():
    frames = 127
    strip = Image.new("RGBA", (KNOB, KNOB * frames), (0, 0, 0, 0))
    for i in range(frames):
        strip.paste(draw_knob_frame(i / (frames - 1)), (0, KNOB * i))
    strip.save(os.path.join(ASSETS, "knob.png"))
    return strip


def row_rect(r):
    """The Q-Link rectangle of grid row r (all four slots), as the MPC draws it."""
    return (SLOT_X[0] - QLINK_PAD, SLOT_Y[r] - QLINK_PAD, SLOT_X[3] + SLOT_W + QLINK_PAD, SLOT_Y[r] + SLOT_H + QLINK_PAD)


def draw_page(rows):
    img = Image.new("RGB", (W, H), PANEL)
    d = ImageDraw.Draw(img)
    f = font(15)
    bar = 20                               # rows are 24 px apart (between their Q-Link rectangles)
    # group the rows into sections: a header row starts one, None continues it
    sections = []
    for r, (header, _) in enumerate(rows):
        if header is not None or not sections:
            sections.append([header, r, r])
        else:
            sections[-1][2] = r
    for header, r0, r1 in sections:
        top = row_rect(r0)[1] - bar - 1
        bottom = row_rect(r1)[3]
        x0, x1 = SLOT_X[0] - QLINK_PAD - 2, SLOT_X[3] + SLOT_W + QLINK_PAD + 2
        d.rounded_rectangle((x0, top, x1, bottom), radius=6, fill=SECTION, outline=EDGE, width=2)
        d.rounded_rectangle((x0, top, x1, top + bar), radius=6, fill=BAR)
        d.rectangle((x0, top + 10, x1, top + bar), fill=BAR)
        d.text((x0 + 14, top + 2), header or "", font=f, fill=BAR_TEXT)
    return img


def draw_patch_page():
    img = Image.new("RGB", (W, H), PANEL)
    d = ImageDraw.Draw(img)
    # title bar, as on the original's top line
    d.text((24, 18), "Khaki Synth", font=font(40), fill=(30, 30, 30))
    d.text((262, 34), "Virtual Analog", font=font(24), fill=(30, 30, 30))
    badge = (918, 18, 1252, 62)
    d.rectangle(badge, fill=RED, outline=(60, 10, 10), width=2)
    d.text((936, 28), "plays .sy1 patches", font=font(22), fill=(250, 250, 246))
    # the LCD
    d.rounded_rectangle(LCD_BOX, radius=14, fill=LCD, outline=LCD_EDGE, width=4)
    lf = font(18)
    for (x, y, w, h), label in ((BANK_DISPLAY, "BANK"), (PATCH_DISPLAY, "PATCH")):
        d.text((x, y - 28), label, font=lf, fill=(90, 170, 180))
        d.line((x, y + h + 8, x + w, y + h + 8), fill=(30, 70, 76), width=2)
    # the volume knob's place, left of the LCD (like the original's "vol")
    vx, vy = VOLUME_KNOB
    d.text((vx + 6, vy - 36), "Volume", font=font(20), fill=(40, 40, 40))
    return img


def control_json(c):
    if c is None:
        return "empty"
    name, widget = c[0], c[1]
    out = {"param": name, "widget": "knob" if widget == M else widget}
    if widget == M:
        out["overlay"] = "menu"
    if len(c) > 2 and c[2] == BI:
        out["polarity"] = "bipolar"
    return out


def make_ui():
    pages = [{
        "name": "PATCH",
        "layout": "free",
        "background": "page_patch.png",
        "controls": [
            {"param": "Bank", "widget": "display", "x": BANK_DISPLAY[0], "y": BANK_DISPLAY[1], "w": BANK_DISPLAY[2], "h": BANK_DISPLAY[3]},
            {"param": "Patch", "widget": "display", "x": PATCH_DISPLAY[0], "y": PATCH_DISPLAY[1], "w": PATCH_DISPLAY[2], "h": PATCH_DISPLAY[3]},
            {"param": "Volume", "widget": "knob", "x": VOLUME_KNOB[0], "y": VOLUME_KNOB[1]},
        ],
    }]
    for name, file, rows in PAGES:
        controls = []
        for _, row in rows:
            controls += [control_json(c) for c in row]
        while controls and controls[-1] == "empty":
            controls.pop()
        pages.append({"name": name, "background": file, "controls": controls})
    ui = {
        "qlinkGroups": "rows",
        "kit": {"theme": "mono", "accent": argb(CYAN)},
        "knobImage": "knob.png",
        "knobFrames": 127,
        "style": {
            "background": argb(PANEL),
            "accent": argb(RED),
            "text": argb((26, 26, 26)),
            "muted": argb((70, 68, 60)),
            "display": argb(CYAN),
        },
        "pages": pages,
    }
    with open(os.path.join(PROJECT, "ui.json"), "w") as fh:
        json.dump(ui, fh, indent=2)
        fh.write("\n")


def preview(knob_strip, backgrounds):
    """All pages side by side, with knobs and labels roughly where the MPC draws them."""
    k = knob_strip.crop((0, KNOB * 80, KNOB, KNOB * 81))
    tiles = []
    lf, vf = font(20, False), font(22)
    for (name, _, rows), bg in zip(PAGES, backgrounds[1:]):
        img = bg.copy()
        d = ImageDraw.Draw(img)
        for r, (_, row) in enumerate(rows):
            for col, c in enumerate(row):
                if c is None:
                    continue
                x, y = SLOT_X[col], SLOT_Y[r]
                if c[1] == S:
                    d.rounded_rectangle((x + 15, y + 54, x + 263, y + 92), radius=6, fill=(46, 46, 48))
                    d.text((x + 15, y + 14), c[0], font=lf, fill=(70, 68, 60))
                else:
                    img.paste(k, (x + 15, y + 15), k)
                    d.text((x + 104, y + 14), c[0], font=lf, fill=(70, 68, 60))
                    d.text((x + 104, y + 54), "64", font=vf, fill=(26, 26, 26))
        d.text((8, H - 24), name, font=font(18), fill=(120, 30, 30))
        tiles.append(img)
    patch = backgrounds[0].copy()
    d = ImageDraw.Draw(patch)
    for (x, y, w, h), text in ((BANK_DISPLAY, "001: Synth2 Factory"), (PATCH_DISPLAY, "001: Soundtrack")):
        d.text((x + 12, y + h // 2 - 28), text, font=font(54), fill=CYAN)
    patch.paste(k, (VOLUME_KNOB[0] + 15, VOLUME_KNOB[1] + 15), k)
    tiles.insert(0, patch)
    cols = 2
    rows_n = (len(tiles) + cols - 1) // cols
    sheet = Image.new("RGB", (W * cols // 2, H * rows_n // 2), (40, 40, 40))
    for i, t in enumerate(tiles):
        sheet.paste(t.resize((W // 2, H // 2), Image.LANCZOS), ((i % cols) * W // 2, (i // cols) * H // 2))
    sheet.save(os.path.join(HERE, "preview.png"))


def main():
    os.makedirs(ASSETS, exist_ok=True)
    strip = make_knob()
    backgrounds = [draw_patch_page()]
    backgrounds[0].save(os.path.join(ASSETS, "page_patch.png"))
    for _, file, rows in PAGES:
        bg = draw_page(rows)
        bg.save(os.path.join(ASSETS, file))
        backgrounds.append(bg)
    make_ui()
    preview(strip, backgrounds)
    print("wrote assets/, ui.json, art/preview.png")


if __name__ == "__main__":
    main()
