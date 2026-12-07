
#include "gc_menu.h"
#include "gc_shaders.h"
#include "gc_input.h"
#include "gc_audio.h"
#include "gc_card.h"
#include "gc_dvd.h"
#include "gc_gl.h"
#include "gc_host.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <SDL.h>

enum { PANEL_W = 420, ROW_H = 22, PAD = 16, TITLE_H = 36 };

enum {
  ROW_SHADER = 0,
  ROW_AA,
  ROW_SCALE,
  ROW_PROMPTS,
  ROW_HDUI,
  ROW_RTGI,
  ROW_FULLSCREEN,
  ROW_DUMP,
  ROW_RES,
  ROW_VOLUME,
  ROW_CARD,
  ROW_DISC,
  ROW_PAD,
  ROW_COUNT
};

static int open_;
static int row;
static char toast[160];
static uint32_t toast_until;
static GLuint panel_tex, panel_vbo, panel_prog;
static int panel_tex_w, panel_tex_h;
static uint32_t last_sig = 0xffffffffu;
static unsigned char *panel_px;
static int fps_probe;
static uint32_t fps_window_start, fps_frames;
static float last_fps;

/* 8x8 font, 32..126 inclusive. Each glyph is 8 bytes (rows, LSB = left).
 * Based on the public-domain font8x8_basic by Marcel Sondaar. */
static const unsigned char FONT8[95][8] = {
  {0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00}, /* space */
  {0x18,0x3C,0x3C,0x18,0x18,0x00,0x18,0x00},
  {0x36,0x36,0x00,0x00,0x00,0x00,0x00,0x00},
  {0x36,0x36,0x7F,0x36,0x7F,0x36,0x36,0x00},
  {0x0C,0x3E,0x03,0x1E,0x30,0x1F,0x0C,0x00},
  {0x00,0x63,0x33,0x18,0x0C,0x66,0x63,0x00},
  {0x1C,0x36,0x1C,0x6E,0x3B,0x33,0x6E,0x00},
  {0x06,0x06,0x03,0x00,0x00,0x00,0x00,0x00},
  {0x18,0x0C,0x06,0x06,0x06,0x0C,0x18,0x00},
  {0x06,0x0C,0x18,0x18,0x18,0x0C,0x06,0x00},
  {0x00,0x66,0x3C,0xFF,0x3C,0x66,0x00,0x00},
  {0x00,0x0C,0x0C,0x3F,0x0C,0x0C,0x00,0x00},
  {0x00,0x00,0x00,0x00,0x00,0x0C,0x0C,0x06},
  {0x00,0x00,0x00,0x3F,0x00,0x00,0x00,0x00},
  {0x00,0x00,0x00,0x00,0x00,0x0C,0x0C,0x00},
  {0x60,0x30,0x18,0x0C,0x06,0x03,0x01,0x00},
  {0x3E,0x63,0x73,0x7B,0x6F,0x67,0x3E,0x00},
  {0x0C,0x0E,0x0C,0x0C,0x0C,0x0C,0x3F,0x00},
  {0x1E,0x33,0x30,0x1C,0x06,0x33,0x3F,0x00},
  {0x1E,0x33,0x30,0x1C,0x30,0x33,0x1E,0x00},
  {0x38,0x3C,0x36,0x33,0x7F,0x30,0x78,0x00},
  {0x3F,0x03,0x1F,0x30,0x30,0x33,0x1E,0x00},
  {0x1C,0x06,0x03,0x1F,0x33,0x33,0x1E,0x00},
  {0x3F,0x33,0x30,0x18,0x0C,0x0C,0x0C,0x00},
  {0x1E,0x33,0x33,0x1E,0x33,0x33,0x1E,0x00},
  {0x1E,0x33,0x33,0x3E,0x30,0x18,0x0E,0x00},
  {0x00,0x0C,0x0C,0x00,0x00,0x0C,0x0C,0x00},
  {0x00,0x0C,0x0C,0x00,0x00,0x0C,0x0C,0x06},
  {0x18,0x0C,0x06,0x03,0x06,0x0C,0x18,0x00},
  {0x00,0x00,0x3F,0x00,0x00,0x3F,0x00,0x00},
  {0x06,0x0C,0x18,0x30,0x18,0x0C,0x06,0x00},
  {0x1E,0x33,0x30,0x18,0x0C,0x00,0x0C,0x00},
  {0x3E,0x63,0x7B,0x7B,0x7B,0x03,0x1E,0x00},
  {0x0C,0x1E,0x33,0x33,0x3F,0x33,0x33,0x00},
  {0x3F,0x66,0x66,0x3E,0x66,0x66,0x3F,0x00},
  {0x3C,0x66,0x03,0x03,0x03,0x66,0x3C,0x00},
  {0x1F,0x36,0x66,0x66,0x66,0x36,0x1F,0x00},
  {0x7F,0x46,0x16,0x1E,0x16,0x46,0x7F,0x00},
  {0x7F,0x46,0x16,0x1E,0x16,0x06,0x0F,0x00},
  {0x3C,0x66,0x03,0x03,0x73,0x66,0x7C,0x00},
  {0x33,0x33,0x33,0x3F,0x33,0x33,0x33,0x00},
  {0x1E,0x0C,0x0C,0x0C,0x0C,0x0C,0x1E,0x00},
  {0x78,0x30,0x30,0x30,0x33,0x33,0x1E,0x00},
  {0x67,0x66,0x36,0x1E,0x36,0x66,0x67,0x00},
  {0x0F,0x06,0x06,0x06,0x46,0x66,0x7F,0x00},
  {0x63,0x77,0x7F,0x6B,0x63,0x63,0x63,0x00},
  {0x63,0x67,0x6F,0x7B,0x73,0x63,0x63,0x00},
  {0x1C,0x36,0x63,0x63,0x63,0x36,0x1C,0x00},
  {0x3F,0x66,0x66,0x3E,0x06,0x06,0x0F,0x00},
  {0x1E,0x33,0x33,0x33,0x3B,0x1E,0x38,0x00},
  {0x3F,0x66,0x66,0x3E,0x36,0x66,0x67,0x00},
  {0x1E,0x33,0x07,0x0E,0x38,0x33,0x1E,0x00},
  {0x3F,0x2D,0x0C,0x0C,0x0C,0x0C,0x1E,0x00},
  {0x33,0x33,0x33,0x33,0x33,0x33,0x3F,0x00},
  {0x33,0x33,0x33,0x33,0x33,0x1E,0x0C,0x00},
  {0x63,0x63,0x63,0x6B,0x7F,0x77,0x63,0x00},
  {0x63,0x63,0x36,0x1C,0x1C,0x36,0x63,0x00},
  {0x33,0x33,0x33,0x1E,0x0C,0x0C,0x1E,0x00},
  {0x7F,0x63,0x31,0x18,0x4C,0x66,0x7F,0x00},
  {0x1E,0x06,0x06,0x06,0x06,0x06,0x1E,0x00},
  {0x03,0x06,0x0C,0x18,0x30,0x60,0x40,0x00},
  {0x1E,0x18,0x18,0x18,0x18,0x18,0x1E,0x00},
  {0x08,0x1C,0x36,0x63,0x00,0x00,0x00,0x00},
  {0x00,0x00,0x00,0x00,0x00,0x00,0x00,0xFF},
  {0x0C,0x0C,0x18,0x00,0x00,0x00,0x00,0x00},
  {0x00,0x00,0x1E,0x30,0x3E,0x33,0x6E,0x00},
  {0x07,0x06,0x06,0x3E,0x66,0x66,0x3B,0x00},
  {0x00,0x00,0x1E,0x33,0x03,0x33,0x1E,0x00},
  {0x38,0x30,0x30,0x3e,0x33,0x33,0x6E,0x00},
  {0x00,0x00,0x1E,0x33,0x3f,0x03,0x1E,0x00},
  {0x1C,0x36,0x06,0x0f,0x06,0x06,0x0F,0x00},
  {0x00,0x00,0x6E,0x33,0x33,0x3E,0x30,0x1F},
  {0x07,0x06,0x36,0x6E,0x66,0x66,0x67,0x00},
  {0x0C,0x00,0x0E,0x0C,0x0C,0x0C,0x1E,0x00},
  {0x30,0x00,0x30,0x30,0x30,0x33,0x33,0x1E},
  {0x07,0x06,0x66,0x36,0x1E,0x36,0x67,0x00},
  {0x0E,0x0C,0x0C,0x0C,0x0C,0x0C,0x1E,0x00},
  {0x00,0x00,0x33,0x7F,0x7F,0x6B,0x63,0x00},
  {0x00,0x00,0x1F,0x33,0x33,0x33,0x33,0x00},
  {0x00,0x00,0x1E,0x33,0x33,0x33,0x1E,0x00},
  {0x00,0x00,0x3B,0x66,0x66,0x3E,0x06,0x0F},
  {0x00,0x00,0x6E,0x33,0x33,0x3E,0x30,0x78},
  {0x00,0x00,0x3B,0x6E,0x66,0x06,0x0F,0x00},
  {0x00,0x00,0x3E,0x03,0x1E,0x30,0x1F,0x00},
  {0x08,0x0C,0x3E,0x0C,0x0C,0x2C,0x18,0x00},
  {0x00,0x00,0x33,0x33,0x33,0x33,0x6E,0x00},
  {0x00,0x00,0x33,0x33,0x33,0x1E,0x0C,0x00},
  {0x00,0x00,0x63,0x6B,0x7F,0x7F,0x36,0x00},
  {0x00,0x00,0x63,0x36,0x1C,0x36,0x63,0x00},
  {0x00,0x00,0x33,0x33,0x33,0x3E,0x30,0x1F},
  {0x00,0x00,0x3F,0x19,0x0C,0x26,0x3F,0x00},
  {0x38,0x0C,0x0C,0x07,0x0C,0x0C,0x38,0x00},
  {0x18,0x18,0x18,0x00,0x18,0x18,0x18,0x00},
  {0x07,0x0C,0x0C,0x38,0x0C,0x0C,0x07,0x00},
  {0x6E,0x3B,0x00,0x00,0x00,0x00,0x00,0x00},
};

static void px(unsigned char *buf, int w, int h, int x, int y,
               unsigned char r, unsigned char g, unsigned char b, unsigned char a) {
  if ((unsigned)x >= (unsigned)w || (unsigned)y >= (unsigned)h) return;
  int i = (y * w + x) * 4;
  buf[i] = r; buf[i+1] = g; buf[i+2] = b; buf[i+3] = a;
}

static void draw_char(unsigned char *buf, int w, int h, int x, int y, int c,
                      unsigned char r, unsigned char g, unsigned char b) {
  if (c < 32 || c > 126) c = '?';
  const unsigned char *gyp = FONT8[c - 32];
  for (int row = 0; row < 8; row++) {
    unsigned char bits = gyp[row];
    for (int col = 0; col < 8; col++) {
      if (bits & (1u << col))
        px(buf, w, h, x + col, y + row, r, g, b, 255);
    }
  }
}

static void draw_text(unsigned char *buf, int w, int h, int x, int y,
                      const char *s, unsigned char r, unsigned char g, unsigned char b) {
  for (; *s; s++, x += 8) draw_char(buf, w, h, x, y, (unsigned char)*s, r, g, b);
}

/* GL 3.3 core (gcn-recomp's context): the kit's GLSL 1.20 does not compile there. */
static const char *BLIT_VS =
  "#version 330 core\n"
  "in vec2 a_pos;\n"
  "in vec2 a_uv;\n"
  "out vec2 v_uv;\n"
  "void main(){ v_uv=a_uv; gl_Position=vec4(a_pos,0.0,1.0); }\n";
static const char *BLIT_FS =
  "#version 330 core\n"
  "uniform sampler2D u_tex;\n"
  "in vec2 v_uv;\n"
  "out vec4 o_color;\n"
  "void main(){ o_color=texture(u_tex,v_uv); }\n";
static GLuint panel_vao;

static GLuint compile_prog(const char *vs, const char *fs) {
  GLuint v = glCreateShader(GL_VERTEX_SHADER);
  glShaderSource(v, 1, &vs, NULL);
  glCompileShader(v);
  GLuint f = glCreateShader(GL_FRAGMENT_SHADER);
  glShaderSource(f, 1, &fs, NULL);
  glCompileShader(f);
  GLuint p = glCreateProgram();
  glAttachShader(p, v);
  glAttachShader(p, f);
  glLinkProgram(p);
  glDeleteShader(v);
  glDeleteShader(f);
  return p;
}

void gc_menu_init(void) {
  open_ = 0;
  row = 0;
  fps_probe = getenv("GC_PANEL_FPS") != NULL;
  panel_prog = compile_prog(BLIT_VS, BLIT_FS);
  glGenBuffers(1, &panel_vbo);
  glGenVertexArrays(1, &panel_vao);
  glGenTextures(1, &panel_tex);
  panel_tex_w = panel_tex_h = 0;
  last_sig = 0xffffffffu;
}

void gc_menu_shutdown(void) {
  if (panel_tex) glDeleteTextures(1, &panel_tex);
  if (panel_vbo) glDeleteBuffers(1, &panel_vbo);
  if (panel_prog) glDeleteProgram(panel_prog);
  free(panel_px);
  panel_px = NULL;
  panel_tex = panel_vbo = panel_prog = 0;
}

int gc_menu_open(void) { return open_; }
void gc_menu_set_open(int o) { open_ = o ? 1 : 0; last_sig = 0xffffffffu; }
void gc_menu_toggle(void) { gc_menu_set_open(!open_); }

uint32_t gc_menu_signature(void) {
  /* Selected row, shader index, aspect, volume, toast, pending flag. */
  uint32_t s = (uint32_t)row;
  s = s * 16777619u ^ (uint32_t)gc_shaders_selected();
  s = s * 16777619u ^ gc_port_signature();
  s = s * 16777619u ^ (uint32_t)gc_audio_volume();
  s = s * 16777619u ^ (uint32_t)gc_shaders_pending();
  s = s * 16777619u ^ (uint32_t)(toast[0] ? 1 : 0);
  s = s * 16777619u ^ (uint32_t)panel_tex_w ^ ((uint32_t)panel_tex_h << 16);
  return s;
}

static void stamp_toast(const char *t, uint32_t ms) {
  snprintf(toast, sizeof toast, "%s", t);
  toast_until = SDL_GetTicks() + ms;
  last_sig = 0xffffffffu;
}

static void adjust(int dir) {
  switch (row) {
    case ROW_SHADER:
      gc_shaders_next(dir);
      break;
    case ROW_AA:
    case ROW_SCALE:
    case ROW_PROMPTS:
    case ROW_HDUI:
    case ROW_RTGI:
    case ROW_FULLSCREEN:
    case ROW_DUMP:
      gc_port_adjust(row - ROW_AA, dir);
      break;
    case ROW_RES:
      stamp_toast("Output capped at 1080 lines / 60 fps; widescreen: in-game Options", 1600);
      break;
    case ROW_VOLUME:
      gc_audio_adjust(dir * 5);
      break;
    case ROW_CARD:
      stamp_toast(gc_card_paths_summary(), 1500);
      break;
    case ROW_DISC:
      stamp_toast(gc_dvd_summary(), 1500);
      break;
    case ROW_PAD:
      stamp_toast(gc_input_summary(), 1500);
      break;
  }
}

void gc_menu_event(const SDL_Event *e) {
  /* Toggle keys work even when the panel is closed. */
  if (e->type == SDL_KEYDOWN) {
    SDL_Keycode k = e->key.keysym.sym;
    SDL_Keymod m = e->key.keysym.mod;
    int plain = !(m & (KMOD_SHIFT | KMOD_CTRL | KMOD_ALT));
    if ((k == SDLK_F12 && plain) || (k == SDLK_ESCAPE && !open_)) {
      if (k == SDLK_ESCAPE && !open_) { /* Esc opens as well, like SNES */ }
      gc_menu_toggle();
      return;
    }
    if (k == SDLK_ESCAPE && open_) {
      gc_menu_set_open(0);
      return;
    }
    if (!open_) return;
    if (k == SDLK_UP) { row = (row + ROW_COUNT - 1) % ROW_COUNT; last_sig = 0xffffffffu; }
    else if (k == SDLK_DOWN) { row = (row + 1) % ROW_COUNT; last_sig = 0xffffffffu; }
    else if (k == SDLK_LEFT) adjust(-1);
    else if (k == SDLK_RIGHT || k == SDLK_RETURN) adjust(+1);
  } else if (e->type == SDL_CONTROLLERBUTTONDOWN) {
    int b = e->cbutton.button;
    if (b == SDL_CONTROLLER_BUTTON_GUIDE) { gc_menu_toggle(); return; }
    if (!open_) return;
    /* Menu: A (south) confirms, B (east) goes back. */
    if (b == SDL_CONTROLLER_BUTTON_B || b == SDL_CONTROLLER_BUTTON_BACK) {
      gc_menu_set_open(0);
    } else if (b == SDL_CONTROLLER_BUTTON_A) {
      adjust(+1);
    } else if (b == SDL_CONTROLLER_BUTTON_DPAD_UP) {
      row = (row + ROW_COUNT - 1) % ROW_COUNT; last_sig = 0xffffffffu;
    } else if (b == SDL_CONTROLLER_BUTTON_DPAD_DOWN) {
      row = (row + 1) % ROW_COUNT; last_sig = 0xffffffffu;
    } else if (b == SDL_CONTROLLER_BUTTON_DPAD_LEFT) {
      adjust(-1);
    } else if (b == SDL_CONTROLLER_BUTTON_DPAD_RIGHT) {
      adjust(+1);
    }
  }
}

void gc_menu_smoke_scroll_shader(int delta) {
  if (!open_) gc_menu_set_open(1);
  row = ROW_SHADER;
  gc_shaders_next(delta);
  last_sig = 0xffffffffu;
}

static void raster_panel(int w, int h) {
  memset(panel_px, 0, (size_t)w * (size_t)h * 4);
  /* Translucent dark panel. */
  for (int y = 0; y < h; y++) {
    for (int x = 0; x < w; x++) {
      int edge = (x < 2);
      px(panel_px, w, h, x, y, edge ? 200 : 12, edge ? 200 : 16, edge ? 220 : 28, 230);
    }
  }
  draw_text(panel_px, w, h, PAD, 10, "OPTIONS", 230, 230, 240);
  draw_text(panel_px, w, h, PAD, 20, "Esc / F12 / Guide", 140, 140, 160);

  char line[192], value[128];
  const char *labels[ROW_COUNT] = {
    "Shader", "Anti-aliasing", "Internal res", "Button Prompts", "HD UI", "Ray-Traced Lighting", "Display", "Dump Textures", "Output", "Volume", "Memory Card", "Disc", "Controllers"
  };
  for (int i = 0; i < ROW_COUNT; i++) {
    int y = TITLE_H + 8 + i * ROW_H;
    int sel = (i == row);
    if (sel) {
      for (int yy = y - 3; yy < y + 14; yy++)
        for (int xx = 8; xx < w - 8; xx++)
          px(panel_px, w, h, xx, yy, 40, 60, 110, 240);
    }
    switch (i) {
      case ROW_SHADER:
        snprintf(value, sizeof value, "%s%s", gc_shaders_selected_name(),
                 gc_shaders_pending() ? "  (preview...)" : "");
        break;
      case ROW_AA:
      case ROW_SCALE:
      case ROW_PROMPTS:
      case ROW_HDUI:
      case ROW_RTGI:
    case ROW_FULLSCREEN:
    case ROW_DUMP:
        snprintf(value, sizeof value, "%s", gc_port_value(i - ROW_AA));
        break;
      case ROW_RES:
        snprintf(value, sizeof value, "fills window, max 1080p / 60");
        break;
      case ROW_VOLUME:
        snprintf(value, sizeof value, "%d%%", gc_audio_volume());
        break;
      case ROW_CARD:
        snprintf(value, sizeof value, "Slot A/B files");
        break;
      case ROW_DISC:
        snprintf(value, sizeof value, "%s", gc_dvd_id());
        break;
      case ROW_PAD:
        snprintf(value, sizeof value, "%d pad(s)", gc_input_pad_count());
        break;
      default:
        value[0] = 0;
    }
    snprintf(line, sizeof line, "%s", labels[i]);
    draw_text(panel_px, w, h, PAD, y, line, 220, 220, 230);
    draw_text(panel_px, w, h, PAD + 168, y, value, 180, 220, 180);
  }
  if (toast[0] && SDL_GetTicks() < toast_until) {
    draw_text(panel_px, w, h, PAD, h - 28, toast, 255, 220, 120);
  } else if (toast[0] && SDL_GetTicks() >= toast_until) {
    toast[0] = 0;
  }
  if (fps_probe && last_fps > 0) {
    char f[32];
    snprintf(f, sizeof f, "%.0f fps", last_fps);
    draw_text(panel_px, w, h, w - 80, 10, f, 180, 255, 180);
  }
}

void gc_menu_draw(int win_w, int win_h) {
  if (!open_) return;
  int pw = PANEL_W;
  int ph = win_h;
  if (pw < 64) pw = 64;
  if (ph < 64) ph = 64;

  if (fps_probe) {
    uint32_t now = SDL_GetTicks();
    if (!fps_window_start) fps_window_start = now;
    fps_frames++;
    if (now - fps_window_start >= 1000) {
      last_fps = fps_frames * 1000.f / (float)(now - fps_window_start);
      fprintf(stderr, "[PANEL] fps=%.1f\n", last_fps);
      fps_window_start = now;
      fps_frames = 0;
      last_sig = 0xffffffffu; /* so the fps figure redraws */
    }
  }

  if (panel_tex_w != pw || panel_tex_h != ph) {
    free(panel_px);
    panel_px = calloc((size_t)pw * (size_t)ph * 4, 1);
    panel_tex_w = pw;
    panel_tex_h = ph;
    last_sig = 0xffffffffu;
    glBindTexture(GL_TEXTURE_2D, panel_tex);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, pw, ph, 0, GL_RGBA, GL_UNSIGNED_BYTE, panel_px);
  }

  uint32_t sig = gc_menu_signature();
  if (sig != last_sig) {
    /* Dirty cache: raster + upload only when the signature changes.
     * Never rescan the shader list here. */
    raster_panel(pw, ph);
    glBindTexture(GL_TEXTURE_2D, panel_tex);
    glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, pw, ph, GL_RGBA, GL_UNSIGNED_BYTE, panel_px);
    last_sig = sig;
  }

  /* Draw as a right-side overlay in NDC, with blending. */
  float x0 = 1.0f - 2.0f * ((float)pw / (float)win_w);
  float verts[] = {
    x0, -1,  0, 1,
     1, -1,  1, 1,
    x0,  1,  0, 0,
     1,  1,  1, 0,
  };
  GLint prev_vao = 0;
  glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &prev_vao);
  glBindFramebuffer(GL_FRAMEBUFFER, 0);
  glDisable(GL_SCISSOR_TEST);
  glDisable(GL_DEPTH_TEST);
  glBindVertexArray(panel_vao);
  glBindSampler(0, 0);
  glViewport(0, 0, win_w, win_h);
  glEnable(GL_BLEND);
  glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
  glUseProgram(panel_prog);
  glActiveTexture(GL_TEXTURE0);
  glBindTexture(GL_TEXTURE_2D, panel_tex);
  GLint loc = glGetUniformLocation(panel_prog, "u_tex");
  if (loc >= 0) glUniform1i(loc, 0);
  glBindBuffer(GL_ARRAY_BUFFER, panel_vbo);
  glBufferData(GL_ARRAY_BUFFER, sizeof verts, verts, GL_DYNAMIC_DRAW);
  GLint a_pos = glGetAttribLocation(panel_prog, "a_pos");
  GLint a_uv  = glGetAttribLocation(panel_prog, "a_uv");
  if (a_pos >= 0) {
    glEnableVertexAttribArray((GLuint)a_pos);
    glVertexAttribPointer((GLuint)a_pos, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void *)0);
  }
  if (a_uv >= 0) {
    glEnableVertexAttribArray((GLuint)a_uv);
    glVertexAttribPointer((GLuint)a_uv, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float),
                          (void *)(2 * sizeof(float)));
  }
  glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
  if (a_pos >= 0) glDisableVertexAttribArray((GLuint)a_pos);
  if (a_uv >= 0) glDisableVertexAttribArray((GLuint)a_uv);
  glDisable(GL_BLEND);
  glUseProgram(0);
  glBindVertexArray((GLuint)prev_vao);
}
