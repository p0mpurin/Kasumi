#include "platform.h"
#include "input_wiiu.h"

#include <padscore/kpad.h>
#include <padscore/wpad.h>
#include <string.h>
#include <vpad/input.h>

/* The GamePad, and any Pro Controller or Classic Controller next to it: all
 * of them play at once, so nobody has to choose. Buttons are where a
 * Nintendo pad has them, as platform.h expects. */

static const struct { u32 from, key; } GAMEPAD[] = {
    { VPAD_BUTTON_A, PLAT_KEY_A }, { VPAD_BUTTON_B, PLAT_KEY_B },
    { VPAD_BUTTON_X, PLAT_KEY_X }, { VPAD_BUTTON_Y, PLAT_KEY_Y },
    { VPAD_BUTTON_L, PLAT_KEY_L }, { VPAD_BUTTON_R, PLAT_KEY_R },
    { VPAD_BUTTON_ZL, PLAT_KEY_ZL }, { VPAD_BUTTON_ZR, PLAT_KEY_ZR },
    { VPAD_BUTTON_STICK_L, PLAT_KEY_L3 }, { VPAD_BUTTON_STICK_R, PLAT_KEY_R3 },
    { VPAD_BUTTON_PLUS, PLAT_KEY_START }, { VPAD_BUTTON_MINUS, PLAT_KEY_SELECT },
    { VPAD_BUTTON_UP, PLAT_KEY_DUP }, { VPAD_BUTTON_DOWN, PLAT_KEY_DDOWN },
    { VPAD_BUTTON_LEFT, PLAT_KEY_DLEFT }, { VPAD_BUTTON_RIGHT, PLAT_KEY_DRIGHT },
}, PRO[] = {
    { WPAD_PRO_BUTTON_A, PLAT_KEY_A }, { WPAD_PRO_BUTTON_B, PLAT_KEY_B },
    { WPAD_PRO_BUTTON_X, PLAT_KEY_X }, { WPAD_PRO_BUTTON_Y, PLAT_KEY_Y },
    { WPAD_PRO_TRIGGER_L, PLAT_KEY_L }, { WPAD_PRO_TRIGGER_R, PLAT_KEY_R },
    { WPAD_PRO_TRIGGER_ZL, PLAT_KEY_ZL }, { WPAD_PRO_TRIGGER_ZR, PLAT_KEY_ZR },
    { WPAD_PRO_BUTTON_STICK_L, PLAT_KEY_L3 }, { WPAD_PRO_BUTTON_STICK_R, PLAT_KEY_R3 },
    { WPAD_PRO_BUTTON_PLUS, PLAT_KEY_START }, { WPAD_PRO_BUTTON_MINUS, PLAT_KEY_SELECT },
    { WPAD_PRO_BUTTON_UP, PLAT_KEY_DUP }, { WPAD_PRO_BUTTON_DOWN, PLAT_KEY_DDOWN },
    { WPAD_PRO_BUTTON_LEFT, PLAT_KEY_DLEFT }, { WPAD_PRO_BUTTON_RIGHT, PLAT_KEY_DRIGHT },
}, CLASSIC[] = {
    { WPAD_CLASSIC_BUTTON_A, PLAT_KEY_A }, { WPAD_CLASSIC_BUTTON_B, PLAT_KEY_B },
    { WPAD_CLASSIC_BUTTON_X, PLAT_KEY_X }, { WPAD_CLASSIC_BUTTON_Y, PLAT_KEY_Y },
    { WPAD_CLASSIC_BUTTON_L, PLAT_KEY_L }, { WPAD_CLASSIC_BUTTON_R, PLAT_KEY_R },
    { WPAD_CLASSIC_BUTTON_ZL, PLAT_KEY_ZL }, { WPAD_CLASSIC_BUTTON_ZR, PLAT_KEY_ZR },
    { WPAD_CLASSIC_BUTTON_PLUS, PLAT_KEY_START }, { WPAD_CLASSIC_BUTTON_MINUS, PLAT_KEY_SELECT },
    { WPAD_CLASSIC_BUTTON_UP, PLAT_KEY_DUP }, { WPAD_CLASSIC_BUTTON_DOWN, PLAT_KEY_DDOWN },
    { WPAD_CLASSIC_BUTTON_LEFT, PLAT_KEY_DLEFT }, { WPAD_CLASSIC_BUTTON_RIGHT, PLAT_KEY_DRIGHT },
};
#define COUNT(a) (sizeof(a) / sizeof((a)[0]))

/* A stick pushed past this reads as a direction too (menus). */
#define STICK_DIRECTION 60

static PlatInput g_input;
static bool g_ready;
static u32 g_repeat_delay = 18, g_repeat_interval = 5;
static unsigned g_held_frames[32];
/* The last good GamePad sample: a scan between two samples keeps it. */
static VPADStatus g_pad;
static bool g_pad_present;

static void start(void)
{
    KPADInit();
    /* Lets Pro Controllers connect to the app. */
    WPADEnableURCC(TRUE);
    g_ready = true;
}

/* The further-pushed stick wins, so an untouched pad's drift can't fight
 * the one being played with. */
static void push(s16 *x, s16 *y, float fx, float fy)
{
    const int nx = (int)(fx * 127.0f), ny = (int)(fy * 127.0f);
    if (nx * nx + ny * ny <= *x * *x + *y * *y) return;
    *x = (s16)nx;
    *y = (s16)ny;
}

static u32 scan_gamepad(PlatInput *in)
{
    VPADReadError error = VPAD_READ_SUCCESS;
    VPADStatus pad;
    if (VPADRead(VPAD_CHAN_0, &pad, 1, &error) > 0 && error == VPAD_READ_SUCCESS) {
        g_pad = pad;
        g_pad_present = true;
    } else if (error != VPAD_READ_NO_SAMPLES && error != VPAD_READ_BUSY) {
        /* Out of range or switched off: nothing may stay held down. */
        g_pad_present = false;
    }
    if (!g_pad_present) return 0;
    u32 held = 0;
    for (unsigned i = 0; i < COUNT(GAMEPAD); ++i)
        if (g_pad.hold & GAMEPAD[i].from) held |= GAMEPAD[i].key;
    push(&in->lstick_x, &in->lstick_y, g_pad.leftStick.x, g_pad.leftStick.y);
    push(&in->rstick_x, &in->rstick_y, g_pad.rightStick.x, g_pad.rightStick.y);
    if (g_pad.tpNormal.touched) {
        VPADTouchData touch;
        VPADGetTPCalibratedPointEx(VPAD_CHAN_0, VPAD_TP_1280X720, &touch, &g_pad.tpNormal);
        int x = touch.x * PLAT_TOUCH_WIDTH / 1280, y = touch.y * PLAT_TOUCH_HEIGHT / 720;
        if (touch.validity != VPAD_VALID && in->touch_count == 0 && (g_input.held & PLAT_KEY_TOUCH)) {
            /* A finger landing or lifting: one axis is noise. Stay put. */
            x = g_input.touch[0].x;
            y = g_input.touch[0].y;
        }
        x = x < 0 ? 0 : x >= PLAT_TOUCH_WIDTH ? PLAT_TOUCH_WIDTH - 1 : x;
        y = y < 0 ? 0 : y >= PLAT_TOUCH_HEIGHT ? PLAT_TOUCH_HEIGHT - 1 : y;
        in->touch[0] = (PlatTouch){ (s16)x, (s16)y, 0 };
        in->touch_count = 1;
    }
    return held;
}

static u32 scan_wireless(PlatInput *in)
{
    /* A controller answers only when it has a new sample; in between, what
     * it last said still holds. */
    static KPADStatus last[4];
    static bool present[4];
    u32 held = 0;
    for (int chan = 0; chan < 4; ++chan) {
        KPADStatus pad;
        KPADError error = KPAD_ERROR_OK;
        memset(&pad, 0, sizeof(pad));
        if (KPADReadEx((KPADChan)chan, &pad, 1, &error) > 0 && error == KPAD_ERROR_OK) {
            last[chan] = pad;
            present[chan] = true;
        } else if (error != KPAD_ERROR_NO_SAMPLES && error != KPAD_ERROR_BUSY) {
            present[chan] = false;
        }
        if (!present[chan]) continue;
        const KPADStatus *p = &last[chan];
        if (p->extensionType == WPAD_EXT_PRO_CONTROLLER) {
            for (unsigned i = 0; i < COUNT(PRO); ++i)
                if (p->pro.hold & PRO[i].from) held |= PRO[i].key;
            push(&in->lstick_x, &in->lstick_y, p->pro.leftStick.x, p->pro.leftStick.y);
            push(&in->rstick_x, &in->rstick_y, p->pro.rightStick.x, p->pro.rightStick.y);
        } else if (p->extensionType == WPAD_EXT_CLASSIC || p->extensionType == WPAD_EXT_MPLUS_CLASSIC) {
            for (unsigned i = 0; i < COUNT(CLASSIC); ++i)
                if (p->classic.hold & CLASSIC[i].from) held |= CLASSIC[i].key;
            push(&in->lstick_x, &in->lstick_y, p->classic.leftStick.x, p->classic.leftStick.y);
            push(&in->rstick_x, &in->rstick_y, p->classic.rightStick.x, p->classic.rightStick.y);
        }
    }
    return held;
}

void plat_input_scan(void)
{
    if (!g_ready) start();
    PlatInput *in = &g_input;
    PlatInput now;
    memset(&now, 0, sizeof(now));
    u32 held = scan_gamepad(&now) | scan_wireless(&now);
    if (now.lstick_x > STICK_DIRECTION) held |= PLAT_KEY_CPAD_RIGHT;
    if (now.lstick_x < -STICK_DIRECTION) held |= PLAT_KEY_CPAD_LEFT;
    if (now.lstick_y > STICK_DIRECTION) held |= PLAT_KEY_CPAD_UP;
    if (now.lstick_y < -STICK_DIRECTION) held |= PLAT_KEY_CPAD_DOWN;
    if (now.rstick_x > STICK_DIRECTION) held |= PLAT_KEY_CSTICK_RIGHT;
    if (now.rstick_x < -STICK_DIRECTION) held |= PLAT_KEY_CSTICK_LEFT;
    if (now.rstick_y > STICK_DIRECTION) held |= PLAT_KEY_CSTICK_UP;
    if (now.rstick_y < -STICK_DIRECTION) held |= PLAT_KEY_CSTICK_DOWN;
    if (now.touch_count) held |= PLAT_KEY_TOUCH;

    const u32 previous = in->held;
    now.held = held;
    now.down = held & ~previous;
    now.up = previous & ~held;
    /* Repeats, counted in scans like the 3DS's HID: first after delay,
     * then every interval. */
    now.repeat = now.down;
    for (unsigned bit = 0; bit < 32; ++bit) {
        if (!(held & (1u << bit))) {
            g_held_frames[bit] = 0;
            continue;
        }
        const unsigned frames = ++g_held_frames[bit];
        if (frames > g_repeat_delay && (frames - g_repeat_delay) % (g_repeat_interval ? g_repeat_interval : 1) == 0)
            now.repeat |= 1u << bit;
    }
    *in = now;
}

const PlatInput *plat_input(void) { return &g_input; }

void plat_input_set_repeat(u32 delay, u32 interval)
{
    g_repeat_delay = delay;
    g_repeat_interval = interval;
}

/* The controllers have every button already. */
void plat_input_set_extra_buttons(PlatExtraButtons where) { (void)where; }
bool plat_input_extra_button(unsigned index, PlatExtraButton *out)
{
    (void)index; (void)out;
    return false;
}

/* The GamePad's gyroscope always runs. */
static bool g_gyro_on;

bool plat_gyro_enable(bool on)
{
    g_gyro_on = on;
    return on;
}

void plat_gyro_read(float *yaw_dps, float *pitch_dps)
{
    *yaw_dps = *pitch_dps = 0.0f;
    if (!g_gyro_on || !g_pad_present) return;
    /* In turns a second. x tilts the screen towards or away from you, y
     * turns it left and right. */
    *yaw_dps = g_pad.gyro.y * 360.0f;
    *pitch_dps = g_pad.gyro.x * 360.0f;
}

bool plat_headset_connected(void) { return g_pad_present && g_pad.usingHeadphones; }

u8 input_wiiu_battery(void)
{
    if (!g_pad_present) return 5;
    return g_pad.battery > 5 ? 5 : g_pad.battery;
}
