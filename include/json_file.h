#pragma once

#include <stdbool.h>
#include <stddef.h>

#include <jansson.h>

/* JSON files that must survive a crash or a power cut while they are being
 * saved. The new content goes to "<path>.new" first and then takes the
 * file's place. The consoles can't rename over an existing file, so for a
 * moment only the ".new" copy exists: loading looks for it too. */
bool json_file_save(const json_t *root, const char *path, size_t flags);
/* NULL when neither the file nor its ".new" copy holds valid JSON. */
json_t *json_file_load(const char *path);
bool json_file_exists(const char *path);
/* Both copies: a deleted login must not come back from the second one. */
void json_file_remove(const char *path);
