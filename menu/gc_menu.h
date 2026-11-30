#ifndef GC_MENU_H
#define GC_MENU_H

#include "gc_host.h"
#include <SDL.h>

void gc_menu_init(void);
void gc_menu_shutdown(void);
int  gc_menu_open(void);
void gc_menu_set_open(int open);
void gc_menu_toggle(void);
void gc_menu_event(const SDL_Event *e);
void gc_menu_draw(int win_w, int win_h);
/* Smoke-test helper: move the Shader row and step the preset. */
void gc_menu_smoke_scroll_shader(int delta);
uint32_t gc_menu_signature(void);

/* Port rows (nfls2_overlay.cpp): 0 anti-aliasing, 1 internal scale, 2 button prompts. */
const char *gc_port_value(int which);
void gc_port_adjust(int which, int dir);
uint32_t gc_port_signature(void);
#endif
