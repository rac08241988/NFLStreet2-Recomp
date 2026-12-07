// Install-root resolution + logging, shared by the port overlay.
// The launcher/setup may start the game exe from another working directory, and the exe itself
// lives in <root>\build\ while videos\, textures\, rom\ and saves\ sit in <root>\. So every
// optional file is looked up relative to the install root, never blindly relative to the cwd.
#include <SDL.h>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <filesystem>
#ifdef _WIN32
#include <direct.h>
#include <windows.h>
#else
#include <unistd.h>
#endif

namespace fs = std::filesystem;
static std::string g_root;
static FILE* g_logf = nullptr;

static bool isdir(const fs::path& p) { std::error_code ec; return fs::is_directory(p, ec); }

static std::string with_slash(std::string s) {
    for (char& c : s) if (c == '\\') c = '/';
    if (!s.empty() && s.back() != '/') s += '/';
    return s;
}

static bool looks_like_root(const std::string& d) {
    return isdir(d + "videos") || isdir(d + "textures") || isdir(d + "rom") || isdir(d + "saves");
}

extern "C" const char* nfls2_root(void) {  // UTF-8, '/' separators, trailing '/'
    if (!g_root.empty()) return g_root.c_str();
    std::string base;
    if (char* b = SDL_GetBasePath()) { base = with_slash(b); SDL_free(b); }
    std::string cwd;
    { std::error_code ec; cwd = with_slash(fs::current_path(ec).generic_string()); }
    std::string cands[6];
    int n = 0;
    if (const char* e = getenv("NFLS2_ROOT")) if (*e) cands[n++] = with_slash(e);
    if (!base.empty()) { cands[n++] = base; cands[n++] = base + "../"; cands[n++] = base + "../../"; }
    cands[n++] = cwd;
    for (int i = 0; i < n; i++) {
        std::error_code ec;
        std::string c = with_slash(fs::weakly_canonical(fs::u8path(cands[i]), ec).generic_string());
        if (!ec && looks_like_root(c)) { g_root = c; break; }
    }
    if (g_root.empty()) g_root = !base.empty() ? base : cwd;
    return g_root.c_str();
}

extern "C" void nfls2_log(const char* fmt, ...) {
    char buf[1024];
    va_list ap; va_start(ap, fmt); vsnprintf(buf, sizeof buf, fmt, ap); va_end(ap);
    fprintf(stderr, "%s\n", buf);
    if (!g_logf) {
        std::string d = std::string(nfls2_root()) + "saves/";
        std::error_code ec; fs::create_directories(fs::u8path(d), ec);
        g_logf = fopen((d + "nfls2_runtime.log").c_str(), "w");
        if (!g_logf) g_logf = (FILE*)1;
    }
    if (g_logf != (FILE*)1) { fprintf(g_logf, "%s\n", buf); fflush(g_logf); }
}

// fopen that takes UTF-8 (Windows: _wfopen, so non-ASCII install folders work).
extern "C" FILE* nfls2_fopen(const char* path, const char* mode) {
#ifdef _WIN32
    wchar_t wp[2048], wm[16];
    if (MultiByteToWideChar(CP_UTF8, 0, path, -1, wp, 2048) && MultiByteToWideChar(CP_UTF8, 0, mode, -1, wm, 16))
        return _wfopen(wp, wm);
#endif
    return fopen(path, mode);
}

// Run the whole port from the install root, so the runtime's own relative paths
// (saves/memcard_a.raw, rom/, shader cache) are right whatever directory we were started in.
static const bool g_chdir = [] {
    const std::string r = nfls2_root();
    std::error_code ec;
    std::string cwd = with_slash(fs::current_path(ec).generic_string());
    std::string a = with_slash(fs::weakly_canonical(fs::u8path(cwd), ec).generic_string());
    if (a != r && looks_like_root(r)) {
        fs::current_path(fs::u8path(r), ec);
        nfls2_log("[paths] started in %s; working directory set to install root %s", cwd.c_str(), r.c_str());
    } else {
        nfls2_log("[paths] install root %s", r.c_str());
    }
    return true;
}();
