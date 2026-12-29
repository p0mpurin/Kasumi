#include "render.h"
#include "platform.h"
#include "mvd_video.h"
#include "ui.h"
#include "ui_vita.h"
#include "video_wiiu.h"
#include "webrtc_transport.h"

#include <math.h>

/* The TV and the GamePad show the same 960x544 picture. screens.c lays out every view for it and
 * reads touches in screen pixels; in a game the picture goes underneath
 * with the whole screen to itself. */

/* Where screens.c puts the game's keyboard (twice its 3DS size). */
#define KEYBOARD_X 160
#define KEYBOARD_Y 32
#define KEYBOARD_SCALE 2

static unsigned g_shown_frames;
static bool g_screenshot_requested;
static const char *g_notice;
static unsigned g_loop_max_ms, g_loop_slow;
/* What the last frame showed, for render_map_touch. */
static bool g_keyboard;

/* Where the last frame went, in screen pixels: touches click there. */
static UiRect g_video_rect;

UiRect render_video_rect(void) { return g_video_rect; }

static void draw_video(void)
{
    bool fresh = false;
    unsigned w = 0, h = 0;
    GfxVideo frame;
    if (!video_wiiu_take_frame(&frame, &fresh, &w, &h) || !w || !h) return;
    if (fresh) {
        ++g_shown_frames;
        if (g_screenshot_requested) {
            g_screenshot_requested = false;
            g_notice = video_wiiu_screenshot() ? "Saving screenshot..." : "Screenshot failed";
        }
    }
    float cx, cy, cw, ch;
    mvd_video_view_crop(&cx, &cy, &cw, &ch);
    /* As large as fits, centred, shape kept; the zoom only narrows the
     * part of the frame drawn. The 960x544 is stretched to the screens' true
     * 16:9, so a 16:9 picture fills it, and others are measured against it. */
    const float shape = (float)w / (float)h * 9.0f / 16.0f;
    const float dw = shape >= 0.98f ? UI_SCREEN_WIDTH : floorf(UI_SCREEN_WIDTH * shape);
    const float dh = shape <= 1.02f ? UI_SCREEN_HEIGHT : floorf(UI_SCREEN_HEIGHT / shape);
    const float x = floorf((UI_SCREEN_WIDTH - dw) / 2.0f), y = floorf((UI_SCREEN_HEIGHT - dh) / 2.0f);
    g_video_rect = (UiRect){ x, y, dw, dh };
    /* The picture is the coded frame's top left part. */
    const float fw = (float)w / (float)frame.width, fh = (float)h / (float)frame.height;
    gfx_video(&frame, x, y, dw, dh, cx * fw, cy * fh, (cx + cw) * fw, (cy + ch) * fh);
}

void render(const App *app, bool draw_ui)
{
    (void)draw_ui;
    const bool streaming = app->view == VIEW_STREAM;
    g_keyboard = streaming && app->keyboard_open;
    ui_frame_begin();
    if (streaming) {
        /* Frames are only looked at under the transport lock: the decoder
         * can be rebuilt from the media thread for a new stream size. */
        webrtc_transport_lock();
        draw_video();
        webrtc_transport_unlock();
    }
    screens_draw_top(app);
    ui_screen();
    ui_frame_end();
}

PlatTouch render_map_touch(PlatTouch touch)
{
    if (!g_keyboard) return touch;
    /* The keyboard reads touches in its own 320x240. */
    PlatTouch out = touch;
    out.x = (s16)floorf((float)(touch.x - KEYBOARD_X) / KEYBOARD_SCALE);
    out.y = (s16)floorf((float)(touch.y - KEYBOARD_Y) / KEYBOARD_SCALE);
    return out;
}

unsigned render_shown_frames(void) { return g_shown_frames; }
void render_request_screenshot(void) { g_screenshot_requested = true; }

const char *render_take_notice(void)
{
    const char *notice = g_notice;
    g_notice = NULL;
    return notice;
}

void render_note_loop(unsigned loop_ms)
{
    if (loop_ms > g_loop_max_ms) g_loop_max_ms = loop_ms;
    if (loop_ms > 25) ++g_loop_slow;
}
