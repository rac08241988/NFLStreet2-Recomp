#ifndef GC_SHADERS_H
#define GC_SHADERS_H

#include "gc_host.h"

typedef struct {
  char id[256];
  char name[128];
  char path[512];   /* empty = compiled from a built-in source string */
  const char *builtin_fs; /* not owned */
} GcPreset;

void gc_shaders_init(const char *exe_dir);
void gc_shaders_shutdown(void);
int  gc_shaders_count(void);
const GcPreset *gc_shaders_preset(int i);
int  gc_shaders_selected(void);
/* Change the highlighted preset. Does not compile. Starts the 250 ms timer. */
void gc_shaders_select(int i);
void gc_shaders_next(int delta);
/* Compile if the selection has rested long enough, or hit the cache. */
void gc_shaders_update(uint32_t now_ms);
/* Active program for presenting the game image. 0 = unshaded blit (pending). */
unsigned gc_shaders_program(void);
int  gc_shaders_pending(void);
const char *gc_shaders_selected_name(void);
/* Rescan presets dir only if its mtime changed. Never call this every frame. */
void gc_shaders_maybe_rescan(void);

#endif
