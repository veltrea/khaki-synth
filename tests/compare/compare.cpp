// Compare: MPC plugin (loaded through the VST2 ABI, program change like the MPC)
// vs. the upstream engine rendered directly (upstream Jobs.hpp RenderJob).
#include "Jobs.hpp"
#include "Sy1Codec.hpp"
#include "InitPatch.hpp"
#include "mpc_vst2_abi.h"
#include <dlfcn.h>
#include <dirent.h>
#include <fstream>
#include <map>
#include <cmath>
#include <cstring>
#include <chrono>

using namespace oxo::s2;
static double gPos = 0, gSr = 44100, gTempo = 120;
static VstTimeInfo gTi;

// Like upstream RenderJob, but transport once per 512 block (as the upstream VST3/AU processors do).
static void RenderVst3Like(const Job &job, std::vector<float> &left, std::vector<float> &right) {
    constexpr int kBlock = 512;
    Synth synth; synth.SetSampleRate(job.sampleRate);
    if (getenv("SWITCH2")) { synth.Reset(); synth.ClearDelay(); synth.BeginPatchChange(); }
    if (getenv("SWITCH")) { // like the plugin: INIT first, one block, then a patch switch
        for (int id = 0; id < kParamCount; ++id) synth.SetParam(id, kInitPatchValues[id]);
        synth.SetVolume(job.volume);
        std::vector<float> a(512), b(512); synth.SetTransport(job.tempo, 0, true); synth.BeginBlock(512); synth.Render(a.data(), b.data(), 512);
        synth.ClearDelay(); synth.BeginPatchChange();
    }
    for (auto [id, v] : job.natives) synth.SetParam(id, v);
    synth.SetVolume(job.volume);
    double samplePos = 0;
    auto transport = [&] { synth.SetTransport(job.tempo, samplePos / job.sampleRate * job.tempo / 60.0, true); };
    std::vector<float> sl(kBlock), sr(kBlock);
    for (size_t pre = size_t(job.preroll * job.sampleRate); pre > 0;) {
        int n = int(std::min<size_t>(pre, kBlock)); transport(); synth.BeginBlock(n);
        synth.Render(sl.data(), sr.data(), n); samplePos += n; pre -= size_t(n); }
    std::vector<JobEvent> events = job.events;
    std::stable_sort(events.begin(), events.end(), [](auto &a, auto &b) { return a.time < b.time; });
    const size_t total = size_t(job.length * job.sampleRate);
    left.assign(total, 0.0f); right.assign(total, 0.0f);
    size_t pos = 0, ev = 0;
    while (pos < total) {
        const size_t block = pos, end = std::min(total, pos + kBlock);
        transport(); synth.BeginBlock(int(end - block));
        while (ev < events.size()) {
            size_t at = size_t(std::llround(events[ev].time * job.sampleRate));
            if (at >= end) break;
            const int status = events[ev].status & 0xF0;
            if (status == 0x90 || status == 0x80) at = block + size_t(NoteEventOffset(int(at - block)));
            at = std::max(at, pos);
            if (at > pos) { synth.Render(left.data() + pos, right.data() + pos, int(at - pos)); pos = at; }
            Dispatch(synth, events[ev++]);
        }
        synth.Render(left.data() + pos, right.data() + pos, int(end - pos));
        samplePos += double(end - block); pos = end;
    }
}


static VstIntPtr host(AEffect*, VstInt32 op, VstInt32, VstIntPtr, void*, float) {
    if (op == audioMasterGetTime) {
        std::memset(&gTi, 0, sizeof gTi);
        gTi.samplePos = gPos; gTi.sampleRate = gSr; gTi.tempo = gTempo;
        gTi.ppqPos = gPos / gSr * gTempo / 60.0;
        gTi.flags = kVstTransportPlaying | kVstTempoValid | kVstPpqPosValid;
        return (VstIntPtr)&gTi;
    }
    if (op == 1) return 2400; // version
    return 0;
}

int main(int argc, char** argv) {
    const char* dylib = argv[1];
    std::string presetDir = argv[2];
    void* h = dlopen(dylib, RTLD_NOW);
    if (!h) { fprintf(stderr, "dlopen: %s\n", dlerror()); return 1; }
    auto entry = (AEffect* (*)(audioMasterCallback))dlsym(h, "VSTPluginMain");
    AEffect* e = entry(host);
    e->dispatcher(e, effOpen, 0, 0, nullptr, 0);
    e->dispatcher(e, effSetSampleRate, 0, 0, nullptr, (float)gSr);
    e->dispatcher(e, effSetBlockSize, 0, 512, nullptr, 0);

    // name -> patch (skip duplicate names)
    std::map<std::string, Sy1Patch> byName; std::map<std::string, int> count;
    for (int ai = 2; ai < argc; ++ai) { presetDir = argv[ai];
    DIR* d = opendir(presetDir.c_str()); dirent* de;
    while ((de = readdir(d))) {
        std::string f = de->d_name;
        if (f.size() < 4 || f.substr(f.size() - 4) != ".sy1") continue;
        std::ifstream in(presetDir + "/" + f); std::string t((std::istreambuf_iterator<char>(in)), {});
        Sy1Patch p = ParseSy1(t);
        while (!p.name.empty() && p.name[0] == 0x20) p.name.erase(0, 1);
        byName[p.name] = p; count[p.name]++;
    }
    closedir(d); }

    const int nProg = e->numPrograms;
    int tested = 0, exact = 0, worstProg = -1; double worst = 0;
    std::vector<float> L(512), R(512); float* outs[2] = {L.data(), R.data()};
    for (int prog = 0; prog < nProg; ++prog) {
        char name[256] = {0};
        if (getenv("FRESH")) { e->dispatcher(e, 1, 0, 0, nullptr, 0); e = entry(host); e->dispatcher(e, effOpen, 0, 0, nullptr, 0);
            e->dispatcher(e, effSetSampleRate, 0, 0, nullptr, (float)gSr); e->dispatcher(e, effSetBlockSize, 0, 512, nullptr, 0); }
        e->dispatcher(e, effMainsChanged, 0, 0, nullptr, 0);
        e->dispatcher(e, effSetProgram, 0, prog, nullptr, 0);
        e->dispatcher(e, 5 /*effGetProgramName*/, 0, 0, name, 0);
        std::string nm = name;
        // reference job
        Job job; job.sampleRate = gSr; job.length = 3.0; job.preroll = getenv("PRE") ? atof(getenv("PRE")) : 0.25; job.tempo = gTempo;
        if (prog == 0) { for (int id = 0; id < kParamCount; ++id) job.natives.emplace_back(id, kInitPatchValues[id]); }
        else {
            const Sy1Patch* hit = nullptr; int hits = 0;
            if (byName.count(nm)) { hit = &byName[nm]; hits = count[nm]; }
            else for (auto& [k, v] : byName) if (k.compare(0, nm.size(), nm) == 0 || nm.compare(0, k.size(), k) == 0) { hit = &v; hits += count[k]; }
            if (hits != 1) { printf("SKIP prog %d '%s' (%d matches)\n", prog, nm.c_str(), hits); continue; }
            const Sy1Patch& p = *hit;
            for (int id = 0; id < kParamCount; ++id) job.natives.emplace_back(id, p.values[(size_t)id]);
        }
        job.events.push_back({0.05, 0x90, 60, 100}); job.events.push_back({1.5, 0x80, 60, 0});
        job.events.push_back({0.30, 0x90, 64, 90});  job.events.push_back({1.6, 0x80, 64, 0});
        job.events.push_back({0.55, 0x90, 67, 80});  job.events.push_back({1.7, 0x80, 67, 0});
        std::vector<float> rl, rr; if (getenv("V3")) RenderVst3Like(job, rl, rr); else RenderJob(job, rl, rr);

        // plugin render, same timing
        e->dispatcher(e, effMainsChanged, 0, 1, nullptr, 0);
        gPos = 0;
        for (size_t pre = size_t(job.preroll * gSr); pre > 0;) {
            int n = (int)std::min<size_t>(pre, 512);
            e->processReplacing(e, outs, outs, n); gPos += n; pre -= n;
        }
        std::vector<JobEvent> ev = job.events;
        std::stable_sort(ev.begin(), ev.end(), [](auto& a, auto& b) { return a.time < b.time; });
        const size_t total = size_t(job.length * gSr);
        std::vector<float> pl(total), pr(total);
        size_t pos = 0, k = 0; double cpu = 0;
        while (pos < total) {
            const size_t end = std::min(total, pos + 512);
            std::vector<VstMidiEvent> mev;
            while (k < ev.size()) {
                size_t at = size_t(std::llround(ev[k].time * gSr));
                if (at >= end) break;
                VstMidiEvent m{}; m.type = kVstMidiType; m.byteSize = sizeof m; m.deltaFrames = (int)(at - pos);
                m.midiData[0] = (char)ev[k].status; m.midiData[1] = (char)ev[k].d1; m.midiData[2] = (char)ev[k].d2;
                mev.push_back(m); ++k;
            }
            std::vector<char> buf(sizeof(VstEvents) + mev.size() * sizeof(VstEvent*));
            VstEvents* ve = (VstEvents*)buf.data(); ve->numEvents = (int)mev.size();
            for (size_t i = 0; i < mev.size(); ++i) ve->events[i] = (VstEvent*)&mev[i];
            if (!mev.empty()) e->dispatcher(e, effProcessEvents, 0, 0, ve, 0);
            const int n = int(end - pos);
            auto t0 = std::chrono::steady_clock::now();
            e->processReplacing(e, outs, outs, n);
            cpu += std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
            std::memcpy(pl.data() + pos, L.data(), n * 4); std::memcpy(pr.data() + pos, R.data(), n * 4);
            gPos += n; pos = end;
        }
        double maxd = 0, peak = 0; long first = -1;
        for (size_t i = 0; i < total; ++i) if (first < 0 && (pl[i] != rl[i] || pr[i] != rr[i])) first = (long)i;
        for (size_t i = 0; i < total; ++i) {
            maxd = std::max(maxd, (double)std::fabs(pl[i] - rl[i]));
            maxd = std::max(maxd, (double)std::fabs(pr[i] - rr[i]));
            peak = std::max(peak, (double)std::fabs(rl[i]));
        }
        if (getenv("CPU")) printf("CPU %6.2f%% prog %3d %s\n", 100.0 * cpu / job.length, prog, nm.c_str());
        ++tested; if (maxd == 0) ++exact;
        if (maxd > worst) { worst = maxd; worstProg = prog; }
        if (maxd > 1e-6) printf("DIFF prog %3d %-28s max diff %.3g (peak %.3g) first %ld\n", prog, nm.c_str(), maxd, peak, first);
    }
    printf("tested %d programs, bit-identical %d, worst diff %.3g (prog %d)\n", tested, exact, worst, worstProg);
    e->dispatcher(e, 1 /*effClose*/, 0, 0, nullptr, 0);
}
