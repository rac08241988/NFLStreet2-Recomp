// A game project's own overlay (a settings menu, say) on the desktop frontend.
// Register once, before main runs its loop -- a static initializer in the project's source
// is enough. Every hook is optional.
#pragma once
#include <stdint.h>
#include <SDL.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef struct GcnOverlayHooks {
    void (*init)(SDL_Window* win);           // after the GL context and renderer are up
    bool (*event)(const SDL_Event* e);       // true: the overlay consumed the event
    void (*draw)(int w, int h);              // over the presented frame, before the swap
    bool (*captures_input)(void);            // true: the game sees an idle controller
} GcnOverlayHooks;
void gcn_set_overlay_hooks(const GcnOverlayHooks* h);
// Master output volume 0..100 (audio.cpp).
void audio_set_master_volume(int pct);
int audio_master_volume(void);
// Output post-processing: aa 0 off / 1 FXAA; preset 0 none / 1 scanlines / 2 CRT / 3 sharpen.
void gcn_set_post(int aa, int preset);
// Internal resolution scale 1..4, taken between frames (above the output it is supersampling).
void gcn_set_internal_scale(int scale);
// Output height cap in lines (default 1080; 0 = none): the frame is resolved at most this tall.
void gcn_set_output_max_height(int lines);
// Texture replacement: called on the guest thread for each decoded texture level, keyed by the
// texture's hash (texels + palette, as GCN_TEXLOG prints it); repaint `rgba` (w*h, R in the low
// byte) in place. Setting it (or null) re-decodes every texture.
typedef void (*GcnTextureReplacer)(uint64_t hash, uint32_t level, uint32_t w, uint32_t h, uint32_t* rgba);
void gcn_set_texture_replacer(GcnTextureReplacer fn);
void gcn_texture_cache_flush(void);
// Optional replacement for a CPU-written XFB movie frame (present thread).
// `first` is set on the first frame of a movie run, `repeat` when the last XFB
// is shown again with no new capture. Return 1 and set *out_tex (GL texture
// name, RGBA8, *out_w x *out_h) to present that instead of the disc movie;
// return 0 to show the original. The hook owns the texture.
typedef int (*GcnMovieFrameHook)(int first, int repeat, uint32_t xfb_w, uint32_t xfb_h,
                                 uint32_t* out_w, uint32_t* out_h, unsigned* out_tex);
void gcn_set_movie_frame_hook(GcnMovieFrameHook fn);
// Native screen-space ray-traced lighting: 0 off, 1 subtle, 2 high. Applied to
// 3D frames only (not CPU-XFB movies). Default off.
void gcn_set_rtgi(int level);
#ifdef __cplusplus
}
#endif
