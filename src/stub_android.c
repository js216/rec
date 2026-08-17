/* Link-time stub for the device's libandroid.so (see stub_c.c). */
#include "droid.h"

#include <stddef.h>
#include <stdint.h>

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

int32_t ANativeWindow_setBuffersGeometry(ANativeWindow *win, int32_t width,
                                         int32_t height, int32_t format)
{
   (void)win;
   (void)width;
   (void)height;
   (void)format;
   return 0;
}

int32_t ANativeWindow_lock(ANativeWindow *win, ANativeWindow_Buffer *buf,
                           ARect *dirty)
{
   (void)win;
   (void)buf;
   (void)dirty;
   return -1;
}

int32_t ANativeWindow_unlockAndPost(ANativeWindow *win)
{
   (void)win;
   return 0;
}

int32_t ANativeWindow_getWidth(ANativeWindow *win)
{
   (void)win;
   return 0;
}

int32_t ANativeWindow_getHeight(ANativeWindow *win)
{
   (void)win;
   return 0;
}

void ANativeActivity_setWindowFlags(ANativeActivity *act, uint32_t add_flags,
                                    uint32_t remove_flags)
{
   (void)act;
   (void)add_flags;
   (void)remove_flags;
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
