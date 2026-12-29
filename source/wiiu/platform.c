#include "platform.h"

#include <coreinit/event.h>
#include <coreinit/memdefaultheap.h>
#include <coreinit/mutex.h>
#include <coreinit/thread.h>
#include <coreinit/time.h>
#include <nn/ac.h>
#include <malloc.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

_Static_assert(sizeof(((PlatLock *)0)->work) >= sizeof(OSMutex), "PlatLock must hold an OSMutex");
_Static_assert(sizeof(PlatEvent) >= sizeof(OSEvent), "PlatEvent must hold an OSEvent");

/* OSGetTime counts from 1 January 2000; plat_time_ms from 1 January 1900,
 * 36,524 days earlier. */
#define MS_1900_TO_2000 (36524ull * 86400ull * 1000ull)

/* Whole seconds first: ticks since 2000 times a thousand is past 64 bits,
 * and wut's own conversions multiply first. */
static u64 ticks_in(OSTime ticks, u64 units_a_second)
{
    const u64 rate = OSTimerClockSpeed, t = (u64)ticks;
    return t / rate * units_a_second + t % rate * units_a_second / rate;
}

u64 plat_time_ms(void) { return ticks_in(OSGetTime(), 1000) + MS_1900_TO_2000; }
u64 plat_ticks(void) { return ticks_in(OSGetSystemTime(), PLAT_TICKS_PER_SEC); }

void plat_sleep_ns(s64 ns)
{
    if (ns > 0) OSSleepTicks(OSNanosecondsToTicks(ns));
    else OSYieldThread();
}

static OSMutex *mutex(PlatLock *lock) { return (OSMutex *)(void *)lock->work; }

/* Made on first use: 0 none, 1 being made, 2 ready. */
static void lock_ready(PlatLock *lock)
{
    if (__atomic_load_n(&lock->state, __ATOMIC_ACQUIRE) == 2) return;
    int expected = 0;
    if (__atomic_compare_exchange_n(&lock->state, &expected, 1, false, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) {
        OSInitMutex(mutex(lock));
        __atomic_store_n(&lock->state, 2, __ATOMIC_RELEASE);
        return;
    }
    while (__atomic_load_n(&lock->state, __ATOMIC_ACQUIRE) != 2) OSSleepTicks(OSMicrosecondsToTicks(10));
}

/* Init again on a lock already made (gallery.c does, on every open) leaves
 * it alone: someone may be waiting on it. */
void plat_lock_init(PlatLock *lock) { lock_ready(lock); }

void plat_lock(PlatLock *lock)
{
    lock_ready(lock);
    OSLockMutex(mutex(lock));
}

void plat_unlock(PlatLock *lock) { OSUnlockMutex(mutex(lock)); }

void plat_rlock_init(PlatRecursiveLock *lock) { lock_ready(lock); }
void plat_rlock(PlatRecursiveLock *lock) { plat_lock(lock); }
void plat_runlock(PlatRecursiveLock *lock) { plat_unlock(lock); }

static OSEvent *event_of(PlatEvent *event) { return (OSEvent *)(void *)event->work; }

void plat_event_init(PlatEvent *event, bool sticky)
{
    OSInitEvent(event_of(event), FALSE, sticky ? OS_EVENT_MODE_MANUAL : OS_EVENT_MODE_AUTO);
}

void plat_event_signal(PlatEvent *event) { OSSignalEvent(event_of(event)); }
void plat_event_clear(PlatEvent *event) { OSResetEvent(event_of(event)); }
void plat_event_wait(PlatEvent *event) { OSWaitEvent(event_of(event)); }

int plat_event_wait_timeout(PlatEvent *event, s64 timeout_ns)
{
    /* This one takes nanoseconds, unlike the rest of coreinit. */
    return OSWaitEventWithTimeout(event_of(event), timeout_ns > 0 ? timeout_ns : 0) ? 0 : 1;
}

struct PlatThreadImpl {
    OSThread thread;
    void (*entry)(void *);
    void *arg;
    void *stack;
    struct PlatThreadImpl *next;
};

/* Threads nobody joins: their memory can only go once they are off their
 * own stack, so the next thread made clears away those that have ended. */
static struct PlatThreadImpl *g_detached;
static PlatLock g_detached_lock = PLAT_LOCK_INIT;

static void free_thread(struct PlatThreadImpl *thread)
{
    free(thread->stack);
    free(thread);
}

static void reap_detached(void)
{
    plat_lock(&g_detached_lock);
    for (struct PlatThreadImpl **at = &g_detached; *at;) {
        struct PlatThreadImpl *thread = *at;
        if (!OSIsThreadTerminated(&thread->thread)) {
            at = &thread->next;
            continue;
        }
        *at = thread->next;
        OSJoinThread(&thread->thread, NULL);
        free_thread(thread);
    }
    plat_unlock(&g_detached_lock);
}

/* The Wii U's main thread runs at 16 of 0-31, lower more urgent, as the
 * 3DS's 0x30 is there: one step for one step. */
#define WIIU_MAIN_PRIORITY 16

int plat_thread_priority(void) { return 0x30; }

static int thread_main(int argc, void *argv)
{
    (void)argc;
    struct PlatThreadImpl *thread = argv;
    thread->entry(thread->arg);
    return 0;
}

PlatThread plat_thread_create(void (*entry)(void *), void *arg, size_t stack_size,
                              int priority, int core, bool detached)
{
    reap_detached();
    struct PlatThreadImpl *thread = memalign(16, sizeof(*thread));
    if (!thread) return NULL;
    memset(thread, 0, sizeof(*thread));
    thread->entry = entry;
    thread->arg = arg;
    /* The 3DS's stacks were sized for ARM; PowerPC frames are larger. */
    if (stack_size < 128 * 1024) stack_size = 128 * 1024;
    stack_size = (stack_size + 15) & ~(size_t)15;
    thread->stack = memalign(16, stack_size);
    if (!thread->stack) {
        free(thread);
        return NULL;
    }
    int wiiu_priority = WIIU_MAIN_PRIORITY + (priority - 0x30);
    if (wiiu_priority < 1) wiiu_priority = 1;
    if (wiiu_priority > 31) wiiu_priority = 31;
    /* Three cores: the app's main thread is on 1, the stream has 2 to
     * itself (as on the 3DS), and the rest share 0 and 1. A thread here runs
     * until it waits, so none of them may sit on the stream's core. */
    const OSThreadAttributes affinity = core == PLAT_CORE_MEDIA ? OS_THREAD_ATTRIB_AFFINITY_CPU2
                                      : core == PLAT_CORE_ANY ? OS_THREAD_ATTRIB_AFFINITY_CPU0
                                      : (OSThreadAttributes)(OS_THREAD_ATTRIB_AFFINITY_CPU0 | OS_THREAD_ATTRIB_AFFINITY_CPU1);
    if (!OSCreateThread(&thread->thread, thread_main, 0, (char *)thread, (u8 *)thread->stack + stack_size,
                        stack_size, wiiu_priority, affinity)) {
        free_thread(thread);
        return NULL;
    }
    OSSetThreadName(&thread->thread, "kasumi");
    if (detached) {
        plat_lock(&g_detached_lock);
        thread->next = g_detached;
        g_detached = thread;
        plat_unlock(&g_detached_lock);
    }
    OSResumeThread(&thread->thread);
    return detached ? (PlatThread)1 : thread;
}

void plat_thread_join(PlatThread thread)
{
    if (!thread || thread == (PlatThread)1) return;
    OSJoinThread(&thread->thread, NULL);
    free_thread(thread);
}

/* The system says whether there is a connection (Wi-Fi or the LAN
 * adapter), not how strong it is or its name. */
bool plat_wifi_connected(void)
{
    BOOL connected = FALSE;
    return NNResult_IsSuccess(ACIsApplicationConnected(&connected)) && connected;
}

int plat_wifi_strength(void) { return plat_wifi_connected() ? 3 : 0; }

bool plat_wifi_ssid(char *out, size_t size)
{
    if (size) out[0] = '\0';
    return false;
}

bool plat_ip_info(u32 *ip, u32 *mask, u32 *broadcast)
{
    u32 address = 0;
    if (!NNResult_IsSuccess(ACGetAssignedAddress(&address)) || !address) return false;
    /* The netmask isn't offered: a home network's. */
    if (ip) *ip = address;
    if (mask) *mask = 0xFFFFFF00u;
    if (broadcast) *broadcast = address | 0xFFu;
    return true;
}
