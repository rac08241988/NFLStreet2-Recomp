// NFL Street 2 Recomp - Windows setup / launcher.
//
// The release zip carries no game code. On first run this program asks for the
// user's own disc image (GN7E69), checks it, downloads a pinned portable
// toolchain (llvm-mingw, CMake, Ninja, Python embeddable) into toolchain\,
// recompiles the game from the disc into build\ and starts it. Later runs start
// the built game directly. Pass --rebuild to build again, --setup-only to stop
// before launching.
#define WIN32_LEAN_AND_MEAN
#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#include <windows.h>
#include <commdlg.h>
#include <urlmon.h>
#include <wincrypt.h>
#include <shellapi.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

static const char* kVersion = "1.2.0";
static const char* kDiscId = "GN7E69";
static const char* kDiscMd5 = "6ac216d88f4c833b0cb2fd9424264dce";

struct Tool {
    const wchar_t* name;      // folder under toolchain\ ;
    const wchar_t* url;
    const char* sha256;
    const wchar_t* file;
};
static const Tool kTools[] = {
    {L"llvm-mingw", L"https://github.com/mstorsjo/llvm-mingw/releases/download/20261006/llvm-mingw-20261006-ucrt-x86_64.zip",
     "317492c456aa27ee607a5919f1d2d38dcdc1112516a24d0bf4b00d078f52d17a", L"llvm-mingw-20261006-ucrt-x86_64.zip"},
    {L"cmake", L"https://github.com/Kitware/CMake/releases/download/v4.4.5/cmake-4.4.5-windows-x86_64.zip",
     "326c826486d46a23cf9d5a1c9ee3a567d427bdd02c4a34071937a2a675cff004", L"cmake-4.4.5-windows-x86_64.zip"},
    {L"ninja", L"https://github.com/ninja-build/ninja/releases/download/v1.13.2/ninja-win.zip",
     "07fc8261b42b20e71d1720b39068c2e14ffcee6396b76fb7a795fb460b78dc65", L"ninja-win.zip"},
    {L"python", L"https://www.python.org/ftp/python/3.13.9/python-3.13.9-embed-amd64.zip",
     "91d828c2da3a029b41699e918674a0cb379c02cf20dab9c501306885f837402a", L"python-3.13.9-embed-amd64.zip"},
};

static std::wstring g_root;

static std::wstring J(const std::wstring& a, const std::wstring& b) {
    if (a.empty()) return b;
    wchar_t last = a.back();
    return (last == L'\\' || last == L'/') ? a + b : a + L"\\" + b;
}
static bool is_file(const std::wstring& p) {
    DWORD a = GetFileAttributesW(p.c_str());
    return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
}
static bool is_dir(const std::wstring& p) {
    DWORD a = GetFileAttributesW(p.c_str());
    return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY);
}
static void mkdirs(const std::wstring& p) {
    if (p.empty() || is_dir(p)) return;
    size_t s = p.find_last_of(L"\\/");
    if (s != std::wstring::npos) mkdirs(p.substr(0, s));
    CreateDirectoryW(p.c_str(), nullptr);
}
static std::string U8(const std::wstring& w) {
    int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), -1, nullptr, 0, nullptr, nullptr);
    std::string s(n > 0 ? n - 1 : 0, '\0');
    if (n > 1) WideCharToMultiByte(CP_UTF8, 0, w.c_str(), -1, &s[0], n, nullptr, nullptr);
    return s;
}
static std::wstring W(const std::string& s) {
    int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, nullptr, 0);
    std::wstring w(n > 0 ? n - 1 : 0, L'\0');
    if (n > 1) MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, &w[0], n);
    return w;
}
static std::string read_text(const std::wstring& p) {
    FILE* f = _wfopen(p.c_str(), L"rb");
    if (!f) return {};
    std::string s; char buf[4096]; size_t n;
    while ((n = fread(buf, 1, sizeof buf, f)) > 0) s.append(buf, n);
    fclose(f);
    while (!s.empty() && (s.back() == '\n' || s.back() == '\r' || s.back() == ' ')) s.pop_back();
    return s;
}
static bool write_text(const std::wstring& p, const std::string& s) {
    FILE* f = _wfopen(p.c_str(), L"wb");
    if (!f) return false;
    fwrite(s.data(), 1, s.size(), f);
    fclose(f);
    return true;
}
static void say(const char* fmt, ...) {
    va_list ap; va_start(ap, fmt); vprintf(fmt, ap); va_end(ap);
    printf("\n"); fflush(stdout);
}
[[noreturn]] static void die(const std::string& msg) {
    printf("\nERROR: %s\n", msg.c_str()); fflush(stdout);
    MessageBoxW(nullptr, W(msg).c_str(), L"NFL Street 2 Recomp setup", MB_OK | MB_ICONERROR);
    exit(1);
}

// Hash a file with CryptoAPI (CALG_MD5 or CALG_SHA_256); lowercase hex.
static std::string hash_file(const std::wstring& p, ALG_ID alg, bool progress) {
    HCRYPTPROV prov = 0; HCRYPTHASH h = 0;
    if (!CryptAcquireContextW(&prov, nullptr, nullptr, PROV_RSA_AES, CRYPT_VERIFYCONTEXT)) return {};
    if (!CryptCreateHash(prov, alg, 0, 0, &h)) { CryptReleaseContext(prov, 0); return {}; }
    HANDLE f = CreateFileW(p.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
                           FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
    std::string out;
    if (f != INVALID_HANDLE_VALUE) {
        LARGE_INTEGER size{}; GetFileSizeEx(f, &size);
        std::vector<BYTE> buf(1 << 22);
        DWORD n = 0; long long done = 0; int lastpct = -1; bool ok = true;
        while (ReadFile(f, buf.data(), (DWORD)buf.size(), &n, nullptr) && n > 0) {
            if (!CryptHashData(h, buf.data(), n, 0)) { ok = false; break; }
            done += n;
            int pct = size.QuadPart ? (int)(done * 100 / size.QuadPart) : 100;
            if (progress && pct / 10 != lastpct / 10) { printf("  %d%%\r", pct); fflush(stdout); lastpct = pct; }
        }
        CloseHandle(f);
        BYTE d[64]; DWORD dl = sizeof d;
        if (ok && CryptGetHashParam(h, HP_HASHVAL, d, &dl, 0)) {
            static const char* hx = "0123456789abcdef";
            for (DWORD i = 0; i < dl; i++) { out += hx[d[i] >> 4]; out += hx[d[i] & 15]; }
        }
    }
    CryptDestroyHash(h); CryptReleaseContext(prov, 0);
    return out;
}

static int run(const std::wstring& cmdline, const std::wstring& cwd, bool wait = true, DWORD flags = 0) {
    STARTUPINFOW si{}; si.cb = sizeof si;
    PROCESS_INFORMATION pi{};
    std::wstring cl = cmdline;
    if (!CreateProcessW(nullptr, &cl[0], nullptr, nullptr, FALSE, flags, nullptr,
                        cwd.empty() ? nullptr : cwd.c_str(), &si, &pi))
        return -1;
    DWORD code = 0;
    if (wait) {
        WaitForSingleObject(pi.hProcess, INFINITE);
        GetExitCodeProcess(pi.hProcess, &code);
    }
    CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
    return (int)code;
}
static std::wstring Q(const std::wstring& s) { return L"\"" + s + L"\""; }

// ---- disc -----------------------------------------------------------------
static bool read_at(const std::wstring& p, long long off, void* dst, size_t n) {
    FILE* f = _wfopen(p.c_str(), L"rb");
    if (!f) return false;
    bool ok = _fseeki64(f, off, SEEK_SET) == 0 && fread(dst, 1, n, f) == n;
    fclose(f);
    return ok;
}
// Returns "" when the image is good, else a reason.
static std::string check_disc(const std::wstring& p) {
    char hdr[8] = {};
    if (!read_at(p, 0, hdr, 6)) return "cannot read the file";
    bool ciso = memcmp(hdr, "CISO", 4) == 0;
    char id[7] = {};
    if (ciso) {
        // 0x8000-byte header, then the stored blocks in order; block 0 is the disc start.
        unsigned char map0 = 0;
        if (!read_at(p, 8, &map0, 1) || !map0) return "CISO without its first block";
        if (!read_at(p, 0x8000, id, 6)) return "cannot read the CISO data";
    } else {
        memcpy(id, hdr, 6);
    }
    if (memcmp(id, kDiscId, 6) != 0)
        return std::string("this is not NFL Street 2 (USA): disc id ") + id + ", expected " + kDiscId;
    if (!ciso) {
        say("Checking the disc image (MD5)...");
        std::string md5 = hash_file(p, CALG_MD5, true);
        say("  MD5 %s", md5.c_str());
        if (md5 != kDiscMd5)
            return "the disc id is right but the MD5 is " + md5 + ", expected " + kDiscMd5 +
                   ". Use a clean 1:1 dump (.iso) of NFL Street 2 (USA).";
    }
    return "";
}
static std::wstring find_rom_dir_image() {
    std::wstring dir = J(g_root, L"rom");
    for (const wchar_t* pat : {L"*.iso", L"*.ciso", L"*.gcm"}) {
        WIN32_FIND_DATAW fd; HANDLE h = FindFirstFileW(J(dir, pat).c_str(), &fd);
        if (h != INVALID_HANDLE_VALUE) { FindClose(h); return J(dir, fd.cFileName); }
    }
    return {};
}
static std::wstring pick_disc() {
    wchar_t file[MAX_PATH * 4] = {};
    OPENFILENAMEW ofn{}; ofn.lStructSize = sizeof ofn;
    ofn.lpstrFilter = L"GameCube disc image (*.iso;*.ciso;*.gcm)\0*.iso;*.ciso;*.gcm\0All files\0*.*\0";
    ofn.lpstrFile = file; ofn.nMaxFile = MAX_PATH * 4;
    ofn.lpstrTitle = L"Select your NFL Street 2 (USA) GameCube disc image (GN7E69)";
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
    if (!GetOpenFileNameW(&ofn)) return {};
    return file;
}

// ---- toolchain ------------------------------------------------------------
static bool download(const std::wstring& url, const std::wstring& dst) {
    DeleteFileW(dst.c_str());
    // curl.exe ships with Windows 10 1803+; URLDownloadToFile is the fallback.
    int r = run(L"curl.exe -L --fail --retry 3 -# -o " + Q(dst) + L" " + Q(url), L"");
    if (r == 0 && is_file(dst)) return true;
    say("  curl failed (%d), trying the Windows downloader...", r);
    return SUCCEEDED(URLDownloadToFileW(nullptr, url.c_str(), dst.c_str(), 0, nullptr)) && is_file(dst);
}
static void ensure_tool(const Tool& t) {
    std::wstring tc = J(g_root, L"toolchain");
    std::wstring dir = J(tc, t.name), ok = J(dir, L".ok");
    if (read_text(ok) == t.sha256) return;
    std::wstring dl = J(tc, L"downloads"), zip = J(dl, t.file);
    mkdirs(dl);
    if (!is_file(zip) || hash_file(zip, CALG_SHA_256, false) != t.sha256) {
        say("Downloading %s ...", U8(t.file).c_str());
        if (!download(t.url, zip)) die("Download failed: " + U8(t.url) + "\nCheck your internet connection and run again.");
    }
    std::string sum = hash_file(zip, CALG_SHA_256, false);
    if (sum != t.sha256) { DeleteFileW(zip.c_str()); die("Checksum mismatch for " + U8(t.file) + " (got " + sum + "). Run again."); }
    say("Unpacking %s ...", U8(t.file).c_str());
    run(L"cmd.exe /c rmdir /s /q " + Q(dir), L"");
    mkdirs(dir);
    // bsdtar (tar.exe, Windows 10+) extracts .zip; PowerShell is the fallback.
    int r = run(L"tar.exe -xf " + Q(zip) + L" -C " + Q(dir), L"");
    if (r != 0)
        r = run(L"powershell.exe -NoProfile -ExecutionPolicy Bypass -Command \"Expand-Archive -Force -LiteralPath '" +
                zip + L"' -DestinationPath '" + dir + L"'\"", L"");
    if (r != 0) die("Could not unpack " + U8(zip));
    write_text(ok, t.sha256);
    DeleteFileW(zip.c_str());
}
// The single top-level folder inside an unpacked zip, or the folder itself.
static std::wstring tool_root(const wchar_t* name, const wchar_t* probe) {
    std::wstring dir = J(J(g_root, L"toolchain"), name);
    if (is_file(J(dir, probe))) return dir;
    WIN32_FIND_DATAW fd; HANDLE h = FindFirstFileW(J(dir, L"*").c_str(), &fd);
    std::wstring found;
    if (h != INVALID_HANDLE_VALUE) {
        do {
            if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && fd.cFileName[0] != L'.') {
                std::wstring c = J(dir, fd.cFileName);
                if (is_file(J(c, probe))) { found = c; break; }
            }
        } while (FindNextFileW(h, &fd));
        FindClose(h);
    }
    if (found.empty()) die("Toolchain folder broken: " + U8(dir) + " (delete it and run again)");
    return found;
}
static std::wstring fwd(std::wstring s) { for (auto& c : s) if (c == L'\\') c = L'/'; return s; }

static void build_game(const std::wstring& disc) {
    for (const Tool& t : kTools) ensure_tool(t);
    std::wstring llvm = tool_root(L"llvm-mingw", L"bin\\clang.exe");
    std::wstring cmake = J(tool_root(L"cmake", L"bin\\cmake.exe"), L"bin\\cmake.exe");
    std::wstring ninja = J(tool_root(L"ninja", L"ninja.exe"), L"ninja.exe");
    std::wstring pydir = tool_root(L"python", L"python.exe");
    std::wstring src = J(g_root, L"src");
    // The embeddable Python ignores PYTHONPATH and does not add the script's folder:
    // list the recompiler's folder in its ._pth file.
    write_text(J(pydir, L"python313._pth"),
               "python313.zip\r\n.\r\n" + U8(J(src, L"gcn-recomp\\recomp")) + "\r\n");

    std::wstring path = J(llvm, L"bin") + L";" + J(tool_root(L"cmake", L"bin\\cmake.exe"), L"bin") + L";" + pydir;
    wchar_t old[32768]; DWORD n = GetEnvironmentVariableW(L"PATH", old, 32768);
    if (n && n < 32768) path += L";" + std::wstring(old);
    SetEnvironmentVariableW(L"PATH", path.c_str());

    std::wstring bdir = J(g_root, L"build\\cmake");
    mkdirs(bdir);
    SYSTEM_INFO si; GetSystemInfo(&si);
    int jobs = (int)si.dwNumberOfProcessors; if (jobs < 1) jobs = 1;
    say("\nRecompiling the game from your disc. This takes a few minutes the first time.");
    std::wstring cfg = Q(cmake) + L" -S " + Q(fwd(src)) + L" -B " + Q(fwd(bdir)) + L" -G Ninja" +
        L" -DCMAKE_BUILD_TYPE=Release -DGCN_OPENXR=OFF" +
        L" -DCMAKE_MAKE_PROGRAM=" + Q(fwd(ninja)) +
        L" -DCMAKE_C_COMPILER=" + Q(fwd(J(llvm, L"bin\\clang.exe"))) +
        L" -DCMAKE_CXX_COMPILER=" + Q(fwd(J(llvm, L"bin\\clang++.exe"))) +
        L" -DCMAKE_RC_COMPILER=" + Q(fwd(J(llvm, L"bin\\windres.exe"))) +
        L" -DPython3_EXECUTABLE=" + Q(fwd(J(pydir, L"python.exe"))) +
        L" -DGCN_SDL2_PREFIX=" + Q(fwd(J(g_root, L"sdl2"))) +
        L" -DGAME_ISO=" + Q(fwd(disc));
    if (run(cfg, g_root) != 0) die("CMake configure failed (see the messages above).");
    std::wstring bld = Q(cmake) + L" --build " + Q(fwd(bdir)) + L" --target nflstreet2 -j " + std::to_wstring(jobs);
    if (run(bld, g_root) != 0) die("The build failed (see the messages above).");

    std::wstring out = J(g_root, L"build");
    if (!CopyFileW(J(bdir, L"nflstreet2.exe").c_str(), J(out, L"NFLStreet2Game.exe").c_str(), FALSE))
        die("Built, but could not copy nflstreet2.exe");
    for (const wchar_t* dll : {L"libc++.dll", L"libunwind.dll"})
        CopyFileW(J(J(llvm, L"x86_64-w64-mingw32\\bin"), dll).c_str(), J(out, dll).c_str(), FALSE);
    write_text(J(out, L"built.txt"), kVersion);
    say("Build complete.");
}

int wmain(int argc, wchar_t** argv) {
    wchar_t self[MAX_PATH * 4]; GetModuleFileNameW(nullptr, self, MAX_PATH * 4);
    g_root = self; g_root = g_root.substr(0, g_root.find_last_of(L"\\/"));
    SetCurrentDirectoryW(g_root.c_str());
    SetConsoleTitleW(L"NFL Street 2 Recomp");

    bool rebuild = false, setup_only = false;
    std::wstring disc_arg, passthru;
    for (int i = 1; i < argc; i++) {
        std::wstring a = argv[i];
        if (a == L"--rebuild") rebuild = true;
        else if (a == L"--setup-only") setup_only = true;
        else if (disc_arg.empty() && is_file(a)) disc_arg = a;
        else passthru += L" " + Q(a);
    }
    mkdirs(J(g_root, L"saves"));
    mkdirs(J(g_root, L"rom"));
    std::wstring disc_txt = J(g_root, L"saves\\disc_path.txt");

    // Which disc: the command line, rom\, the remembered one, else ask.
    std::wstring disc = disc_arg;
    if (disc.empty()) disc = find_rom_dir_image();
    if (disc.empty()) { std::wstring r = W(read_text(disc_txt)); if (is_file(r)) disc = r; }

    std::wstring game = J(g_root, L"build\\NFLStreet2Game.exe");
    bool built = is_file(game) && read_text(J(g_root, L"build\\built.txt")) == kVersion;
    if (!built || rebuild) {
        say("NFL Street 2 Recomp %s - first-time setup", kVersion);
        say("No game code ships with this program; it is rebuilt from your own disc.\n");
        if (disc.empty()) {
            say("Select your NFL Street 2 (USA) GameCube disc image (.iso or .ciso)...");
            disc = pick_disc();
            if (disc.empty()) die("No disc image selected. Put your .iso or .ciso in the rom folder, or run again and pick it.");
        }
        say("Disc: %s", U8(disc).c_str());
        std::string why = check_disc(disc);
        if (!why.empty()) die("Disc check failed: " + why);
        write_text(disc_txt, U8(disc));
        build_game(disc);
    }
    if (setup_only) return 0;
    if (disc.empty()) {
        disc = pick_disc();
        if (disc.empty()) die("No disc image. Put your .iso or .ciso in the rom folder.");
        write_text(disc_txt, U8(disc));
    }
    // The game is a console program; keep its log window hidden (set NFLS2_CONSOLE=1 to see it).
    bool show_log = GetEnvironmentVariableW(L"NFLS2_CONSOLE", nullptr, 0) > 0;
    if (!show_log) ShowWindow(GetConsoleWindow(), SW_HIDE);
    return run(Q(game) + L" " + Q(disc) + passthru, g_root, true, show_log ? 0 : CREATE_NO_WINDOW);
}
