#ifndef GC_INPUT_H
#define GC_INPUT_H
#include <SDL.h>
void gc_input_init(void);
void gc_input_shutdown(void);
void gc_input_event(const SDL_Event *e);
int  gc_input_pad_count(void);
const char *gc_input_summary(void);
#endif
