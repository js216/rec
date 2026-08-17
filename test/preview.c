/* preview -- offline behavioral gate. Links the real rec.c on the host,
 * stubs the Android runtime, drives render() through every app state,
 * asserts pixel colors and fmt_time strings, and dumps the screens as PNGs
 * for human eyeballing. Usage: preview <outdir>
 *
 * `preview --store <outdir>` skips the assertions and renders the Play
 * listing artwork instead (see store_shots). Same binary because the store
 * screenshots must be the real render(), and the Android stand-ins that make
 * render() runnable off-device live here. */

#include "droid.h"

#include "pngw.h"
#include "rec.h"
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* The surface is a variable, not a constant: the layout has to hold under a
 * system-bar inset (Android 15+ draws the bars over a full-screen surface)
 * and in landscape (Android 16 ignores screenOrientation on large screens),
 * so the harness must be able to change its shape between renders. */
#define SURF_MAX_W 1920
#define SURF_MAX_H 1920

static int pw = 540;
static int ph = 1170;

/* must mirror rec.c's RGB(): R in the low byte */
#define RGB(r, g, b)                                                           \
   (0xFF000000U | ((uint32_t)(b) << 16U) | ((uint32_t)(g) << 8U) |             \
    (uint32_t)(r))

static uint32_t pixels[SURF_MAX_W * SURF_MAX_H];
static int dummy_window;
static const char *out_dir = ".";

/* ---- host stand-ins for the Android runtime symbols rec.c references ---- */

int32_t ANativeWindow_lock(ANativeWindow *win, ANativeWindow_Buffer *buf,
                           ARect *dirty)
{
   (void)win;
   (void)dirty;
   buf->width  = pw;
   buf->height = ph;
   buf->stride = pw;
   buf->format = WINDOW_FORMAT_RGBX_8888;
   buf->bits   = pixels;
   return 0;
}

int32_t ANativeWindow_unlockAndPost(ANativeWindow *win)
{
   (void)win;
   return 0;
}

int32_t ANativeWindow_setBuffersGeometry(ANativeWindow *win, int32_t width,
                                         int32_t height, int32_t format)
{
   (void)win;
   (void)width;
   (void)height;
   (void)format;
   return 0;
}

int32_t ANativeWindow_getWidth(ANativeWindow *win)
{
   (void)win;
   return pw;
}

int32_t ANativeWindow_getHeight(ANativeWindow *win)
{
   (void)win;
   return ph;
}

void ANativeActivity_setWindowFlags(ANativeActivity *act, uint32_t add_flags,
                                    uint32_t remove_flags)
{
   (void)act;
   (void)add_flags;
   (void)remove_flags;
}

ALooper *ALooper_forThread(void)
{
   return NULL;
}

int ALooper_addFd(ALooper *looper, int fd, int ident, int events,
                  ALooper_callbackFunc cb, void *data)
{
   (void)looper;
   (void)fd;
   (void)ident;
   (void)events;
   (void)cb;
   (void)data;
   return 1;
}

int ALooper_removeFd(ALooper *looper, int fd)
{
   (void)looper;
   (void)fd;
   return 1;
}

void AInputQueue_attachLooper(AInputQueue *queue, ALooper *looper, int ident,
                              ALooper_callbackFunc cb, void *data)
{
   (void)queue;
   (void)looper;
   (void)ident;
   (void)cb;
   (void)data;
}

void AInputQueue_detachLooper(AInputQueue *queue)
{
   (void)queue;
}

int32_t AInputQueue_getEvent(AInputQueue *queue, AInputEvent **ev)
{
   (void)queue;
   (void)ev;
   return -1;
}

int32_t AInputQueue_preDispatchEvent(AInputQueue *queue, AInputEvent *ev)
{
   (void)queue;
   (void)ev;
   return 0;
}

void AInputQueue_finishEvent(AInputQueue *queue, AInputEvent *ev, int handled)
{
   (void)queue;
   (void)ev;
   (void)handled;
}

int32_t AInputEvent_getType(const AInputEvent *ev)
{
   (void)ev;
   return 0;
}

int32_t AMotionEvent_getAction(const AInputEvent *ev)
{
   (void)ev;
   return 0;
}

float AMotionEvent_getX(const AInputEvent *ev, size_t pointer_index)
{
   (void)ev;
   (void)pointer_index;
   return 0.0F;
}

float AMotionEvent_getY(const AInputEvent *ev, size_t pointer_index)
{
   (void)ev;
   (void)pointer_index;
   return 0.0F;
}

aaudio_result_t AAudio_createStreamBuilder(AAudioStreamBuilder **out)
{
   (void)out;
   return -1;
}

void AAudioStreamBuilder_setDirection(AAudioStreamBuilder *bld, int32_t dir)
{
   (void)bld;
   (void)dir;
}

void AAudioStreamBuilder_setSampleRate(AAudioStreamBuilder *bld, int32_t rate)
{
   (void)bld;
   (void)rate;
}

void AAudioStreamBuilder_setChannelCount(AAudioStreamBuilder *bld,
                                         int32_t channels)
{
   (void)bld;
   (void)channels;
}

void AAudioStreamBuilder_setFormat(AAudioStreamBuilder *bld, int32_t format)
{
   (void)bld;
   (void)format;
}

void AAudioStreamBuilder_setDataCallback(AAudioStreamBuilder *bld,
                                         AAudioStream_dataCallback cb,
                                         void *user)
{
   (void)bld;
   (void)cb;
   (void)user;
}

void AAudioStreamBuilder_setErrorCallback(AAudioStreamBuilder *bld,
                                          AAudioStream_errorCallback cb,
                                          void *user)
{
   (void)bld;
   (void)cb;
   (void)user;
}

aaudio_result_t AAudioStreamBuilder_openStream(AAudioStreamBuilder *bld,
                                               AAudioStream **out)
{
   (void)bld;
   (void)out;
   return -1;
}

aaudio_result_t AAudioStreamBuilder_delete(AAudioStreamBuilder *bld)
{
   (void)bld;
   return 0;
}

aaudio_result_t AAudioStream_requestStart(AAudioStream *stream)
{
   (void)stream;
   return -1;
}

aaudio_result_t AAudioStream_requestStop(AAudioStream *stream)
{
   (void)stream;
   return 0;
}

aaudio_result_t AAudioStream_close(AAudioStream *stream)
{
   (void)stream;
   return 0;
}

int32_t AAudioStream_getSampleRate(AAudioStream *stream)
{
   (void)stream;
   return 48000;
}

int32_t AAudioStream_getFormat(AAudioStream *stream)
{
   (void)stream;
   return AAUDIO_FORMAT_PCM_I16;
}

int32_t AAudioStream_getChannelCount(AAudioStream *stream)
{
   (void)stream;
   return 1;
}

int __android_log_print(int prio, const char *tag, const char *fmt, ...)
{
   (void)prio;
   (void)tag;
   (void)fmt;
   return 0;
}

/* ---- assertion helpers ---- */

static uint32_t px_at(int x, int y)
{
   return pixels[((size_t)y * (size_t)pw) + (size_t)x];
}

static void fail(const char *what)
{
   (void)fprintf(stderr, "uitest FAILED: %s\n", what);
   exit(1);
}

static void expect_px(const char *what, int x, int y, uint32_t want)
{
   if (px_at(x, y) != want) {
      (void)fprintf(stderr,
                    "uitest FAILED: %s: pixel (%d,%d) = %08X, want %08X\n",
                    what, x, y, px_at(x, y), want);
      exit(1);
   }
}

static int band_has(uint32_t color, int y0, int y1)
{
   for (int y = y0; y < y1; y++)
      for (int x = 0; x < pw; x++)
         if (px_at(x, y) == color)
            return 1;
   return 0;
}

static void expect_time(int32_t rate, int32_t frames, const char *want)
{
   char buf[8] = {0};
   g_rate      = rate;
   (void)fmt_time(buf, frames);
   if (memcmp(buf, want, 7) != 0) {
      buf[7] = 0;
      (void)fprintf(stderr,
                    "uitest FAILED: fmt_time(%d, %d) = '%s', want '%s'\n",
                    (int)rate, (int)frames, buf, want);
      exit(1);
   }
}

static void dump(const char *name)
{
   char path[512] = {0};
   const int n    = snprintf(path, sizeof path, "%s/%s", out_dir, name);
   if (n < 0 || n >= (int)sizeof path)
      fail("output path too long");
   pngw_write(path, pixels, pw, ph);
}

/* ---- Play listing artwork ----
 * Not mock-ups: every frame here is the shipping render(), so the listing
 * cannot drift from the app. 1080x1920 is 9:16, inside Play's 2:1 aspect
 * limit and well inside its 320..3840 px bounds; the feature graphic is the
 * same renderer in the 1024x500 box the console demands, which lands as the
 * app's own two halves. `make store` runs this and then optipng (pngw emits
 * uncompressed RGBA; Play wants opaque and small). */
static void store_shots(void)
{
   pw     = 1080;
   ph     = 1920;
   g_rate = 48000;

   /* a take is in memory: red dot above, green triangle below, its length */
   g_state = ST_IDLE;
   g_len   = 48000 * 137;
   render();
   dump("01-idle.png");

   /* recording: the top half goes red, the elapsed time counts up */
   g_state      = ST_REC;
   g_rec_frames = 48000 * 26;
   render();
   dump("02-recording.png");

   /* playing back: the bottom half splits into pause and stop */
   g_state    = ST_PLAY;
   g_play_pos = 48000 * 51;
   render();
   dump("03-playing.png");

   /* the entire settings screen -- two switches, nothing else */
   g_state = ST_IDLE;
   g_menu  = 1;
   render();
   dump("04-settings.png");
   g_menu = 0;

   /* tablet screenshots: Play wants 7"/10" artwork before it will show the
    * app on large screens, and Android 16 ignores screenOrientation there,
    * so these are the landscape layout the device will actually get */
   pw      = 1920;
   ph      = 1200;
   g_state = ST_IDLE;
   render();
   dump("05-tablet-idle.png");

   g_state    = ST_PLAY;
   g_play_pos = 48000 * 51;
   render();
   dump("06-tablet-playing.png");

   pw      = 1024;
   ph      = 500;
   g_state = ST_REC;
   render();
   dump("feature.png");
}

int main(int argc, char **argv)
{
   if (argc > 1)
      out_dir = argv[1];
   g_win = (ANativeWindow *)&dummy_window;

   if (argc > 2 && strcmp(argv[1], "--store") == 0) {
      out_dir = argv[2];
      store_shots();
      return 0;
   }

   const uint32_t col_bg      = RGB(24, 24, 24);
   const uint32_t col_bg_rec  = RGB(80, 24, 24);
   const uint32_t col_bg_play = RGB(20, 60, 32);
   const uint32_t col_dot_hot = RGB(230, 55, 55);
   const uint32_t col_dot     = RGB(150, 85, 85);
   const uint32_t col_tri_hot = RGB(60, 200, 85);
   const uint32_t col_tri     = RGB(85, 140, 100);
   const uint32_t col_white   = RGB(235, 235, 235);
   const uint32_t col_gray    = RGB(120, 120, 120);
   const uint32_t col_black   = RGB(0, 0, 0);

   const int h2       = ph / 2;
   const int top_cy   = h2 / 2;
   const int bot_cy   = h2 + (h2 / 2);
   const int top_time = (7 * h2) / 8;
   const int bot_time = h2 + ((7 * h2) / 8);

   /* fresh install: red dot, gray triangle, no time line */
   g_state = ST_IDLE;
   g_len   = 0;
   g_err   = ERR_NONE;
   render();
   dump("idle0.png");
   expect_px("idle0 dot", pw / 2, top_cy, col_dot);
   expect_px("idle0 tri", pw / 2, bot_cy, col_gray);
   expect_px("idle0 divider", pw / 2, h2, col_black);
   expect_px("idle0 top bg", 2, 2, col_bg);
   expect_px("idle0 bottom bg", 2, ph - 3, col_bg);
   if (band_has(col_gray, bot_time - 12, bot_time + 12))
      fail("idle0 must show no time line");

   /* a 10 s take exists: green triangle, its length below */
   g_len  = 480000;
   g_rate = 48000;
   render();
   dump("idle.png");
   expect_px("idle tri", pw / 2, bot_cy, col_tri);
   if (!band_has(col_gray, bot_time - 12, bot_time + 12))
      fail("idle must show the take length");

   /* recording: tinted top, bright dot, elapsed time, triangle stays
    * available (desaturated green) for stop-and-replay */
   g_state      = ST_REC;
   g_rec_frames = 48000 * 83;
   render();
   dump("rec.png");
   expect_px("rec top bg", 2, 2, col_bg_rec);
   expect_px("rec dot bright", pw / 2, top_cy, col_dot_hot);
   expect_px("rec tri active", pw / 2, bot_cy, col_tri);
   if (!band_has(col_white, top_time - 12, top_time + 12))
      fail("rec must show elapsed time");

   /* playing: tinted bottom split by a vertical divider, bright pause bars
    * left, white stop square right, desaturated dot, current/total time */
   g_state    = ST_PLAY;
   g_play_pos = 48000 * 4;
   g_len      = 48000 * 10;
   render();
   dump("play.png");
   {
      const int w8 = pw / 8;
      const int rb = w8 < h2 / 4 ? w8 : h2 / 4;
      expect_px("play bottom bg", 2, ph - 3, col_bg_play);
      expect_px("play divider", pw / 2, bot_cy, col_black);
      expect_px("play bar left", (pw / 4) - (rb / 2), bot_cy, col_tri_hot);
      expect_px("play bar right", (pw / 4) + (rb / 2), bot_cy, col_tri_hot);
      expect_px("play bar gap", pw / 4, bot_cy, col_bg_play);
      expect_px("play stop square", (3 * pw) / 4, bot_cy, col_white);
      expect_px("play dot desat", pw / 2, top_cy, col_dot);
      if (!band_has(col_white, bot_time - 12, bot_time + 12))
         fail("play must show current/total");

      /* paused: tint gone, bars become a resume triangle, stop square and
       * current/total stay */
      g_state = ST_PAUSE;
      render();
      dump("pause.png");
      expect_px("pause bottom bg", 2, ph - 3, col_bg);
      expect_px("pause divider", pw / 2, bot_cy, col_black);
      expect_px("pause resume tri", pw / 4, bot_cy, col_tri);
      expect_px("pause stop square", (3 * pw) / 4, bot_cy, col_white);
      if (!band_has(col_white, bot_time - 12, bot_time + 12))
         fail("pause must show current/total");
   }

   /* idle error banners */
   g_state = ST_IDLE;
   g_err   = ERR_MIC;
   render();
   dump("nomic.png");
   if (!band_has(col_dot, top_time - 12, top_time + 12))
      fail("ERR_MIC must show NO MIC");

   /* settings button dots in the idle top-right corner */
   g_err = ERR_NONE;
   render();
   {
      const int bs = pw / 6;
      expect_px("menu dots", pw - (bs / 2), bs / 2, col_gray);
      /* a status-bar inset pushes the dots down out of the bar's way */
      g_inset_top = bs / 2;
      render();
      expect_px("menu dots inset", pw - (bs / 2), g_inset_top + (bs / 2),
                col_gray);
      g_inset_top = 0;
      render();
   }

   /* settings overlay: header row, STAY AWAKE ON (bright green value) */
   g_menu       = 1;
   g_stay_awake = 1;
   render();
   dump("menu_on.png");
   {
      const int st  = pw / 100;
      const int si  = (2 * st) / 3;
      const int rh  = 14 * st;
      const int rhi = 14 * si;
      expect_px("menu header bg", 2, 2, col_bg);
      if (!band_has(col_white, 0, rh))
         fail("menu must show SETTINGS in the header");
      if (!band_has(col_gray, 0, rh))
         fail("menu must show the X close mark");
      if (!band_has(col_tri_hot, rh + rhi, rh + (2 * rhi)))
         fail("STAY AWAKE ON must render bright green");
      /* one blank line separates the items: nothing drawn between them */
      if (band_has(col_white, rh + (2 * rhi), rh + (3 * rhi)))
         fail("item rows must be separated by a blank line");
      /* FULLSCREEN defaults to off: gray value, no green in its row */
      if (band_has(col_tri_hot, rh + (3 * rhi), rh + (4 * rhi)))
         fail("FULLSCREEN OFF must not render green");
      if (!band_has(col_gray, rh + (3 * rhi), rh + (4 * rhi)))
         fail("FULLSCREEN OFF must render the gray OFF value");

      /* toggled off: value renders gray, no green left in the item row */
      g_stay_awake = 0;
      render();
      dump("menu_off.png");
      if (band_has(col_tri_hot, rh + rhi, rh + (2 * rhi)))
         fail("STAY AWAKE OFF must not render green");
      if (!band_has(col_gray, rh + rhi, rh + (2 * rhi)))
         fail("STAY AWAKE OFF must render the gray OFF value");

      /* FULLSCREEN toggled on: bright green value in its row */
      g_fullscreen = 1;
      render();
      if (!band_has(col_tri_hot, rh + (3 * rhi), rh + (4 * rhi)))
         fail("FULLSCREEN ON must render bright green");

      /* with a status-bar inset the whole menu shifts down: the header
       * band is empty and SETTINGS renders below the inset instead */
      g_inset_top = 3 * rh;
      render();
      dump("menu_inset.png");
      if (band_has(col_white, 0, g_inset_top))
         fail("menu must not draw text above the status-bar inset");
      if (!band_has(col_white, g_inset_top, g_inset_top + rh))
         fail("menu header must render below the status-bar inset");
      g_inset_top = 0;
   }
   g_menu       = 0;
   g_stay_awake = 1;
   g_fullscreen = 0;

   /* Android 15+ edge-to-edge: the bars are composited over a full-screen
    * surface, so every control moves inside the content box while the
    * backgrounds keep running to the screen edges */
   g_inset_top    = 96;
   g_inset_bottom = 144;
   render();
   dump("insets.png");
   {
      const int iy0  = g_inset_top;
      const int iy1  = ph - g_inset_bottom;
      const int half = (iy1 - iy0) / 2;
      const int mid  = iy0 + half;
      const int tcy  = mid + ((7 * half) / 8);
      expect_px("inset divider", pw / 2, mid, col_black);
      expect_px("inset dot", pw / 2, iy0 + (half / 2), col_dot);
      expect_px("inset tri", pw / 2, mid + (half / 2), col_tri);
      expect_px("inset top bg", 2, 2, col_bg);
      expect_px("inset bottom bg", 2, ph - 3, col_bg);
      if (band_has(col_white, 0, iy0) || band_has(col_gray, 0, iy0))
         fail("nothing may render under the status bar");
      if (band_has(col_white, iy1, ph) || band_has(col_gray, iy1, ph))
         fail("nothing may render under the navigation bar");
      if (!band_has(col_gray, tcy - 12, tcy + 12))
         fail("inset: the take length must follow the content box");
   }
   g_inset_top    = 0;
   g_inset_bottom = 0;

   /* landscape: Android 16 ignores screenOrientation on large screens, so
    * the same layout has to survive a wide, short surface */
   pw = 1170;
   ph = 540;
   render();
   dump("landscape.png");
   {
      const int lh2 = ph / 2;
      const int tcy = lh2 + ((7 * lh2) / 8);
      const int bs  = (pw < ph ? pw : ph) / 6; /* mirrors btn_size() */
      /* the dead edge strips are sized off the shorter edge; off the width
       * they would swallow the whole record half of a landscape screen */
      if ((lh2 / 2) <= bs)
         fail("landscape: the record dot must clear the top dead strip");
      expect_px("landscape divider", pw / 2, lh2, col_black);
      expect_px("landscape dot", pw / 2, lh2 / 2, col_dot);
      expect_px("landscape tri", pw / 2, lh2 + (lh2 / 2), col_tri);
      expect_px("landscape top bg", 2, 2, col_bg);
      expect_px("landscape bottom bg", 2, ph - 3, col_bg);
      if (!band_has(col_gray, tcy - 12, tcy + 12))
         fail("landscape must show the take length");
   }
   pw = 540;
   ph = 1170;

   /* fmt_time boundaries */
   expect_time(48000, 48000 * 59, "0:00:59");
   expect_time(48000, 48000 * 60, "0:01:00");
   expect_time(48000, 48000 * 599, "0:09:59");
   expect_time(48000, 48000 * 600, "0:10:00");
   expect_time(8000, 8000 * 3600, "1:00:00");
   expect_time(0, 12345, "0:00:00");

   (void)fputs("uitest: all render and fmt_time assertions passed\n", stdout);
   return 0;
}
