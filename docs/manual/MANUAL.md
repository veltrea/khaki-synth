# Khaki Synth manual (a synth plugin for the MPC)

[日本語](MANUAL.ja.md)

Every screen in this manual was captured on a real MPC One running MPC OS 3.11.0.

This manual keeps two terms apart:

- **Install**: copy the Khaki Synth folder into the `VST2 Plugins` folder on a drive. You do this once
- **Load onto a track**: on the MPC screen, choose Khaki Synth in a track's plugin field. You do this for each track that uses Khaki Synth

## Khaki Synth plays Synth1 patch files on the MPC

Khaki Synth is a synthesizer plugin (VST2, instrument) that runs inside an Akai MPC.
It is a Synth1-style synth and reads and plays Synth1 patch files (`.sy1`).

The sound engine is the source code of [Oxo Synth2](https://github.com/chab/oxo_synth2), used unchanged.
Oxo Synth2 is Francois Chabloz's open recreation of Synth1 (MIT license).
Khaki Synth is veltrea's personal port to the MPC.
Please do not contact the authors of Oxo Synth2 or Synth1 about Khaki Synth.

- Free. The source code is public (MIT license)
- 186 patches included
- You can add your own `.sy1` files

## It needs an MPC with MPC OS 3.10.1 or later

- MPC OS 3.10.1 or later is required. Older versions ignore the plugin folder
- It does not run on the MPC Sample
- The author has tested it only on the MPC One

**Akai (inMusic) does not support third-party plugins.**
If something goes wrong with Khaki Synth, Akai support cannot help.
A faulty plugin can freeze the MPC. Save your work often.

## To install, copy one folder to `VST2 Plugins` and turn on two settings

1. Download the zip from [Releases](https://github.com/veltrea/khaki-synth/releases) and unzip it.
2. Copy the `veltrea - VST - Khaki Synth` folder into the `VST2 Plugins` folder on an MPC drive.
   - The drive can be an SD card, a USB drive or the MPC's internal drive
   - `VST2 Plugins` goes at the top level of the drive. Create it if it is not there
   - Do not rename the folder. The MPC finds the plugin by this name

   ```
   (top of the drive)
   └ VST2 Plugins
      └ veltrea - VST - Khaki Synth
         ├ plugin.json
         ├ version.xml
         └ VST
   ```

3. On the MPC, open **Preferences → ENHANCEMENTS** and tick both:
   - **ENABLE ENHANCEMENTS**
   - **EXTERNAL PLUGIN SUPPORT**
4. Insert the drive in the MPC. If the plugin does not appear, restart the MPC.

How to check the MPC OS version, and pictures of this settings screen, are in [Getting your MPC ready for external plugins](https://veltrea.github.io/mpc-plugin-setup-guide/).

## To load it onto a track, double-tap the track name in the Track Mixer and choose Khaki Synth in the PLUGIN field

Khaki Synth is an instrument plugin, so it goes on a plugin track.

Open a project (the song data) first. Without one, the Track Mixer has no tracks to edit.

- To use Khaki Synth in a project you already have, open that project first
- To start fresh, create a project with **NEW PROJECT** at the bottom right of the first menu page

1. Press the **Menu** button and tap **TRACK MIXER**

   ![The menu screen with TRACK MIXER framed in red](images/17_menu_track_mixer.png)

2. The Track Mixer opens. Double-tap the name of the track to load Khaki Synth onto (here track 4, "Plugin 001", framed in white)

   ![The Track Mixer. The name of track 4, Plugin 001, is framed in white](images/18_track_mixer.png)

3. A window titled **TRACK SETTINGS** opens. In the middle of it is a field with a small **PLUGIN** label at its top left (the **PRESET** field is to its right). Double-tap this field. A single tap only puts a red frame around it; it does not open the list
   - If you cannot see the PLUGIN field, scroll the window up or down with your finger

   ![The TRACK SETTINGS window. The PLUGIN field has a red frame](images/19_track_settings.png)

4. The plugin list opens. Choose **External Plugins → veltrea → Khaki Synth** and tap **SELECT**

   ![The plugin list. Khaki Synth is selected under External Plugins → veltrea, and SELECT at the bottom right is lit while pressed](images/20_plugin_list_select.png)

5. Khaki Synth is loaded onto the track and you return to the Track Mixer, on the tab you had open before TRACK SETTINGS (VOLUME, SENDS, EFFECTS and so on)

   ![The Track Mixer after tapping SELECT, with the EFFECTS tab selected](images/21_track_mixer_after_select.png)

### You can also load it from Track View

In Track View, double-tapping a track's plugin field opens the same plugin list.
Below, track 4 uses Khaki Synth.

![Track View. Track 4, Plugin 001, shows Khaki Synth and the patch Soundtrack](images/15_track_view.png)

![The plugin list. Khaki Synth is inside veltrea, inside External Plugins](images/16_plugin_list.png)

## On the MPC One, the Prog Edit button opens the plugin screen

Select the Khaki Synth track and press the **Prog Edit** button. The Khaki Synth screen opens.
The button says "Prog", but on a plugin track it opens the plugin's screen.

Other ways to open it:

- Menu → Track Edit
- On the main screen, tap the round right-arrow icon to the right of the plugin name in the track area

The MPC manual says other models use the Track Edit button. The author has tested this only on the MPC One.

## The screen has 10 pages, switched with the 6 buttons along the bottom

Pressing the same button again switches to its second page.
A button with two small squares under it has two pages.

| Button | 1st press | 2nd press |
|---|---|---|
| PATCH | PATCH | — |
| OSC | OSC | OSC MOD |
| FILTER | FILTER | AMP |
| LFO | LFO | — |
| FX/EQ | FX/EQ | DLY/CHO |
| VOICE | VOICE | ARP/MIDI |

Touching a control on the screen draws an orange frame around its group of four.
The controls in the frame follow the MPC's Q-Link knobs.

The control names are the same as in Synth1.
For what each control does, see the [Synth1 manual](https://daichilab.sakura.ne.jp/softsynth/synmanu/readme.html).

### PATCH: choose the bank and patch, and set the overall volume

![PATCH page. Bank shows 000: Madame Eljay, Patch shows 001: Soundtrack](images/02_patch.png)

- **Bank**: a set of patches. Turn it to change the bank
- **Patch**: a patch in the bank. Turn it to change the patch
- **Volume**: Khaki Synth's overall volume. Synth1 does not have this control; Khaki Synth adds it

### OSC: the two oscillators and the sub oscillator

![OSC page](images/03_osc.png)

Osc1 Wave, Osc1 Det, Osc1 FM, Tune, Sub Wave, Sub Level, Sub Oct, Key Shift, Osc2 Wave, Osc2 Pitch, Osc2 Fine, Osc2 Track, Osc Mix, P/W, Ring, Sync

### OSC MOD: the envelope that modulates the oscillators

![OSC MOD page](images/04_osc_mod.png)

M.Env, M.Env A, M.Env D, M.Env Amt, M.Env Dest, Osc Phase

### FILTER: the filter and its envelope

![FILTER page](images/05_filter.png)

Cutoff, Reso, Sat, Flt Track, Flt Type, Flt Amt, Flt Vel, Flt A, Flt D, Flt S, Flt R

### AMP: the volume envelope

![AMP page](images/06_amp.png)

Amp A, Amp D, Amp S, Amp R, Gain, Amp Vel

### LFO: the two LFOs

![LFO page](images/07_lfo.png)

LFO1, LFO1 Wave, LFO1 Speed, LFO1 Amt, LFO1 Dest, LFO1 Tempo, LFO1 Key; LFO2 has the same controls.

### FX/EQ: effect, equalizer and pan

![FX/EQ page](images/08_fx_eq.png)

Effect, FX Type, FX Ctrl1, FX Ctrl2, FX Level, EQ Freq, EQ Level, EQ Q, EQ Tone, Pan

### DLY/CHO: delay and chorus

![DLY/CHO page](images/09_dly_cho.png)

Delay, Dly Type, Dly Time, Dly Spread, Dly Fdbk, Dly Tone, Dly D/W, Chorus, Cho Type, Cho Time, Cho Depth, Cho Rate, Cho Fdbk, Cho Level

### VOICE: play mode and unison

![VOICE page](images/10_voice.png)

Play Mode, Poly, Porta, Porta Auto, Unison, Uni Voices, Uni Detune, Uni Phase, Uni Spread, Uni Pitch

Unison (stacking several copies of each note) uses more processing. If the sound breaks up on the MPC, lower Uni Voices.

### ARP/MIDI: the arpeggiator and the wheel assignments

![ARP/MIDI page](images/11_arp_midi.png)

Arp, Arp Type, Arp Range, Arp Beat, Arp Gate, Src1, Assign1, Sens1, Bend Range, Src2, Assign2, Sens2

## There are three ways to choose a patch, and all give the same sound

### 1. Turn the Bank and Patch controls on the PATCH page

See "PATCH" above.

### 2. Double-tap the PRESET field at the top of the screen for a list of patches

![The PRESET list: Soundtrack, Analog Strings, DX7 Tubular Bells and more in one column](images/12_preset_menu.png)

This list shows every patch in one column, not in bank folders.
The MPC's PRESET list cannot show an external plugin's patches in folders.

### 3. Press the folder icon to the right of PRESET to choose from bank folders

The Load screen opens with each bank as a folder.

![The Load screen with two folders, Madame Eljay and Synth2 Factory](images/13_load_banks.png)

Open a folder to see its patches in number order. Choose one and press **LOAD**.

![Inside the Madame Eljay folder, starting with 001 Soundtrack.xpl](images/14_load_bank_contents.png)

Each time Khaki Synth is loaded onto a track, it writes the files for this screen (`.xpl`) to:

```
MPC Documents/Plugin Presets/Instruments/veltrea - VST - Khaki Synth/
```

It writes only files that are missing or whose content changed.
It never changes or deletes presets you saved yourself.

## 186 patches are included

- **Madame Eljay**: 128
- **Synth2 Factory**: 58 (the first is INIT, a blank patch)

Both come with Oxo Synth2. Synth1's own patch collections are not included.

## Put your own `.sy1` files in `VST2 Plugins/Presets` and they join Khaki Synth's patches

Connect the drive to a computer and create these folders:

1. In the `VST2 Plugins` folder on the drive where Khaki Synth is installed, create a `Presets` folder
2. In `Presets`, create a folder named `veltrea - VST - Khaki Synth`, the same name as the plugin folder
3. In it, create folders with any names and put `.sy1` files in them. Each folder becomes one bank

```
(top of the drive)
└ VST2 Plugins
   ├ veltrea - VST - Khaki Synth      ← the plugin
   └ Presets                          ← create this
      └ veltrea - VST - Khaki Synth   ← create this, same name as the plugin
         ├ My Pads                    ← any name; one folder = one bank
         │  ├ patch1.sy1
         │  └ patch2.sy1
         └ My Leads
            └ patch3.sy1
```

- `.sy1` files placed outside a folder form one bank named "User"
- Up to 128 banks and 1024 patches in total. Anything beyond that is not read
- Khaki Synth reads the `.sy1` files when it is loaded onto a track. After adding files, choose [NONE] (no plugin) in the track's plugin field, then choose Khaki Synth again

On the MPC, the internal drive appears as "User", and an SD card or USB drive appears under its own name (the left column of the Load screen above).

## To uninstall it, delete the Khaki Synth folder from `VST2 Plugins`

Delete the `veltrea - VST - Khaki Synth` folder in `VST2 Plugins`.
Projects that used Khaki Synth still open, but without Khaki Synth's sound.

If the MPC freezes or the plugin does not appear, also delete this folder and restart the MPC.

## Known problems and things not yet tested

- The Bank field sometimes shows a bank name from an earlier version (such as "000: Init"). Khaki Synth returns the right name; the MPC seems to remember an old list. Not fixed yet
- A broken `.sy1` file is loaded as a patch without any warning
- Khaki Synth appears in the INSTRUMENTS list opened with the SOUNDS button, but double-tapping its picture does not open the Khaki Synth screen. Tap **EDIT INSTRUMENT** at the bottom right to open it. To load it onto a track, use the Track Mixer method above

![The INSTRUMENTS list in SOUNDS. Khaki Synth is in the bottom row; EDIT INSTRUMENT is at the bottom right](images/22_sounds_instruments.png)

- CPU load on the MPC has not been measured. On the MPC One it feels light. Heavy patches that use unison may be too heavy for older models

## License

- Khaki Synth: MIT license. Copyright (c) 2026 veltrea
- Sound engine (Oxo Synth2 EngineCore): MIT license. Copyright (c) 2026 Francois Chabloz, sl23, Eufex
- Included patches: from the Oxo Synth2 repository
- Synth1 is the work of Daichi Laboratory

Source code: https://github.com/veltrea/khaki-synth
