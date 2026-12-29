#pragma once

/* What source/wiiu draws with: coloured, textured triangles on GX2. The
 * frame is recorded once, in the 960x544 pixels screens.c lays out in, and
 * replayed on the TV and on the GamePad at each one's own resolution. UI
 * thread only. */

#include "platform.h"

#define GFX_WIDTH 960.0f
#define GFX_HEIGHT 544.0f

typedef struct GfxTexture GfxTexture;

bool gfx_init(void);
void gfx_exit(void);

/* TV pixels to one of ours: 1.33 at 720p, 2 at 1080p. */
float gfx_sharpness(void);

/* An empty texture. rgba: four bytes a pixel, R first; otherwise one byte of
 * coverage, drawn as white with that alpha. NULL when out of memory. */
GfxTexture *gfx_texture_create(unsigned width, unsigned height, bool rgba);
void gfx_texture_free(GfxTexture *texture);
/* Its pixels, for the CPU; stride in bytes. Between frames only, and
 * gfx_texture_changed once written. */
u8 *gfx_texture_pixels(GfxTexture *texture, unsigned *stride);
void gfx_texture_changed(GfxTexture *texture);
unsigned gfx_texture_width(const GfxTexture *texture);
unsigned gfx_texture_height(const GfxTexture *texture);
/* The picture repeats outside its edges. */
void gfx_texture_repeat(GfxTexture *texture);

/* color is UI_RGBA's (red in the low byte). */
typedef struct {
    float x, y, u, v;
    u32 color;
} GfxVertex;

void gfx_begin(void);
/* Everything outside is cut off from now on; pixels, right and bottom
 * excluded. */
void gfx_clip(int left, int top, int right, int bottom);
/* Triangles, three vertices each; u and v run 0..1. */
void gfx_triangles(const GfxTexture *texture, const GfxVertex *vertices, unsigned count);
/* Corners: top left, top right, bottom left, bottom right. */
void gfx_quad(const GfxTexture *texture, const GfxVertex corners[4]);

/* A decoded video frame: NV12, as the H.264 decoder leaves it. */
typedef struct {
    const u8 *luma, *chroma;
    unsigned width, height; /* the coded picture */
    unsigned stride;        /* bytes a row, both planes */
    bool bt709, full_range;
} GfxVideo;
/* The part (u0, v0)-(u1, v1) of the frame at x, y, w x h. One a frame. */
void gfx_video(const GfxVideo *video, float x, float y, float w, float h, float u0, float v0, float u1, float v1);

/* Draws what was recorded on both screens, waits for the GPU and shows it. */
void gfx_end(void);
/* Between the two: something else (the system keyboard) draws over it. */
void gfx_end_with(void (*draw_tv)(void), void (*draw_gamepad)(void));
