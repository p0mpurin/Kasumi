#pragma once

#include <stdbool.h>
#include <stddef.h>

/* Random bytes for keys and tokens (source/wiiu/random.c). */
bool wiiu_random(void *out, size_t size);
