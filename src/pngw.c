#include "pngw.h"

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint32_t crc_table[256];
static int crc_ready;

static void crc_init(void)
{
   for (uint32_t n = 0; n < 256; n++) {
      uint32_t c = n;
      for (int k = 0; k < 8; k++)
         c = (c & 1U) != 0U ? 0xEDB88320U ^ (c >> 1U) : c >> 1U;
      crc_table[n] = c;
   }
   crc_ready = 1;
}

static uint32_t crc32_of(const uint8_t *p, size_t n, uint32_t crc)
{
   crc = ~crc;
   while (n-- > 0) {
      crc = crc_table[(crc ^ (uint32_t)*p) & 0xFFU] ^ (crc >> 8U);
      p++;
   }
   return ~crc;
}

static uint32_t adler32_of(const uint8_t *p, size_t n)
{
   uint32_t a = 1;
   uint32_t b = 0;
   while (n-- > 0) {
      a = (a + (uint32_t)*p) % 65521U;
      b = (b + a) % 65521U;
      p++;
   }
   return (b << 16U) | a;
}

static void be32(uint8_t *p, uint32_t v)
{
   p[0] = (uint8_t)(v >> 24U);
   p[1] = (uint8_t)(v >> 16U);
   p[2] = (uint8_t)(v >> 8U);
   p[3] = (uint8_t)v;
}

static void die(const char *what)
{
   perror(what);
   exit(1);
}

static void put(FILE *f, const uint8_t *data, size_t n)
{
   if (n != 0 && fwrite(data, 1, n, f) != n)
      die("fwrite");
}

static void chunk(FILE *f, const char *type, const uint8_t *data, uint32_t len)
{
   uint8_t hdr[8]  = {0};
   uint8_t tail[4] = {0};
   be32(hdr, len);
   memcpy(hdr + 4, type, 4);
   put(f, hdr, sizeof hdr);
   put(f, data, len);
   uint32_t crc = crc32_of((const uint8_t *)type, 4, 0);
   crc          = crc32_of(data, len, crc);
   be32(tail, crc);
   put(f, tail, sizeof tail);
}

void pngw_write(const char *path, const uint32_t *rgbx, int width, int height)
{
   if (crc_ready == 0)
      crc_init();
   if (width < 1 || height < 1 || width > 8192 || height > 8192) {
      (void)fprintf(stderr, "pngw: bad size %dx%d\n", width, height);
      exit(1);
   }
   const size_t row     = 1 + ((size_t)width * 4); /* filter byte + RGBA */
   const size_t raw_len = (size_t)height * row;
   const size_t blocks  = (raw_len / 65535) + 1;
   uint8_t *const raw   = malloc(raw_len);
   uint8_t *const idat  = malloc(raw_len + 6 + (5 * blocks));
   if (raw == NULL || idat == NULL)
      die("malloc");

   for (int y = 0; y < height; y++) {
      uint8_t *const out = raw + ((size_t)y * row);
      out[0]             = 0; /* filter: none */
      for (int x = 0; x < width; x++) {
         const uint32_t p  = rgbx[((size_t)y * (size_t)width) + (size_t)x];
         uint8_t *const px = out + 1 + ((size_t)x * 4);
         px[0]             = (uint8_t)(p & 0xFFU);
         px[1]             = (uint8_t)((p >> 8U) & 0xFFU);
         px[2]             = (uint8_t)((p >> 16U) & 0xFFU);
         px[3]             = (uint8_t)((p >> 24U) & 0xFFU);
      }
   }

   /* zlib stream: header + stored deflate blocks + adler32 */
   size_t n    = 0;
   size_t todo = raw_len;
   size_t off  = 0;
   idat[n++]   = 0x78;
   idat[n++]   = 0x01;
   while (todo > 0) {
      const uint32_t blk = todo > 65535 ? 65535U : (uint32_t)todo;
      idat[n++]          = todo - blk == 0 ? 1 : 0; /* BFINAL, BTYPE=00 */
      idat[n++]          = (uint8_t)(blk & 0xFFU);
      idat[n++]          = (uint8_t)(blk >> 8U);
      idat[n++]          = (uint8_t)(~blk & 0xFFU);
      idat[n++]          = (uint8_t)((~blk >> 8U) & 0xFFU);
      memcpy(idat + n, raw + off, blk);
      n += blk;
      off += blk;
      todo -= blk;
   }
   be32(idat + n, adler32_of(raw, raw_len));
   n += 4;

   FILE *const f = fopen(path, "wb");
   if (f == NULL)
      die(path);
   static const uint8_t sig[8] = {137, 'P', 'N', 'G', 13, 10, 26, 10};
   put(f, sig, sizeof sig);
   uint8_t ihdr[13] = {0};
   be32(ihdr, (uint32_t)width);
   be32(ihdr + 4, (uint32_t)height);
   ihdr[8]  = 8; /* bit depth */
   ihdr[9]  = 6; /* color type RGBA */
   ihdr[10] = 0;
   ihdr[11] = 0;
   ihdr[12] = 0;
   chunk(f, "IHDR", ihdr, sizeof ihdr);
   chunk(f, "IDAT", idat, (uint32_t)n);
   chunk(f, "IEND", NULL, 0);
   if (fclose(f) != 0)
      die("fclose");
   free(raw);
   free(idat);
}
