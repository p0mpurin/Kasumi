#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

bool h264_sps_dimensions(const uint8_t *annex_b, size_t size,
                         unsigned *width, unsigned *height,
                         unsigned *profile, unsigned *level, unsigned *refs,
                         uint32_t *signature);

/* How the colours are coded: H.264's matrix_coefficients (1 BT.709, 5 or 6
 * BT.601, 2 not said) and whether black is 0 rather than 16. False without
 * an SPS in the data. */
bool h264_sps_colours(const uint8_t *annex_b, size_t size,
                      unsigned *matrix, bool *full_range);
