#ifndef GC_CARD_H
#define GC_CARD_H
int  gc_card_init(const char *exe_dir);
void gc_card_shutdown(void);
const char *gc_card_paths_summary(void);
#endif
