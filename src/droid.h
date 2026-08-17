/* droid.h -- the Android / bionic / JNI surface of rec, hand-declared.
 *
 * Android build (__ANDROID__): every libc and OS type below is declared by
 * hand against the stable ABI of the device's libc.so / libandroid.so /
 * liblog.so / libaaudio.so; nothing from a sysroot is used (there is none).
 *
 * Host build (tests, tools): the same names come from the real glibc headers
 * so the exact same rec.c compiles as an ordinary hosted translation unit.
 */
#ifndef REC_DROID_H
#define REC_DROID_H

#ifdef __ANDROID__

#include <stddef.h>
#include <stdint.h>

/* ---- bionic libc ----
 * rec_-prefixed C names with the real bionic symbol as the asm link name:
 * the freestanding build has no libc headers, and reusing the standard
 * identifiers would collide with the compiler's builtin knowledge of them
 * (and with the standard headers on the host side). */
typedef struct {
   long tv_sec;
   long tv_nsec;
} rec_timespec;

typedef struct {
   rec_timespec it_interval;
   rec_timespec it_value;
} rec_itimerspec;

extern void *rec_memset(void *dest, int ch, size_t n) __asm__("memset");
extern void *rec_memcpy(void *dest, const void *src,
                        size_t n) __asm__("memcpy");
extern int rec_pipe2(int fds[2], int flags) __asm__("pipe2");
extern int rec_close(int fd) __asm__("close");
extern long rec_read(int fd, void *buf, size_t n) __asm__("read");
extern long rec_write(int fd, const void *buf, size_t n) __asm__("write");
extern int rec_clock_gettime(int clock_id,
                             rec_timespec *ts) __asm__("clock_gettime");
extern int rec_timerfd_create(int clock_id,
                              int flags) __asm__("timerfd_create");
extern int rec_timerfd_settime(int fd, int flags, const rec_itimerspec *value,
                               rec_itimerspec *old) __asm__("timerfd_settime");

#define REC_O_NONBLOCK      04000
#define REC_CLOCK_MONOTONIC 1
#define REC_TFD_NONBLOCK    REC_O_NONBLOCK

#else /* hosted: the same names map to the real libc */

#ifndef _GNU_SOURCE
#define _GNU_SOURCE 1 /* pipe2 */
#endif
#include <fcntl.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <sys/timerfd.h>
#include <time.h>
#include <unistd.h>

typedef struct timespec rec_timespec;
typedef struct itimerspec rec_itimerspec;

#define rec_memset          memset
#define rec_memcpy          memcpy
#define rec_pipe2           pipe2
#define rec_close           close
#define rec_read            read
#define rec_write           write
#define rec_clock_gettime   clock_gettime
#define rec_timerfd_create  timerfd_create
#define rec_timerfd_settime timerfd_settime

#define REC_O_NONBLOCK      O_NONBLOCK
#define REC_CLOCK_MONOTONIC CLOCK_MONOTONIC
#define REC_TFD_NONBLOCK    TFD_NONBLOCK

#endif

#include <jni.h>

/* ---- liblog ---- */
extern int __android_log_print(int prio, const char *tag, const char *fmt, ...)
    __attribute__((format(printf, 3, 4)));

#define LOG_PRIO_INFO  4
#define LOG_PRIO_ERROR 6
#define LOGI(...)      __android_log_print(LOG_PRIO_INFO, "rec", __VA_ARGS__)
#define LOGE(...)      __android_log_print(LOG_PRIO_ERROR, "rec", __VA_ARGS__)

/* ---- libandroid: looper ---- */
typedef struct ALooper ALooper;

typedef int (*ALooper_callbackFunc)(int fd, int events, void *data);

extern ALooper *ALooper_forThread(void);
extern int ALooper_addFd(ALooper *looper, int fd, int ident, int events,
                         ALooper_callbackFunc cb, void *data);
extern int ALooper_removeFd(ALooper *looper, int fd);

#define ALOOPER_EVENT_INPUT 1

/* ---- libandroid: window ---- */
typedef struct ANativeWindow ANativeWindow;

typedef struct ARect {
   int32_t left, top, right, bottom;
} ARect;

typedef struct ANativeWindow_Buffer {
   int32_t width, height, stride, format;
   void *bits;
   uint32_t reserved[6];
} ANativeWindow_Buffer;

extern int32_t ANativeWindow_setBuffersGeometry(ANativeWindow *win,
                                                int32_t width, int32_t height,
                                                int32_t format);
extern int32_t ANativeWindow_lock(ANativeWindow *win, ANativeWindow_Buffer *buf,
                                  ARect *dirty);
extern int32_t ANativeWindow_unlockAndPost(ANativeWindow *win);
extern int32_t ANativeWindow_getWidth(ANativeWindow *win);
extern int32_t ANativeWindow_getHeight(ANativeWindow *win);

#define WINDOW_FORMAT_RGBA_8888     1
#define WINDOW_FORMAT_RGBX_8888     2
#define AWINDOW_FLAG_KEEP_SCREEN_ON 0x00000080U
#define AWINDOW_FLAG_FULLSCREEN     0x00000400U

/* ---- libandroid: input ---- */
typedef struct AInputQueue AInputQueue;
typedef struct AInputEvent AInputEvent;

extern void AInputQueue_attachLooper(AInputQueue *queue, ALooper *looper,
                                     int ident, ALooper_callbackFunc cb,
                                     void *data);
extern void AInputQueue_detachLooper(AInputQueue *queue);
extern int32_t AInputQueue_getEvent(AInputQueue *queue, AInputEvent **ev);
extern int32_t AInputQueue_preDispatchEvent(AInputQueue *queue,
                                            AInputEvent *ev);
extern void AInputQueue_finishEvent(AInputQueue *queue, AInputEvent *ev,
                                    int handled);
extern int32_t AInputEvent_getType(const AInputEvent *ev);
extern int32_t AMotionEvent_getAction(const AInputEvent *ev);
extern float AMotionEvent_getX(const AInputEvent *ev, size_t pointer_index);
extern float AMotionEvent_getY(const AInputEvent *ev, size_t pointer_index);

#define AINPUT_EVENT_TYPE_MOTION  2
#define AMOTION_EVENT_ACTION_MASK 0xFFU
#define AMOTION_EVENT_ACTION_DOWN 0U

/* ---- libandroid: NativeActivity ---- */
typedef struct ANativeActivity ANativeActivity;

typedef struct ANativeActivityCallbacks {
   void (*on_start)(ANativeActivity *act);
   void (*on_resume)(ANativeActivity *act);
   void *(*on_save_instance_state)(ANativeActivity *act, size_t *out_len);
   void (*on_pause)(ANativeActivity *act);
   void (*on_stop)(ANativeActivity *act);
   void (*on_destroy)(ANativeActivity *act);
   void (*on_window_focus_changed)(ANativeActivity *act, int has_focus);
   void (*on_native_window_created)(ANativeActivity *act, ANativeWindow *win);
   void (*on_native_window_resized)(ANativeActivity *act, ANativeWindow *win);
   void (*on_native_window_redraw_needed)(ANativeActivity *act,
                                          ANativeWindow *win);
   void (*on_native_window_destroyed)(ANativeActivity *act, ANativeWindow *win);
   void (*on_input_queue_created)(ANativeActivity *act, AInputQueue *queue);
   void (*on_input_queue_destroyed)(ANativeActivity *act, AInputQueue *queue);
   void (*on_content_rect_changed)(ANativeActivity *act, const ARect *rect);
   void (*on_configuration_changed)(ANativeActivity *act);
   void (*on_low_memory)(ANativeActivity *act);
} ANativeActivityCallbacks;

struct ANativeActivity {
   ANativeActivityCallbacks *callbacks;
   JavaVM *vm;
   JNIEnv *env;
   jobject clazz;
   const char *internal_data_path;
   const char *external_data_path;
   int32_t sdk_version;
   void *instance;
   struct AAssetManager *asset_manager;
   const char *obb_path;
};

extern void ANativeActivity_setWindowFlags(ANativeActivity *act,
                                           uint32_t add_flags,
                                           uint32_t remove_flags);

/* ---- libaaudio ---- */
typedef struct AAudioStreamStruct AAudioStream;
typedef struct AAudioStreamBuilderStruct AAudioStreamBuilder;
typedef int32_t aaudio_result_t;

typedef int32_t (*AAudioStream_dataCallback)(AAudioStream *stream, void *user,
                                             void *audio_data, int32_t frames);

typedef void (*AAudioStream_errorCallback)(AAudioStream *stream, void *user,
                                           aaudio_result_t error);

extern aaudio_result_t AAudio_createStreamBuilder(AAudioStreamBuilder **out);
extern void AAudioStreamBuilder_setDirection(AAudioStreamBuilder *bld,
                                             int32_t dir);
extern void AAudioStreamBuilder_setSampleRate(AAudioStreamBuilder *bld,
                                              int32_t rate);
extern void AAudioStreamBuilder_setChannelCount(AAudioStreamBuilder *bld,
                                                int32_t channels);
extern void AAudioStreamBuilder_setFormat(AAudioStreamBuilder *bld,
                                          int32_t format);
extern void AAudioStreamBuilder_setDataCallback(AAudioStreamBuilder *bld,
                                                AAudioStream_dataCallback cb,
                                                void *user);
extern void AAudioStreamBuilder_setErrorCallback(AAudioStreamBuilder *bld,
                                                 AAudioStream_errorCallback cb,
                                                 void *user);
extern aaudio_result_t AAudioStreamBuilder_openStream(AAudioStreamBuilder *bld,
                                                      AAudioStream **out);
extern aaudio_result_t AAudioStreamBuilder_delete(AAudioStreamBuilder *bld);
extern aaudio_result_t AAudioStream_requestStart(AAudioStream *stream);
extern aaudio_result_t AAudioStream_requestStop(AAudioStream *stream);
extern aaudio_result_t AAudioStream_close(AAudioStream *stream);
extern int32_t AAudioStream_getSampleRate(AAudioStream *stream);
extern int32_t AAudioStream_getFormat(AAudioStream *stream);
extern int32_t AAudioStream_getChannelCount(AAudioStream *stream);

#define AAUDIO_DIRECTION_OUTPUT         0
#define AAUDIO_DIRECTION_INPUT          1
#define AAUDIO_UNSPECIFIED              0
#define AAUDIO_FORMAT_PCM_I16           1
#define AAUDIO_CALLBACK_RESULT_CONTINUE 0
#define AAUDIO_CALLBACK_RESULT_STOP     1

#endif /* REC_DROID_H */
