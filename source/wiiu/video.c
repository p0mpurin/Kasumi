#include "mvd_video.h"
#include "video_wiiu.h"
#include "platform.h"
#include "diagnostic.h"
#include "screenshot.h"

#include <coreinit/cache.h>
#include <h264/decode.h>
#include <malloc.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* The Wii U's hardware H.264 decoder (h264.rpl) behind mvd_video.h. Encoded
 * frames queue up from the media thread; a decoder thread turns each into
 * NV12 in one of four buffers, which render.c hands to the GPU as they are.
 * The buffers are made once, at 720p, and kept for the app's life. */

#define MAX_WIDTH 1280
#define MAX_HEIGHT 720
/* The decoder's rows: a multiple of 256 bytes, also what the GPU needs. */
#define PITCH(width) (((width) + 255u) & ~255u)
#define FRAME_BYTES (PITCH(MAX_WIDTH) * MAX_HEIGHT * 3 / 2)
#define FRAMES 4
#define QUEUE 8
#define PROFILE_HIGH 100
#define LEVEL_4_1 41

static u8 *g_frames[FRAMES];
static PlatLock g_frame_lock = PLAT_LOCK_INIT;
/* The newest finished frame, the one render.c took last, and the one
 * before it (the GPU may still be drawing that). */
static int g_ready = -1, g_shown = -1, g_prev_shown = -1;
static bool g_ready_fresh;
static unsigned g_pic_w = 960, g_pic_h = 544;
static unsigned g_visible_w, g_visible_h;
/* Colours as the stream describes them (its SPS), or by size if it doesn't. */
static bool g_bt709, g_full_range;

typedef struct {
    unsigned char *data;
    size_t size;
} Unit;
static Unit g_queue[QUEUE];
static unsigned g_queue_head, g_queue_count;
static PlatLock g_queue_lock = PLAT_LOCK_INIT;
static PlatEvent g_queue_event;
static bool g_event_ready;

static void *g_decoder;
static bool g_decoder_ready;
static unsigned g_width, g_height;
static PlatThread g_thread;
static volatile bool g_quit, g_active, g_failed, g_skip_to_idr, g_resync_request;
static volatile unsigned g_decoded, g_errors, g_lost;
static unsigned long long g_decode_sum_us;
static unsigned g_decode_count, g_decode_max_us;
static volatile bool g_dark;
static char g_status[96] = "idle";

/* Zoom: 0 off, then 1.5x, 2x and 3x, centred at a point (percent). */
static unsigned g_zoom, g_zoom_x = 50, g_zoom_y = 50;
static const float ZOOMS[4] = { 1.0f, 1.5f, 2.0f, 3.0f };

static unsigned align16(unsigned v) { return (v + 15u) & ~15u; }

/* An IDR slice or an SPS: decoding can start (again) here. */
static bool has_keyframe(const unsigned char *data, size_t size)
{
    for (size_t i = 0; i + 3 < size; ++i) {
        if (data[i] == 0 && data[i + 1] == 0 && data[i + 2] == 1) {
            const unsigned type = data[i + 3] & 0x1F;
            if (type == 5 || type == 7) return true;
            i += 2;
        }
    }
    return false;
}

static void free_queue(void)
{
    while (g_queue_count) {
        free(g_queue[g_queue_head].data);
        g_queue[g_queue_head].data = NULL;
        g_queue_head = (g_queue_head + 1) % QUEUE;
        --g_queue_count;
    }
}

bool video_wiiu_prepare(void)
{
    for (int i = 0; i < FRAMES; ++i) {
        if (g_frames[i]) continue;
        g_frames[i] = memalign(1024, FRAME_BYTES);
        if (!g_frames[i]) return false;
        memset(g_frames[i], 0, FRAME_BYTES);
        /* From here on only the decoder writes it, past the CPU's cache. */
        DCFlushRange(g_frames[i], FRAME_BYTES);
    }
    return true;
}

static int pick_target(void)
{
    for (int i = 0; i < FRAMES; ++i)
        if (i != g_ready && i != g_shown && i != g_prev_shown) return i;
    return -1;
}

static void check_brightness(int index)
{
    const u8 *luma = g_frames[index];
    const unsigned pitch = PITCH(g_width);
    unsigned sum = 0;
    for (unsigned y = 1; y <= 8; ++y)
        for (unsigned x = 1; x <= 8; ++x) {
            const u8 *p = luma + (g_pic_h * y / 9) * pitch + g_pic_w * x / 9;
            DCInvalidateRange((void *)(uintptr_t)p, 1);
            sum += *p;
        }
    const unsigned black = g_full_range ? 0 : 16;
    g_dark = sum / 64 < black + 12;
}

/* From inside H264DECExecute: a picture is finished. */
static void on_output(H264DecodeOutput *output)
{
    for (int i = 0; i < output->frameCount; ++i) {
        const H264DecodeResult *result = output->decodeResults[i];
        int index = -1;
        for (int f = 0; f < FRAMES; ++f)
            if (result->framebuffer == g_frames[f]) index = f;
        if (index < 0) continue;
        bool bt709 = g_height >= 720, full_range = false;
        const H264DecodedVuiParameters *vui = result->vui_parameters_present_flag ? result->vui_parameters : NULL;
        if (vui && vui->video_signal_type_present_flag) {
            full_range = vui->video_full_range_flag;
            if (vui->colour_description_present_flag && vui->matrix_coefficients != 2)
                bt709 = vui->matrix_coefficients == 1;
        }
        const unsigned w = g_visible_w ? g_visible_w : g_width, h = g_visible_h ? g_visible_h : g_height;
        plat_lock(&g_frame_lock);
        g_ready = index;
        g_ready_fresh = true;
        g_pic_w = w <= g_width ? w : g_width;
        g_pic_h = h <= g_height ? h : g_height;
        g_bt709 = bt709;
        g_full_range = full_range;
        plat_unlock(&g_frame_lock);
        if (++g_decoded % 60 == 1) check_brightness(index);
    }
}

static void decode_unit(Unit *unit)
{
    plat_lock(&g_frame_lock);
    const int target = pick_target();
    plat_unlock(&g_frame_lock);
    if (target < 0) return;
    const u64 start = plat_ticks();
    H264Error rc = H264DECSetBitstream(g_decoder, unit->data, unit->size, 0.0);
    if (rc == H264_ERROR_OK) rc = H264DECExecute(g_decoder, g_frames[target]);
    const unsigned us = (unsigned)(plat_ticks() - start);
    /* The low byte says how much of the picture came out (0xE4: all). */
    if ((unsigned)rc & 0xFFFFFF00u) {
        ++g_errors;
        if (g_errors <= 5 || g_errors % 100 == 0) diagnostic_log("VIDEO", "decode error 0x%08X (%u)", (unsigned)rc, g_errors);
        snprintf(g_status, sizeof(g_status), "decode error 0x%08X", (unsigned)rc);
        g_skip_to_idr = true;
        g_resync_request = true;
        return;
    }
    g_decode_sum_us += us;
    ++g_decode_count;
    if (us > g_decode_max_us) g_decode_max_us = us;
}

static void decoder_main(void *arg)
{
    (void)arg;
    while (!g_quit) {
        plat_event_wait_timeout(&g_queue_event, 100000000LL);
        for (;;) {
            plat_lock(&g_queue_lock);
            if (!g_queue_count || g_quit) {
                plat_unlock(&g_queue_lock);
                break;
            }
            Unit unit = g_queue[g_queue_head];
            g_queue[g_queue_head].data = NULL;
            g_queue_head = (g_queue_head + 1) % QUEUE;
            --g_queue_count;
            plat_unlock(&g_queue_lock);
            if (g_skip_to_idr && !has_keyframe(unit.data, unit.size)) {
                free(unit.data);
                continue;
            }
            g_skip_to_idr = false;
            decode_unit(&unit);
            free(unit.data);
        }
    }
}

static void close_decoder(void)
{
    if (g_decoder_ready) {
        H264DECFlush(g_decoder);
        H264DECEnd(g_decoder);
        H264DECClose(g_decoder);
    }
    g_decoder_ready = false;
    free(g_decoder);
    g_decoder = NULL;
}

static bool refuse(const char *what, unsigned code)
{
    snprintf(g_status, sizeof(g_status), "%s 0x%08X", what, code);
    diagnostic_log("VIDEO", "%s", g_status);
    close_decoder();
    g_failed = true;
    return false;
}

bool mvd_video_init(unsigned input_width, unsigned input_height)
{
    const unsigned w = align16(input_width ? input_width : 960), h = align16(input_height ? input_height : 544);
    if (g_active && w == g_width && h == g_height) return true;
    if (g_active) mvd_video_close();
    if (w > MAX_WIDTH || h > MAX_HEIGHT) {
        snprintf(g_status, sizeof(g_status), "%ux%u is too big for the decoder", w, h);
        g_failed = true;
        return false;
    }
    if (!g_event_ready) {
        plat_event_init(&g_queue_event, false);
        g_event_ready = true;
    }
    if (!video_wiiu_prepare()) return refuse("no memory for video frames", FRAME_BYTES);
    uint32_t size = 0;
    H264Error rc = H264DECMemoryRequirement(PROFILE_HIGH, LEVEL_4_1, (int32_t)w, (int32_t)h, &size);
    if (rc != H264_ERROR_OK) return refuse("decoder size", (unsigned)rc);
    g_decoder = memalign(1024, size);
    if (!g_decoder) return refuse("decoder memory", size);
    rc = H264DECInitParam((int32_t)size, g_decoder);
    if (rc == H264_ERROR_OK) rc = H264DECSetParam_FPTR_OUTPUT(g_decoder, on_output);
    /* Each picture as soon as it is decoded: no waiting to reorder. */
    if (rc == H264_ERROR_OK) rc = H264DECSetParam_OUTPUT_PER_FRAME(g_decoder, 1);
    if (rc == H264_ERROR_OK) rc = H264DECOpen(g_decoder);
    if (rc != H264_ERROR_OK) return refuse("decoder open", (unsigned)rc);
    g_decoder_ready = true;
    rc = H264DECBegin(g_decoder);
    if (rc != H264_ERROR_OK) return refuse("decoder begin", (unsigned)rc);
    g_width = w;
    g_height = h;
    g_pic_w = input_width ? input_width : w;
    g_pic_h = input_height ? input_height : h;
    g_failed = false;
    g_skip_to_idr = true;
    g_resync_request = false;
    g_errors = 0;
    g_quit = false;
    g_thread = plat_thread_create(decoder_main, NULL, 128 * 1024, plat_thread_priority() - 1, PLAT_CORE_DEFAULT, false);
    if (!g_thread) return refuse("decoder thread", 0);
    g_active = true;
    snprintf(g_status, sizeof(g_status), "h264 %ux%u", w, h);
    diagnostic_log("VIDEO", "decoder ready %ux%u (work %u KiB)", w, h, (unsigned)(size / 1024));
    return true;
}

void mvd_video_close(void)
{
    if (g_thread) {
        g_quit = true;
        plat_event_signal(&g_queue_event);
        plat_thread_join(g_thread);
        g_thread = NULL;
    }
    plat_lock(&g_queue_lock);
    free_queue();
    plat_unlock(&g_queue_lock);
    close_decoder();
    plat_lock(&g_frame_lock);
    g_ready = g_shown = g_prev_shown = -1;
    g_ready_fresh = false;
    plat_unlock(&g_frame_lock);
    g_active = false;
    g_visible_w = g_visible_h = 0;
    g_zoom = 0;
    snprintf(g_status, sizeof(g_status), "closed");
}

bool mvd_video_submit(const unsigned char *annex_b, size_t size)
{
    if (!g_active || !annex_b || !size) return false;
    unsigned char *copy = memalign(256, size);
    if (!copy) return false;
    memcpy(copy, annex_b, size);
    /* The decoder reads memory, not the CPU's cache. */
    DCFlushRange(copy, size);
    plat_lock(&g_queue_lock);
    if (g_queue_count == QUEUE) {
        /* The decoder fell behind: start again at a keyframe. */
        g_lost += g_queue_count;
        free_queue();
        if (!has_keyframe(copy, size)) {
            g_skip_to_idr = true;
            g_resync_request = true;
        }
    }
    g_queue[(g_queue_head + g_queue_count) % QUEUE] = (Unit){ copy, size };
    ++g_queue_count;
    plat_unlock(&g_queue_lock);
    plat_event_signal(&g_queue_event);
    return true;
}

/* The frame last taken, described for the GPU. Call with the lock held. */
static void describe(GfxVideo *frame, int index)
{
    frame->width = g_width;
    frame->height = g_height;
    frame->stride = PITCH(g_width);
    frame->luma = g_frames[index];
    frame->chroma = g_frames[index] + frame->stride * g_height;
    frame->bt709 = g_bt709;
    frame->full_range = g_full_range;
}

bool video_wiiu_take_frame(GfxVideo *frame, bool *fresh, unsigned *width, unsigned *height)
{
    plat_lock(&g_frame_lock);
    *fresh = false;
    if (g_ready >= 0 && g_ready_fresh) {
        if (g_ready != g_shown) {
            g_prev_shown = g_shown;
            g_shown = g_ready;
        }
        g_ready_fresh = false;
        *fresh = true;
    }
    const bool shown = g_shown >= 0;
    if (shown) describe(frame, g_shown);
    *width = g_pic_w;
    *height = g_pic_h;
    plat_unlock(&g_frame_lock);
    return shown;
}

static unsigned clamp8(int v) { return v < 0 ? 0 : v > 255 ? 255 : (unsigned)v; }

bool video_wiiu_screenshot(void)
{
    GfxVideo frame;
    plat_lock(&g_frame_lock);
    const bool shown = g_shown >= 0;
    if (shown) describe(&frame, g_shown);
    const unsigned w = g_pic_w, h = g_pic_h;
    plat_unlock(&g_frame_lock);
    u32 *pixels = shown ? malloc(w * h * 4) : NULL;
    if (!pixels) return false;
    DCInvalidateRange((void *)(uintptr_t)frame.luma, frame.stride * frame.height * 3 / 2);
    /* gfx.c's matrix in 1/256ths. */
    const int gain = frame.full_range ? 256 : 298, black = frame.full_range ? 0 : 16;
    const int range = frame.full_range ? 224 : 255;
    const int rv = (frame.bt709 ? 403 : 359) * range / 224, gu = (frame.bt709 ? 48 : 88) * range / 224;
    const int gv = (frame.bt709 ? 120 : 183) * range / 224, bu = (frame.bt709 ? 475 : 454) * range / 224;
    for (unsigned y = 0; y < h; ++y) {
        const u8 *luma = frame.luma + y * frame.stride, *chroma = frame.chroma + y / 2 * frame.stride;
        for (unsigned x = 0; x < w; ++x) {
            const int l = (luma[x] - black) * gain + 128, u = chroma[x & ~1u] - 128, v = chroma[x | 1u] - 128;
            pixels[y * w + x] = clamp8((l + rv * v) >> 8) | clamp8((l - gu * u - gv * v) >> 8) << 8 |
                                clamp8((l + bu * u) >> 8) << 16 | 0xFF000000u;
        }
    }
    const bool saved = screenshot_capture_rgba(pixels, w, h, w);
    free(pixels);
    return saved;
}

/* The 3DS's decode modes and memory sizes don't apply here. */
void mvd_video_set_hd_mode(int mode) { (void)mode; }
void mvd_video_set_big_work(bool big) { (void)big; }
bool mvd_video_failed(void) { return g_failed; }
bool mvd_video_hd(void) { return g_width > 960; }
bool mvd_video_wide(void) { return true; }

void mvd_video_wide_size(unsigned *width, unsigned *height)
{
    *width = g_pic_w;
    *height = g_pic_h;
}

void mvd_video_set_visible(unsigned width, unsigned height)
{
    g_visible_w = width;
    g_visible_h = height;
}

/* render.c takes frames through video_wiiu_take_frame instead. */
const void *mvd_video_take_gpu_frame(void) { return NULL; }
void mvd_video_release_gpu_frame(void) {}
unsigned mvd_video_ready_frames(void) { return g_ready >= 0 && g_ready_fresh ? 1 : 0; }
void mvd_video_skip_oldest_frame(void) {}
size_t mvd_video_ready_frame_bytes(unsigned index) { (void)index; return 0; }
unsigned mvd_video_ready_frame_age_us(unsigned index) { (void)index; return 0; }
void mvd_video_hd_skip_one(void) {}
bool mvd_video_hd_halving(void) { return false; }
void mvd_video_skip_ready_frame(unsigned index) { (void)index; }

void mvd_video_resync(void)
{
    g_skip_to_idr = true;
    ++g_lost;
}

bool mvd_video_take_resync_request(void)
{
    const bool requested = g_resync_request;
    g_resync_request = false;
    return requested;
}

unsigned mvd_video_drop_backlog(void)
{
    plat_lock(&g_queue_lock);
    const unsigned dropped = g_queue_count;
    free_queue();
    plat_unlock(&g_queue_lock);
    g_skip_to_idr = true;
    g_resync_request = true;
    return dropped;
}

bool mvd_video_toggle_zoom(void)
{
    g_zoom = (g_zoom + 1) % 4;
    return g_zoom != 0;
}

bool mvd_video_set_zoom(unsigned level, unsigned x_percent, unsigned y_percent)
{
    g_zoom = level < 4 ? level : 0;
    g_zoom_x = x_percent <= 100 ? x_percent : 50;
    g_zoom_y = y_percent <= 100 ? y_percent : 50;
    return g_zoom != 0;
}

/* A point on the lower view (320x240 in screens.c's units). */
bool mvd_video_pan_to_touch(unsigned touch_x, unsigned touch_y)
{
    if (!g_zoom) return false;
    g_zoom_x = touch_x * 100 / 320;
    g_zoom_y = touch_y * 100 / 240;
    if (g_zoom_x > 100) g_zoom_x = 100;
    if (g_zoom_y > 100) g_zoom_y = 100;
    return true;
}

bool mvd_video_pan_to(unsigned x_permille, unsigned y_permille)
{
    if (!g_zoom) return false;
    g_zoom_x = (x_permille > 1000 ? 1000 : x_permille) / 10;
    g_zoom_y = (y_permille > 1000 ? 1000 : y_permille) / 10;
    return true;
}

bool mvd_video_zoomed(void) { return g_zoom != 0; }

void mvd_video_view_crop(float *x, float *y, float *w, float *h)
{
    const float size = 1.0f / ZOOMS[g_zoom];
    float cx = (float)g_zoom_x / 100.0f - size / 2.0f, cy = (float)g_zoom_y / 100.0f - size / 2.0f;
    cx = cx < 0.0f ? 0.0f : cx > 1.0f - size ? 1.0f - size : cx;
    cy = cy < 0.0f ? 0.0f : cy > 1.0f - size ? 1.0f - size : cy;
    *x = cx;
    *y = cy;
    *w = *h = size;
}

unsigned mvd_video_zoom_level(void) { return g_zoom; }

void mvd_video_zoom_position(unsigned *x, unsigned *y)
{
    *x = g_zoom_x;
    *y = g_zoom_y;
}

bool mvd_video_active(void) { return g_active; }
unsigned mvd_video_decoded_frames(void) { return g_decoded; }
unsigned mvd_video_pending_units(void) { return g_queue_count; }
unsigned mvd_video_frames_lost(void) { return g_lost; }

void mvd_video_decode_totals(unsigned long long *sum_us, unsigned *count, unsigned *max_us, bool reset_max)
{
    *sum_us = g_decode_sum_us;
    *count = g_decode_count;
    *max_us = g_decode_max_us;
    if (reset_max) g_decode_max_us = 0;
}

unsigned mvd_video_errors(void) { return g_errors; }
bool mvd_video_picture_dark(void) { return g_dark; }
const char *mvd_video_status(void) { return g_status; }
