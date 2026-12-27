#include "json_file.h"

#include <stdio.h>
#include <sys/stat.h>

enum { JSON_PATH_MAX = 128 };

static bool new_path(char out[JSON_PATH_MAX], const char *path)
{
    const int length = snprintf(out, JSON_PATH_MAX, "%s.new", path);
    return length > 0 && length < JSON_PATH_MAX;
}

static bool exists(const char *path)
{
    struct stat info;
    return stat(path, &info) == 0;
}

static json_t *load_one(const char *path)
{
    json_error_t error;
    return json_load_file(path, 0, &error);
}

bool json_file_save(const json_t *root, const char *path, size_t flags)
{
    char next[JSON_PATH_MAX];
    if (!root || !new_path(next, path)) return false;
    /* A cut during the last save left only the ".new" copy: put it in place
     * before writing over it. */
    if (!exists(path) && exists(next)) {
        json_t *kept = load_one(next);
        if (kept && rename(next, path) != 0) {
            json_decref(kept);
            return false;
        }
        json_decref(kept);
    }
    FILE *file = fopen(next, "wb");
    if (!file) return false;
    bool ok = json_dumpf(root, file, flags) == 0;
    /* A full card can show up only when the last bytes go out. */
    ok = fflush(file) == 0 && ok;
    ok = fclose(file) == 0 && ok;
    if (!ok) {
        remove(next);
        return false;
    }
    /* If the rename fails, the ".new" copy stays: loading finds it. */
    remove(path);
    return rename(next, path) == 0;
}

json_t *json_file_load(const char *path)
{
    json_t *root = load_one(path);
    if (root) return root;
    char next[JSON_PATH_MAX];
    if (!new_path(next, path) || !exists(next)) return NULL;
    root = load_one(next);
    /* Another thread may have finished saving in between. */
    return root ? root : load_one(path);
}

bool json_file_exists(const char *path)
{
    char next[JSON_PATH_MAX];
    return exists(path) || (new_path(next, path) && exists(next));
}

void json_file_remove(const char *path)
{
    char next[JSON_PATH_MAX];
    if (new_path(next, path)) remove(next);
    remove(path);
}
