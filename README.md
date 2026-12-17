# Khaki Synth

A Synth1-style synthesizer plugin (VST2, instrument) for the Akai MPC. It plays Synth1 `.sy1`
patches. The sound engine is taken from [Oxo Synth2](https://github.com/chab/oxo_synth2), an
open-source (MIT) recreation of Synth1 by Francois Chabloz. This is an independent port, not
made or supported by the Oxo Synth2 author or by the author of Synth1. The names "Oxo" and
"Oxo Synth2" belong to their author, so this port uses its own name.

## Manual

The illustrated manual is [docs/manual/MANUAL.md](docs/manual/MANUAL.md).

## Install

Download the zip from [Releases](https://github.com/veltrea/khaki-synth/releases), unzip it and
copy the folder `veltrea - VST - Khaki Synth` into the `VST2 Plugins` folder on your MPC's drive
(SD card, USB drive or internal drive). It needs MPC OS 3.10.1 or later with external plugin
support turned on. It does not run on the MPC Sample.

## What it is

- The sound engine is the original `EngineCore` code, copied unchanged into `src/engine/`
  (upstream commit `5a7765b`).
- `src/KhakiSynth.cpp` connects the engine to the MPC framework: 99 original parameters,
  plus Volume, Bank and Patch.
- The screen is redrawn for the MPC in the colours of the original (khaki panel, dark
  section bars, black knobs with a red pointer, a cyan patch display).
- 186 patches: the "Madame Eljay" starter bank (128) and "Synth2 Factory" (58, starting
  with the original INIT), read from `.sy1` files.

## Pages

The knobs are the same as Synth1's. For what each one does, see the
[Synth1 manual](https://daichilab.sakura.ne.jp/softsynth/synmanu/readmeeng.html).

| Function key | First press | Second press |
|---|---|---|
| 1 | PATCH (bank and patch name, volume) | |
| 2 | OSC | OSC MOD |
| 3 | FILTER | AMP |
| 4 | LFO | |
| 5 | FX/EQ | DLY/CHO |
| 6 | VOICE | ARP/MIDI |

On the PATCH page, turn the Bank and Patch knobs to change the sound. The MPC's own program
list selects the same patches.

## Your own patches

On the drive where you installed Khaki Synth, make a `Presets` folder inside `VST2 Plugins`.
Inside it, make a folder with the same name as the plugin folder, `veltrea - VST - Khaki Synth`, and put your `.sy1` files there.

```
(top of the drive)
└ VST2 Plugins
   ├ veltrea - VST - Khaki Synth      <- the plugin (the folder you installed)
   └ Presets                          <- make this
      └ veltrea - VST - Khaki Synth   <- make this; same name as the plugin folder
         ├ My Pads                    <- any name; each folder is one bank
         │  ├ patch1.sy1
         │  └ patch2.sy1
         └ My Leads
            └ patch3.sy1
```

Each folder inside `veltrea - VST - Khaki Synth` becomes one bank; loose files form a bank called "User".
They are read when the plugin loads. At most 128 banks and 1024 patches; files beyond that are not read.

## Banks as folders in the MPC's Load screen

The MPC's PRESET menu lists all patches in one flat list (the MPC gives folders there only to
its own built-in synths). The folder icon beside the PRESET name opens the Load screen, which
shows `MPC Documents/Plugin Presets/Instruments/veltrea - VST - Khaki Synth/`. Each time the
plugin loads, it writes every patch there as `<bank>/NNN <name>.xpl`, so the banks show up as
folders. It writes only missing or changed files, keeps a list of the files it wrote
(`.khaki-synth-written`), and never changes or removes presets you saved yourself.
`tools/test_user_banks.py` tests this on a computer with a fake MPC drive.

## Build

Put the [MPC Plugin SDK](https://github.com/inmusic-software/mpc-plugin-builder-sdk) in `../sdk`
(next to this folder). The SDK headers this plugin needs are copied into `src/`
(`mpc_plugin.h` and its neighbours, with additions not yet in the public SDK: reading `.sy1`
folders and the user preset folder), so the public SDK is enough. In this folder:

```
python3 art/make_art.py          # draws the pictures and ui.json
python3 art/make_skins.py        # generates skins/ and the page keys
sh tools/package.sh              # builds (Mac test build, 32-bit and 64-bit ARM)
```

The result is `build/veltrea - VST - Khaki Synth/`. It needs MPC OS 3.10.1 or later with
external plugin support turned on. It does not run on the MPC Sample.

## What has been checked

- All three builds (Mac, 32-bit ARM, 64-bit ARM) compile with no warnings.
- `host_sim` passes all 19 checks (state save and restore, silence after all-notes-off,
  no NaN, no clipping, no denormals).
- Runs on an MPC One (OS 3.10.1.12): patches load from the Bank and Patch knobs, the
  PRESET menu and the Load screen, and sound the same as on a computer.
- `tests/compare/run.sh` plays every one of the patches through the built plugin and
  compares it with the original engine driven the way the original VST3 plugin drives it.
  They match (at the last full run, 170 of 187 were bit-identical and the other 17 differed by
  at most 1e-30: the plugin writes exact zeros for values below 1e-30).

## Not checked yet

- **CPU on the MPC has not been measured.** It plays smoothly on an MPC One by ear. On an M1 Max, three notes take 0.22% of one core with INIT
  and 3.4% with the heaviest patch (One Finger Phazed Pad, unison). The SDK documents say
  the older MPCs (X, Live, One; Cortex-A17) are 15 to 25 times slower and a plugin should
  stay under 15%. Heavy unison patches will likely be too much for those models.
- Your own banks and large numbers of patches have been tested only on a computer.

## Known problems

- The Bank display sometimes shows a bank name from an older build of the plugin (for
  example "000: Init"). The plugin itself returns the right name; the MPC seems to keep an
  old list. Not solved.
- Damaged `.sy1` files are loaded as patches without a warning.

## Licenses

- Engine code (`src/engine/`): MIT, Copyright (c) 2026 Francois Chabloz, sl23, Eufex.
  See `src/engine/LICENSE`.
- `tests/compare/Jobs.hpp`: from the same repository, MIT.
- Patches in `Content/Presets/`: from the same repository (`Shared/Resources`).
- Synth1 is a work of its own author; no Synth1 banks are included.
- `src/mpc_plugin.h`, `src/mpc_resources.h`, `src/mpc_levellog.h`, `src/mpc_vst2_abi.h`: from the
  MPC Plugin SDK, MIT, Copyright (c) 2026 inMusic Brands, Inc., with additions by veltrea (MIT).
- The glue code, pictures and scripts in this folder: MIT, Copyright (c) 2026 veltrea.
