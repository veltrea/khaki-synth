// Prints the saved state (effGetChunk) of every patch of the built plugin, so
// tools/make_xpl.py can write them as MPC preset files (.xpl).
// The state is taken from the plugin itself, after turning its Bank and Patch
// knobs, so a preset file loads exactly what the knobs would load.
//
//   xpl_states <plugin.dylib>
//   xpl_states <plugin.dylib> --check <file>   (file: one hex state per line)
//     loads each state into a fresh plugin that starts on another patch, and
//     checks that the plugin then saves the same state again.
// Output, one line per patch:  bank<TAB>bank name<TAB>patch<TAB>patch name<TAB>hex state
#include "mpc_vst2_abi.h"
#include <dlfcn.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

static VstIntPtr host(AEffect*, VstInt32 op, VstInt32, VstIntPtr, void*, float)
{
    if (op == audioMasterVersion) return 2400;
    return 0;
}

static const int kBank = 1, kPatch = 2;

static std::string display(AEffect* e, int i)
{
    char b[256] = {0};
    e->dispatcher(e, effGetParamDisplay, i, 0, b, 0);
    return b;
}

// "003: Name" -> 3 and "Name"
static int split(const std::string& s, std::string& name)
{
    name = s.size() > 5 ? s.substr(5) : "";
    return std::atoi(s.c_str());
}

int main(int argc, char** argv)
{
    if (argc == 4 && std::string(argv[2]) == "--check")
    {
        void* h = dlopen(argv[1], RTLD_NOW);
        if (!h) { std::fprintf(stderr, "dlopen: %s\n", dlerror()); return 1; }
        auto entry = (AEffect * (*)(audioMasterCallback)) dlsym(h, "VSTPluginMain");
        FILE* f = std::fopen(argv[3], "r");
        if (!f) return 1;
        static char line[1 << 20];
        int n = 0, bad = 0;
        while (std::fgets(line, sizeof line, f))
        {
            std::string hex(line);
            while (!hex.empty() && (hex.back() == '\n' || hex.back() == '\r')) hex.pop_back();
            std::vector<unsigned char> in(hex.size() / 2);
            for (size_t i = 0; i < in.size(); ++i) in[i] = (unsigned char)std::strtol(hex.substr(i * 2, 2).c_str(), nullptr, 16);
            AEffect* e = entry(host);
            e->dispatcher(e, effOpen, 0, 0, nullptr, 0);
            e->setParameter(e, kBank, 0.5f);     // start on another patch
            e->setParameter(e, kPatch, 0.3f);
            e->dispatcher(e, effSetChunk, 0, (VstIntPtr)in.size(), in.data(), 0);
            if (std::getenv("XPL_SHOW")) std::printf("state %d: bank \"%s\" patch \"%s\"\n", n, display(e, kBank).c_str(), display(e, kPatch).c_str());
            void* data = nullptr;
            const VstIntPtr len = e->dispatcher(e, effGetChunk, 0, 0, &data, 0);
            if ((size_t)len != in.size() || std::memcmp(data, in.data(), in.size()) != 0) { ++bad; std::printf("DIFF state %d\n", n); }
            e->dispatcher(e, effClose, 0, 0, nullptr, 0);
            ++n;
        }
        std::printf("checked %d states, %d differ\n", n, bad);
        return bad ? 1 : 0;
    }
    if (argc != 2) { std::fprintf(stderr, "usage: xpl_states <plugin.dylib>\n"); return 2; }
    void* h = dlopen(argv[1], RTLD_NOW);
    if (!h) { std::fprintf(stderr, "dlopen: %s\n", dlerror()); return 1; }
    auto entry = (AEffect * (*)(audioMasterCallback)) dlsym(h, "VSTPluginMain");
    AEffect* e = entry(host);
    e->dispatcher(e, effOpen, 0, 0, nullptr, 0);

    // Banks: the Bank knob's top value shows the last bank.
    e->setParameter(e, kBank, 1.0f);
    std::string name;
    const int banks = split(display(e, kBank), name) + 1;
    // Patches per bank: the Patch knob's top value shows the bank's last patch.
    std::vector<int> count((size_t)banks);
    int largest = 1;
    for (int b = 0; b < banks; ++b)
    {
        e->setParameter(e, kBank, banks > 1 ? (float)b / (float)(banks - 1) : 0.0f);
        e->setParameter(e, kPatch, 1.0f);
        count[(size_t)b] = split(display(e, kPatch), name);
        if (count[(size_t)b] > largest) largest = count[(size_t)b];
    }
    for (int b = 0; b < banks; ++b)
    {
        e->setParameter(e, kBank, banks > 1 ? (float)b / (float)(banks - 1) : 0.0f);
        std::string bankName;
        split(display(e, kBank), bankName);
        for (int k = 0; k < count[(size_t)b]; ++k)
        {
            e->setParameter(e, kPatch, largest > 1 ? (float)k / (float)(largest - 1) : 0.0f);
            std::string patchName;
            if (split(display(e, kPatch), patchName) != k + 1) { std::fprintf(stderr, "bank %d patch %d: knob mismatch\n", b, k); return 1; }
            void* data = nullptr;
            const VstIntPtr n = e->dispatcher(e, effGetChunk, 0, 0, &data, 0);
            std::printf("%d\t%s\t%d\t%s\t", b, bankName.c_str(), k, patchName.c_str());
            for (VstIntPtr i = 0; i < n; ++i) std::printf("%02x", ((const unsigned char*)data)[i]);
            std::printf("\n");
        }
    }
    e->dispatcher(e, effClose, 0, 0, nullptr, 0);
    return 0;
}
