/* pngw.h -- minimal PNG writer for host-side tools (icon generator, offline
 * render harness). Stored-deflate zlib stream, own CRC32/Adler32, no
 * libraries. Pixels are 32-bit RGBA with R in the low byte and alpha in the
 * high byte, matching the app's window format (which always writes alpha
 * 0xFF). Exits with a message on any I/O failure. */
#ifndef REC_PNGW_H
#define REC_PNGW_H

#include <stdint.h>

void pngw_write(const char *path, const uint32_t *rgbx, int width, int height);

#endif /* REC_PNGW_H */
