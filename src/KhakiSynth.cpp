// Khaki Synth for the MPC (veltrea)
//
// The sound engine is Oxo Synth2's EngineCore (https://github.com/chab/oxo_synth2,
// MIT License, Copyright (c) 2026 Francois Chabloz), copied unchanged into
// src/engine/ (commit in src/engine/UPSTREAM_COMMIT.txt). It is a Synth1
// recreation tuned against renders of the original. This file only connects
// that engine to the MPC Plugin SDK; it makes no sound of its own.
//
// Signal flow: everything happens inside oxo::s2::Synth (see src/engine/Synth.hpp):
//   2 oscillators + sub osc -> filter -> amp envelope (per voice, up to 32 voices)
//   -> effect -> pan -> delay -> chorus -> EQ -> volume
//
// Parameters (the order is permanent once projects use the plugin):
//   0      Volume  - the original's "vol" knob (0..127, 64 = 0 dB). Not part of a patch.
//   1      Bank    - which bank (folder of .sy1 files) the Patch knob picks from
//   2      Patch   - which patch of that bank; turning Bank or Patch loads the patch
//   3..101 the 99 Synth1 parameters, in Synth1's own order (engine id = index - 3),
//          with the engine's native integer values (0..127 knobs, choice numbers).
//
// Bank and Patch come before the 99 patch parameters on purpose: when the MPC
// restores a project it writes the parameters in this order, so the patch is
// loaded first and the saved knob values (the user's edits) are written over it.
//
// Patches: every .sy1 file in Content/Presets and in the user's preset folder
// (VST2 Plugins/Presets/<plugin folder>/) becomes a program. Each subfolder is
// a bank; loose .sy1 files form a bank of their own. Files are read once, in
// the constructor.

#include "mpc_plugin.h"

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wc++20-extensions" // Envelope.hpp: a defaulted operator==
#endif
#include "engine/InitPatch.hpp"
#include "engine/ParamFormat.hpp"
#include "engine/Sy1Codec.hpp"
#include "engine/Synth.hpp"
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

#include <algorithm>
#include <climits>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <memory>
#include <string>
#include <vector>

#if !defined(_WIN32)
#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace s2 = oxo::s2;

namespace {

constexpr int kVolume = 0;
constexpr int kBank = 1;
constexpr int kPatch = 2;
constexpr int kFirstEngine = 3; // plugin parameter of engine id 0
constexpr int kMaxPrograms = 1024;
constexpr int kMaxBanks = 128;

inline int engineIndex(int pluginIndex) { return pluginIndex - kFirstEngine; }
inline int pluginIndex(int engineId) { return engineId + kFirstEngine; }

// Short names for the MPC screen (the knob labels; ui.json refers to them).
const char* const kShortNames[s2::kParamCount] = {
    "Osc1 Wave", "Osc2 Wave", "Osc2 Pitch", "Osc2 Fine", "Osc2 Track", "Osc Mix", "Sync", "Ring",
    "P/W", "Key Shift", "M.Env", "M.Env Amt", "M.Env A", "M.Env D",
    "Flt Type", "Flt A", "Flt D", "Flt S", "Flt R", "Cutoff",
    "Reso", "Flt Amt", "Flt Track", "Sat", "Flt Vel",
    "Amp A", "Amp D", "Amp S", "Amp R", "Gain", "Amp Vel",
    "Arp Type", "Arp Range", "Arp Beat", "Arp Gate", "Dly Time", "Dly Fdbk", "Dly D/W",
    "Play Mode", "Porta", "Bend Range", "LFO1 Dest", "LFO1 Wave", "LFO1 Speed", "LFO1 Amt", "Osc1 FM",
    "LFO2 Dest", "LFO2 Wave", "LFO2 Speed", "LFO2 Amt", "Sens1", "Sens2",
    "Cho Time", "Cho Depth", "Cho Rate", "Cho Fdbk", "Cho Level",
    "LFO1", "LFO2", "Arp", "EQ Tone", "EQ Freq", "EQ Level", "EQ Q", "Cho Type", "Delay", "Chorus",
    "LFO1 Tempo", "LFO1 Key", "LFO2 Tempo", "LFO2 Key", "M.Env Dest", "Tune",
    "Unison", "Porta Auto", "Uni Detune", "Osc1 Det", "Effect", "FX Type", "FX Ctrl1",
    "FX Ctrl2", "FX Level", "Dly Type", "Dly Spread", "Uni Spread", "Uni Pitch",
    "Src1", "Assign1", "Src2", "Assign2", "Pan", "Osc Phase", "Uni Phase",
    "Uni Voices", "Poly", "Sub Level", "Sub Wave", "Sub Oct", "Dly Tone",
};

// Choice labels (short enough for the MPC's segment switches). The choice
// index is (engine value - min) except where noted.
struct ChoiceDef { int id; std::vector<std::string> labels; };

std::vector<std::string> divisionLabels(int id, int count)
{
    std::vector<std::string> out;
    for (int v = 0; v < count; ++v) out.push_back(s2::FormatParam(id, v));
    return out;
}

const std::vector<ChoiceDef>& choiceDefs()
{
    static const std::vector<ChoiceDef> defs = {
        {s2::kOsc1Shape, {"Sine", "Saw", "Pulse", "Tri"}},
        {s2::kOsc2Shape, {"Saw", "Pulse", "Tri", "Noise"}},
        {s2::kSubShape, {"Sine", "Tri", "Saw", "Sq"}},
        {s2::kSubOctave, {"0 oct", "-1 oct"}},
        {s2::kOsc2KbdTrack, {"Off", "On"}},
        {s2::kFilterType, {"LP12", "LP24", "HP12", "BP12", "LPDL"}},
        {s2::kLfo1Type, {"Saw", "Tri", "Square", "S&H", "Smooth", "Sine"}},
        {s2::kLfo2Type, {"Saw", "Tri", "Square", "S&H", "Smooth", "Sine"}},
        {s2::kLfo1Dest, {"Osc2", "Osc1+2", "Filter", "Amp", "P/W", "FM", "Pan"}},
        {s2::kLfo2Dest, {"Osc2", "Osc1+2", "Filter", "Amp", "P/W", "FM", "Pan"}},
        {s2::kModEnvDest, {"Osc2", "FM", "P/W"}},
        {s2::kArpType, {"Up&Down", "Up", "Down", "Random"}},
        {s2::kArpOctRange, {"1 oct", "2 oct", "3 oct", "4 oct"}},
        {s2::kArpBeat, divisionLabels(s2::kArpBeat, 19)},
        {s2::kDelayTime, divisionLabels(s2::kDelayTime, 20)},
        {s2::kDelayType, {"ST", "X", "PP"}},
        {s2::kPlayMode, {"Poly", "Mono", "Legato"}},
        {s2::kChorusType, {"x1", "x2", "x4"}}, // engine 1, 2, 4 (3 plays as 2)
        {s2::kEffectType, {"AD1", "AD2", "DD", "DECI", "RM", "COMP", "PH1", "PH2", "PH3", "PH4"}},
    };
    return defs;
}

const ChoiceDef* findChoice(int id)
{
    for (const ChoiceDef& d : choiceDefs()) if (d.id == id) return &d;
    return nullptr;
}

// MIDI control routing: source words (status << 8 | data1) and Synth1's assign list.
const int kAssignTargets[] = {
    76, 45, 95, 2, 12, 13, 11, 5, 8, 91, 15, 16, 17, 18, 19, 20, 21, 23, 22, 25, 26, 27, 28, 29, 79, 80, 81,
    61, 62, 63, 60, 90, 35, 36, 37, 83, 98, 52, 53, 54, 55, 56, 39, 75, 92, 84, 85, 34, 43, 44, 48, 49,
};
constexpr int kNumAssign = (int)(sizeof kAssignTargets / sizeof kAssignTargets[0]);

const char* ccName(int cc)
{
    switch (cc)
    {
    case 1: return "mod wheel"; case 2: return "breath"; case 4: return "foot"; case 5: return "porta time";
    case 7: return "volume"; case 8: return "balance"; case 10: return "pan"; case 11: return "expression";
    case 64: return "sustain"; case 65: return "portamento"; case 66: return "sostenuto"; case 67: return "soft";
    case 71: return "resonance"; case 72: return "release"; case 73: return "attack"; case 74: return "cutoff";
    case 91: return "reverb"; case 93: return "chorus";
    default: return "cc";
    }
}

// Src choice: 0 none, 1 pitch bend, 2 channel pressure, 3 + n = CC n.
std::vector<std::string> srcLabels()
{
    std::vector<std::string> out = {"none", "pitch bend", "ch pressure"};
    char b[32];
    for (int cc = 0; cc < 128; ++cc) { std::snprintf(b, sizeof b, "#%d:%s", cc, ccName(cc)); out.push_back(b); }
    return out;
}
int srcToEngine(int choice)
{
    if (choice <= 0) return -1;
    if (choice == 1) return 0xE000;
    if (choice == 2) return 0xD000;
    return 0xB000 | std::min(choice - 3, 127);
}
int srcFromEngine(int word)
{
    switch ((word >> 8) & 0xF0)
    {
    case 0xB0: return 3 + (word & 0x7F);
    case 0xE0: return 1;
    case 0xD0: return 2;
    default: return 0;
    }
}

// Assign choice: 0 none, 1 + k = kAssignTargets[k].
std::vector<std::string> assignLabels()
{
    std::vector<std::string> out = {"none"};
    for (int t : kAssignTargets) out.push_back(kShortNames[t]);
    return out;
}
int assignToEngine(int choice) { return choice <= 0 || choice > kNumAssign ? -1 : kAssignTargets[choice - 1]; }
int assignFromEngine(int target)
{
    for (int k = 0; k < kNumAssign; ++k) if (kAssignTargets[k] == target) return k + 1;
    return 0;
}

bool isSrc(int id) { return id == s2::kCtrlSrc1 || id == s2::kCtrlSrc2; }
bool isAssign(int id) { return id == s2::kCtrlAssign1 || id == s2::kCtrlAssign2; }
bool isOnOff(int id)
{
    return s2::FormatParam(id, 0) == "off" && s2::FormatParam(id, 1) == "on" && s2::kParams[id].min == 0 && s2::kParams[id].max == 1;
}

// Plugin plain value <-> engine native value.
float toPlain(int id, int32_t v)
{
    v = s2::ClampValue(id, v);
    if (isSrc(id)) return (float)srcFromEngine(v);
    if (isAssign(id)) return (float)assignFromEngine(v);
    if (id == s2::kChorusType) return (float)(v >= 4 ? 2 : v >= 2 ? 1 : 0);
    if (findChoice(id) != nullptr) return (float)(v - s2::kParams[id].min);
    return (float)v;
}
int32_t toEngine(int id, float plain)
{
    const int p = (int)std::lround(plain);
    if (isSrc(id)) return srcToEngine(p);
    if (isAssign(id)) return assignToEngine(p);
    if (id == s2::kChorusType) return p >= 2 ? 4 : p == 1 ? 2 : 1;
    if (findChoice(id) != nullptr) return s2::ClampValue(id, s2::kParams[id].min + p);
    return s2::ClampValue(id, p);
}

bool validUtf8(const std::string& s)
{
    for (size_t i = 0; i < s.size();)
    {
        const unsigned char c = (unsigned char)s[i];
        const size_t extra = c < 0x80 ? 0 : (c >> 5) == 6 ? 1 : (c >> 4) == 14 ? 2 : (c >> 3) == 30 ? 3 : 99;
        if (extra == 99 || i + extra >= s.size()) return false; // a bad lead byte, or cut off at the end
        for (size_t k = 1; k <= extra; ++k)
            if (((unsigned char)s[i + k] >> 6) != 2) return false;
        i += extra + 1;
    }
    return true;
}

// At most `max` bytes, cut on a character boundary.
std::string cutUtf8(std::string s, size_t max)
{
    if (s.size() <= max) return s;
    size_t n = max;
    while (n > 0 && ((unsigned char)s[n] >> 6) == 2) --n;
    s.resize(n);
    return s;
}

std::string trim(std::string s)
{
    while (!s.empty() && (s.back() == ' ' || s.back() == '\t' || s.back() == '\r')) s.pop_back();
    size_t a = 0;
    while (a < s.size() && (s[a] == ' ' || s[a] == '\t')) ++a;
    return s.substr(a);
}

// Subfolders of `folder`, sorted (hidden ones skipped). Constructor only.
std::vector<std::string> listFolders(const std::string& folder)
{
    std::vector<std::string> out;
#if !defined(_WIN32)
    if (DIR* d = opendir(folder.c_str()))
    {
        while (dirent* e = readdir(d))
        {
            const std::string n = e->d_name;
            if (n.empty() || n[0] == '.') continue;
            struct stat st;
            if (stat((folder + "/" + n).c_str(), &st) == 0 && S_ISDIR(st.st_mode)) out.push_back(n);
        }
        closedir(d);
    }
    std::sort(out.begin(), out.end());
#else
    (void)folder;
#endif
    return out;
}

} // namespace

class KhakiSynth : public mpc::Plugin
{
public:
    KhakiSynth() : mpc::Plugin(makeInfo()), synth_(new s2::Synth())
    {
        // 1. Read the patches first: the Bank / Patch ranges depend on them.
        addSy1Root(mpc::contentPath("Presets"), "Presets");
        addSy1Root(userPresetFolder(), "User");
        if (banks_.empty())
        {
            // No patch files at all: one bank with the INIT patch.
            addBank("Init");
            programs_.push_back({"INIT", s2::kInitPatchValues});
            banks_.back().count = 1;
        }
        // The plugin opens on the first patch of "Synth2 Factory", which is INIT.
        // (An "Init" bank of its own made the Patch knob show INIT at every
        // position until the Bank knob was turned, which looked broken.)
        int startBank = 0;
        for (int b = 0; b < (int)banks_.size(); ++b)
            if (banks_[(size_t)b].name == "Synth2 Factory") { startBank = b; break; }

        int largest = 1;
        for (const Bank& b : banks_) largest = std::max(largest, b.count);

        // 2. Parameters.
        addParam(mpc::intParam("volume", "Volume", 0, 127, s2::kVolumeParam.def));
        addParam(mpc::intParam("bank", "Bank", 0, std::max(1, (int)banks_.size() - 1), startBank));
        addParam(mpc::intParam("patch", "Patch", 0, std::max(1, largest - 1), 0));
        for (int id = 0; id < s2::kParamCount; ++id)
        {
            const s2::ParamInfo& info = s2::kParams[id];
            const int def = (int)toPlain(id, info.def);
            if (isSrc(id)) addParam(mpc::choiceParam(info.key, kShortNames[id], srcLabels(), def));
            else if (isAssign(id)) addParam(mpc::choiceParam(info.key, kShortNames[id], assignLabels(), def));
            else if (const ChoiceDef* c = findChoice(id)) addParam(mpc::choiceParam(info.key, kShortNames[id], c->labels, def));
            else if (isOnOff(id)) addParam(mpc::boolParam(info.key, kShortNames[id], def != 0));
            else addParam(mpc::intParam(info.key, kShortNames[id], info.min, info.max, def));
        }

        // 3. Programs, in bank order: the MPC's PRESET menu lists them (one flat list).
        //    Each one is also written as an .xpl file (see writeXplFiles).
        std::vector<XplEntry> xpl;
        for (int b = 0; b < (int)banks_.size(); ++b)
            for (int k = 0; k < banks_[(size_t)b].count; ++k)
            {
                const Patch& p = programs_[(size_t)(banks_[(size_t)b].first + k)];
                std::vector<float> values((size_t)numParams());
                values[kVolume] = param(kVolume).def;
                values[kBank] = (float)b;
                values[kPatch] = (float)k;
                for (int id = 0; id < s2::kParamCount; ++id) values[(size_t)pluginIndex(id)] = toPlain(id, p.values[(size_t)id]);
                xpl.push_back({b, k, chunkFor(values)});
                addProgram(p.name.c_str(), std::move(values));
                programBank_.push_back(b);
            }
        writeXplFiles(xpl);
        currentProgram_ = banks_[(size_t)startBank].first;
        for (int id = 0; id < s2::kParamCount; ++id) sent_[id] = INT32_MIN;
        sentVolume_ = -1;
    }

    // ---- the patch browser (Bank / Patch knobs) --------------------------------
    void parameterChanged(int index, float plainValue) override
    {
        (void)plainValue;
        if ((index != kBank && index != kPatch) || applying_) return;
        const int b = std::clamp(getInt(kBank), 0, (int)banks_.size() - 1);
        // The MPC's own program selection writes Bank, then Patch: Bank already
        // equals the new program's bank then, so it must not load anything yet.
        if (index == kBank && b == programBank_[(size_t)std::clamp(currentProgram(), 0, (int)programBank_.size() - 1)]) return;
        const Bank& bank = banks_[(size_t)b];
        const int program = bank.first + std::clamp(getInt(kPatch), 0, bank.count - 1);
        if (program == currentProgram()) return;
        loadPatch(program);
    }

    // Loads program `program` into the 99 patch parameters only: the volume
    // stays (as in the original), and Bank / Patch keep the values the knob
    // was turned to (rewriting the knob that is being turned makes it jump).
    void loadPatch(int program)
    {
        applying_ = true;
        currentProgram_ = program;
        const s2::PatchValues& v = programs_[(size_t)program].values;
        for (int id = 0; id < s2::kParamCount; ++id) set(pluginIndex(id), toPlain(id, v[(size_t)id]));
        stateLoadPending_.store(true, std::memory_order_release); // process() -> reset(): the patch switch fade
        for (int id = 0; id < s2::kParamCount; ++id) notifyHostParameterChanged(pluginIndex(id));
        requestDisplayUpdate();
        applying_ = false;
    }

    // ---- state loading (a user .xpl preset, a project) -------------------------
    // The framework's internalLoadState() only sets the values: without telling
    // the MPC, its screen kept showing the old knob values until the plugin
    // screen was closed and opened again. Khaki Synth has no extra state.
    void loadExtraState(const uint8_t* data, size_t size) override
    {
        (void)data; (void)size;
        notifyAllParameters();
    }
    void stateLoadedWithoutExtra() override { notifyAllParameters(); }
    void notifyAllParameters()
    {
        for (int k = 0; k < numParams(); ++k) notifyHostParameterChanged(k);
        requestDisplayUpdate();
    }

    bool formatValue(int index, float plainValue, std::string& out) override
    {
        const int v = (int)std::lround(plainValue);
        char b[64];
        if (index == kVolume) { out = s2::FormatParam(s2::kVolumeParamId, v); return true; }
        if (index == kBank)
        {
            const int i = std::clamp(v, 0, (int)banks_.size() - 1);
            std::snprintf(b, sizeof b, "%03d: %s", i, banks_[(size_t)i].name.c_str());
            out = b;
            return true;
        }
        if (index == kPatch)
        {
            const Bank& bank = banks_[(size_t)std::clamp(getInt(kBank), 0, (int)banks_.size() - 1)];
            const int k = std::clamp(v, 0, bank.count - 1);
            std::snprintf(b, sizeof b, "%03d: %s", k + 1, programs_[(size_t)(bank.first + k)].name.c_str());
            out = b;
            return true;
        }
        const int id = engineIndex(index);
        if (id < 0 || id >= s2::kParamCount) return false;
        if (isSrc(id) || isAssign(id) || findChoice(id) != nullptr || isOnOff(id)) return false; // the choice labels
        const int sync = s2::TempoSyncSwitch(id);
        const bool tempoSync = sync >= 0 && getInt(pluginIndex(sync)) != 0;
        const int effectType = getInt(pluginIndex(s2::kEffectType));
        out = s2::FormatParam(id, toEngine(id, plainValue), tempoSync, effectType);
        return true;
    }

    // ---- audio -------------------------------------------------------------------
    void prepare(double sampleRate, int maxBlockSize) override
    {
        (void)maxBlockSize;
        synth_->SetSampleRate(sampleRate); // allocates the delay lines: not in process()
        hardReset_ = true;
    }

    void reset() override
    {
        // After prepare / resume: everything off. After a program change or a
        // project load (the framework calls reset() then too): the original's
        // patch switch, a short fade while the new values land, notes keep playing.
        if (hardReset_) { synth_->Reset(); hardReset_ = false; }
        else { synth_->ClearDelay(); synth_->BeginPatchChange(); }
        for (int id = 0; id < s2::kParamCount; ++id) sent_[id] = INT32_MIN;
        sentVolume_ = -1;
    }

    void process(mpc::ProcessContext& ctx) override
    {
        const int n = ctx.numFrames;
        float* left = ctx.outputs[0];
        float* right = ctx.numOutputs > 1 ? ctx.outputs[1] : nullptr;
        if (right == nullptr) right = scratch_;
        if (n <= 0) return;

        syncParameters();
        const mpc::Transport& t = ctx.transport;
        synth_->SetTransport(t.tempoValid ? t.bpm : 120.0, t.ppqValid ? t.ppqPos : 0.0, t.playing);

        // Render up to each MIDI event, then apply it. Notes start on the
        // original's 16-sample grid (s2::NoteEventOffset); the rest is exact.
        synth_->BeginBlock(n);
        int pos = 0;
        for (int i = 0; i < ctx.numMidiEvents; ++i)
        {
            const mpc::MidiEvent& e = ctx.midi[i];
            const bool note = e.isNoteOn() || e.isNoteOff();
            const int at = std::clamp(note ? s2::NoteEventOffset(e.sampleOffset) : e.sampleOffset, pos, n);
            if (at > pos) { renderChunk(left, right, pos, at - pos); pos = at; }
            if (e.isNoteOn()) synth_->NoteOn(e.note(), e.velocity());
            else if (e.isNoteOff()) synth_->NoteOff(e.note());
            else if (e.isController()) synth_->ControlChange(e.controller(), e.controllerValue());
            else if (e.isPitchBend()) synth_->PitchBend(e.pitchBend() + 8192);
            else if (e.isAftertouch()) synth_->ChannelPressure(e.data[1]);
        }
        if (pos < n) renderChunk(left, right, pos, n - pos);

        // Release tails end in values far below hearing (< 1e-30): send exact
        // zeros, so nothing after the plugin spends time on denormal numbers.
        for (int i = 0; i < n; ++i)
        {
            if (std::fabs(left[i]) < 1e-30f) left[i] = 0.0f;
            if (right != scratch_ && std::fabs(right[i]) < 1e-30f) right[i] = 0.0f;
        }
    }

private:
    struct Patch { std::string name; s2::PatchValues values; };
    struct Bank { std::string name; int first = 0; int count = 0; };

    void renderChunk(float* left, float* right, int pos, int count)
    {
        // The right channel may be the scratch buffer (mono output): render in its size.
        if (right != scratch_) { synth_->Render(left + pos, right + pos, count); return; }
        while (count > 0)
        {
            const int k = std::min(count, kScratch);
            synth_->Render(left + pos, scratch_, k);
            pos += k; count -= k;
        }
    }

    // Push changed parameter values to the engine (cheap: 99 integer compares).
    void syncParameters()
    {
        for (int id = 0; id < s2::kParamCount; ++id)
        {
            const int32_t v = toEngine(id, get(pluginIndex(id)));
            if (v != sent_[id]) { synth_->SetParam(id, v); sent_[id] = v; }
        }
        const int vol = std::clamp(getInt(kVolume), 0, 127);
        if (vol != sentVolume_) { synth_->SetVolume(vol); sentVolume_ = vol; }
    }

    // ---- reading .sy1 files (constructor only) -------------------------------------
    void addBank(const std::string& name)
    {
        Bank b; b.name = cutUtf8(name, 24); b.first = (int)programs_.size(); b.count = 0;
        banks_.push_back(b);
    }

    // Loose .sy1 files in `root` = one bank called `looseName`; each subfolder = one bank.
    void addSy1Root(const std::string& root, const char* looseName)
    {
        if (root.empty()) return;
        addSy1Folder(root, looseName);
        for (const std::string& sub : listFolders(root)) addSy1Folder(root + "/" + sub, sub);
    }

    void addSy1Folder(const std::string& folder, const std::string& bankName)
    {
        const std::vector<std::string> files = mpc::listFiles(folder, ".sy1");
        if (files.empty() || (int)banks_.size() >= kMaxBanks) return;
        Bank b;
        b.name = cutUtf8(validUtf8(bankName) ? bankName : std::string("Bank"), 24);
        b.first = (int)programs_.size();
        for (const std::string& f : files)
        {
            if ((int)programs_.size() >= kMaxPrograms) break;
            std::string text;
            if (!mpc::readTextFile(folder + "/" + f, text) || text.size() > 65536) continue;
            s2::Sy1Patch p = s2::ParseSy1(text);
            // A Shift_JIS (Japanese Windows) name would show as garbage: use the file name then.
            std::string name = trim(p.name);
            if (name.empty() || !validUtf8(name)) name = f.substr(0, f.size() - 4);
            if (!validUtf8(name)) name = "Patch";
            programs_.push_back({cutUtf8(name, 24), p.values});
            ++b.count;
        }
        if (b.count > 0) banks_.push_back(b);
    }

    // ---- .xpl files for the MPC's preset browser (constructor only) ----------------
    // The folder icon beside the PRESET name opens a file browser on
    //   <drive>/MPC Documents/Plugin Presets/Instruments/<plugin folder>/
    // Every patch is written there as "<bank>/NNN <name>.xpl", the MPC's own preset
    // format, so the banks show up as folders. A file is written only when it is
    // missing or is one this plugin wrote that no longer matches its patch. The
    // plugin keeps a list of the files it wrote (.khaki-synth-written: path, time,
    // size); files the user saved are never on it, so they are never changed or
    // removed. A listed file whose patch is gone is removed, unless the file was
    // changed since (the MPC wrote over it).
    struct XplEntry { int bank; int patch; std::vector<uint8_t> chunk; };

    // The state the plugin returns from effGetChunk once this program is loaded
    // (the framework's "MPCP" format, version 2, no extra state).
    std::vector<uint8_t> chunkFor(const std::vector<float>& plain) const
    {
        std::vector<uint8_t> out;
        auto putU32 = [&out](uint32_t v) { for (int i = 0; i < 4; ++i) out.push_back((uint8_t)(v >> (8 * i))); };
        auto putF32 = [&](float f) { uint32_t v; std::memcpy(&v, &f, 4); putU32(v); };
        out.insert(out.end(), {'M', 'P', 'C', 'P'});
        putU32(2);
        putU32((uint32_t)numParams());
        for (int i = 0; i < numParams(); ++i)
        {
            const mpc::Param& pr = param(i);
            const std::string& id = pr.id;
            out.push_back((uint8_t)std::min<size_t>(id.size(), 255));
            out.insert(out.end(), id.begin(), id.begin() + (ptrdiff_t)std::min<size_t>(id.size(), 255));
            const float norm = pr.toNormalised(plain[(size_t)i]);
            putF32(pr.toPlain(norm));
            putF32(norm);
        }
        putU32(0);
        return out;
    }

    // JUCE's MemoryBlock::toBase64Encoding: "<size>." then 6-bit groups, lowest bits first.
    static std::string juceBase64(const std::vector<uint8_t>& d)
    {
        static const char* abc = ".ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
        std::string s = std::to_string(d.size()) + ".";
        const size_t groups = (d.size() * 8 + 5) / 6;
        for (size_t g = 0; g < groups; ++g)
        {
            const size_t bit = g * 6, byte = bit / 8, shift = bit % 8;
            unsigned v = (unsigned)d[byte] >> shift;
            if (byte + 1 < d.size()) v |= (unsigned)d[byte + 1] << (8 - shift);
            s += abc[v & 63];
        }
        return s;
    }

    static std::string xmlEscape(const std::string& t)
    {
        std::string s;
        for (char c : t)
        {
            if (c == '&') s += "&amp;"; else if (c == '<') s += "&lt;"; else if (c == '>') s += "&gt;";
            else if (c == '"') s += "&quot;"; else s += c;
        }
        return s;
    }

    // A name the MPC accepts as a file name ("-" separates parts in its own names).
    static std::string fileSafe(const std::string& t, const char* fallback)
    {
        std::string s;
        for (char c : t)
        {
            const bool bad = std::strchr("\"#@,;:<>*^|?\\/-", c) != nullptr || (unsigned char)c < 32;
            if (bad || c == ' ') { if (!s.empty() && s.back() != ' ') s += ' '; }
            else s += c;
        }
        while (!s.empty() && s.back() == ' ') s.pop_back();
        while (!s.empty() && (s[0] == '.' || s[0] == ' ')) s.erase(0, 1);
        return s.empty() ? std::string(fallback) : s;
    }

    static bool isFolder(const std::string& p)
    {
        struct stat st;
        return stat(p.c_str(), &st) == 0 && S_ISDIR(st.st_mode);
    }

    void writeXplFiles(const std::vector<XplEntry>& entries) const
    {
#if !defined(_WIN32)
        const std::string plugin = mpc::pluginFolder();
        if (plugin.empty()) return;
        const std::string drive = mpc::detail::parentOf(mpc::detail::parentOf(plugin));
        const std::string docs = drive + "/MPC Documents";
        if (drive.empty() || !isFolder(docs)) return; // not on an MPC drive (a test build): write nothing
        std::string root = docs;
        for (const char* part : {"Plugin Presets", "Instruments"})
        {
            root += std::string("/") + part;
            mkdir(root.c_str(), 0755);
        }
        root += "/" + mpc::detail::baseNameOf(plugin);
        mkdir(root.c_str(), 0755);
        if (!isFolder(root)) return;

        // The files written before: relative path -> time and size when written.
        struct Stamp { long long time = 0; long long size = -1; };
        std::vector<std::pair<std::string, Stamp>> before;
        {
            std::string text;
            mpc::readTextFile(root + "/.khaki-synth-written", text);
            size_t pos = 0;
            while (pos < text.size())
            {
                size_t end = text.find('\n', pos);
                if (end == std::string::npos) end = text.size();
                const std::string line = text.substr(pos, end - pos);
                pos = end + 1;
                const size_t t1 = line.find('\t'), t2 = line.find('\t', t1 + 1);
                if (t1 == std::string::npos || t2 == std::string::npos) continue;
                Stamp st;
                st.time = std::atoll(line.c_str() + t1 + 1);
                st.size = std::atoll(line.c_str() + t2 + 1);
                before.push_back({line.substr(0, t1), st});
            }
        }
        auto stampOf = [](const std::string& path, Stamp& st)
        {
            struct stat s;
            if (stat(path.c_str(), &s) != 0) return false;
            st.time = (long long)s.st_mtime; st.size = (long long)s.st_size;
            return true;
        };
        auto ours = [&](const std::string& rel, const std::string& path)
        {
            for (const auto& b : before)
                if (b.first == rel) { Stamp now; return stampOf(path, now) && now.time == b.second.time && now.size == b.second.size; }
            return false;
        };

        const mpc::PluginInfo& in = info();
        const std::string version = std::to_string(in.version / 1000) + "." + std::to_string(in.version / 100 % 10) + "."
                                  + std::to_string(in.version / 10 % 10) + "." + std::to_string(in.version % 10);
        char uid[16];
        std::snprintf(uid, sizeof(uid), "%08x", (unsigned)in.uniqueId);
        char date[32] = "2026-01-01-00-00";
        const std::time_t now = std::time(nullptr);
        if (const std::tm* t = std::localtime(&now)) std::strftime(date, sizeof(date), "%Y-%m-%d-%H-%M", t);
        const std::string head =
            std::string("  <PLUGIN name=\"") + xmlEscape(in.name) + "\" format=\"VST\" category=\"Synth\" manufacturer=\""
            + xmlEscape(in.vendor) + "\"\n          version=\"" + version + "\" file=\"" + xmlEscape(mpc::detail::libraryPath())
            + "\" uid=\"" + uid + "\" isInstrument=\"1\" fileTime=\"0\"\n"
            + "          infoUpdateTime=\"0\" numInputs=\"0\" numOutputs=\"2\" isShell=\"0\"/>\n";

        std::vector<std::pair<std::string, Stamp>> after;
        int written = 0;
        for (const XplEntry& e : entries)
        {
            const Bank& bank = banks_[(size_t)e.bank];
            const Patch& p = programs_[(size_t)(bank.first + e.patch)];
            const std::string folder = fileSafe(bank.name, "Bank");
            char number[8];
            std::snprintf(number, sizeof(number), "%03d ", e.patch + 1);
            const std::string rel = folder + "/" + number + fileSafe(p.name, "Untitled") + ".xpl";
            const std::string path = root + "/" + rel;

            // The chunk set the MPC stores: "CcnK", 0, "FBCh", 1, uid, version, programs, 128 zeros, size, chunk.
            std::vector<uint8_t> set;
            auto putBE = [&set](uint32_t v) { for (int i = 3; i >= 0; --i) set.push_back((uint8_t)(v >> (8 * i))); };
            set.insert(set.end(), {'C', 'c', 'n', 'K'}); putBE(0);
            set.insert(set.end(), {'F', 'B', 'C', 'h'}); putBE(1); putBE(in.uniqueId); putBE((uint32_t)in.version);
            putBE((uint32_t)numPrograms());
            set.insert(set.end(), 128, 0);
            putBE((uint32_t)e.chunk.size());
            set.insert(set.end(), e.chunk.begin(), e.chunk.end());
            const std::string body = "  <preset>" + xmlEscape(p.name) + "</preset>\n  <state>" + juceBase64(set) + "</state>\n";

            Stamp st;
            const bool exists = stampOf(path, st);
            const bool mine = exists && ours(rel, path);
            if (exists && !mine) continue;          // the user's own file: leave it
            if (mine)
            {
                std::string old;
                if (mpc::readTextFile(path, old) && old.find(body) != std::string::npos) { after.push_back({rel, st}); continue; }
            }
            mkdir((root + "/" + folder).c_str(), 0755);
            const std::string text = "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n\n<pluginstate>\n  <version file=\"1\" date=\""
                                   + std::string(date) + "\"/>\n" + head + body + "</pluginstate>\n";
            const std::string tmp = root + "/" + folder + "/.writing.tmp";
            std::FILE* f = std::fopen(tmp.c_str(), "wb");
            if (f == nullptr) continue;
            const bool ok = std::fwrite(text.data(), 1, text.size(), f) == text.size();
            if (std::fclose(f) != 0 || !ok || std::rename(tmp.c_str(), path.c_str()) != 0) { std::remove(tmp.c_str()); continue; }
            if (stampOf(path, st)) after.push_back({rel, st});
            ++written;
        }

        // Files this plugin wrote whose patch is gone (and nobody changed since): remove them.
        int removed = 0;
        for (const auto& b : before)
        {
            bool still = false;
            for (const auto& a : after) if (a.first == b.first) { still = true; break; }
            if (still) continue;
            const std::string path = root + "/" + b.first;
            if (ours(b.first, path) && std::remove(path.c_str()) == 0)
            {
                ++removed;
                rmdir(mpc::detail::parentOf(path).c_str()); // only succeeds when the bank folder is now empty
            }
        }

        std::string list;
        for (const auto& a : after)
            list += a.first + "\t" + std::to_string(a.second.time) + "\t" + std::to_string(a.second.size) + "\n";
        const std::string listTmp = root + "/.khaki-synth-written.tmp";
        if (std::FILE* f = std::fopen(listTmp.c_str(), "wb"))
        {
            const bool ok = std::fwrite(list.data(), 1, list.size(), f) == list.size();
            if (std::fclose(f) == 0 && ok) std::rename(listTmp.c_str(), (root + "/.khaki-synth-written").c_str());
            else std::remove(listTmp.c_str());
        }
        if (written > 0 || removed > 0) mpc::log("Khaki Synth: preset files: %d written, %d removed", written, removed);
#else
        (void)entries;
#endif
    }

    static mpc::PluginInfo makeInfo()
    {
        mpc::PluginInfo info;
        info.name = "Khaki Synth";
        info.vendor = "veltrea";
        info.uniqueId = MPC_FOURCC('V', 'K', 'h', 'k');
        info.version = 900;
        info.isInstrument = true;
        info.numInputs = 0;
        info.numOutputs = 2;
        info.tailSamples = 0;
        info.presetFiles = false; // patches are .sy1 files, read above (bank / patch order)
        return info;
    }

    static constexpr int kScratch = 512;

    std::unique_ptr<s2::Synth> synth_;
    std::vector<Patch> programs_;
    std::vector<Bank> banks_;
    std::vector<int> programBank_; // bank of each program
    int32_t sent_[s2::kParamCount];
    int sentVolume_ = -1;
    bool hardReset_ = true;
    bool applying_ = false;
    float scratch_[kScratch] = {};
};

MPC_PLUGIN_ENTRY(KhakiSynth)
