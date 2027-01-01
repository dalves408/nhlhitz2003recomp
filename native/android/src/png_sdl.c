#include <SDL3/SDL.h>
#include "png.h"

int png_image_begin_read_from_file(png_image *im, const char *path)
{
    SDL_Surface *s = SDL_LoadPNG(path);
    if (!s) return 0;
    im->opaque = s; im->width = (uint32_t)s->w; im->height = (uint32_t)s->h;
    return 1;
}

int png_image_finish_read(png_image *im, const void *background, void *to, int row_bytes, void *colormap)
{
    SDL_Surface *s = im->opaque;
    int ok = s && SDL_ConvertPixels(s->w, s->h, s->format, s->pixels, s->pitch,
        im->format == PNG_FORMAT_BGRA ? SDL_PIXELFORMAT_BGRA32 : SDL_PIXELFORMAT_RGBA32, to, s->w * 4);
    (void)background; (void)row_bytes; (void)colormap;
    png_image_free(im);
    return ok;
}

void png_image_free(png_image *im) { SDL_DestroySurface(im->opaque); im->opaque = NULL; }
