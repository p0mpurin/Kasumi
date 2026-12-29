#include "package.h"
#include "app_paths.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/statvfs.h>

/* Kasumi on the Wii U is a .wuhb on the SD card. The one running is open
 * and can't be replaced, so the updater saves the checked download next to
 * Kasumi's data and the player copies it over the old one. */
#define PACKAGE_PATH APP_DATA_DIR "/Kasumi.wuhb"

void package_init(const char *self_path) { (void)self_path; }
const char *package_file(void) { return "Kasumi.wuhb"; }
const char *package_kind(void) { return "wuhb"; }
const char *package_label(void) { return ".wuhb"; }

uint64_t package_space_free(void)
{
    struct statvfs info;
    if (statvfs(APP_ROOT_DIR, &info) != 0) return UINT64_MAX;
    return (uint64_t)info.f_bavail * info.f_frsize;
}

static PackageResult failed(char *error, size_t error_size, const char *format, ...)
    __attribute__((format(printf, 3, 4)));
static PackageResult failed(char *error, size_t error_size, const char *format, ...)
{
    va_list args;
    va_start(args, format);
    vsnprintf(error, error_size, format, args);
    va_end(args);
    return PACKAGE_FAILED;
}

PackageResult package_install(const unsigned char *data, size_t size, void (*progress)(unsigned permille),
                              char *error, size_t error_size)
{
    mkdir(APP_DATA_DIR, 0777);
    FILE *f = fopen(PACKAGE_PATH ".part", "wb");
    if (!f) return failed(error, error_size, "Could not write to the SD card");
    const bool written = fwrite(data, 1, size, f) == size;
    if (fclose(f) != 0 || !written) {
        remove(PACKAGE_PATH ".part");
        return failed(error, error_size, "SD card write failed");
    }
    remove(PACKAGE_PATH);
    if (rename(PACKAGE_PATH ".part", PACKAGE_PATH) != 0) return failed(error, error_size, "Could not save the update");
    progress(1000);
    /* Not installed yet: the message says where it is. */
    return failed(error, error_size, "Saved sd:/kasumi/Kasumi.wuhb: copy it over the one in wiiu/apps");
}

bool package_can_relaunch(void) { return false; }
void package_relaunch(void) {}
