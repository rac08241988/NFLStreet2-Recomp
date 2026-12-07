// NFL Street 2 (GN7E69) desktop overlay for gcn-recomp: the GC kit's fast side-panel menu
// (kit/templates/runtime/src/gc_menu.c, adapted to GL 3.3 core) plus the box-art window icon.
// House rules: the panel redraws only when its contents change (dirty signature), so the
// game keeps its full frame rate with it open; Esc / F12 / Guide toggle it; A confirms,
// B backs out; while it is open the game sees an idle controller.
#include <SDL.h>
#include <glad/gl.h>
#include <cstdio>
#include <cstring>
#include <string>
#include "overlay.h"
#include "icon_rgba.h"
#ifndef NFLS2_VERSION
#define NFLS2_VERSION "1.2.0"
#endif
extern "C" {
#include "gc_menu.h"
#include "gc_shaders.h"
}

// ---- the kit menu's back ends, mapped onto gcn-recomp ----
extern "C" {
int gc_audio_volume(void) { return audio_master_volume(); }
void gc_audio_adjust(int delta) { audio_set_master_volume(audio_master_volume() + delta); }
int gc_input_pad_count(void) {
    int n = 0;
    for (int i = 0; i < SDL_NumJoysticks(); i++) n += SDL_IsGameController(i) ? 1 : 0;
    return n ? n : 1;  // the keyboard drives port 1 when no controller is attached
}
const char* gc_input_summary(void) { return "Port 1: keyboard / first controller (controls.txt)"; }
const char* gc_dvd_id(void) { return "GN7E69 (NFL Street 2, USA)"; }
const char* gc_dvd_summary(void) { return "GN7E69 rev 0, MD5 6ac216d8... verified"; }
const char* gc_card_paths_summary(void) { return "Slot A: saves/memcard_a.raw"; }
}

// ---- settings: saves/nfls2_settings.ini, written when they change ----
// preset 0 none / 1 scanlines / 2 CRT / 3 sharpen; aa 0 off / 1 FXAA; scale 1..4 (internal
// resolution; above the output it is supersampling, resolved down to at most 1080 lines);
// prompts 0 Xbox / 1 GameCube; hdui 0 off / 1 on; rtgi 0 off / 1 subtle / 2 high.
struct Settings { int preset = 0, aa = 1, scale = 2, prompts = 0, hdui = 0, rtgi = 0, volume = 100, fullscreen = 1, dump = 0; };
static Settings g_set, g_saved;
extern "C" const char* nfls2_root(void);
static std::string settings_path() { return std::string(nfls2_root()) + "saves/nfls2_settings.ini"; }
static const char* kPresetNames[] = {"None (sharp)", "Scanlines", "CRT (mask + scanlines)", "Sharpen"};
static constexpr int kPresets = 4;

extern "C" const char* nfls2_root(void);
extern "C" FILE* nfls2_fopen(const char* path, const char* mode);
extern "C" void nfls2_log(const char* fmt, ...);
extern "C" void nfls2_tex_set_dump(int on);
extern "C" void nfls2_prompts_apply(int xbox);
extern "C" void nfls2_tex_install();
extern "C" void nfls2_tex_set_hd_ui(int on);
extern "C" int  nfls2_tex_hd_ui_available(void);
extern "C" void nfls2_video_install();

static SDL_Window* g_win;
static void apply_fullscreen(int on) {
    if (!g_win) return;
    const bool is = (SDL_GetWindowFlags(g_win) & SDL_WINDOW_FULLSCREEN_DESKTOP) == SDL_WINDOW_FULLSCREEN_DESKTOP;
    if (is != (on != 0)) SDL_SetWindowFullscreen(g_win, on ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0);
}
static void apply_all(const Settings& s, const Settings* before) {
    if (!before || before->aa != s.aa || before->preset != s.preset) gcn_set_post(s.aa, s.preset);
    if (!before || before->scale != s.scale) gcn_set_internal_scale(s.scale);
    if (!before || before->prompts != s.prompts) nfls2_prompts_apply(s.prompts == 0);
    if (!before || before->hdui != s.hdui) nfls2_tex_set_hd_ui(s.hdui);
    if (!before || before->rtgi != s.rtgi) gcn_set_rtgi(s.rtgi);
    if (!before || before->fullscreen != s.fullscreen) apply_fullscreen(s.fullscreen);
    if (!before || before->dump != s.dump) nfls2_tex_set_dump(s.dump);
}
static void settings_load() {
    if (FILE* f = nfls2_fopen(settings_path().c_str(), "r")) {
        char line[128];
        int v;
        while (fgets(line, sizeof line, f)) {
            if (sscanf(line, "preset=%d", &v) == 1 && v >= 0 && v < kPresets) g_set.preset = v;
            else if (sscanf(line, "aa=%d", &v) == 1 && v >= 0 && v <= 1) g_set.aa = v;
            else if (sscanf(line, "scale=%d", &v) == 1 && v >= 1 && v <= 4) g_set.scale = v;
            else if (sscanf(line, "prompts=%d", &v) == 1 && v >= 0 && v <= 1) g_set.prompts = v;
            else if (sscanf(line, "hdui=%d", &v) == 1 && v >= 0 && v <= 1) g_set.hdui = v;
            else if (sscanf(line, "rtgi=%d", &v) == 1 && v >= 0 && v <= 2) g_set.rtgi = v;
            else if (sscanf(line, "fullscreen=%d", &v) == 1 && v >= 0 && v <= 1) g_set.fullscreen = v;
            else if (sscanf(line, "dump_textures=%d", &v) == 1 && v >= 0 && v <= 1) g_set.dump = v;
            else if (sscanf(line, "volume=%d", &v) == 1) g_set.volume = v;
        }
        fclose(f);
    }
    audio_set_master_volume(g_set.volume);
    g_set.volume = audio_master_volume();
    apply_all(g_set, nullptr);
    g_saved = g_set;
}
static void settings_sync() {
    g_set.volume = audio_master_volume();
    if (!memcmp(&g_set, &g_saved, sizeof g_set)) return;
    apply_all(g_set, &g_saved);
    g_saved = g_set;
    if (FILE* f = nfls2_fopen(settings_path().c_str(), "w")) {
        fprintf(f, "preset=%d\naa=%d\nscale=%d\nprompts=%d\nhdui=%d\nrtgi=%d\nfullscreen=%d\ndump_textures=%d\nvolume=%d\n",
                g_set.preset, g_set.aa, g_set.scale, g_set.prompts, g_set.hdui, g_set.rtgi, g_set.fullscreen, g_set.dump, g_set.volume);
        fclose(f);
    }
}

extern "C" {
// Shader presets (output post-processing in gcn-recomp render_gl.cpp, gcn_set_post).
static GcPreset g_presets[kPresets];
void gc_shaders_init(const char*) {
    for (int i = 0; i < kPresets; i++) {
        memset(&g_presets[i], 0, sizeof g_presets[i]);
        snprintf(g_presets[i].id, sizeof g_presets[i].id, "preset%d", i);
        snprintf(g_presets[i].name, sizeof g_presets[i].name, "%s", kPresetNames[i]);
    }
}
void gc_shaders_shutdown(void) {}
int gc_shaders_count(void) { return kPresets; }
const GcPreset* gc_shaders_preset(int i) { return &g_presets[i < 0 || i >= kPresets ? 0 : i]; }
int gc_shaders_selected(void) { return g_set.preset; }
void gc_shaders_select(int i) { if (i >= 0 && i < kPresets) g_set.preset = i; }
void gc_shaders_next(int d) { g_set.preset = (g_set.preset + (d >= 0 ? 1 : kPresets - 1)) % kPresets; }
void gc_shaders_update(uint32_t) {}
unsigned gc_shaders_program(void) { return 0; }
int gc_shaders_pending(void) { return 0; }
const char* gc_shaders_selected_name(void) { return kPresetNames[g_set.preset]; }
void gc_shaders_maybe_rescan(void) {}

// The port rows of the menu.
const char* gc_port_value(int which) {
    static char buf[64];
    switch (which) {
    case 0: return g_set.aa ? "FXAA" : "Off";
    case 1:
        snprintf(buf, sizeof buf, "%dx (%dp)%s", g_set.scale, 528 * g_set.scale, g_set.scale > 2 ? " SSAA" : "");
        return buf;
    case 2: return g_set.prompts == 0 ? "Xbox" : "GameCube";
    case 3:
        if (!g_set.hdui) return nfls2_tex_hd_ui_available() ? "Off" : "Off (no pack)";
        return "On";
    case 4: return g_set.rtgi == 2 ? "High" : (g_set.rtgi == 1 ? "Subtle" : "Off");
    case 5: return g_set.fullscreen ? "Fullscreen" : "Windowed";
    case 6: return g_set.dump ? "On" : "Off";
    }
    return "";
}
void gc_port_adjust(int which, int dir) {
    switch (which) {
    case 0: g_set.aa ^= 1; break;
    case 1: g_set.scale = ((g_set.scale - 1 + (dir >= 0 ? 1 : 3)) % 4) + 1; break;
    case 2: g_set.prompts ^= 1; break;
    case 3: g_set.hdui ^= 1; break;
    case 4: g_set.rtgi = (g_set.rtgi + (dir >= 0 ? 1 : 2)) % 3; break;
    case 5: g_set.fullscreen ^= 1; break;
    case 6: g_set.dump ^= 1; break;
    }
}
uint32_t gc_port_signature(void) {
    return (uint32_t)(g_set.aa | g_set.scale << 2 | g_set.prompts << 5 | g_set.preset << 6 |
                      g_set.hdui << 10 | g_set.rtgi << 11 | g_set.fullscreen << 13 | g_set.dump << 14);
}
}

static void ov_init(SDL_Window* win) {
    if (SDL_Surface* s = SDL_CreateRGBSurfaceWithFormatFrom((void*)kIconRGBA, 128, 128, 32, 128 * 4, SDL_PIXELFORMAT_RGBA32)) {
        SDL_SetWindowIcon(win, s);
        SDL_FreeSurface(s);
    }
    SDL_SetWindowTitle(win, "NFL Street 2 Recomp");
    g_win = win;
    nfls2_log("[overlay] NFL Street 2 Recomp %s, install root %s", NFLS2_VERSION, nfls2_root());
    gc_shaders_init(nullptr);
    nfls2_tex_install();
    nfls2_video_install();
    settings_load();
    gc_menu_init();
    if (getenv("NFLS2_MENU_OPEN")) gc_menu_set_open(1);  // for headless screenshots of the panel
}
static bool ov_event(const SDL_Event* e) {
    // F11 / Alt+Enter: borderless fullscreen on the current display, and back.
    if (e->type == SDL_KEYDOWN && !e->key.repeat &&
        (e->key.keysym.sym == SDLK_F11 || (e->key.keysym.sym == SDLK_RETURN && (e->key.keysym.mod & KMOD_ALT)))) {
        if (g_win) {
            const bool fs = SDL_GetWindowFlags(g_win) & SDL_WINDOW_FULLSCREEN_DESKTOP;
            SDL_SetWindowFullscreen(g_win, fs ? 0 : SDL_WINDOW_FULLSCREEN_DESKTOP);
            g_set.fullscreen = fs ? 0 : 1;  // F11 / Alt+Enter is remembered too
        }
        return true;
    }
    const bool was_open = gc_menu_open();
    if (e->type == SDL_KEYDOWN || e->type == SDL_CONTROLLERBUTTONDOWN) {
        gc_menu_event(e);
        const bool toggle_key = e->type == SDL_KEYDOWN &&
            (e->key.keysym.sym == SDLK_ESCAPE || e->key.keysym.sym == SDLK_F12);
        const bool guide = e->type == SDL_CONTROLLERBUTTONDOWN && e->cbutton.button == SDL_CONTROLLER_BUTTON_GUIDE;
        return was_open || gc_menu_open() || toggle_key || guide;
    }
    if ((e->type == SDL_KEYUP || e->type == SDL_CONTROLLERBUTTONUP) && was_open) return true;
    return false;
}
static void ov_draw(int w, int h) { settings_sync(); gc_menu_draw(w, h); }
static bool ov_captures(void) { return gc_menu_open(); }

static const bool g_registered = [] {
    static const GcnOverlayHooks hooks = {ov_init, ov_event, ov_draw, ov_captures};
    gcn_set_overlay_hooks(&hooks);
    return true;
}();
