/* rec.h -- the app's test interface: the state the offline render harness
 * (test/preview.c) needs to drive render() and check its output. Everything
 * else in rec.c stays static. -fvisibility=hidden keeps all of this out of
 * the shipped library's dynamic symbol table. */
#ifndef REC_REC_H
#define REC_REC_H

#include "droid.h"

#include <stdint.h>

#define ST_IDLE  0
#define ST_REC   1
#define ST_PLAY  2
#define ST_PAUSE 3

#define ERR_NONE 0
#define ERR_MIC  1
#define ERR_PLAY 2

extern int g_state;
extern int g_err;
extern int g_menu;             /* settings overlay visible */
extern int g_stay_awake;       /* STAY AWAKE setting, defaults to 1 */
extern int g_fullscreen;       /* FULLSCREEN setting, defaults to 0 */
extern int32_t g_inset_top;    /* rows covered by the status bar / cutout */
extern int32_t g_inset_bottom; /* rows covered by the navigation bar */
extern int32_t g_len;
extern int32_t g_rate;
extern volatile int32_t g_rec_frames;
extern volatile int32_t g_play_pos;
extern ANativeWindow *g_win;

void render(void);
int fmt_time(char *out, int32_t frames);
__attribute__((visibility("default"))) void
ANativeActivity_onCreate(ANativeActivity *activity, void *saved,
                         size_t saved_size);

#endif /* REC_REC_H */
