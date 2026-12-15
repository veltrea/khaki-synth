// mpc_resources.h - find the plugin's own folder and load files from its Content/ folder.
//
// SPDX-License-Identifier: MIT
//
// Included automatically by mpc_plugin.h.
//
//   <Manufacturer> - VST - <Name>/
//   |-- plugin.json
//   |-- VST/<slug>-arm64.so      <- the code that is running
//   |-- Plugin Skins/
//   `-- Content/                 <- samples, wavetables, impulse responses, ... (your files)
//
//   mpc::pluginFolder()            "/.../<Manufacturer> - VST - <Name>"   (no trailing slash)
//   mpc::contentFolder()           pluginFolder() + "/Content"
//   mpc::contentPath("Samples/kick.wav")   full path inside Content/
//   mpc::readFile(path, bytes)     whole file into a vector; false if it cannot be read
//   mpc::readTextFile(path, text)
//   mpc::listFiles(folder, ".txt") names of the files in a folder with that extension, sorted
//   mpc::listFolders(folder)       names of the folders in a folder, sorted
//
// How it works: the library asks the OS where its own code was loaded from (/proc/self/maps on
// Linux, dladdr on macOS, GetModuleHandleEx on Windows), then walks up from that file to the first
// folder containing plugin.json (inside a macOS .vst bundle: Contents/Resources). If none is found, a parent folder named "VST" is stepped out of,
// else the library's own folder is used.
//
// Override for testing: set the environment variable MPC_PLUGIN_FOLDER to a folder. build.py also
// copies Content/ next to the native test library, which is found automatically.
//
// REALTIME: these functions allocate and do file I/O. Call them from the constructor, prepare(),
// loadExtraState() or a worker you own, NEVER from process(). Load everything into memory up front
// (a std::vector<float> filled in prepare()) and read from that in process().
// Paths always use '/' (works on Windows too). Do not assume a file exists: handle failure by
// falling back to a built-in sound (e.g. a generated waveform) so the plugin still works.

#ifndef MPC_RESOURCES_H
#define MPC_RESOURCES_H

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <algorithm>
#include <vector>

#if defined(_WIN32)
  #ifndef WIN32_LEAN_AND_MEAN
    #define WIN32_LEAN_AND_MEAN
  #endif
  #include <windows.h>
#else
  #include <dirent.h>
  #include <dlfcn.h>
  #include <sys/stat.h>
  #include <unistd.h>
#endif

namespace mpc {
namespace detail {

inline void resourceAnchor() {}   // its address lies inside this library

inline std::string normaliseSlashes(std::string s)
{
    for (char& c : s) if (c == '\\') c = '/';
    while (s.size() > 1 && s.back() == '/') s.pop_back();
    return s;
}

inline std::string parentOf(const std::string& p)
{
    size_t i = p.find_last_of('/');
    if (i == std::string::npos) return std::string();
    return i == 0 ? std::string("/") : p.substr(0, i);
}

inline std::string baseNameOf(const std::string& p)
{
    size_t i = p.find_last_of('/');
    return i == std::string::npos ? p : p.substr(i + 1);
}

inline bool fileExists(const std::string& p)
{
    std::FILE* f = std::fopen(p.c_str(), "rb");
    if (f == nullptr) return false;
    std::fclose(f);
    return true;
}

// Full path of the shared library this code lives in, or "" if the OS cannot say.
inline std::string libraryPath()
{
#if defined(_WIN32)
    HMODULE mod = nullptr;
    if (!GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                            reinterpret_cast<LPCSTR>(&resourceAnchor), &mod))
        return std::string();
    char buf[4096];
    DWORD n = GetModuleFileNameA(mod, buf, (DWORD)sizeof(buf));
    return n > 0 && n < sizeof(buf) ? normaliseSlashes(std::string(buf, n)) : std::string();
#else
    std::string result;
  #if defined(__linux__)
    // dladdr needs -ldl on older C libraries; /proc/self/maps needs nothing.
    const uintptr_t addr = reinterpret_cast<uintptr_t>(&resourceAnchor);
    if (std::FILE* f = std::fopen("/proc/self/maps", "r"))
    {
        char line[4608];
        while (std::fgets(line, sizeof(line), f) != nullptr)
        {
            unsigned long long lo = 0, hi = 0;
            char perms[8] = {0};
            int pathStart = 0;
            if (std::sscanf(line, "%llx-%llx %7s %*s %*s %*s %n", &lo, &hi, perms, &pathStart) < 3 || pathStart <= 0) continue;
            if (addr < lo || addr >= hi) continue;
            std::string p(line + pathStart);
            while (!p.empty() && (p.back() == '\n' || p.back() == '\r')) p.pop_back();
            const size_t deleted = p.rfind(" (deleted)");
            if (deleted != std::string::npos && deleted + 10 == p.size()) p.resize(deleted);
            result = p;
            break;
        }
        std::fclose(f);
    }
    if (!result.empty()) return result;
  #endif
    Dl_info info;
    if (dladdr(reinterpret_cast<void*>(&resourceAnchor), &info) != 0 && info.dli_fname != nullptr)
    {
        std::string p = info.dli_fname;
        if (!p.empty() && p[0] != '/')   // relative: resolve against the working directory
        {
            char cwd[4096];
            if (getcwd(cwd, sizeof(cwd)) != nullptr) p = std::string(cwd) + "/" + p;
        }
        return p;
    }
    return std::string();
#endif
}

inline std::string computePluginFolder()
{
    if (const char* env = std::getenv("MPC_PLUGIN_FOLDER"))
        if (env[0] != '\0') return normaliseSlashes(env);

    const std::string lib = normaliseSlashes(libraryPath());
    if (lib.empty()) return std::string();

    std::string dir = parentOf(lib);
    // macOS desktop bundle: Name.vst/Contents/MacOS/<binary>; files live in Contents/Resources.
    if (baseNameOf(dir) == "MacOS" && baseNameOf(parentOf(dir)) == "Contents")
        return parentOf(dir) + "/Resources";
    std::string d = dir;
    for (int level = 0; level < 4 && !d.empty(); ++level)   // plugin.json marks the plugin folder
    {
        if (fileExists(d + "/plugin.json")) return d;
        const std::string next = parentOf(d);
        if (next == d) break;
        d = next;
    }
    if (baseNameOf(dir) == "VST") return parentOf(dir);
    return dir;
}

} // namespace detail

// The plugin's own folder ("<Manufacturer> - VST - <Name>"), or "" if it cannot be found.
inline const std::string& pluginFolder()
{
    static const std::string folder = detail::computePluginFolder();
    return folder;
}

inline std::string contentFolder()
{
    const std::string& f = pluginFolder();
    return f.empty() ? std::string("Content") : f + "/Content";
}

// Full path of a file inside Content/. `relative` uses '/' separators, e.g. "Samples/kick.wav".
inline std::string contentPath(const std::string& relative)
{
    std::string r = detail::normaliseSlashes(relative);
    while (!r.empty() && r[0] == '/') r.erase(0, 1);
    return contentFolder() + "/" + r;
}

// Read a whole file. Not realtime-safe.
inline bool readFile(const std::string& path, std::vector<uint8_t>& out)
{
    out.clear();
    std::FILE* f = std::fopen(path.c_str(), "rb");
    if (f == nullptr) return false;
    uint8_t buf[16384];
    size_t n;
    while ((n = std::fread(buf, 1, sizeof(buf), f)) > 0) out.insert(out.end(), buf, buf + n);
    const bool ok = std::ferror(f) == 0;
    std::fclose(f);
    if (!ok) out.clear();
    return ok;
}

inline bool readTextFile(const std::string& path, std::string& out)
{
    std::vector<uint8_t> bytes;
    if (!readFile(path, bytes)) { out.clear(); return false; }
    out.assign(reinterpret_cast<const char*>(bytes.data()), bytes.size());
    return true;
}

// Names (not full paths) of the regular files directly inside `folder` whose name ends with
// `extension` (case-insensitive, e.g. ".txt"; "" = every file), sorted case-insensitively.
// Hidden files (starting with '.', including macOS "._" files) are skipped. An empty list if
// the folder does not exist. Allocates and does I/O: not from process().
inline std::vector<std::string> listFiles(const std::string& folder, const std::string& extension = "")
{
    auto lower = [](std::string t) { for (char& c : t) if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a'); return t; };
    const std::string ext = lower(extension);
    std::vector<std::string> names;
    auto consider = [&](const std::string& n)
    {
        if (n.empty() || n[0] == '.') return;
        if (!ext.empty() && (n.size() <= ext.size() || lower(n.substr(n.size() - ext.size())) != ext)) return;
        names.push_back(n);
    };
#if defined(_WIN32)
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA((folder + "/*").c_str(), &fd);
    if (h != INVALID_HANDLE_VALUE)
    {
        do { if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) consider(fd.cFileName); } while (FindNextFileA(h, &fd));
        FindClose(h);
    }
#else
    if (DIR* d = opendir(folder.c_str()))
    {
        while (dirent* e = readdir(d))
        {
            const std::string n = e->d_name;
            struct stat st;
            if (stat((folder + "/" + n).c_str(), &st) == 0 && S_ISREG(st.st_mode)) consider(n);
        }
        closedir(d);
    }
#endif
    std::sort(names.begin(), names.end(), [&](const std::string& a, const std::string& b)
    {
        const std::string la = lower(a), lb = lower(b);
        return la != lb ? la < lb : a < b;
    });
    return names;
}

// Names of the folders in a folder, sorted without regard to case. Names starting with '.' are left out.
inline std::vector<std::string> listFolders(const std::string& folder)
{
    std::vector<std::string> names;
#if defined(_WIN32)
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA((folder + "/*").c_str(), &fd);
    if (h != INVALID_HANDLE_VALUE)
    {
        do { if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && fd.cFileName[0] != '.') names.push_back(fd.cFileName); } while (FindNextFileA(h, &fd));
        FindClose(h);
    }
#else
    if (DIR* d = opendir(folder.c_str()))
    {
        while (dirent* e = readdir(d))
        {
            const std::string n = e->d_name;
            struct stat st;
            if (!n.empty() && n[0] != '.' && stat((folder + "/" + n).c_str(), &st) == 0 && S_ISDIR(st.st_mode)) names.push_back(n);
        }
        closedir(d);
    }
#endif
    auto lower = [](std::string t) { for (char& c : t) if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a'); return t; };
    std::sort(names.begin(), names.end(), [&](const std::string& a, const std::string& b)
    {
        const std::string la = lower(a), lb = lower(b);
        return la != lb ? la < lb : a < b;
    });
    return names;
}

} // namespace mpc

#endif // MPC_RESOURCES_H
