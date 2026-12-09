// mpc_levellog.h - log a plugin's levels and parameters, play a test signal into it, record it.
//
// SPDX-License-Identifier: MIT
//
// Used by mpc_plugin.h; plugins do not include it themselves. Lets an agent check on the real
// MPC what a plugin gets and gives, with which settings (tools/mpc_remote.py `levels`,
// tools/level_report.py).
//
// Off unless a folder named "Level Logs" exists next to the plugin folders:
//
//     <drive>/VST2 Plugins/Level Logs/
//
// When it exists, every instance of every SDK plugin built with this file:
//
// 1. Appends JSON lines (one object per line) to  Level Logs/<plugin folder name>.jsonl
//      {"type":"load", ...}      plugin name, vendor, version, sample rate, the parameter list
//      {"type":"params", ...}    every parameter (plain and 0..1 values), whenever one changes
//      {"type":"levels", ...}    every half second while there is sound: per channel peak and
//                                RMS in dBFS of the input and the output, and the gain (out - in)
//      {"type":"silence"}, {"type":"test", ...}, {"type":"record", ...}, {"type":"note", ...}
//    Every object has "time" (local clock), "instance" (several copies of one plugin share a
//    file) and "t" (seconds of audio this instance has processed). A file stops at 4 MB.
//
// 2. Watches for command files that name it (written by mpc_remote.py):
//      Level Logs/test-<plugin folder name>.cmd    replace the input with the test signal
//                                                   (the same as "Level Test.wav": a 1 kHz sine
//                                                   and a guitar-like chord at -30, -20, -12 and
//                                                   -6 dBFS peak, 29 s) once
//      Level Logs/record-<plugin folder name>.cmd  record the input and output for N seconds
//                                                   (the file holds N; default 35, at most 120)
//                                                   into "<plugin folder> <time>-i<instance> in.wav" / "out.wav"
//                                                   (32-bit float stereo), with the parameters at
//                                                   the start in the "record" JSON line
//      Level Logs/set-<plugin folder name>.cmd     set parameters: one "id=value" per line (or
//                                                   separated by ";"); the value is the plain value
//                                                   or a choice name. The values before the first
//                                                   set are kept for:
//      Level Logs/restore-<plugin folder name>.cmd  put the parameters back as they were
//      Level Logs/bypass-<plugin folder name>.cmd   "on": pass the input straight to the output;
//                                                   "off": process again
//    Set and restore tell the MPC about every changed parameter, so its knobs follow.
//    Only one instance takes a command (the file is renamed away). To aim at one instance when
//    several copies of a plugin are loaded, put "@<instance>" before ".cmd" (the instance numbers
//    are in the "load" lines: they count from 1 since the MPC app started). Commands work only while the
//    MPC is running audio through the plugin; the file stays until then.
//
// Realtime: the audio thread only adds numbers, copies samples into buffers that are already
// allocated, and hands small records over through a fixed ring. A separate thread, which sleeps
// between wakes, allocates, formats, reads command files and writes files. When the folder is
// missing nothing is started at all.

#pragma once

#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <functional>
#include <string>
#include <thread>
#include <vector>

#if !defined(_WIN32)
  #include <sys/stat.h>
  #include <sys/statvfs.h>
#endif

namespace mpc {
namespace detail {

inline std::string jsonEscape(const std::string& s)
{
    std::string o;
    for (char ch : s)
    {
        const unsigned char c = (unsigned char)ch;
        if (c == '"' || c == '\\') { o += '\\'; o += ch; }
        else if (c < 0x20) { char b[8]; std::snprintf(b, sizeof b, "\\u%04x", c); o += b; }
        else o += ch;
    }
    return o;
}

inline std::string jsonNumber(double v, const char* fmt = "%.4g")
{
    if (!std::isfinite(v)) return "null";
    if (std::fabs(v) < 1e-5) v = 0.0;   // 7e-07 dB is 0 dB
    char b[32];
    std::snprintf(b, sizeof b, fmt, v);
    return b;
}

// The test signal: identical to tools/mpc_remote.py level_test_wav(). Mono, peak-normalised parts.
inline std::vector<float> makeLevelTestSignal(double sr)
{
    std::vector<float> out;
    auto silence = [&](double sec) { out.insert(out.end(), (size_t)(sr * sec), 0.0f); };
    auto sine = [&](double db, double sec) {
        const double a = std::pow(10.0, db / 20.0);
        const int n = (int)(sr * sec), ramp = (int)(sr * 0.01);
        for (int i = 0; i < n; ++i)
        {
            double g = std::min(1.0, std::min((double)i / ramp, (double)(n - 1 - i) / ramp));
            out.push_back((float)(a * g * std::sin(2.0 * 3.14159265358979323846 * 1000.0 * i / sr)));
        }
    };
    const double notes[6] = {82.41, 110.0, 146.83, 196.0, 246.94, 329.63};
    auto chord = [&](double db, double sec) {
        const int n = (int)(sr * sec);
        std::vector<double> raw((size_t)n);
        double peak = 0.0;
        for (int i = 0; i < n; ++i)
        {
            const double t = i / sr;
            double v = 0.0;
            for (int k = 0; k < 6; ++k) v += std::sin(2.0 * 3.14159265358979323846 * notes[k] * t) * std::pow(1.0 / (k + 1), 0.5) * std::exp(-t * 1.5);
            raw[(size_t)i] = v;
            peak = std::max(peak, std::fabs(v));
        }
        const double a = std::pow(10.0, db / 20.0) / (peak > 0.0 ? peak : 1.0);
        for (double v : raw) out.push_back((float)(v * a));
    };
    for (double db : {-30.0, -20.0, -12.0, -6.0}) { silence(1.0); sine(db, 2.0); }
    for (double db : {-30.0, -20.0, -12.0, -6.0}) { silence(1.0); chord(db, 3.0); }
    // Pink noise at an RMS level (every frequency band at once: shows the tone of the output).
    auto pink = [&](double rmsDb, double sec) {
        const int n = (int)(sr * sec), ramp = (int)(sr * 0.01);
        std::vector<double> raw((size_t)n);
        uint32_t s = 0x12345678u;
        double b0 = 0, b1 = 0, b2 = 0, b3 = 0, b4 = 0, b5 = 0, b6 = 0, sum = 0.0;
        for (int i = 0; i < n; ++i)
        {
            s ^= s << 13; s ^= s >> 17; s ^= s << 5;
            const double w = (double)s / 2147483648.0 - 1.0;
            b0 = 0.99886 * b0 + w * 0.0555179; b1 = 0.99332 * b1 + w * 0.0750759;
            b2 = 0.96900 * b2 + w * 0.1538520; b3 = 0.86650 * b3 + w * 0.3104856;
            b4 = 0.55000 * b4 + w * 0.5329522; b5 = -0.7616 * b5 - w * 0.0168980;
            const double v = b0 + b1 + b2 + b3 + b4 + b5 + b6 + w * 0.5362;
            b6 = w * 0.115926;
            raw[(size_t)i] = v;
            sum += v * v;
        }
        const double a = std::pow(10.0, rmsDb / 20.0) / std::sqrt(sum / (n > 0 ? n : 1) + 1e-30);
        for (int i = 0; i < n; ++i)
        {
            const double g = std::min(1.0, std::min((double)i / ramp, (double)(n - 1 - i) / ramp));
            out.push_back((float)(raw[(size_t)i] * a * g));
        }
    };
    // Exponential sine sweep, 20 Hz to 20 kHz (the whole audible range), at a peak level: the
    // frequency response. Upwards, so the harmonics can be told apart from the response.
    auto sweep = [&](double db, double sec) {
        const double a = std::pow(10.0, db / 20.0), f1 = 20.0, f2 = 20000.0, L = sec / std::log(f2 / f1);
        const int n = (int)(sr * sec), ramp = (int)(sr * 0.05);
        for (int i = 0; i < n; ++i)
        {
            const double t = i / sr;
            const double g = std::min(1.0, std::min((double)i / ramp, (double)(n - 1 - i) / ramp));
            out.push_back((float)(a * g * std::sin(2.0 * 3.14159265358979323846 * f1 * L * (std::exp(t / L) - 1.0))));
        }
    };
    silence(1.0); pink(-24.0, 4.0);
    silence(1.0); pink(-12.0, 4.0);
    silence(1.0); sweep(-30.0, 10.0);
    silence(1.0); sweep(-12.0, 10.0);
    // Sines across the guitar's range at two levels: distortion against frequency.
    auto tone = [&](double f, double db, double sec) {
        const double a = std::pow(10.0, db / 20.0);
        const int n = (int)(sr * sec), ramp = (int)(sr * 0.01);
        for (int i = 0; i < n; ++i)
        {
            double g = std::min(1.0, std::min((double)i / ramp, (double)(n - 1 - i) / ramp));
            out.push_back((float)(a * g * std::sin(2.0 * 3.14159265358979323846 * f * i / sr)));
        }
    };
    for (double db : {-24.0, -12.0})
        for (double f : {82.0, 165.0, 330.0, 660.0, 1320.0, 2640.0}) { silence(0.25); tone(f, db, 1.0); }
    // Two tones together (330 + 440 Hz, -12 dBFS peak in all): intermodulation, the muddiness of chords.
    {
        silence(1.0);
        const double a = std::pow(10.0, -12.0 / 20.0) * 0.5;
        const int n = (int)(sr * 3.0), ramp = (int)(sr * 0.01);
        for (int i = 0; i < n; ++i)
        {
            double g = std::min(1.0, std::min((double)i / ramp, (double)(n - 1 - i) / ramp));
            const double t = i / sr;
            out.push_back((float)(a * g * (std::sin(2.0 * 3.14159265358979323846 * 330.0 * t) +
                                           std::sin(2.0 * 3.14159265358979323846 * 440.0 * t))));
        }
    }
    silence(1.0);
    return out;
}

class LevelLog
{
public:
    static constexpr int kMaxChannels = 2;
    static constexpr long kMaxFileBytes = 4L * 1024 * 1024;
    static constexpr int kMaxRecordSeconds = 120;

    // The folder to write into, or "" when logging is off. pluginFolder is the plugin's own folder.
    static std::string folderFor(const std::string& pluginFolder)
    {
#if defined(_WIN32)
        (void)pluginFolder;
        return std::string();   // the MPC is Linux; a Windows test build never logs
#else
        if (pluginFolder.empty()) return std::string();
        const size_t slash = pluginFolder.find_last_of('/');
        if (slash == std::string::npos || slash == 0) return std::string();
        const std::string dir = pluginFolder.substr(0, slash) + "/Level Logs";
        struct stat st;
        if (::stat(dir.c_str(), &st) != 0 || !S_ISDIR(st.st_mode)) return std::string();
        return dir;
#endif
    }

    // dir: the Level Logs folder. name: the plugin folder name. header: JSON members for the
    // "load" line. describeParams: JSON members "params":{...},"normalised":{...}; it is called
    // on the writer thread and must only read atomics.
    // control(text, restore) runs a set / restore command on the writer thread and returns JSON
    // members describing what it did.
    using Control = std::function<std::string(const std::string& text, bool restore)>;

    LevelLog(const std::string& dir, const std::string& name, const std::string& header,
             std::function<std::string()> describeParams, Control control)
        : dir_(dir), name_(name), header_(header), describeParams_(std::move(describeParams)), control_(std::move(control))
    {
        static std::atomic<int> counter{0};
        instance_ = ++counter;
        path_ = dir_ + "/" + name_ + ".jsonl";
        thread_ = std::thread([this] { run(); });
    }

    ~LevelLog() { stop(); }

    // Stops the writer thread; after this no command touches the plugin. Safe to call twice.
    void stop()
    {
        stop_.store(true, std::memory_order_release);
        if (thread_.joinable()) thread_.join();
    }

    LevelLog(const LevelLog&) = delete;
    LevelLog& operator=(const LevelLog&) = delete;

    // ---- audio thread ------------------------------------------------------------------------
    void setSampleRate(double sr) { sampleRate_.store(sr > 0.0 ? sr : 44100.0, std::memory_order_relaxed); }

    // Call before process(). May replace the input with the test signal, then records and measures it.
    // True while a "bypass" command has switched the plugin off (the host wrapper then copies input to output).
    bool bypassed() const { return bypass_.load(std::memory_order_acquire); }

    void beforeProcess(float* const* in, int channels, int frames)
    {
        channels = in != nullptr ? channels : 0;
        if (channels == 0 && testState_.load(std::memory_order_acquire) == kArmed)
            testState_.store(kDone, std::memory_order_release);   // no input to replace
        if (channels > 0 && testState_.load(std::memory_order_acquire) == kArmed)
        {
            const int n = (int)std::min<int64_t>(frames, testLen_ - testPos_);
            for (int c = 0; c < channels; ++c)
            {
                if (in[c] == nullptr) continue;
                for (int i = 0; i < n; ++i) in[c][i] = testBuf_[testPos_ + i];
                for (int i = n; i < frames; ++i) in[c][i] = 0.0f;
            }
            testPos_ += n;
            if (testPos_ >= testLen_) testState_.store(kDone, std::memory_order_release);
        }
        if (recState_.load(std::memory_order_acquire) == kArmed)
        {
            const int n = (int)std::min<int64_t>(frames, recLen_ - recPos_);
            float* dst = recBuf_ + (size_t)recPos_ * 4;
            for (int i = 0; i < n; ++i)
            {
                dst[i * 4 + 0] = channels > 0 && in[0] ? in[0][i] : 0.0f;
                dst[i * 4 + 1] = channels > 1 && in[1] ? in[1][i] : dst[i * 4 + 0];
            }
            recPending_ = n;
        }
        measure(in, channels, frames, inPeak_, inSum_);
        inChannels_ = channels < kMaxChannels ? channels : kMaxChannels;
    }

    // Call after process() with the output buffers. Publishes a levels record every half second.
    void afterProcess(const float* const* out, int channels, int frames)
    {
        if (recPending_ > 0)
        {
            float* dst = recBuf_ + (size_t)recPos_ * 4;
            for (int i = 0; i < recPending_; ++i)
            {
                dst[i * 4 + 2] = channels > 0 && out[0] ? out[0][i] : 0.0f;
                dst[i * 4 + 3] = channels > 1 && out[1] ? out[1][i] : dst[i * 4 + 2];
            }
            recPos_ += recPending_;
            recPending_ = 0;
            if (recPos_ >= recLen_) recState_.store(kDone, std::memory_order_release);
        }
        measure(out, channels, frames, outPeak_, outSum_);
        outChannels_ = channels < kMaxChannels ? channels : kMaxChannels;
        frames_ += frames;
        const double sr = sampleRate_.load(std::memory_order_relaxed);
        if (frames_ >= (int64_t)(sr * 0.5)) publish(sr);
        processedFrames_.store(totalFrames_ + frames_, std::memory_order_relaxed);
    }

private:
    enum { kIdle = 0, kArmed = 1, kDone = 2 };

    struct Record
    {
        double startSeconds = 0.0, seconds = 0.0;
        int inChannels = 0, outChannels = 0;
        float inPeak[kMaxChannels] = {}, inRms[kMaxChannels] = {};
        float outPeak[kMaxChannels] = {}, outRms[kMaxChannels] = {};
        float inMeanSquare = 0.0f, outMeanSquare = 0.0f;
    };
    static constexpr int kRing = 64;   // 32 seconds of records; the writer drains 4 times a second

    static void measure(const float* const* buf, int channels, int frames, float* peak, double* sum)
    {
        if (buf == nullptr) return;
        for (int c = 0; c < channels && c < kMaxChannels; ++c)
        {
            const float* x = buf[c];
            if (x == nullptr) continue;
            float pk = peak[c];
            double s = 0.0;
            for (int i = 0; i < frames; ++i)
            {
                const float a = std::fabs(x[i]);
                if (a > pk) pk = a;
                s += (double)x[i] * x[i];
            }
            peak[c] = pk;
            sum[c] += s;
        }
    }

    void publish(double sr)
    {
        Record r;
        r.startSeconds = (double)totalFrames_ / sr;
        r.seconds = (double)frames_ / sr;
        r.inChannels = inChannels_;
        r.outChannels = outChannels_;
        double inAll = 0.0, outAll = 0.0;
        for (int c = 0; c < kMaxChannels; ++c)
        {
            r.inPeak[c] = inPeak_[c];
            r.outPeak[c] = outPeak_[c];
            r.inRms[c] = (float)std::sqrt(inSum_[c] / (double)frames_);
            r.outRms[c] = (float)std::sqrt(outSum_[c] / (double)frames_);
            if (c < inChannels_) inAll += inSum_[c];
            if (c < outChannels_) outAll += outSum_[c];
            inPeak_[c] = outPeak_[c] = 0.0f;
            inSum_[c] = outSum_[c] = 0.0;
        }
        r.inMeanSquare = inChannels_ > 0 ? (float)(inAll / ((double)frames_ * inChannels_)) : 0.0f;
        r.outMeanSquare = outChannels_ > 0 ? (float)(outAll / ((double)frames_ * outChannels_)) : 0.0f;
        totalFrames_ += frames_;
        frames_ = 0;

        const int head = head_.load(std::memory_order_relaxed);
        const int next = (head + 1) % kRing;
        if (next == tail_.load(std::memory_order_acquire)) { dropped_.fetch_add(1, std::memory_order_relaxed); return; }
        ring_[head] = r;
        head_.store(next, std::memory_order_release);
    }

    // ---- writer thread -----------------------------------------------------------------------
    static std::string db(float v) { return v < 1e-6f ? "null" : jsonNumber(20.0 * std::log10((double)v), "%.1f"); }

    static std::tm localTime(std::time_t t)
    {
        std::tm tm{};
#if defined(_WIN32)
        localtime_s(&tm, &t);
#else
        localtime_r(&t, &tm);
#endif
        return tm;
    }

    static std::string clock(const char* fmt = "%H:%M:%S", bool tenths = true)
    {
        const auto now = std::chrono::system_clock::now();
        const std::tm tm = localTime(std::chrono::system_clock::to_time_t(now));
        char b[48];
        std::strftime(b, sizeof b, fmt, &tm);
        std::string s = b;
        if (tenths)
        {
            const int t = (int)(std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()).count() % 1000) / 100;
            s += "." + std::to_string(t);
        }
        return s;
    }

    // The start of a JSON line: {"type":"...","time":"...","instance":N,"t":seconds
    std::string begin(const char* type, double t = -1.0) const
    {
        if (t < 0.0)
        {
            const double sr = sampleRate_.load(std::memory_order_relaxed);
            t = (double)processedFrames_.load(std::memory_order_relaxed) / sr;
        }
        return std::string("{\"type\":\"") + type + "\",\"time\":\"" + clock() + "\",\"instance\":" +
               std::to_string(instance_) + ",\"t\":" + jsonNumber(t, "%.2f");
    }

    void write(const std::string& text)
    {
        if (full_ || text.empty()) return;
        std::FILE* f = std::fopen(path_.c_str(), "a");
        if (f == nullptr) return;
        std::fseek(f, 0, SEEK_END);
        if (std::ftell(f) >= kMaxFileBytes)
        {
            full_ = true;
            std::fputs((begin("note") + ",\"text\":\"log is full (4 MB); delete it to log again\"}\n").c_str(), f);
        }
        else
            std::fputs(text.c_str(), f);
        std::fclose(f);
    }

    // Takes the command file "<kind>-<name>.cmd" if it is there; returns its text, or false.
    bool takeCommand(const char* kind, std::string& text)
    {
        const std::string base = dir_ + "/" + kind + "-" + name_;
        const std::string taken = dir_ + "/." + kind + "-" + std::to_string(instance_) + ".taken";
        // first a command for this instance only, then one for any instance
        if (std::rename((base + "@" + std::to_string(instance_) + ".cmd").c_str(), taken.c_str()) != 0 &&
            std::rename((base + ".cmd").c_str(), taken.c_str()) != 0)
            return false;   // missing, or another instance took it
        text.clear();
        if (std::FILE* f = std::fopen(taken.c_str(), "r"))
        {
            // read the whole file: a set command lists every parameter and is
            // far longer than one small buffer (a 64-byte read cut it short)
            char b[256];
            size_t n;
            while ((n = std::fread(b, 1, sizeof b, f)) > 0 && text.size() < 16384)
                text.append(b, n);
            std::fclose(f);
        }
        std::remove(taken.c_str());
        return true;
    }

    bool enoughSpace(double megabytes) const
    {
#if defined(_WIN32)
        (void)megabytes;
        return true;
#else
        struct statvfs v;
        if (::statvfs(dir_.c_str(), &v) != 0) return true;
        return (double)v.f_bavail * (double)v.f_frsize > (megabytes + 100.0) * 1024.0 * 1024.0;
#endif
    }

    static bool writeWav(const std::string& path, const float* frames4, int64_t n, int offset, double sr)
    {
        std::FILE* f = std::fopen(path.c_str(), "wb");
        if (f == nullptr) return false;
        const uint32_t dataBytes = (uint32_t)(n * 2 * 4);
        auto u32 = [f](uint32_t v) { unsigned char b[4] = {(unsigned char)v, (unsigned char)(v >> 8), (unsigned char)(v >> 16), (unsigned char)(v >> 24)}; std::fwrite(b, 1, 4, f); };
        auto u16 = [f](uint16_t v) { unsigned char b[2] = {(unsigned char)v, (unsigned char)(v >> 8)}; std::fwrite(b, 1, 2, f); };
        std::fwrite("RIFF", 1, 4, f); u32(4 + 26 + 12 + 8 + dataBytes); std::fwrite("WAVE", 1, 4, f);
        std::fwrite("fmt ", 1, 4, f); u32(18); u16(3); u16(2); u32((uint32_t)sr); u32((uint32_t)sr * 8); u16(8); u16(32); u16(0);
        std::fwrite("fact", 1, 4, f); u32(4); u32((uint32_t)n);
        std::fwrite("data", 1, 4, f); u32(dataBytes);
        std::vector<float> chunk;
        chunk.reserve(8192);
        for (int64_t i = 0; i < n; ++i)
        {
            chunk.push_back(frames4[i * 4 + offset]);
            chunk.push_back(frames4[i * 4 + offset + 1]);
            if (chunk.size() >= 8192) { std::fwrite(chunk.data(), 4, chunk.size(), f); chunk.clear(); }
        }
        std::fwrite(chunk.data(), 4, chunk.size(), f);   // the MPC (ARM Linux) is little-endian, like WAV
        const bool ok = std::ferror(f) == 0;
        std::fclose(f);
        return ok;
    }

    void handleCommands(std::string& text, std::string& params)
    {
        std::string arg;
        bool changed = false;
        if (control_ && takeCommand("set", arg))
        {
            text += begin("set") + "," + control_(arg, false) + "}\n";
            changed = true;
        }
        if (control_ && takeCommand("restore", arg))
        {
            text += begin("restore") + "," + control_(arg, true) + "}\n";
            changed = true;
        }
        if (changed)
        {
            params = describeParams_ ? describeParams_() : params;
            if (params != lastParams_)
            {
                lastParams_ = params;
                text += begin("params") + "," + params + "}\n";
            }
        }
        // Bypass: the plugin passes its input straight to its output (for measuring the path without
        // it). "on" or "off" in the file. Recorded on every record line, so a measurement says it.
        if (takeCommand("bypass", arg))
        {
            const bool on = arg.find("on") != std::string::npos;
            bypass_.store(on, std::memory_order_release);
            text += begin("bypass") + ",\"state\":\"" + (on ? "on" : "off") + "\"}\n";
        }
        const double sr = sampleRate_.load(std::memory_order_relaxed);
        if (testState_.load(std::memory_order_acquire) == kIdle && takeCommand("test", arg))
        {
            testSignal_ = makeLevelTestSignal(sr);
            testBuf_ = testSignal_.data();
            testLen_ = (int64_t)testSignal_.size();
            testPos_ = 0;
            testState_.store(kArmed, std::memory_order_release);
            text += begin("test") + ",\"state\":\"start\",\"seconds\":" + jsonNumber(testLen_ / sr, "%.1f") + "," + params + "}\n";
        }
        if (testState_.load(std::memory_order_acquire) == kDone)
        {
            std::vector<float>().swap(testSignal_);
            testBuf_ = nullptr;
            testState_.store(kIdle, std::memory_order_release);
            text += begin("test") + ",\"state\":\"end\"}\n";
        }
        if (recState_.load(std::memory_order_acquire) == kIdle && takeCommand("record", arg))
        {
            double seconds = std::atof(arg.c_str());
            if (!(seconds > 0.0)) seconds = 35.0;
            if (seconds > kMaxRecordSeconds) seconds = kMaxRecordSeconds;
            const double mb = seconds * sr * 16.0 / (1024.0 * 1024.0);
            if (!enoughSpace(mb))
                text += begin("record") + ",\"state\":\"refused\",\"reason\":\"not enough free space on the drive\"}\n";
            else
            {
                // The instance number keeps two copies of one plugin (e.g. Test Probe before and
                // after the plugin under test) from writing the same file in the same second.
                recStamp_ = clock("%Y%m%d-%H%M%S", false) + "-i" + std::to_string(instance_);
                recStorage_.assign((size_t)(seconds * sr) * 4, 0.0f);
                recBuf_ = recStorage_.data();
                recLen_ = (int64_t)(seconds * sr);
                recPos_ = 0;
                recState_.store(kArmed, std::memory_order_release);
                text += begin("record") + ",\"state\":\"start\",\"seconds\":" + jsonNumber(seconds, "%.1f") +
                        ",\"files\":[\"" + jsonEscape(name_ + " " + recStamp_ + " in.wav") + "\",\"" +
                        jsonEscape(name_ + " " + recStamp_ + " out.wav") + "\"],\"bypass\":" +
                        (bypass_.load(std::memory_order_acquire) ? "true" : "false") + "," + params + "}\n";
            }
        }
        if (recState_.load(std::memory_order_acquire) == kDone)
        {
            const std::string base = dir_ + "/" + name_ + " " + recStamp_;
            const bool ok = writeWav(base + " in.wav", recBuf_, recLen_, 0, sr) && writeWav(base + " out.wav", recBuf_, recLen_, 2, sr);
            std::vector<float>().swap(recStorage_);
            recBuf_ = nullptr;
            recState_.store(kIdle, std::memory_order_release);
            text += begin("record") + ",\"state\":\"" + (ok ? "end" : "write failed") + "\"," + params + "}\n";
        }
    }

    std::string levelsLine(const Record& r) const
    {
        auto side = [](const char* key, int ch, const float* pk, const float* rms) {
            std::string s = std::string(",\"") + key + "\":{\"peak\":[";
            for (int c = 0; c < ch; ++c) s += (c ? "," : "") + db(pk[c]);
            s += "],\"rms\":[";
            for (int c = 0; c < ch; ++c) s += (c ? "," : "") + db(rms[c]);
            return s + "]}";
        };
        std::string line = begin("levels", r.startSeconds) + ",\"seconds\":" + jsonNumber(r.seconds, "%.2f");
        if (r.inChannels > 0) line += side("in", r.inChannels, r.inPeak, r.inRms);
        line += side("out", r.outChannels, r.outPeak, r.outRms);
        if (r.inChannels > 0 && r.inMeanSquare > 1e-12f && r.outMeanSquare > 1e-12f)
            line += ",\"gainDb\":" + jsonNumber(10.0 * std::log10((double)r.outMeanSquare / r.inMeanSquare), "%.1f");
        return line + "}\n";
    }

    void run()
    {
        write(begin("load") + "," + header_ + ",\"date\":\"" + clock("%Y-%m-%d %H:%M:%S", false) + "\"}\n");
        bool silent = true;
        int reportedDrops = 0;
        for (;;)
        {
            const bool stopping = stop_.load(std::memory_order_acquire);
            std::string text;
            std::string params = describeParams_ ? describeParams_() : std::string("\"params\":{}");
            if (params != lastParams_)
            {
                lastParams_ = params;
                text += begin("params") + "," + params + "}\n";
            }
            int tail = tail_.load(std::memory_order_relaxed);
            while (tail != head_.load(std::memory_order_acquire))
            {
                const Record& r = ring_[tail];
                if (r.inMeanSquare < 1e-10f && r.outMeanSquare < 1e-10f)   // below -100 dB
                {
                    if (!silent) text += begin("silence", r.startSeconds) + "}\n";
                    silent = true;
                }
                else
                {
                    silent = false;
                    text += levelsLine(r);
                }
                tail = (tail + 1) % kRing;
                tail_.store(tail, std::memory_order_release);
            }
            const int drops = dropped_.load(std::memory_order_relaxed);
            if (drops != reportedDrops)
            {
                text += begin("note") + ",\"text\":\"" + std::to_string(drops - reportedDrops) + " level records lost\"}\n";
                reportedDrops = drops;
            }
            if (!stopping) handleCommands(text, params);
            else
            {
                if (testState_.load() != kIdle) text += begin("test") + ",\"state\":\"stopped\",\"reason\":\"plugin removed\"}\n";
                if (recState_.load() == kArmed) text += begin("record") + ",\"state\":\"stopped\",\"reason\":\"plugin removed before the recording was complete\"}\n";
                text += begin("unload") + "}\n";
            }
            write(text);
            if (stopping) break;
            std::this_thread::sleep_for(std::chrono::milliseconds(250));
        }
    }

    // audio thread only
    float inPeak_[kMaxChannels] = {}, outPeak_[kMaxChannels] = {};
    double inSum_[kMaxChannels] = {}, outSum_[kMaxChannels] = {};
    int inChannels_ = 0, outChannels_ = 0;
    int64_t frames_ = 0, totalFrames_ = 0;
    int64_t testPos_ = 0, recPos_ = 0;
    int recPending_ = 0;

    // handed over between the threads (the buffers are set before the state turns kArmed)
    std::atomic<double> sampleRate_{44100.0};
    std::atomic<int64_t> processedFrames_{0};
    Record ring_[kRing];
    std::atomic<int> head_{0}, tail_{0}, dropped_{0};
    std::atomic<int> testState_{kIdle}, recState_{kIdle};
    const float* testBuf_ = nullptr;
    int64_t testLen_ = 0;
    float* recBuf_ = nullptr;
    int64_t recLen_ = 0;
    std::atomic<bool> stop_{false};
    std::atomic<bool> bypass_{false};

    // writer thread only
    std::string dir_, name_, header_, path_, lastParams_, recStamp_;
    std::function<std::string()> describeParams_;
    Control control_;
    std::vector<float> testSignal_, recStorage_;
    int instance_ = 0;
    bool full_ = false;
    std::thread thread_;
};

} // namespace detail
} // namespace mpc
