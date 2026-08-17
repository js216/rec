/* Link-time stub for the device's bionic libc.so. Only the symbol names and
 * the soname matter: the dynamic linker binds the real functions on-device.
 * The rec_ definitions emit the real libc symbol names via their asm labels
 * (declared in droid.h), so nothing here collides with compiler builtins. */
#include "droid.h"

#include <stddef.h>

void *rec_memset(void *dest, int ch, size_t n)
{
   (void)ch;
   (void)n;
   return dest;
}

void *rec_memcpy(void *dest, const void *src, size_t n)
{
   (void)src;
   (void)n;
   return dest;
}

int rec_pipe2(int fds[2], int flags)
{
   (void)fds;
   (void)flags;
   return 0;
}

int rec_close(int fd)
{
   (void)fd;
   return 0;
}

long rec_read(int fd, void *buf, size_t n)
{
   (void)fd;
   (void)buf;
   (void)n;
   return 0;
}

long rec_write(int fd, const void *buf, size_t n)
{
   (void)fd;
   (void)buf;
   (void)n;
   return 0;
}

int rec_clock_gettime(int clock_id, rec_timespec *ts)
{
   (void)clock_id;
   (void)ts;
   return 0;
}

int rec_timerfd_create(int clock_id, int flags)
{
   (void)clock_id;
   (void)flags;
   return 0;
}

int rec_timerfd_settime(int fd, int flags, const rec_itimerspec *value,
                        rec_itimerspec *old)
{
   (void)fd;
   (void)flags;
   (void)value;
   (void)old;
   return 0;
}
