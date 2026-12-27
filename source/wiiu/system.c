#include "platform.h"
#include "input_wiiu.h"
#include "system_wiiu.h"

#include <coreinit/energysaver.h>
#include <coreinit/memexpheap.h>
#include <nn/ac.h>
#include <proc_ui/procui.h>
#include <sysapp/launch.h>
#include <whb/proc.h>
#include <whb/sdcard.h>

static void (*g_system_handler)(PlatSystemEvent event);
static bool g_sleep_allowed = true;

static bool g_running = true;

bool system_wiiu_start(void)
{
    WHBProcInit();
    /* Without a card Kasumi still runs; it just can't keep anything. */
    WHBMountSdCard();
    return true;
}

void system_wiiu_leave(void)
{
    if (!g_running) return;
    SYSLaunchMenu();
    while (WHBProcIsRunning()) {}
    g_running = false;
}

void system_wiiu_stop(void)
{
    WHBUnmountSdCard();
    WHBProcShutdown();
}

static u32 on_acquire(void *context)
{
    (void)context;
    if (g_system_handler) g_system_handler(PLAT_SYS_RESTORE);
    return 0;
}

static u32 on_release(void *context)
{
    (void)context;
    if (g_system_handler) g_system_handler(PLAT_SYS_SUSPEND);
    return 0;
}

bool plat_services_init(char *error, size_t error_size)
{
    /* wut brings the sockets up before main() and starts connecting; wait
     * for that here so the first request finds a network. No connection is
     * not a failure: Kasumi says so itself. */
    (void)error; (void)error_size;
    ACConnect();
    ProcUIRegisterCallback(PROCUI_CALLBACK_ACQUIRE, on_acquire, NULL, 200);
    ProcUIRegisterCallback(PROCUI_CALLBACK_RELEASE, on_release, NULL, 200);
    return true;
}

void plat_services_exit(void) { g_system_handler = NULL; }

/* Every Wii U has the hardware decoder, and one clock speed. */
bool plat_model_supported(void) { return true; }
void plat_full_speed(void) {}

/* Waits while another app has the screen; false once the player closes
 * Kasumi from the HOME Menu. */
bool plat_main_loop(void)
{
    do {
        g_running = g_running && WHBProcIsRunning();
    } while (g_running && !ProcUIInForeground());
    return g_running;
}

void plat_allow_sleep(bool allowed)
{
    if (allowed == g_sleep_allowed) return;
    g_sleep_allowed = allowed;
    /* A queue or a game with few button presses must not dim the TV or
     * power the console down. */
    if (allowed) {
        IMEnableAPD();
        IMEnableDim();
    } else {
        IMDisableAPD();
        IMDisableDim();
    }
}

void plat_on_system_event(void (*handler)(PlatSystemEvent event)) { g_system_handler = handler; }

void plat_battery(u8 *level, bool *charging)
{
    /* The GamePad's, in the 3DS's steps: 0 empty ... 5 full. */
    *level = input_wiiu_battery();
    *charging = false;
}

void plat_wifi_exclusive(bool on) { (void)on; }

u32 plat_device_memory_free(void)
{
    /* The GPU and the decoder read ordinary memory. */
    const MEMHeapHandle heap = MEMGetBaseHeapHandle(MEM_BASE_HEAP_MEM2);
    return heap ? MEMGetAllocatableSizeForExpHeapEx(heap, 4) : 0;
}

/* No notification light, lid or separate backlights to control. */
void plat_notify_light(u32 color) { (void)color; }
bool plat_lid_closed(void) { return false; }
void plat_screens_on(bool on) { (void)on; }
bool plat_lower_screen_light(unsigned percent) { (void)percent; return true; }
