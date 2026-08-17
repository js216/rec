/* gen_icon -- build-time tool (runs on the host, not on Android).
 * Two products from one glyph, the app's 5x7 font 'R', crude and pixelated:
 *
 *   gen_icon <out.png>            adaptive-icon FOREGROUND layer, 144x144:
 *                                 white R on a transparent canvas. The solid
 *                                 red background is a separate color-drawable
 *                                 layer (see the icon.xml rule in the
 *                                 Makefile), so the launcher masks red edge to
 *                                 edge -- no white areas besides the R.
 *   gen_icon --store <out.png>    Play Console listing icon, 512x512: the same
 *                                 R on the same red, flattened into one opaque
 *                                 square. Play applies its own corner mask, so
 *                                 the art is full-bleed.
 *
 * Either way the glyph sits inside the adaptive-icon safe zone (center ~60%),
 * which also keeps it clear of Play's rounding. */

#include "pngw.h"

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static const uint8_t r_glyph[7] = {0x1E, 0x11, 0x11, 0x1E, 0x14, 0x12, 0x11};

#define GLYPH_W 5
#define GLYPH_H 7

/* R in the low byte, alpha in the high byte -- pngw's pixel order */
#define RGBA(r, g, b, a)                                                       \
   (((uint32_t)(a) << 24U) | ((uint32_t)(b) << 16U) | ((uint32_t)(g) << 8U) |  \
    (uint32_t)(r))

#define COL_R    RGBA(235, 235, 235, 255) /* the glyph, in both products */
#define COL_RED  RGBA(220, 40, 40, 255)   /* keep in sync with icon_bg.xml */
#define COL_NONE 0U                       /* transparent */

#define LAUNCH_SIDE 144
#define LAUNCH_CELL 10 /* one font pixel = 10x10 icon pixels */
#define STORE_SIDE  512
#define STORE_CELL  36
#define MAX_SIDE    STORE_SIDE

static uint32_t pixels[(size_t)MAX_SIDE * MAX_SIDE];

/* centers the glyph in a square canvas, one font pixel per cell x cell block */
static void draw_glyph(int side, int cell, uint32_t bg, uint32_t fg)
{
   const int gx = (side - (GLYPH_W * cell)) / 2;
   const int gy = (side - (GLYPH_H * cell)) / 2;
   for (int y = 0; y < side; y++) {
      for (int x = 0; x < side; x++) {
         const int cx = (x - gx) / cell;
         const int cy = (y - gy) / cell;
         const int on = x >= gx && y >= gy && cx < GLYPH_W && cy < GLYPH_H &&
                        ((unsigned)r_glyph[cy] & (0x10U >> (unsigned)cx)) != 0U;
         pixels[((size_t)y * (size_t)side) + (size_t)x] = on ? fg : bg;
      }
   }
}

int main(int argc, char **argv)
{
   const int store = argc == 3 && strcmp(argv[1], "--store") == 0;
   const char *out = NULL;
   if (store)
      out = argv[2];
   else if (argc == 2)
      out = argv[1];
   if (out == NULL) {
      (void)fprintf(stderr, "usage: gen_icon [--store] <output.png>\n");
      return 1;
   }
   if (store) {
      draw_glyph(STORE_SIDE, STORE_CELL, COL_RED, COL_R);
      pngw_write(out, pixels, STORE_SIDE, STORE_SIDE);
   } else {
      draw_glyph(LAUNCH_SIDE, LAUNCH_CELL, COL_NONE, COL_R);
      pngw_write(out, pixels, LAUNCH_SIDE, LAUNCH_SIDE);
   }
   return 0;
}
