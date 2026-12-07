// Local HD intro / movie replacement. Looks in videos/ next to the exe (or the cwd)
// for intro.mpg / intro.mpeg (MPEG-1, decoded with pl_mpeg). The upscaled file is
// kept with the user's install; it is never committed to GitHub.
// When a file is present, CPU-XFB movie frames are replaced with the HD picture
// while the game's own audio (exact original timing) keeps playing. If the file
// is missing or cannot be decoded, the disc movie is shown unchanged.
#include <SDL.h>
#include <glad/gl.h>
#include <atomic>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include "overlay.h"

#define PL_MPEG_IMPLEMENTATION
#include "third_party/pl_mpeg.h"

namespace {

struct Player {
    plm_t* plm = nullptr;
    GLuint tex = 0;
    int w = 0, h = 0;
    int new_frames = 0;
    double fps = 30.0;
    double xfb_hz = 30.0;
    double decoded_t = -1.0;
    std::vector<uint8_t> rgba;
    std::string path;
    bool tried = false;
    bool open = false;
    uint32_t last_ms = 0;
};

Player g_p;

extern "C" const char* nfls2_root(void);
extern "C" void nfls2_log(const char* fmt, ...);
extern "C" FILE* nfls2_fopen(const char* path, const char* mode);
static std::string base_dir() { return nfls2_root(); }

static bool file_ok(const std::string& p) {
    if (p.empty()) return false;
    FILE* f = nfls2_fopen(p.c_str(), "rb");
    if (!f) return false;
    fclose(f);
    return true;
}

static std::string find_intro() {
    const char* env = getenv("NFLS2_INTRO");
    if (env && file_ok(env)) return env;
    const std::string base = base_dir();
    nfls2_log("[video] looking for videos/intro.mpg under install root %s", base.c_str());
    const char* names[] = {
        "videos/intro.mpg", "videos/intro.mpeg", "videos/intro.mp4",
        "videos/movie.mpg", "videos/movie.mpeg", "intro.mpg", nullptr
    };
    for (int i = 0; names[i]; i++) {
        if (file_ok(base + names[i])) return base + names[i];
        if (file_ok(names[i])) return names[i];
    }
    return {};
}

// MPEG-1 program streams start with 00 00 01 BA; an H.264 MP4 starts with a size+'ftyp'.
static bool looks_like_mpeg1(const std::string& path) {
    FILE* f = nfls2_fopen(path.c_str(), "rb");
    if (!f) return false;
    unsigned char b[12] = {};
    size_t n = fread(b, 1, sizeof b, f);
    fclose(f);
    if (n >= 4 && b[0] == 0 && b[1] == 0 && b[2] == 1 && b[3] == 0xBA) return true;
    if (n >= 4 && b[0] == 0 && b[1] == 0 && b[2] == 1 && b[3] == 0xB3) return true;  // raw video
    // Some .mp4 files are MPEG-1 in disguise; reject ISO BMFF.
    if (n >= 8 && memcmp(b + 4, "ftyp", 4) == 0) return false;
    // Let pl_mpeg try anything else (including .mpg without a probe match).
    return true;
}

static void close_player() {
    if (g_p.plm) { plm_destroy(g_p.plm); g_p.plm = nullptr; }
    g_p.open = false;
    g_p.new_frames = 0;
    g_p.decoded_t = -1.0;
    g_p.last_ms = 0;
}

static bool open_player() {
    if (g_p.open) return true;
    if (!g_p.tried) {
        g_p.tried = true;
        g_p.path = find_intro();
        if (g_p.path.empty()) {
            nfls2_log("[video] no videos/intro.mpg found (disc movie will play)");
            return false;
        }
        if (!looks_like_mpeg1(g_p.path)) {
            fprintf(stderr, "[video] %s is not MPEG-1 (H.264 MP4 is not decoded; use the .mpg from the HD pack)\n",
                    g_p.path.c_str());
            return false;
        }
    }
    if (g_p.path.empty()) return false;
    FILE* vf = nfls2_fopen(g_p.path.c_str(), "rb");
    if (!vf) {
        nfls2_log("[video] cannot open %s (fopen failed); disc movie will play", g_p.path.c_str());
        return false;
    }
    g_p.plm = plm_create_with_file(vf, 1);  // pl_mpeg owns + closes the FILE; UTF-8 safe on Windows
    if (!g_p.plm) {
        fclose(vf);
        nfls2_log("[video] pl_mpeg could not parse %s (not a valid MPEG-1 program stream?); disc movie will play", g_p.path.c_str());
        return false;
    }
    plm_set_audio_enabled(g_p.plm, 0);  // game audio keeps the original timing
    plm_set_video_enabled(g_p.plm, 1);
    g_p.fps = plm_get_framerate(g_p.plm);
    if (g_p.fps < 1.0) g_p.fps = 30.0;
    g_p.w = plm_get_width(g_p.plm);
    g_p.h = plm_get_height(g_p.plm);
    if (g_p.w <= 0 || g_p.h <= 0) { close_player(); return false; }
    g_p.rgba.resize((size_t)g_p.w * (size_t)g_p.h * 4);
    if (!g_p.tex) glGenTextures(1, &g_p.tex);
    glBindTexture(GL_TEXTURE_2D, g_p.tex);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, g_p.w, g_p.h, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    g_p.open = true;
    g_p.new_frames = 0;
    g_p.decoded_t = -1.0;
    if (const char* hz = getenv("NFLS2_XFB_HZ")) {
        double v = atof(hz);
        if (v >= 15.0 && v <= 75.0) g_p.xfb_hz = v;
    }
    nfls2_log("[video] replacing movies with %s (%dx%d @ %.3f fps)",
              g_p.path.c_str(), g_p.w, g_p.h, g_p.fps);
    return true;
}

// pl_mpeg writes RGB into a tightly packed 3-byte buffer; we need RGBA, and the
// XFB present path stores the bottom row first (EFB convention).
static void frame_to_texture(plm_frame_t* fr) {
    if (!fr) return;
    const int w = fr->width, h = fr->height;
    if (w != g_p.w || h != g_p.h) return;
    std::vector<uint8_t> rgb((size_t)w * h * 3);
    plm_frame_to_rgb(fr, rgb.data(), w * 3);
    for (int y = 0; y < h; y++) {
        const uint8_t* src = &rgb[(size_t)y * w * 3];
        uint8_t* dst = &g_p.rgba[(size_t)(h - 1 - y) * w * 4];
        for (int x = 0; x < w; x++) {
            dst[x * 4 + 0] = src[x * 3 + 0];
            dst[x * 4 + 1] = src[x * 3 + 1];
            dst[x * 4 + 2] = src[x * 3 + 2];
            dst[x * 4 + 3] = 255;
        }
    }
    glBindTexture(GL_TEXTURE_2D, g_p.tex);
    glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, g_p.rgba.data());
}

static bool decode_to(double t) {
    if (!g_p.plm) return false;
    if (t < 0) t = 0;
    if (g_p.decoded_t > t + 0.25) {
        plm_seek(g_p.plm, t, 0);
        g_p.decoded_t = -1;
    }
    plm_frame_t* last = nullptr;
    while (g_p.decoded_t < t) {
        plm_frame_t* fr = plm_decode_video(g_p.plm);
        if (!fr) break;
        last = fr;
        g_p.decoded_t = plm_get_time(g_p.plm);
    }
    if (last) frame_to_texture(last);
    return g_p.decoded_t >= 0;
}

static int hook(int first, int repeat, uint32_t xfb_w, uint32_t xfb_h,
                uint32_t* out_w, uint32_t* out_h, unsigned* out_tex) {
    (void)xfb_w; (void)xfb_h;
    // `first` is true at the start of a CPU-XFB run, but the run can drop for a
    // few presents and come back; restarting would rewind the replacement. Only
    // reopen after a real idle gap (a new movie).
    const uint32_t now = SDL_GetTicks();
    const bool idle = !g_p.open || (g_p.last_ms != 0 && now - g_p.last_ms > 1500);
    if (first && idle) {
        close_player();
        g_p.tried = false;
        if (!open_player()) return 0;
    }
    if (!g_p.open && !open_player()) return 0;
    g_p.last_ms = now;
    if (!repeat) g_p.new_frames++;
    const double t = (g_p.new_frames - 1) / g_p.xfb_hz;
    if (!decode_to(t)) return 0;
    *out_w = (uint32_t)g_p.w;
    *out_h = (uint32_t)g_p.h;
    *out_tex = (unsigned)g_p.tex;
    return 1;
}

}  // namespace

extern "C" void nfls2_video_install() {
    gcn_set_movie_frame_hook(hook);
}
