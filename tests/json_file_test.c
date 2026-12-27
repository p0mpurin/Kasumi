/* Saves cut off at each step must leave the old or the new content. */
#include "json_file.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(cond) do { if (!(cond)) { fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); exit(1); } } while (0)
#define PATH "json_file_test.json"
#define NEXT PATH ".new"

static void put(const char *path, const char *text)
{
    FILE *f = fopen(path, "wb");
    CHECK(f && fputs(text, f) >= 0);
    CHECK(fclose(f) == 0);
}

static bool there(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (f) fclose(f);
    return f != NULL;
}

static int value(void)
{
    json_t *root = json_file_load(PATH);
    const int v = root ? (int)json_integer_value(json_object_get(root, "v")) : -1;
    json_decref(root);
    return v;
}

static bool save(int v)
{
    json_t *root = json_pack("{s:i}", "v", v);
    const bool ok = json_file_save(root, PATH, JSON_COMPACT);
    json_decref(root);
    return ok;
}

int main(void)
{
    json_file_remove(PATH);
    CHECK(value() == -1);
    CHECK(save(1) && value() == 1 && !there(NEXT));
    CHECK(save(2) && value() == 2 && !there(NEXT));

    /* Cut while writing the new copy: the old file stands. */
    put(NEXT, "{\"v\":");
    CHECK(value() == 2);
    CHECK(save(3) && value() == 3);

    /* Cut between removing the old file and renaming the new one. */
    remove(PATH);
    put(NEXT, "{\"v\":4}");
    CHECK(value() == 4);
    /* The next save keeps that copy safe while it writes. */
    CHECK(save(5) && value() == 5 && !there(NEXT));

    /* A file broken by an older version, with nothing to recover. */
    put(PATH, "{\"v\":");
    CHECK(value() == -1);
    CHECK(save(6) && value() == 6);

    /* Removing leaves no copy to come back. */
    put(NEXT, "{\"v\":7}");
    json_file_remove(PATH);
    CHECK(value() == -1 && !there(PATH) && !there(NEXT));
    puts("PASS: save, cut while writing, cut before rename, broken file, remove");
    return 0;
}
