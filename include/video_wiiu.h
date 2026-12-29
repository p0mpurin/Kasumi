#pragma once

/* The Wii U side of mvd_video.h: decoded frames stay in the decoder's own
 * format (NV12) and the GPU turns them into colours while drawing. */

#include "gfx_wiiu.h"

/* Makes the frame buffers (at start-up, while memory is whole). */
bool video_wiiu_prepare(void);
/* The newest decoded frame; false before the first. *fresh is true when it
 * is new since the last call; *width x *height is the picture inside the
 * coded frame. It stays untouched until two newer ones have been taken. */
bool video_wiiu_take_frame(GfxVideo *frame, bool *fresh, unsigned *width, unsigned *height);
/* Saves the frame last taken as a screenshot. */
bool video_wiiu_screenshot(void);
