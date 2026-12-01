/* Surfaces of 32-bit pixels, four bytes each, rows packed one after the
 * other, and the tile operations a screen sharing codec needs: which
 * tiles of two surfaces differ, and the rows of a run of tiles read out
 * or written in.
 *
 * Every call returns 0 on success and 1 when an argument does not fit
 * the surface. */

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "foundation/library.h"

typedef struct {
    uint32_t width;
    uint32_t height;
    uint8_t *pix;
} pixels_surface;

uint8_t *pixels_buffer(uint64_t size) {
    return fdn_alloc(size > 0 ? (size_t)size : 1);
}

void pixels_release(uint8_t *buffer) {
    fdn_dealloc(buffer);
}

static pixels_surface *surface_of(uint64_t handle) {
    return (pixels_surface *)(uintptr_t)handle;
}

int32_t pixels_new(uint32_t width, uint32_t height, uint64_t *handle) {
    if (width == 0 || height == 0 || width > 65535 || height > 65535) {
        return 1;
    }
    pixels_surface *surface = fdn_alloc(sizeof(pixels_surface));
    if (surface == NULL) {
        return 1;
    }
    size_t size = (size_t)width * height * 4;
    surface->pix = fdn_alloc(size);
    if (surface->pix == NULL) {
        fdn_dealloc(surface);
        return 1;
    }
    memset(surface->pix, 0, size);
    surface->width = width;
    surface->height = height;
    *handle = (uint64_t)(uintptr_t)surface;
    return 0;
}

void pixels_free(uint64_t handle) {
    pixels_surface *surface = surface_of(handle);
    if (surface == NULL) {
        return;
    }
    fdn_dealloc(surface->pix);
    fdn_dealloc(surface);
}

/* Copies an image of the surface's size whose rows lie `stride` bytes
 * apart; `size` is how many bytes `source` holds. */
int32_t pixels_load(uint64_t handle, const uint8_t *source, uint64_t stride,
                    uint64_t size) {
    pixels_surface *surface = surface_of(handle);
    uint64_t row = (uint64_t)surface->width * 4;
    if (stride < row || size < stride * (surface->height - 1) + row) {
        return 1;
    }
    for (uint32_t y = 0; y < surface->height; y++) {
        memcpy(surface->pix + (size_t)y * row, source + (size_t)y * stride, row);
    }
    return 0;
}

int32_t pixels_copy(uint64_t to, uint64_t from) {
    pixels_surface *target = surface_of(to);
    pixels_surface *source = surface_of(from);
    if (target->width != source->width || target->height != source->height) {
        return 1;
    }
    memcpy(target->pix, source->pix, (size_t)target->width * target->height * 4);
    return 0;
}

void pixels_read(uint64_t handle, uint8_t *out) {
    pixels_surface *surface = surface_of(handle);
    memcpy(out, surface->pix, (size_t)surface->width * surface->height * 4);
}

static int tile_differs(const pixels_surface *a, const pixels_surface *b,
                        uint32_t x0, uint32_t y0, uint32_t x1, uint32_t y1) {
    size_t row = (size_t)a->width * 4;
    for (uint32_t y = y0; y < y1; y++) {
        size_t at = (size_t)y * row + (size_t)x0 * 4;
        if (memcmp(a->pix + at, b->pix + at, (size_t)(x1 - x0) * 4) != 0) {
            return 1;
        }
    }
    return 0;
}

/* Writes the coordinates of the tiles, `tile` pixels square, in which two
 * surfaces of the same size differ, row by row, each as a big-endian
 * 16-bit x then y, into `out`, which holds room for every tile; `count`
 * says how many. With `all` set every tile is listed. */
int32_t pixels_changed(uint64_t current, uint64_t previous, uint32_t tile,
                       int32_t all, uint8_t *out, uint64_t *count) {
    pixels_surface *a = surface_of(current);
    pixels_surface *b = surface_of(previous);
    if (tile == 0 || a->width != b->width || a->height != b->height) {
        return 1;
    }
    uint64_t found = 0;
    for (uint32_t ty = 0; (uint64_t)ty * tile < a->height; ty++) {
        for (uint32_t tx = 0; (uint64_t)tx * tile < a->width; tx++) {
            uint32_t x0 = tx * tile;
            uint32_t y0 = ty * tile;
            uint32_t x1 = x0 + tile < a->width ? x0 + tile : a->width;
            uint32_t y1 = y0 + tile < a->height ? y0 + tile : a->height;
            if (!all && !tile_differs(a, b, x0, y0, x1, y1)) {
                continue;
            }
            uint8_t *at = out + found * 4;
            at[0] = (uint8_t)(tx >> 8);
            at[1] = (uint8_t)tx;
            at[2] = (uint8_t)(ty >> 8);
            at[3] = (uint8_t)ty;
            found++;
        }
    }
    *count = found;
    return 0;
}

static uint32_t coordinate(const uint8_t *at) {
    return ((uint32_t)at[0] << 8) | at[1];
}

/* Counts the bytes the rows of tiles `from` to `to` of a list hold. */
int32_t pixels_tile_bytes(uint64_t handle, uint32_t tile, const uint8_t *tiles,
                          uint64_t from, uint64_t to, uint64_t *size) {
    pixels_surface *surface = surface_of(handle);
    uint64_t total = 0;
    for (uint64_t index = from; index < to; index++) {
        uint32_t x0 = coordinate(tiles + index * 4) * tile;
        uint32_t y0 = coordinate(tiles + index * 4 + 2) * tile;
        if (x0 >= surface->width || y0 >= surface->height) {
            return 1;
        }
        uint32_t x1 = x0 + tile < surface->width ? x0 + tile : surface->width;
        uint32_t y1 = y0 + tile < surface->height ? y0 + tile : surface->height;
        total += (uint64_t)(x1 - x0) * 4 * (y1 - y0);
    }
    *size = total;
    return 0;
}

/* Reads out, or with `put` set writes in, the rows of tiles `from` to
 * `to`, tile after tile and row after row; `data` holds what
 * pixels_tile_bytes counted. */
int32_t pixels_tile_rows(uint64_t handle, uint32_t tile, const uint8_t *tiles,
                         uint64_t from, uint64_t to, uint8_t *data, int32_t put) {
    pixels_surface *surface = surface_of(handle);
    size_t row = (size_t)surface->width * 4;
    size_t done = 0;
    for (uint64_t index = from; index < to; index++) {
        uint32_t x0 = coordinate(tiles + index * 4) * tile;
        uint32_t y0 = coordinate(tiles + index * 4 + 2) * tile;
        if (x0 >= surface->width || y0 >= surface->height) {
            return 1;
        }
        uint32_t x1 = x0 + tile < surface->width ? x0 + tile : surface->width;
        uint32_t y1 = y0 + tile < surface->height ? y0 + tile : surface->height;
        size_t width = (size_t)(x1 - x0) * 4;
        for (uint32_t y = y0; y < y1; y++) {
            uint8_t *at = surface->pix + (size_t)y * row + (size_t)x0 * 4;
            if (put) {
                memcpy(at, data + done, width);
            } else {
                memcpy(data + done, at, width);
            }
            done += width;
        }
    }
    return 0;
}

/* Fills a rectangle, cut to the surface, with one pixel value stored
 * little-endian. */
void pixels_fill(uint64_t handle, int64_t x0, int64_t y0, int64_t w, int64_t h,
                 uint32_t color) {
    pixels_surface *surface = surface_of(handle);
    int64_t left = x0 < 0 ? 0 : x0;
    int64_t top = y0 < 0 ? 0 : y0;
    int64_t right = x0 + w;
    int64_t bottom = y0 + h;
    uint8_t value[4] = {(uint8_t)color, (uint8_t)(color >> 8),
                        (uint8_t)(color >> 16), (uint8_t)(color >> 24)};
    if (right > (int64_t)surface->width) {
        right = surface->width;
    }
    if (bottom > (int64_t)surface->height) {
        bottom = surface->height;
    }
    for (int64_t y = top; y < bottom; y++) {
        uint8_t *row = surface->pix + (size_t)y * surface->width * 4;
        for (int64_t x = left; x < right; x++) {
            memcpy(row + x * 4, value, 4);
        }
    }
}

void pixels_clear(uint64_t handle) {
    pixels_surface *surface = surface_of(handle);
    memset(surface->pix, 0, (size_t)surface->width * surface->height * 4);
}

/* Draws an image of `width` by `height` pixels, packed rows, into the
 * rectangle at `x`, `y` of `fit_w` by `fit_h`: copied as it is when the
 * sizes match, otherwise each pixel takes the nearest source pixel. */
int32_t pixels_draw(uint64_t handle, const uint8_t *source, uint64_t size,
                    uint32_t width, uint32_t height, uint32_t x, uint32_t y,
                    uint32_t fit_w, uint32_t fit_h) {
    pixels_surface *surface = surface_of(handle);
    uint64_t row = (uint64_t)width * 4;
    if (width == 0 || height == 0 || size < row * height ||
        (uint64_t)x + fit_w > surface->width ||
        (uint64_t)y + fit_h > surface->height) {
        return 1;
    }
    uint64_t stride = (uint64_t)surface->width * 4;
    if (fit_w == width && fit_h == height) {
        for (uint32_t line = 0; line < height; line++) {
            memcpy(surface->pix + (y + line) * stride + (uint64_t)x * 4,
                   source + line * row, row);
        }
        return 0;
    }
    for (uint32_t line = 0; line < fit_h; line++) {
        uint64_t from = (uint64_t)line * height / fit_h;
        uint8_t *to = surface->pix + (y + line) * stride + (uint64_t)x * 4;
        const uint8_t *picked = source + from * row;
        for (uint32_t column = 0; column < fit_w; column++) {
            uint64_t across = (uint64_t)column * width / fit_w;
            memcpy(to + (uint64_t)column * 4, picked + across * 4, 4);
        }
    }
    return 0;
}

/* Writes the rows `stride` bytes apart, the bytes between rows zero. */
int32_t pixels_strided(uint64_t handle, uint8_t *out, uint64_t stride) {
    pixels_surface *surface = surface_of(handle);
    uint64_t row = (uint64_t)surface->width * 4;
    if (stride < row) {
        return 1;
    }
    memset(out, 0, (size_t)(stride * surface->height));
    for (uint32_t y = 0; y < surface->height; y++) {
        memcpy(out + (size_t)y * stride, surface->pix + (size_t)y * row, row);
    }
    return 0;
}

/* Swaps the first and third byte of every pixel of `height` rows of
 * `width` pixels lying `stride` bytes apart; the bytes after each row
 * are left as they are. */
int32_t pixels_swap_red_blue(uint8_t *data, uint64_t size, uint32_t width,
                             uint32_t height, uint64_t stride) {
    uint64_t row = (uint64_t)width * 4;
    if (stride < row || (height > 0 && (height - 1) * stride + row > size)) {
        return 1;
    }
    for (uint32_t y = 0; y < height; y++) {
        uint8_t *at = data + (size_t)y * stride;
        for (uint32_t x = 0; x < width; x++, at += 4) {
            uint8_t first = at[0];
            at[0] = at[2];
            at[2] = first;
        }
    }
    return 0;
}

/* Copies the rectangle at `x`, `y` of `width` by `height` pixels out of
 * rows lying `stride` bytes apart into rows with no gap. */
int32_t pixels_crop(const uint8_t *data, uint64_t size, uint64_t stride,
                    uint32_t x, uint32_t y, uint32_t width, uint32_t height,
                    uint8_t *out) {
    uint64_t row = (uint64_t)width * 4;
    uint64_t left = (uint64_t)x * 4;
    if (left + row > stride) {
        return 1;
    }
    if (height > 0 && ((uint64_t)y + height - 1) * stride + left + row > size) {
        return 1;
    }
    for (uint32_t line = 0; line < height; line++) {
        memcpy(out + (size_t)line * row,
               data + ((size_t)y + line) * stride + left, row);
    }
    return 0;
}
