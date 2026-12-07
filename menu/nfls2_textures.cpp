// Local HD UI texture pack + optional dump of decoded textures.
// Pack lives in textures/hd_ui/ next to the exe (or the cwd), files named
//   <16-digit lowercase hash>.png
// or <hash>_<w>x<h>.png. Never ships in the GitHub repo (copyrighted game art).
// Xbox prompt replacements still win when that option is on.
#include <SDL.h>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <unordered_map>
#include <mutex>
#include <atomic>
#include <filesystem>
#include <vector>
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include "overlay.h"
#include "third_party/stb_image.h"
#include "third_party/stb_image_write.h"

void nfls2_prompts_paint(uint64_t hash, uint32_t level, uint32_t w, uint32_t h, uint32_t* rgba);

extern "C" const char* nfls2_root(void);
extern "C" void nfls2_log(const char* fmt, ...);
extern "C" FILE* nfls2_fopen(const char* path, const char* mode);

namespace {

std::atomic<int> g_xbox{1};
std::atomic<int> g_hd{0};
std::mutex g_mu;

struct Img { uint32_t w = 0, h = 0; std::vector<uint32_t> rgba; };
std::unordered_map<uint64_t, Img> g_pack;  // level-0 art
bool g_pack_loaded = false;
std::string g_pack_dir;
std::string g_dump_dir;
std::unordered_map<uint64_t, uint8_t> g_dumped;

static void write_png_func(void* ctx, void* data, int size) {
    fwrite(data, 1, (size_t)size, (FILE*)ctx);
}

static std::string base_dir() { return nfls2_root(); }
std::atomic<int> g_dump_on{0};

static std::string first_existing(const std::vector<std::string>& cands) {
    for (const auto& c : cands) {
        std::error_code ec;
        if (!c.empty() && std::filesystem::is_directory(std::filesystem::u8path(c), ec)) return c;
    }
    return {};
}

static uint64_t parse_hash_name(const std::string& stem) {
    // accept 16 hex digits, optionally followed by _<w>x<h>
    if (stem.size() < 16) return 0;
    for (int i = 0; i < 16; i++) {
        char c = stem[i];
        if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F'))) return 0;
    }
    if (stem.size() > 16 && stem[16] != '_') return 0;
    return strtoull(stem.c_str(), nullptr, 16);
}

static bool load_png_file(const std::filesystem::path& p, Img& out) {
    std::error_code ec;
    auto sz = std::filesystem::file_size(p, ec);
    if (ec || sz == 0 || sz > 64u * 1024u * 1024u) return false;
    std::vector<uint8_t> buf((size_t)sz);
    FILE* f = nfls2_fopen(reinterpret_cast<const char*>(p.u8string().c_str()), "rb");
    if (!f) return false;
    size_t n = fread(buf.data(), 1, buf.size(), f);
    fclose(f);
    if (n != buf.size()) return false;
    int w = 0, h = 0, comp = 0;
    unsigned char* px = stbi_load_from_memory(buf.data(), (int)buf.size(), &w, &h, &comp, 4);
    if (!px || w <= 0 || h <= 0) { if (px) stbi_image_free(px); return false; }
    out.w = (uint32_t)w;
    out.h = (uint32_t)h;
    out.rgba.resize((size_t)w * (size_t)h);
    memcpy(out.rgba.data(), px, out.rgba.size() * 4);
    stbi_image_free(px);
    return true;
}

static void ensure_pack() {
    if (g_pack_loaded) return;
    g_pack_loaded = true;
    const std::string base = base_dir();
    const char* env = getenv("NFLS2_HD_UI");
    g_pack_dir = first_existing({
        env ? std::string(env) : std::string(),
        base + "textures/hd_ui",
        std::string("textures/hd_ui"),
        base + "textures/hd_ui/",
    });
    const char* denv = getenv("NFLS2_TEXDUMP");
    if (denv && denv[0]) { g_dump_dir = denv; g_dump_on = 1; }
    else g_dump_dir = base + "textures/dumped";
    if (g_pack_dir.empty()) {
        nfls2_log("[hd-ui] no pack at %stextures/hd_ui (HD UI will fall back to disc art)", base.c_str());
        return;
    }
    int n = 0;
    std::error_code ec;
    for (auto it = std::filesystem::recursive_directory_iterator(std::filesystem::u8path(g_pack_dir), ec);
         it != std::filesystem::recursive_directory_iterator(); ++it) {
        if (ec) break;
        if (!it->is_regular_file(ec)) continue;
        auto ext = it->path().extension().string();
        for (char& c : ext) if (c >= 'A' && c <= 'Z') c = char(c - 'A' + 'a');
        if (ext != ".png") continue;
        uint64_t hsh = parse_hash_name(it->path().stem().string());
        if (!hsh) continue;
        Img img;
        if (!load_png_file(it->path(), img)) continue;
        g_pack[hsh] = std::move(img);
        n++;
    }
    nfls2_log("[hd-ui] loaded %d textures from %s", n, g_pack_dir.c_str());
}

static void dump_one(uint64_t hash, uint32_t w, uint32_t h, const uint32_t* rgba) {
    if (!g_dump_on.load() || g_dump_dir.empty()) return;
    if (g_dumped[hash]) return;
    g_dumped[hash] = 1;
    std::error_code ec;
    std::filesystem::create_directories(std::filesystem::u8path(g_dump_dir), ec);
    char name[80];
    snprintf(name, sizeof name, "%016llx.png", (unsigned long long)hash);
    std::string path = g_dump_dir + "/" + name;
    FILE* f = nfls2_fopen(path.c_str(), "wb");
    if (!f) return;
    stbi_write_png_to_func(write_png_func, f, (int)w, (int)h, 4, rgba, (int)w * 4);
    fclose(f);
}

static void blit_scaled(const Img& src, uint32_t w, uint32_t h, uint32_t* dst) {
    if (src.w == w && src.h == h) {
        memcpy(dst, src.rgba.data(), (size_t)w * h * 4);
        return;
    }
    // Bilinear upsample (HD pack is typically 2x/4x the original).
    for (uint32_t y = 0; y < h; y++) {
        const float fy = ((y + 0.5f) * src.h / (float)h) - 0.5f;
        int y0 = (int)floorf(fy);
        float ty = fy - y0;
        int y1 = y0 + 1;
        if (y0 < 0) y0 = 0;
        if (y1 < 0) y1 = 0;
        if (y0 >= (int)src.h) y0 = (int)src.h - 1;
        if (y1 >= (int)src.h) y1 = (int)src.h - 1;
        for (uint32_t x = 0; x < w; x++) {
            const float fx = ((x + 0.5f) * src.w / (float)w) - 0.5f;
            int x0 = (int)floorf(fx);
            float tx = fx - x0;
            int x1 = x0 + 1;
            if (x0 < 0) x0 = 0;
            if (x1 < 0) x1 = 0;
            if (x0 >= (int)src.w) x0 = (int)src.w - 1;
            if (x1 >= (int)src.w) x1 = (int)src.w - 1;
            auto at = [&](int xx, int yy) { return src.rgba[(size_t)yy * src.w + (size_t)xx]; };
            auto ch = [](uint32_t p, int s) { return (int)((p >> s) & 255); };
            uint32_t p00 = at(x0, y0), p10 = at(x1, y0), p01 = at(x0, y1), p11 = at(x1, y1);
            uint32_t out = 0;
            for (int s = 0; s <= 24; s += 8) {
                float a = ch(p00, s) + (ch(p10, s) - ch(p00, s)) * tx;
                float b = ch(p01, s) + (ch(p11, s) - ch(p01, s)) * tx;
                int v = (int)(a + (b - a) * ty + 0.5f);
                if (v < 0) v = 0;
                if (v > 255) v = 255;
                out |= (uint32_t)v << s;
            }
            dst[y * w + x] = out;
        }
    }
}

static void replace(uint64_t hash, uint32_t level, uint32_t w, uint32_t h, uint32_t* rgba) {
    if (level == 0) {
        std::lock_guard<std::mutex> lk(g_mu);
        ensure_pack();
        dump_one(hash, w, h, rgba);
    }
    bool used_hd = false;
    if (g_hd.load()) {
        std::lock_guard<std::mutex> lk(g_mu);
        auto it = g_pack.find(hash);
        if (it != g_pack.end()) {
            blit_scaled(it->second, w, h, rgba);
            used_hd = true;
        }
    }
    if (g_xbox.load()) nfls2_prompts_paint(hash, level, w, h, rgba);
    (void)used_hd;
}

}  // namespace

extern "C" {

void nfls2_tex_set_prompts(int xbox_on) {
    g_xbox = xbox_on ? 1 : 0;
    gcn_texture_cache_flush();
}
void nfls2_tex_set_hd_ui(int on) {
    g_hd = on ? 1 : 0;
    if (on) {
        std::lock_guard<std::mutex> lk(g_mu);
        ensure_pack();
    }
    gcn_texture_cache_flush();
}
int nfls2_tex_hd_ui_available(void) {
    std::lock_guard<std::mutex> lk(g_mu);
    ensure_pack();
    return g_pack.empty() ? 0 : 1;
}
void nfls2_tex_set_dump(int on) {
    g_dump_on = on ? 1 : 0;
    if (on) {
        std::lock_guard<std::mutex> lk(g_mu);
        ensure_pack();
        nfls2_log("[dump] dumping each unique texture to %s/<hash>.png (hash = textures/hd_ui lookup hash)",
                  g_dump_dir.c_str());
    }
    gcn_texture_cache_flush();  // already-cached textures are re-decoded and offered again
}
void nfls2_tex_install() {
    gcn_set_texture_replacer(replace);
}

}
