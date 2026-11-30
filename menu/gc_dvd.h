#ifndef GC_DVD_H
#define GC_DVD_H
int  gc_dvd_init(const char *game_yaml, const char *disc_path);
void gc_dvd_shutdown(void);
const char *gc_dvd_id(void);
const char *gc_dvd_summary(void);
#endif
