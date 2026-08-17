/* rec -- two-button audio recorder for Android, pure C99.
 *
 * No Java, no DEX, no NDK, no SDK. This translation unit is the whole app: a
 * NativeActivity cross-built with stock Debian clang and linked against stub
 * libraries; the device's real libandroid/libaaudio/liblog/libc (bionic)
 * resolve the symbols at runtime. All Android declarations live in droid.h,
 * hand-written against the stable C ABI; JNI (used only to request the
 * RECORD_AUDIO permission) comes from the JDK's spec-identical jni.h.
 *
 * UI: screen split in two halves -- red record dot on top, green play
 * triangle on bottom; a symbol is desaturated when inactive and turns
 * bright while its action runs. During playback the bottom half splits
 * vertically: pause bars on the left, a stop square on the right; paused,
 * the bars become a resume triangle. Times and status render in a hardcoded
 * 5x7 bitmap font. The play triangle stays active while recording: tapping
 * it commits the take and replays it immediately. Everything is event-driven
 * on the main thread (input queue, a wakeup pipe and a timerfd on the main
 * ALooper); audio moves through AAudio's own callback thread.
 *
 * Targeting SDK 36 means Android 15+ forces edge-to-edge: the surface spans
 * the whole display, the system bars are composited over it, and the
 * window's fullscreen flag is ignored. So the backgrounds run edge to edge
 * (the bars sit on the app's own colour) while every control is laid out
 * inside the content box -- the surface minus the bar insets, queried from
 * Java in update_insets() and applied by content_box().
 */

#include "droid.h"

#include "rec.h"
#include <jni.h>
#include <jni_md.h>
#include <stddef.h>
#include <stdint.h>

/* ---------- 5x7 bitmap font, bit 4 = leftmost column ---------- */
static const uint8_t font5x7[26][7] = {
    {0x0E, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11}, /* A */
    {0x1E, 0x11, 0x11, 0x1E, 0x11, 0x11, 0x1E}, /* B */
    {0x0E, 0x11, 0x10, 0x10, 0x10, 0x11, 0x0E}, /* C */
    {0x1C, 0x12, 0x11, 0x11, 0x11, 0x12, 0x1C}, /* D */
    {0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x1F}, /* E */
    {0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x10}, /* F */
    {0x0E, 0x11, 0x10, 0x17, 0x11, 0x11, 0x0F}, /* G */
    {0x11, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11}, /* H */
    {0x0E, 0x04, 0x04, 0x04, 0x04, 0x04, 0x0E}, /* I */
    {0x07, 0x02, 0x02, 0x02, 0x02, 0x12, 0x0C}, /* J */
    {0x11, 0x12, 0x14, 0x18, 0x14, 0x12, 0x11}, /* K */
    {0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x1F}, /* L */
    {0x11, 0x1B, 0x15, 0x15, 0x11, 0x11, 0x11}, /* M */
    {0x11, 0x11, 0x19, 0x15, 0x13, 0x11, 0x11}, /* N */
    {0x0E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E}, /* O */
    {0x1E, 0x11, 0x11, 0x1E, 0x10, 0x10, 0x10}, /* P */
    {0x0E, 0x11, 0x11, 0x11, 0x15, 0x12, 0x0D}, /* Q */
    {0x1E, 0x11, 0x11, 0x1E, 0x14, 0x12, 0x11}, /* R */
    {0x0F, 0x10, 0x10, 0x0E, 0x01, 0x01, 0x1E}, /* S */
    {0x1F, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04}, /* T */
    {0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E}, /* U */
    {0x11, 0x11, 0x11, 0x11, 0x11, 0x0A, 0x04}, /* V */
    {0x11, 0x11, 0x11, 0x15, 0x15, 0x15, 0x0A}, /* W */
    {0x11, 0x11, 0x0A, 0x04, 0x0A, 0x11, 0x11}, /* X */
    {0x11, 0x11, 0x0A, 0x04, 0x04, 0x04, 0x04}, /* Y */
    {0x1F, 0x01, 0x02, 0x04, 0x08, 0x10, 0x1F}, /* Z */
};

static const uint8_t digits5x7[10][7] = {
    {0x0E, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0E}, /* 0 */
    {0x04, 0x0C, 0x04, 0x04, 0x04, 0x04, 0x0E}, /* 1 */
    {0x0E, 0x11, 0x01, 0x02, 0x04, 0x08, 0x1F}, /* 2 */
    {0x1F, 0x02, 0x04, 0x02, 0x01, 0x11, 0x0E}, /* 3 */
    {0x02, 0x06, 0x0A, 0x12, 0x1F, 0x02, 0x02}, /* 4 */
    {0x1F, 0x10, 0x1E, 0x01, 0x01, 0x11, 0x0E}, /* 5 */
    {0x06, 0x08, 0x10, 0x1E, 0x11, 0x11, 0x0E}, /* 6 */
    {0x1F, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08}, /* 7 */
    {0x0E, 0x11, 0x11, 0x0E, 0x11, 0x11, 0x0E}, /* 8 */
    {0x0E, 0x11, 0x11, 0x0F, 0x01, 0x02, 0x0C}, /* 9 */
};

static const uint8_t colon5x7[7] = {0x00, 0x0C, 0x0C, 0x00, 0x0C, 0x0C, 0x00};

static const uint8_t slash5x7[7] = {0x01, 0x01, 0x02, 0x04, 0x08, 0x10, 0x10};

static const uint8_t *glyph(char ch)
{
   if (ch >= 'A' && ch <= 'Z')
      return font5x7[ch - 'A'];
   if (ch >= '0' && ch <= '9')
      return digits5x7[ch - '0'];
   if (ch == ':')
      return colon5x7;
   if (ch == '/')
      return slash5x7;
   return NULL;
}

/* ---------- app state ---------- */

/* 10 min at 48 kHz, mono s16 (57.6 MB of BSS; pages commit only as used) */
#define MAX_SAMPLES (48000 * 600)
static int16_t g_buf[MAX_SAMPLES];

static ANativeActivity *g_act;
static AInputQueue *g_queue;
static ALooper *g_looper;
static AAudioStream *g_stream;
static int g_pipe[2] = {-1, -1};
static int g_tfd     = -1;

/* stream generation: wakeup bytes carry it so pipe_cb can ignore wakeups from
 * a dead stream even within one looper poll round (the looper batches fd
 * dispatch, so a drain cannot un-queue an already-collected callback) */
static volatile int32_t g_gen;

/* ignore taps until this time: set on stream start (a double-tap must not
 * instantly stop and thereby overwrite the previous take) and on automatic
 * record stops (a tap racing the auto-stop must not restart and overwrite) */
static int64_t g_tap_block_ns;

/* test interface (rec.h); hidden visibility keeps these out of the .so ABI */
int g_state;
int g_err;
int g_menu;
int g_stay_awake = 1;
int g_fullscreen;
int32_t g_inset_top;
int32_t g_inset_bottom;
int32_t g_len;
int32_t g_rate = 48000;
volatile int32_t g_rec_frames;
volatile int32_t g_play_pos;
ANativeWindow *g_win;

#define RGB(r, g, b)                                                           \
   (0xFF000000U | ((uint32_t)(b) << 16U) | ((uint32_t)(g) << 8U) |             \
    (uint32_t)(r))

static const uint32_t col_bg      = RGB(24, 24, 24);
static const uint32_t col_bg_rec  = RGB(80, 24, 24);
static const uint32_t col_bg_play = RGB(20, 60, 32);
static const uint32_t col_dot_hot = RGB(230, 55, 55);
static const uint32_t col_dot     = RGB(150, 85, 85);
static const uint32_t col_tri_hot = RGB(60, 200, 85);
static const uint32_t col_tri     = RGB(85, 140, 100);
static const uint32_t col_white   = RGB(235, 235, 235);
static const uint32_t col_gray    = RGB(120, 120, 120);

static int64_t now_ns(void)
{
   rec_timespec ts = {0, 0};
   rec_clock_gettime(REC_CLOCK_MONOTONIC, &ts);
   return ((int64_t)ts.tv_sec * 1000000000LL) + ts.tv_nsec;
}

/* ---------- audio callbacks (run on AAudio's threads) ----------
 * `user` is the generation the stream was opened under, NOT the live g_gen:
 * a late callback from a dead stream (esp. error_cb, whose thread is not
 * joined by close on API < 30) must not be able to forge a current-gen byte */

static void wakeup_main(void *user)
{
   const char gen = (char)(intptr_t)user;
   rec_write(g_pipe[1], &gen, 1);
}

static void error_cb(AAudioStream *stream, void *user, aaudio_result_t error)
{
   (void)stream;
   LOGE("stream error %d", (int)error);
   wakeup_main(user); /* disconnect etc: get the main thread back to idle */
}

static int32_t rec_cb(AAudioStream *stream, void *user, void *audio_data,
                      int32_t frames)
{
   (void)stream;
   const int32_t pos  = g_rec_frames;
   const int32_t room = MAX_SAMPLES - pos;
   const int32_t n    = frames < room ? frames : room;
   if (n > 0) {
      rec_memcpy(g_buf + pos, audio_data, (size_t)n * 2);
      g_rec_frames = pos + n;
   }
   if (n < frames) {
      wakeup_main(user);
      return AAUDIO_CALLBACK_RESULT_STOP;
   }
   return AAUDIO_CALLBACK_RESULT_CONTINUE;
}

static int32_t play_cb(AAudioStream *stream, void *user, void *audio_data,
                       int32_t frames)
{
   (void)stream;
   const int32_t pos = g_play_pos;
   if (pos >= g_len) { /* everything was handed over on a previous call */
      rec_memset(audio_data, 0, (size_t)frames * 2);
      wakeup_main(user);
      return AAUDIO_CALLBACK_RESULT_STOP;
   }
   const int32_t left = g_len - pos;
   const int32_t n    = frames < left ? frames : left;
   rec_memcpy(audio_data, g_buf + pos, (size_t)n * 2);
   if (n < frames)
      rec_memset((int16_t *)audio_data + n, 0, (size_t)(frames - n) * 2);
   g_play_pos = pos + n;
   return AAUDIO_CALLBACK_RESULT_CONTINUE;
}

/* ---------- audio control (main thread) ---------- */

static int open_stream(int input)
{
   AAudioStreamBuilder *bld = NULL;
   if (AAudio_createStreamBuilder(&bld) != 0 || bld == NULL)
      return -1;
   AAudioStreamBuilder_setDirection(bld, input ? AAUDIO_DIRECTION_INPUT
                                               : AAUDIO_DIRECTION_OUTPUT);
   AAudioStreamBuilder_setSampleRate(bld, input ? AAUDIO_UNSPECIFIED : g_rate);
   AAudioStreamBuilder_setChannelCount(bld, 1);
   AAudioStreamBuilder_setFormat(bld, AAUDIO_FORMAT_PCM_I16);
   /* bind this stream to its generation */
   void *const gen = (void *)(intptr_t)g_gen;
   AAudioStreamBuilder_setDataCallback(bld, input ? rec_cb : play_cb, gen);
   AAudioStreamBuilder_setErrorCallback(bld, error_cb, gen);
   const aaudio_result_t res = AAudioStreamBuilder_openStream(bld, &g_stream);
   AAudioStreamBuilder_delete(bld);
   if (res != 0 || g_stream == NULL) {
      LOGE("openStream(%s) failed: %d", input ? "in" : "out", (int)res);
      g_stream = NULL;
      return -1;
   }
   /* API 26 contract: the stream may open with different parameters than
    * requested (no automatic conversion back then) -- verify what we got */
   if (AAudioStream_getFormat(g_stream) != AAUDIO_FORMAT_PCM_I16 ||
       AAudioStream_getChannelCount(g_stream) != 1 ||
       (!input && AAudioStream_getSampleRate(g_stream) != g_rate)) {
      LOGE("stream params not honored (fmt %d ch %d rate %d)",
           (int)AAudioStream_getFormat(g_stream),
           (int)AAudioStream_getChannelCount(g_stream),
           (int)AAudioStream_getSampleRate(g_stream));
      AAudioStream_close(g_stream);
      g_stream = NULL;
      return -1;
   }
   return 0;
}

static void close_stream(void)
{
   if (g_stream == NULL)
      return;
   AAudioStream_requestStop(g_stream);
   AAudioStream_close(g_stream); /* joins the data-callback thread */
   g_stream = NULL;
}

/* ---------- JNI (main thread) ----------
 * Every block below runs inside a pushed local frame: render() reaches into
 * Java four times a second while a stream runs, and JNI local references
 * leaked from a native (non-Java) call frame accumulate in the thread's
 * reference table until it overflows and the runtime aborts. */

/* Android 15 forces edge-to-edge on apps targeting SDK 35+: the surface then
 * covers the whole display, the bars are drawn over it, and FLAG_FULLSCREEN
 * is ignored. Below 15 the window is still laid out inside the bars (and
 * Theme.NoTitleBar.Fullscreen hides the status bar outright), so the surface
 * already excludes them and there is nothing to inset. */
#define SDK_EDGE_TO_EDGE 35

/* WindowInsetsController.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE */
#define BARS_BY_SWIPE 2

/* call a no-argument method returning an object; NULL on any failure, with
 * the pending exception cleared, so every step of a chain checks alike */
static jobject call_obj(JNIEnv *env, jobject obj, const char *name,
                        const char *sig)
{
   if (obj == NULL)
      return NULL;
   jclass cls = (*env)->GetObjectClass(env, obj);
   if (cls == NULL) {
      (*env)->ExceptionClear(env);
      return NULL;
   }
   jmethodID mid = (*env)->GetMethodID(env, cls, name, sig);
   if (mid == NULL) {
      (*env)->ExceptionClear(env);
      return NULL;
   }
   jvalue noargs[1] = {{0}};
   jobject res      = (*env)->CallObjectMethodA(env, obj, mid, noargs);
   if ((*env)->ExceptionCheck(env)) {
      (*env)->ExceptionClear(env);
      return NULL;
   }
   return res;
}

/* android.view.WindowInsets.Type bit mask (API 30+), 0 if unavailable */
static jint insets_type(JNIEnv *env, int with_cutout)
{
   jclass cls = (*env)->FindClass(env, "android/view/WindowInsets$Type");
   if (cls == NULL) {
      (*env)->ExceptionClear(env);
      return 0;
   }
   jmethodID bars = (*env)->GetStaticMethodID(env, cls, "systemBars", "()I");
   if (bars == NULL) {
      (*env)->ExceptionClear(env);
      return 0;
   }
   jvalue noargs[1] = {{0}};
   uint32_t mask =
       (uint32_t)(*env)->CallStaticIntMethodA(env, cls, bars, noargs);
   if (with_cutout) { /* on 15+ the cutout is inside the window too */
      jmethodID cut =
          (*env)->GetStaticMethodID(env, cls, "displayCutout", "()I");
      if (cut != NULL)
         mask |= (uint32_t)(*env)->CallStaticIntMethodA(env, cls, cut, noargs);
      else
         (*env)->ExceptionClear(env);
   }
   if ((*env)->ExceptionCheck(env)) {
      (*env)->ExceptionClear(env);
      return 0;
   }
   return (jint)mask;
}

/* getWindow().getDecorView().getRootWindowInsets().getInsets(mask), whose
 * top/bottom are the rows the system bars cover. 0 = could not resolve */
static int query_insets(JNIEnv *env, int32_t *top, int32_t *bottom)
{
   jobject win =
       call_obj(env, g_act->clazz, "getWindow", "()Landroid/view/Window;");
   jobject decor = call_obj(env, win, "getDecorView", "()Landroid/view/View;");
   jobject wins  = call_obj(env, decor, "getRootWindowInsets",
                            "()Landroid/view/WindowInsets;");
   if (wins == NULL)
      return 0; /* no window attached yet */
   const jint mask = insets_type(env, 1);
   if (mask == 0)
      return 0;
   jclass cls    = (*env)->GetObjectClass(env, wins);
   jmethodID get = cls == NULL
                       ? NULL
                       : (*env)->GetMethodID(env, cls, "getInsets",
                                             "(I)Landroid/graphics/Insets;");
   if (get == NULL) {
      (*env)->ExceptionClear(env);
      return 0;
   }
   jvalue arg[1] = {{0}};
   arg[0].i      = mask;
   jobject ins   = (*env)->CallObjectMethodA(env, wins, get, arg);
   if (ins == NULL) {
      (*env)->ExceptionClear(env);
      return 0;
   }
   jclass icls = (*env)->GetObjectClass(env, ins);
   jfieldID ftop =
       icls == NULL ? NULL : (*env)->GetFieldID(env, icls, "top", "I");
   jfieldID fbot =
       icls == NULL ? NULL : (*env)->GetFieldID(env, icls, "bottom", "I");
   if (ftop == NULL || fbot == NULL) {
      (*env)->ExceptionClear(env);
      return 0;
   }
   *top    = (*env)->GetIntField(env, ins, ftop);
   *bottom = (*env)->GetIntField(env, ins, fbot);
   return 1;
}

/* refresh the bar insets; keeps the last good values if anything fails */
static void update_insets(void)
{
   if (g_act == NULL || g_act->sdk_version < SDK_EDGE_TO_EDGE)
      return; /* pre-15: the window is already laid out inside the bars */
   JNIEnv *const env = g_act->env;
   if (env == NULL || (*env)->PushLocalFrame(env, 16) != 0) {
      if (env != NULL)
         (*env)->ExceptionClear(env);
      return;
   }
   int32_t top    = 0;
   int32_t bottom = 0;
   const int ok   = query_insets(env, &top, &bottom);
   (*env)->PopLocalFrame(env, NULL);
   if (ok) {
      g_inset_top    = top;
      g_inset_bottom = bottom;
   }
}

/* hide/show the system bars through WindowInsetsController (API 30+), the
 * only thing that still works once FLAG_FULLSCREEN is ignored */
static void set_bars_hidden(int hide)
{
   JNIEnv *const env = g_act->env;
   if (env == NULL || (*env)->PushLocalFrame(env, 16) != 0) {
      if (env != NULL)
         (*env)->ExceptionClear(env);
      return;
   }
   jobject win =
       call_obj(env, g_act->clazz, "getWindow", "()Landroid/view/Window;");
   jobject ctl = call_obj(env, win, "getInsetsController",
                          "()Landroid/view/WindowInsetsController;");
   jclass cls  = ctl == NULL ? NULL : (*env)->GetObjectClass(env, ctl);
   if (cls != NULL) {
      jvalue arg[1] = {{0}};
      /* transient-by-swipe: hidden bars must stay reachable, or the user
       * loses the notification shade and the back/home gestures' hints */
      jmethodID beh =
          (*env)->GetMethodID(env, cls, "setSystemBarsBehavior", "(I)V");
      if (beh != NULL) {
         arg[0].i = BARS_BY_SWIPE;
         (*env)->CallVoidMethodA(env, ctl, beh, arg);
      }
      jmethodID op =
          (*env)->GetMethodID(env, cls, hide ? "hide" : "show", "(I)V");
      arg[0].i = insets_type(env, 0); /* a cutout cannot be hidden */
      if (op != NULL && arg[0].i != 0)
         (*env)->CallVoidMethodA(env, ctl, op, arg);
   }
   if ((*env)->ExceptionCheck(env))
      (*env)->ExceptionClear(env);
   (*env)->PopLocalFrame(env, NULL);
}

/* the permission dance itself; the caller owns the local frame */
static void request_mic_perm_frame(JNIEnv *env)
{
   jobject me    = g_act->clazz;
   jclass cls    = (*env)->GetObjectClass(env, me);
   jmethodID chk = (*env)->GetMethodID(env, cls, "checkSelfPermission",
                                       "(Ljava/lang/String;)I");
   if (chk == NULL) { /* API < 23: granted at install time */
      (*env)->ExceptionClear(env);
      return;
   }
   jstring perm = (*env)->NewStringUTF(env, "android.permission.RECORD_AUDIO");
   if (perm == NULL) {
      (*env)->ExceptionClear(env);
      return;
   }
   jvalue args[2];
   args[0].l = perm;
   jint got  = (*env)->CallIntMethodA(env, me, chk, args);
   if ((*env)->ExceptionCheck(env)) {
      (*env)->ExceptionClear(env);
      got = -1;
   }
   if (got == 0)
      return; /* granted */
   jclass strcls = (*env)->FindClass(env, "java/lang/String");
   if (strcls == NULL) {
      (*env)->ExceptionClear(env);
      return;
   }
   jobjectArray arr = (*env)->NewObjectArray(env, 1, strcls, perm);
   if (arr == NULL) {
      (*env)->ExceptionClear(env);
      return;
   }
   jmethodID req = (*env)->GetMethodID(env, cls, "requestPermissions",
                                       "([Ljava/lang/String;I)V");
   if (req == NULL) {
      (*env)->ExceptionClear(env);
      return;
   }
   args[0].l = arr;
   args[1].i = 1;
   (*env)->CallVoidMethodA(env, me, req, args);
   (*env)->ExceptionClear(env);
}

static void request_mic_permission(void)
{
   JNIEnv *const env = g_act == NULL ? NULL : g_act->env;
   if (env == NULL || (*env)->PushLocalFrame(env, 16) != 0) {
      if (env != NULL)
         (*env)->ExceptionClear(env);
      return;
   }
   request_mic_perm_frame(env);
   (*env)->PopLocalFrame(env, NULL);
}

/* ---------- rendering ---------- */

static void fill_rect(ANativeWindow_Buffer *buf, int x0, int y0, int x1, int y1,
                      uint32_t col)
{
   if (x0 < 0)
      x0 = 0;
   if (y0 < 0)
      y0 = 0;
   if (x1 > buf->width)
      x1 = buf->width;
   if (y1 > buf->height)
      y1 = buf->height;
   uint32_t *const px = buf->bits;
   for (int y = y0; y < y1; y++) {
      uint32_t *const row = px + ((size_t)y * (size_t)buf->stride);
      for (int x = x0; x < x1; x++)
         row[x] = col;
   }
}

static void draw_disc(ANativeWindow_Buffer *buf, int cx, int cy, int r,
                      uint32_t col)
{
   for (int dy = -r; dy <= r; dy++) {
      int hw = 0;
      while (((hw + 1) * (hw + 1)) + (dy * dy) <= r * r)
         hw++;
      fill_rect(buf, cx - hw, cy + dy, cx + hw + 1, cy + dy + 1, col);
   }
}

/* right-pointing play triangle in [cx-2s/3, cx+2s/3] x [cy-s, cy+s] */
static void draw_tri(ANativeWindow_Buffer *buf, int cx, int cy, int s,
                     uint32_t col)
{
   const int x0 = cx - ((2 * s) / 3);
   for (int dy = -s; dy <= s; dy++) {
      const int ady = dy < 0 ? -dy : dy;
      const int w   = ((s - ady) * 4) / 3;
      fill_rect(buf, x0, cy + dy, x0 + w, cy + dy + 1, col);
   }
}

/* two pause bars in [cx-2s/3, cx+2s/3] x [cy-s, cy+s], gap s/3 wide */
static void draw_pause(ANativeWindow_Buffer *buf, int cx, int cy, int s,
                       uint32_t col)
{
   fill_rect(buf, cx - ((2 * s) / 3), cy - s, cx - (s / 6), cy + s, col);
   fill_rect(buf, cx + (s / 6), cy - s, cx + ((2 * s) / 3), cy + s, col);
}

/* stop square with half-side 3s/4, centered on (cx, cy) */
static void draw_square(ANativeWindow_Buffer *buf, int cx, int cy, int s,
                        uint32_t col)
{
   fill_rect(buf, cx - ((3 * s) / 4), cy - ((3 * s) / 4), cx + ((3 * s) / 4),
             cy + ((3 * s) / 4), col);
}

static void draw_text(ANativeWindow_Buffer *buf, const char *str, int cx,
                      int cy, int sc, uint32_t col)
{
   int n = 0;
   while (str[n] != 0)
      n++;
   int x       = cx - ((((n * 6) - 1) * sc) / 2);
   const int y = cy - ((7 * sc) / 2);
   for (int i = 0; i < n; i++, x += 6 * sc) {
      const uint8_t *const gl = glyph(str[i]);
      if (gl == NULL)
         continue;
      for (int row = 0; row < 7; row++)
         for (unsigned k = 0; k < 5; k++)
            if (((unsigned)gl[row] & (0x10U >> k)) != 0U)
               fill_rect(buf, x + ((int)k * sc), y + (row * sc),
                         x + (((int)k + 1) * sc), y + ((row + 1) * sc), col);
   }
}

static int text_cols(const char *str)
{
   int n = 0;
   while (str[n] != 0)
      n++;
   return (n * 6) - 1;
}

static void draw_text_left(ANativeWindow_Buffer *buf, const char *str, int x,
                           int cy, int sc, uint32_t col)
{
   draw_text(buf, str, x + ((text_cols(str) * sc) / 2), cy, sc, col);
}

static void draw_text_right(ANativeWindow_Buffer *buf, const char *str, int x,
                            int cy, int sc, uint32_t col)
{
   draw_text(buf, str, x - ((text_cols(str) * sc) / 2), cy, sc, col);
}

int fmt_time(char *out, int32_t frames)
{
   const int32_t sec = g_rate > 0 ? frames / g_rate : 0;
   int32_t hrs       = sec / 3600;
   const int32_t min = (sec / 60) % 60;
   const int32_t scn = sec % 60;
   if (hrs > 9)
      hrs = 9;
   out[0] = (char)('0' + hrs);
   out[1] = ':';
   out[2] = (char)('0' + (min / 10));
   out[3] = (char)('0' + (min % 10));
   out[4] = ':';
   out[5] = (char)('0' + (scn / 10));
   out[6] = (char)('0' + (scn % 10));
   return 7;
}

static void set_timer(int on)
{
   if (g_tfd < 0)
      return;
   rec_itimerspec ts = {
       {0, 0},
       {0, 0}
   };
   if (on) {
      ts.it_value.tv_nsec    = 100L * 1000 * 1000; /* first tick soon */
      ts.it_interval.tv_nsec = 250L * 1000 * 1000; /* then 4 Hz */
   }
   rec_timerfd_settime(g_tfd, 0, &ts, NULL);
}

/* one-shot redraw, for a layout change that lands after the tap that caused
 * it: hiding or showing the system bars is animated, so the new insets are
 * only readable a few frames later. No-op while a stream runs -- the 4 Hz
 * timer is already armed and must not be disturbed. */
static void relayout_soon(void)
{
   if (g_tfd < 0 || g_state != ST_IDLE)
      return;
   rec_itimerspec ts = {
       {0, 0},
       {0, 0}
   };
   ts.it_value.tv_nsec = 400L * 1000 * 1000;
   rec_timerfd_settime(g_tfd, 0, &ts, NULL);
}

/* the content box: the rows between the system bars, shared by the renderer
 * and the tap hit-test so what is drawn and what is touchable cannot drift.
 * With no insets (pre-15, or FULLSCREEN on) it is the whole surface and the
 * layout is exactly what it always was. */
typedef struct {
   int y0;   /* first usable row */
   int mid;  /* divider: last row of the top half */
   int half; /* half the usable height */
} layout;

/* side of the settings-button square and width of the dead edge strips,
 * shared by the renderer and the hit-test. Off the SHORTER edge: these
 * stand in for physical sizes (a status bar, a gesture strip), and a
 * fraction of the width would eat a third of a landscape screen -- which
 * matters now that Android 16 ignores screenOrientation on large ones. */
static int btn_size(int w, int h)
{
   return (w < h ? w : h) / 6;
}

static layout content_box(int h)
{
   int top = g_inset_top;
   int bot = h - g_inset_bottom;
   if (top < 0)
      top = 0;
   if (bot > h)
      bot = h;
   if (bot - top < h / 2) { /* implausible insets: use the whole surface */
      top = 0;
      bot = h;
   }
   const int half   = (bot - top) / 2;
   const layout lay = {top, top + half, half};
   return lay;
}

/* menu text scale: shared by draw_menu and the tap hit-test */
static int menu_scale(int w)
{
   int st = w / 100;
   if (st < 1)
      st = 1;
   return st;
}

/* item text is smaller than the SETTINGS title */
static int item_scale(int w)
{
   int si = (2 * menu_scale(w)) / 3;
   if (si < 1)
      si = 1;
   return si;
}

/* settings overlay: header row "SETTINGS ... X" (tapping the row closes),
 * then one item per row below it, in the smaller item font, with a blank
 * item-sized line between rows so the tap targets don't crowd each other.
 * Everything starts below g_inset_top so the status bar can't cover it. */
static void draw_menu(ANativeWindow_Buffer *buf)
{
   const int st  = menu_scale(buf->width);
   const int si  = item_scale(buf->width);
   const int rh  = 14 * st; /* header row height */
   const int rhi = 14 * si; /* item row height */
   const int m   = 6 * st;  /* side margin */
   const int y0  = content_box(buf->height).y0;
   fill_rect(buf, 0, 0, buf->width, buf->height, col_bg);
   fill_rect(buf, 0, y0 + rh, buf->width, y0 + rh + 2, RGB(0, 0, 0));
   draw_text_left(buf, "SETTINGS", m, y0 + (rh / 2), st, col_white);
   draw_text_right(buf, "X", buf->width - m, y0 + (rh / 2), st, col_gray);
   const int cy1 = y0 + rh + rhi + (rhi / 2);
   draw_text_left(buf, "STAY AWAKE", m, cy1, si, col_white);
   if (g_stay_awake)
      draw_text_right(buf, "ON", buf->width - m, cy1, si, col_tri_hot);
   else
      draw_text_right(buf, "OFF", buf->width - m, cy1, si, col_gray);
   const int cy2 = cy1 + (2 * rhi);
   draw_text_left(buf, "FULLSCREEN", m, cy2, si, col_white);
   if (g_fullscreen)
      draw_text_right(buf, "ON", buf->width - m, cy2, si, col_tri_hot);
   else
      draw_text_right(buf, "OFF", buf->width - m, cy2, si, col_gray);
}

void render(void)
{
   if (g_win == NULL)
      return;
   update_insets(); /* the bars can move without the surface changing size */
   ANativeWindow_Buffer buf = {
       0, 0, 0, 0, NULL, {0, 0, 0, 0, 0, 0}
   };
   if (ANativeWindow_lock(g_win, &buf, NULL) != 0)
      return;
   if (buf.format != WINDOW_FORMAT_RGBA_8888 &&
       buf.format != WINDOW_FORMAT_RGBX_8888) {
      /* not a 32-bit format: writing uint32 pixels would overrun the buffer */
      ANativeWindow_unlockAndPost(g_win);
      return;
   }

   if (g_menu) {
      draw_menu(&buf);
      ANativeWindow_unlockAndPost(g_win);
      return;
   }

   /* halves of the content box; symbols centered at h2/2 within their half
    * with extent capped to h2/4, so their bottom stays <= 3*h2/4 <
    * 31*h2/40 <= top of the time line (center 7*h2/8). Backgrounds run to
    * the surface edges, so the system bars sit on the app's own colour. */
   const layout lay = content_box(buf.height);
   const int h2     = lay.half;
   const int w4     = buf.width / 4;
   const int r      = w4 < h2 / 4 ? w4 : h2 / 4; /* symbol half-size */

   fill_rect(&buf, 0, 0, buf.width, lay.mid - 2,
             g_state == ST_REC ? col_bg_rec : col_bg);
   fill_rect(&buf, 0, lay.mid - 2, buf.width, lay.mid + 2, RGB(0, 0, 0));
   fill_rect(&buf, 0, lay.mid + 2, buf.width, buf.height,
             g_state == ST_PLAY ? col_bg_play : col_bg);

   /* top: record dot -- bright while recording, desaturated otherwise */
   const uint32_t dotcol = g_state == ST_REC ? col_dot_hot : col_dot;
   draw_disc(&buf, buf.width / 2, lay.y0 + (h2 / 2), r, dotcol);

   /* bottom: during playback it splits vertically -- pause bars (resume
    * triangle when paused) on the left, stop square on the right. Otherwise
    * one full-width play triangle: desaturated when merely available (idle
    * with a take, or recording: tap = commit + replay), gray only when there
    * is nothing to play */
   if (g_state == ST_PLAY || g_state == ST_PAUSE) {
      const int w8  = buf.width / 8;
      const int rb  = w8 < h2 / 4 ? w8 : h2 / 4; /* half-width symbols */
      const int bcy = lay.mid + (h2 / 2);
      fill_rect(&buf, (buf.width / 2) - 2, lay.mid + 2, (buf.width / 2) + 2,
                buf.height, RGB(0, 0, 0));
      if (g_state == ST_PLAY)
         draw_pause(&buf, buf.width / 4, bcy, rb, col_tri_hot);
      else
         draw_tri(&buf, buf.width / 4, bcy, rb, col_tri);
      draw_square(&buf, (3 * buf.width) / 4, bcy, rb, col_white);
   } else {
      const uint32_t tricol =
          g_state == ST_REC || g_len != 0 ? col_tri : col_gray;
      draw_tri(&buf, buf.width / 2, lay.mid + (h2 / 2), r, tricol);
   }

   /* settings button: three dots in the top-right corner, idle only (during
    * record/play the whole top half is the stop button); pushed below the
    * status bar so the two don't overlap */
   if (g_state == ST_IDLE) {
      const int bs = btn_size(buf.width, buf.height); /* matches handle_tap */
      const int dr = bs / 14;
      for (int k = -1; k <= 1; k++)
         draw_disc(&buf, buf.width - (bs / 2),
                   lay.y0 + (bs / 2) + ((k * bs) / 4), dr, col_gray);
   }

   /* time line under the active symbol */
   char t[16] = {0};
   int n      = 0;
   int sc2    = buf.width / 180;
   if (7 * sc2 > h2 / 5)
      sc2 = h2 / 35;
   /* window too small for a non-overlapping time line: draw none at all
    * rather than floor the scale and smudge it into the symbol */
   if (sc2 >= 1) {
      switch (g_state) {
         case ST_REC: /* elapsed, counting up, under the dot */
            n    = fmt_time(t, g_rec_frames);
            t[n] = 0;
            draw_text(&buf, t, buf.width / 2, lay.y0 + ((7 * h2) / 8), sc2,
                      col_white);
            break;
         case ST_PLAY: /* current / total under the controls */
         case ST_PAUSE:
            n      = fmt_time(t, g_play_pos);
            t[n++] = '/';
            n += fmt_time(t + n, g_len);
            t[n] = 0;
            draw_text(&buf, t, buf.width / 2, lay.mid + ((7 * h2) / 8), sc2,
                      col_white);
            break;
         default: /* idle: status or the length of the last take */
            if (g_err == ERR_MIC)
               draw_text(&buf, "NO MIC", buf.width / 2, lay.y0 + ((7 * h2) / 8),
                         sc2, col_dot);
            if (g_err == ERR_PLAY) {
               draw_text(&buf, "ERROR", buf.width / 2, lay.mid + ((7 * h2) / 8),
                         sc2, col_gray);
            } else if (g_len != 0) {
               n    = fmt_time(t, g_len);
               t[n] = 0;
               draw_text(&buf, t, buf.width / 2, lay.mid + ((7 * h2) / 8), sc2,
                         col_gray);
            }
            break;
      }
   }

   ANativeWindow_unlockAndPost(g_win);
}

/* ---------- state machine (main thread) ---------- */

static void drain_pipe(void)
{
   char tmp[16] = {0};
   while (g_pipe[0] >= 0 && rec_read(g_pipe[0], tmp, sizeof tmp) > 0) {
   }
}

static void stop_to_idle(void)
{
   close_stream();
   if (g_state == ST_REC)
      g_len = g_rec_frames;
   g_state = ST_IDLE;
   set_timer(0);
   render();
}

static void start_record(void)
{
   if (g_pipe[0] < 0)
      return; /* no wakeup channel: refuse to start */
   drain_pipe();
   g_gen++; /* wakeups from any earlier stream are now ignorable */
   g_rec_frames = 0;
   if (open_stream(1) != 0 || AAudioStream_requestStart(g_stream) != 0) {
      close_stream();
      g_err = ERR_MIC;
      request_mic_permission();
      render();
      return;
   }
   g_rate         = AAudioStream_getSampleRate(g_stream);
   g_state        = ST_REC;
   g_err          = ERR_NONE;
   g_tap_block_ns = now_ns() + (400LL * 1000 * 1000);
   set_timer(1);
   render();
}

/* from 0 on a fresh start, from the kept g_play_pos on resume-after-pause */
static void start_playback_at(int32_t pos)
{
   if (g_pipe[0] < 0 || g_len == 0)
      return;
   drain_pipe();
   g_gen++;
   g_play_pos = pos;
   if (open_stream(0) != 0 || AAudioStream_requestStart(g_stream) != 0) {
      close_stream();
      g_err   = ERR_PLAY;
      g_state = ST_IDLE; /* a failed resume must not stay in ST_PAUSE */
      render();
      return;
   }
   g_state        = ST_PLAY;
   g_err          = ERR_NONE;
   g_tap_block_ns = now_ns() + (400LL * 1000 * 1000);
   set_timer(1);
   render();
}

static void start_playback(void)
{
   start_playback_at(0);
}

static void pause_playback(void)
{
   close_stream();
   drain_pipe();
   g_gen++; /* wakeups already queued by the closed stream are now stale */
   g_state = ST_PAUSE;
   set_timer(0);
   render();
}

static void apply_stay_awake(void)
{
   if (g_act == NULL)
      return;
   if (g_stay_awake)
      ANativeActivity_setWindowFlags(g_act, AWINDOW_FLAG_KEEP_SCREEN_ON, 0);
   else
      ANativeActivity_setWindowFlags(g_act, 0, AWINDOW_FLAG_KEEP_SCREEN_ON);
}

static void apply_fullscreen(void)
{
   if (g_act == NULL)
      return;
   if (g_act->sdk_version >= SDK_EDGE_TO_EDGE) {
      set_bars_hidden(g_fullscreen); /* the window flag is ignored on 15+ */
      return;
   }
   if (g_fullscreen)
      ANativeActivity_setWindowFlags(g_act, AWINDOW_FLAG_FULLSCREEN, 0);
   else
      ANativeActivity_setWindowFlags(g_act, 0, AWINDOW_FLAG_FULLSCREEN);
}

static void handle_tap(int x, int y, int w, int h)
{
   if (now_ns() < g_tap_block_ns)
      return; /* debounce / auto-stop race guard */

   const layout lay = content_box(h);

   if (g_menu) {
      const int rh  = 14 * menu_scale(w);
      const int rhi = 14 * item_scale(w);
      const int y0  = lay.y0; /* rows sit below the status bar */
      if (y < y0 + rh) {      /* anywhere in the SETTINGS/X header row closes */
         g_menu = 0;
         render();
      } else if (y >= y0 + rh + rhi && y < y0 + rh + (2 * rhi)) {
         /* STAY AWAKE row */
         g_stay_awake = !g_stay_awake;
         apply_stay_awake();
         render();
      } else if (y >= y0 + rh + (3 * rhi) && y < y0 + rh + (4 * rhi)) {
         /* FULLSCREEN row (one blank line below STAY AWAKE) */
         g_fullscreen = !g_fullscreen;
         apply_fullscreen();
         render();
         relayout_soon(); /* the bars animate; re-read the insets after */
      }
      return;
   }

   /* dead strips top and bottom, in every state: a notification-shade pull
    * or the swipe-up home gesture begins with a touch at the screen edge and
    * must not press a button. The top strip's dot corner (idle) is the one
    * live spot; everything else there is inert. */
   const int bs = btn_size(w, h);
   if (y >= lay.y0 + (2 * lay.half) - bs)
      return;
   if (y <= lay.y0 + bs) { /* strip grows with the dot offset */
      if (g_state == ST_IDLE && x >= w - bs) {
         g_menu = 1;
         render();
      }
      return;
   }

   const int top_half = y < lay.mid;
   switch (g_state) {
      case ST_IDLE:
         if (top_half)
            start_record();
         else
            start_playback();
         break;
      case ST_REC:
         stop_to_idle();
         if (!top_half)
            start_playback(); /* commit the take, replay at once */
         break;
      case ST_PLAY:
      case ST_PAUSE:
         if (top_half) {
            stop_to_idle();
            start_record();      /* stop playback, record a new take at once */
         } else if (x < w / 2) { /* left button: pause / resume */
            if (g_state == ST_PLAY)
               pause_playback();
            else
               start_playback_at(g_play_pos);
         } else { /* right button: stop */
            stop_to_idle();
         }
         break;
      default: break;
   }
}

/* ---------- looper callbacks (main thread) ---------- */

static int pipe_cb(int fd, int events, void *data)
{
   (void)events;
   (void)data;
   char tmp[16] = {0};
   long n       = 0;
   int current  = 0;
   while ((n = rec_read(fd, tmp, sizeof tmp)) > 0)
      for (long i = 0; i < n; i++)
         if (tmp[i] == (char)g_gen)
            current = 1;
   /* playback done, buffer full, or stream error -- but only if the wakeup
    * came from the live stream, not a stale one from the same poll round */
   if (current && g_state != ST_IDLE) {
      const int was_rec = g_state == ST_REC;
      stop_to_idle();
      /* only a finished RECORDING needs the racing-tap guard (a tap could
       * restart and overwrite it); after playback, replay instantly */
      if (was_rec)
         g_tap_block_ns = now_ns() + (400LL * 1000 * 1000);
   }
   return 1;
}

static int timer_cb(int fd, int events, void *data)
{
   (void)events;
   (void)data;
   char tmp[8] = {0};
   while (rec_read(fd, tmp, sizeof tmp) > 0) {
   }
   /* unconditional: the timer is only armed while a stream runs (4 Hz) or
    * for a single relayout tick after the bars were hidden or shown */
   render();
   return 1;
}

static int input_cb(int fd, int events, void *data)
{
   (void)fd;
   (void)events;
   (void)data;
   AInputEvent *ev = NULL;
   while (g_queue != NULL && AInputQueue_getEvent(g_queue, &ev) >= 0) {
      if (AInputQueue_preDispatchEvent(g_queue, ev))
         continue;
      int handled = 0;
      if (AInputEvent_getType(ev) == AINPUT_EVENT_TYPE_MOTION &&
          ((uint32_t)AMotionEvent_getAction(ev) & AMOTION_EVENT_ACTION_MASK) ==
              AMOTION_EVENT_ACTION_DOWN) {
         const int w = g_win != NULL ? ANativeWindow_getWidth(g_win) : 0;
         const int h = g_win != NULL ? ANativeWindow_getHeight(g_win) : 0;
         if (w > 0 && h > 0)
            handle_tap((int)AMotionEvent_getX(ev, 0),
                       (int)AMotionEvent_getY(ev, 0), w, h);
         handled = 1;
      }
      AInputQueue_finishEvent(g_queue, ev, handled);
   }
   return 1;
}

/* ---------- activity callbacks ---------- */

static void on_window_created(ANativeActivity *act, ANativeWindow *win)
{
   (void)act;
   ANativeWindow_setBuffersGeometry(win, 0, 0, WINDOW_FORMAT_RGBX_8888);
   g_win = win;
   render();
}

static void on_window_redraw(ANativeActivity *act, ANativeWindow *win)
{
   (void)act;
   (void)win;
   render();
}

static void on_window_destroyed(ANativeActivity *act, ANativeWindow *win)
{
   (void)act;
   (void)win;
   g_win = NULL;
}

static void on_queue_created(ANativeActivity *act, AInputQueue *queue)
{
   (void)act;
   g_queue = queue;
   AInputQueue_attachLooper(queue, g_looper, 1, input_cb, NULL);
}

static void on_queue_destroyed(ANativeActivity *act, AInputQueue *queue)
{
   (void)act;
   if (g_queue == queue)
      g_queue = NULL;
   AInputQueue_detachLooper(queue);
}

/* pre-15 the content rect excludes system UI, so its top edge is the status
 * bar height (0 when the window is fullscreen). From 15 the surface spans
 * the display and the rect is always flush with it -- update_insets(), run
 * from render(), is the only thing that knows where the bars are. */
static void on_content_rect(ANativeActivity *act, const ARect *rect)
{
   if (act->sdk_version < SDK_EDGE_TO_EDGE)
      g_inset_top = rect->top;
   render();
}

static void on_pause(ANativeActivity *act)
{
   (void)act;
   if (g_state != ST_IDLE)
      stop_to_idle();
}

static void on_destroy(ANativeActivity *act)
{
   (void)act;
   close_stream();
   if (g_pipe[0] >= 0) {
      ALooper_removeFd(g_looper, g_pipe[0]);
      rec_close(g_pipe[0]);
      rec_close(g_pipe[1]);
      g_pipe[0] = -1;
      g_pipe[1] = -1;
   }
   if (g_tfd >= 0) {
      ALooper_removeFd(g_looper, g_tfd);
      rec_close(g_tfd);
      g_tfd = -1;
   }
   g_act = NULL;
}

void ANativeActivity_onCreate(ANativeActivity *activity, void *saved,
                              size_t saved_size)
{
   (void)saved;
   (void)saved_size;
   g_act   = activity;
   g_state = ST_IDLE;
   g_err   = ERR_NONE; /* an error banner must not outlive its activity */
   g_menu  = 0;        /* the settings overlay neither */
   /* deliberately no g_len/g_buf reset: statics survive activity recreation
    * (split-screen, back-then-relaunch), and so should the last recording */

   ANativeActivityCallbacks *const cb = activity->callbacks;
   cb->on_pause                       = on_pause;
   cb->on_destroy                     = on_destroy;
   cb->on_native_window_created       = on_window_created;
   cb->on_native_window_resized       = on_window_redraw;
   cb->on_native_window_redraw_needed = on_window_redraw;
   cb->on_native_window_destroyed     = on_window_destroyed;
   cb->on_input_queue_created         = on_queue_created;
   cb->on_input_queue_destroyed       = on_queue_destroyed;
   cb->on_content_rect_changed        = on_content_rect;

   /* STAY AWAKE (default on): a screen timeout would pause us and kill a
    * recording mid-take. FULLSCREEN (default off) hides the status bar.
    * Both settings survive activity recreation. */
   apply_stay_awake();
   apply_fullscreen();

   g_looper = ALooper_forThread();
   if (rec_pipe2(g_pipe, REC_O_NONBLOCK) == 0)
      ALooper_addFd(g_looper, g_pipe[0], 2, ALOOPER_EVENT_INPUT, pipe_cb, NULL);
   g_tfd = rec_timerfd_create(REC_CLOCK_MONOTONIC, REC_TFD_NONBLOCK);
   if (g_tfd >= 0)
      ALooper_addFd(g_looper, g_tfd, 3, ALOOPER_EVENT_INPUT, timer_cb, NULL);

   request_mic_permission();
   LOGI("rec started, sdk %d", (int)activity->sdk_version);
}
