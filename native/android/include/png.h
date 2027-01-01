/* The few libpng calls the player makes, on SDL's PNG reader (android/src/png_sdl.c): the NDK has no libpng. */
#ifndef HITZ_PNG_H
#define HITZ_PNG_H
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#define PNG_IMAGE_VERSION 1
#define PNG_FORMAT_RGBA 0
#define PNG_FORMAT_BGRA 1
#define PNG_IMAGE_SIZE(im) ((size_t)(im).width * (im).height * 4)
typedef struct png_image { void *opaque; uint32_t version, width, height, format; } png_image;
int png_image_begin_read_from_file(png_image *im, const char *path);
int png_image_finish_read(png_image *im, const void *background, void *to, int row_bytes, void *colormap);
void png_image_free(png_image *im);
#define png_sig_cmp(b, at, n) memcmp((b) + (at), "\x89PNG\r\n\x1a\n", n)
#endif
