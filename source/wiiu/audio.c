#include "platform.h"
#include "diagnostic.h"

#include <SDL2/SDL.h>
#include <malloc.h>
#include <mic/mic.h>
#include <stdlib.h>
#include <string.h>

/* All of Kasumi's sound is mixed here (the 3DS's DSP does it in hardware):
 * SDL asks for 256-frame blocks at 48 kHz, and each channel is resampled and
 * added up. SDL plays them on the TV and the GamePad. Only SDL's audio is
 * used; the screens are gfx.c's. */
#define OUT_RATE 48000
#define GRAIN 256

/* As ndsp's: free, waiting, playing, finished. */
enum { BUF_FREE, BUF_QUEUED, BUF_PLAYING, BUF_DONE };

typedef struct {
    bool open, paused, smooth;
    unsigned channels;
    float step; /* source frames per output frame */
    float left, right;
    PlatAudioBuffer *head, *tail;
    float position;
} Channel;

static Channel g_channels[PLAT_AUDIO_CHANNELS];
static PlatLock g_lock = PLAT_LOCK_INIT;
static SDL_AudioDeviceID g_device;

static PlatAudioBuffer *next_of(PlatAudioBuffer *buffer) { return (PlatAudioBuffer *)buffer->voice.next; }

static void drop_queue(Channel *c)
{
    for (PlatAudioBuffer *b = c->head; b;) {
        PlatAudioBuffer *next = next_of(b);
        b->voice.next = NULL;
        b->voice.status = BUF_DONE;
        b = next;
    }
    c->head = c->tail = NULL;
    c->position = 0.0f;
}

/* One sample of the buffer at frame index, both sides. */
static void sample_at(const Channel *c, const PlatAudioBuffer *b, u32 index, float *l, float *r)
{
    if (c->channels == 1) {
        *l = *r = b->data[index];
    } else {
        *l = b->data[index * 2];
        *r = b->data[index * 2 + 1];
    }
}

static void mix_channel(Channel *c, float *out)
{
    for (unsigned i = 0; i < GRAIN && c->head;) {
        PlatAudioBuffer *b = c->head;
        u32 index = (u32)c->position;
        if (index >= b->frames) {
            c->position -= (float)b->frames;
            c->head = next_of(b);
            if (!c->head) c->tail = NULL;
            b->voice.next = NULL;
            b->voice.status = BUF_DONE;
            continue;
        }
        b->voice.status = BUF_PLAYING;
        float l, r;
        sample_at(c, b, index, &l, &r);
        if (c->smooth || c->step != 1.0f) {
            /* Linear between this sample and the next one in the buffer. */
            const float t = c->position - (float)index;
            if (t > 0.0f && index + 1 < b->frames) {
                float l2, r2;
                sample_at(c, b, index + 1, &l2, &r2);
                l += (l2 - l) * t;
                r += (r2 - r) * t;
            }
        }
        out[i * 2] += l * c->left;
        out[i * 2 + 1] += r * c->right;
        c->position += c->step;
        ++i;
    }
}

static void mix_block(void *context, Uint8 *stream, int bytes)
{
    (void)context;
    static float mix[GRAIN * 2];
    s16 *out = (s16 *)(void *)stream;
    for (int left = bytes / (int)(GRAIN * 2 * sizeof(s16)); left > 0; --left, out += GRAIN * 2) {
        memset(mix, 0, sizeof(mix));
        plat_lock(&g_lock);
        for (unsigned ch = 0; ch < PLAT_AUDIO_CHANNELS; ++ch) {
            Channel *c = &g_channels[ch];
            if (c->open && !c->paused && c->head) mix_channel(c, mix);
        }
        plat_unlock(&g_lock);
        for (unsigned i = 0; i < GRAIN * 2; ++i) {
            const float v = mix[i];
            out[i] = (s16)(v > 32767.0f ? 32767 : v < -32768.0f ? -32768 : (int)v);
        }
    }
}

bool plat_audio_init(void)
{
    SDL_AudioSpec want, have;
    memset(&want, 0, sizeof(want));
    want.freq = OUT_RATE;
    want.format = AUDIO_S16SYS;
    want.channels = 2;
    want.samples = GRAIN;
    want.callback = mix_block;
    if (SDL_InitSubSystem(SDL_INIT_AUDIO) == 0) g_device = SDL_OpenAudioDevice(NULL, 0, &want, &have, 0);
    if (!g_device) {
        diagnostic_log("AUDIO", "no output (%s): playing without sound", SDL_GetError());
        return false;
    }
    SDL_PauseAudioDevice(g_device, 0);
    diagnostic_log("AUDIO", "mixer ready 48k stereo, %u-frame blocks", (unsigned)have.samples);
    return true;
}

bool plat_audio_firmware_missing(void) { return false; }

void plat_audio_exit(void)
{
    if (!g_device) return;
    SDL_CloseAudioDevice(g_device);
    SDL_QuitSubSystem(SDL_INIT_AUDIO);
    g_device = 0;
    plat_lock(&g_lock);
    for (unsigned ch = 0; ch < PLAT_AUDIO_CHANNELS; ++ch) drop_queue(&g_channels[ch]);
    plat_unlock(&g_lock);
}

void *plat_audio_alloc(size_t bytes) { return malloc(bytes); }
void plat_audio_free(void *memory) { free(memory); }

static Channel *channel(int index)
{
    return index >= 0 && index < PLAT_AUDIO_CHANNELS ? &g_channels[index] : NULL;
}

void plat_audio_channel_open(int index, float rate, unsigned channels, bool smooth)
{
    Channel *c = channel(index);
    if (!c) return;
    plat_lock(&g_lock);
    drop_queue(c);
    c->open = true;
    c->paused = false;
    c->smooth = smooth;
    c->channels = channels == 1 ? 1 : 2;
    c->step = rate > 0.0f ? rate / (float)OUT_RATE : 1.0f;
    c->left = c->right = 1.0f;
    plat_unlock(&g_lock);
}

void plat_audio_channel_close(int index)
{
    Channel *c = channel(index);
    if (!c) return;
    plat_lock(&g_lock);
    drop_queue(c);
    c->open = false;
    plat_unlock(&g_lock);
}

void plat_audio_channel_clear(int index)
{
    Channel *c = channel(index);
    if (!c) return;
    plat_lock(&g_lock);
    drop_queue(c);
    plat_unlock(&g_lock);
}

void plat_audio_channel_volume(int index, float left, float right)
{
    Channel *c = channel(index);
    if (!c) return;
    plat_lock(&g_lock);
    c->left = left;
    c->right = right;
    plat_unlock(&g_lock);
}

void plat_audio_channel_pause(int index, bool paused)
{
    Channel *c = channel(index);
    if (!c) return;
    plat_lock(&g_lock);
    c->paused = paused;
    plat_unlock(&g_lock);
}

void plat_audio_queue(int index, PlatAudioBuffer *buffer)
{
    Channel *c = channel(index);
    if (!c || !buffer->frames) return;
    plat_lock(&g_lock);
    buffer->voice.next = NULL;
    buffer->voice.status = BUF_QUEUED;
    if (c->tail) c->tail->voice.next = buffer;
    else c->head = buffer;
    c->tail = buffer;
    plat_unlock(&g_lock);
}

bool plat_audio_buffer_idle(const PlatAudioBuffer *buffer)
{
    const u32 status = buffer->voice.status;
    return status == BUF_FREE || status == BUF_DONE;
}

/* ---- Microphone ---------------------------------------------------------- */

/* The GamePad's microphone: the system fills a ring of 32 kHz samples, and
 * plat_mic_read empties it. */
#define MIC_RING 0x4000

static MICHandle g_mic = -1;
static s16 *g_mic_ring;

bool plat_mic_open(void)
{
    static MICWorkMemory work;
    g_mic_ring = memalign(0x40, MIC_RING * sizeof(*g_mic_ring));
    if (!g_mic_ring) return false;
    memset(g_mic_ring, 0, MIC_RING * sizeof(*g_mic_ring));
    work.sampleMaxCount = MIC_RING;
    work.sampleBuffer = g_mic_ring;
    MICError error = MIC_ERROR_OK;
    g_mic = MICInit(MIC_INSTANCE_0, 0, &work, &error);
    if (g_mic >= 0 && error == MIC_ERROR_OK) error = MICOpen(g_mic);
    if (g_mic < 0 || error != MIC_ERROR_OK) {
        diagnostic_log("MIC", "GamePad microphone refused %d", (int)error);
        if (g_mic >= 0) MICUninit(g_mic);
        g_mic = -1;
        free(g_mic_ring);
        g_mic_ring = NULL;
        return false;
    }
    return true;
}

void plat_mic_close(void)
{
    if (g_mic < 0) return;
    MICClose(g_mic);
    MICUninit(g_mic);
    g_mic = -1;
    free(g_mic_ring);
    g_mic_ring = NULL;
}

size_t plat_mic_read(s16 *out, size_t max)
{
    MICStatus status;
    if (g_mic < 0 || MICGetStatus(g_mic, &status) != MIC_ERROR_OK || status.availableData <= 0) return 0;
    size_t count = (size_t)status.availableData;
    if (count > max) count = max;
    for (size_t i = 0; i < count; ++i) out[i] = g_mic_ring[((size_t)status.bufferPos + i) % MIC_RING];
    MICSetDataConsumed(g_mic, (int)count);
    return count;
}
