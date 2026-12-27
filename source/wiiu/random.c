#include "random_wiiu.h"
#include "platform.h"

#include <coreinit/cache.h>
#include <coreinit/ios.h>
#include <coreinit/systeminfo.h>
#include <coreinit/time.h>
#include <string.h>

/* The portlibs' headers, not the transport's: this uses curl's mbedTLS. */
#include <mbedtls/sha256.h>

/* The Wii U gives apps no hardware random source, and the entropy in the
 * portlibs' mbedTLS is srand() from the clock: 32 guessable bits behind every
 * TLS key. Here it is timing noise instead. Each sample times a request to
 * the IOSU (a separate ARM processor on its own clock and schedule) with the
 * 62 MHz time base; how long the round trip takes varies by many ticks. 256
 * of them are hashed into a pool before first use and 32 more at every call,
 * so even one unpredictable bit a sample fills the 256-bit pool. */

#define FIRST_SAMPLES 256
#define MORE_SAMPLES 32

static PlatLock g_lock = PLAT_LOCK_INIT;
static unsigned char g_pool[32];
static u64 g_counter;
static bool g_seeded;

static u32 sample(void)
{
    const u32 start = OSGetSystemTick();
    /* No such device: the IOSU looks, refuses and answers. */
    const IOSHandle handle = IOS_Open("/dev/kasumi", IOS_OPEN_READ);
    if (handle >= 0) IOS_Close(handle);
    return ((u32)OSGetSystemTick() - start) ^ ((u32)OSGetSystemTick() << 16);
}

static void hash(const void *a, size_t a_size, const void *b, size_t b_size, unsigned char out[32])
{
    mbedtls_sha256_context sha;
    mbedtls_sha256_init(&sha);
    mbedtls_sha256_starts_ret(&sha, 0);
    mbedtls_sha256_update_ret(&sha, a, a_size);
    mbedtls_sha256_update_ret(&sha, b, b_size);
    mbedtls_sha256_finish_ret(&sha, out);
    mbedtls_sha256_free(&sha);
}

static void stir(unsigned count)
{
    u32 samples[FIRST_SAMPLES + 4];
    for (unsigned i = 0; i < count; ++i) samples[i] = sample();
    const u64 now = (u64)OSGetTime(), up = (u64)OSGetSystemTime();
    memcpy(samples + count, &now, sizeof(now));
    memcpy(samples + count + 2, &up, sizeof(up));
    hash(g_pool, sizeof(g_pool), samples, (count + 4) * sizeof(samples[0]), g_pool);
}

bool wiiu_random(void *out, size_t size)
{
    unsigned char *p = out;
    plat_lock(&g_lock);
    stir(g_seeded ? MORE_SAMPLES : FIRST_SAMPLES);
    g_seeded = true;
    while (size) {
        /* Output blocks never reveal the pool: each is a hash of it. */
        unsigned char block[32];
        ++g_counter;
        hash(g_pool, sizeof(g_pool), &g_counter, sizeof(g_counter), block);
        const size_t n = size < sizeof(block) ? size : sizeof(block);
        memcpy(p, block, n);
        p += n;
        size -= n;
    }
    /* And the pool moves on, so an old one can't be worked out later. */
    hash(g_pool, sizeof(g_pool), "next", 4, g_pool);
    plat_unlock(&g_lock);
    return true;
}

bool plat_random_bytes(void *out, size_t size) { return wiiu_random(out, size); }

/* Both copies of mbedTLS (curl's and the transport's) take their entropy
 * here: tools/build-transport-wiiu.sh makes the portlibs' own weak. */
int mbedtls_hardware_poll(void *data, unsigned char *output, size_t len, size_t *olen);
int mbedtls_hardware_poll(void *data, unsigned char *output, size_t len, size_t *olen)
{
    (void)data;
    wiiu_random(output, len);
    *olen = len;
    return 0;
}
