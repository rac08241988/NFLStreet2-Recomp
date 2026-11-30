#ifndef GC_AUDIO_H
#define GC_AUDIO_H
void gc_audio_init(void);
void gc_audio_shutdown(void);
int  gc_audio_volume(void);
void gc_audio_adjust(int delta);
/* Path B hook: submit a buffer of AX/DSP output (s16 stereo). */
void gc_audio_submit(const short *frames, int nframes);
#endif
