#include "platform.h"
#include "diagnostic.h"

#include <coreinit/cache.h>
#include <malloc.h>
#include <mic/mic.h>
#include <sndcore2/core.h>
#include <sndcore2/device.h>
#include <sndcore2/voice.h>
#include <stdlib.h>
#include <string.h>

/* All of Kasumi's sound is mixed here (the 3DS's DSP does it in hardware):
 * each channel is resampled and added up into two endless loops, left and
 * right, which the system plays on the TV and the GamePad. It takes 144
 * frames every 3 ms and calls back; the mixer then fills up what is ahead. */
#define OUT_RATE 48000
#define GRAIN 144
#define RING (32 * GRAIN)
#define AHEAD (5 * GRAIN) /* 15 ms */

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

static s16 *g_ring[2];
static AXVoice *g_voices[2];
static PlatEvent g_block_event;
static PlatThread g_mixer;
static volatile bool g_running;

static void mix_block(u32 at)
{
    static float mix[GRAIN * 2];
    memset(mix, 0, sizeof(mix));
    plat_lock(&g_lock);
    for (unsigned ch = 0; ch < PLAT_AUDIO_CHANNELS; ++ch) {
        Channel *c = &g_channels[ch];
        if (c->open && !c->paused && c->head) mix_channel(c, mix);
    }
    plat_unlock(&g_lock);
    for (unsigned side = 0; side < 2; ++side) {
        s16 *out = g_ring[side] + at;
        for (unsigned i = 0; i < GRAIN; ++i) {
            const float v = mix[i * 2 + side];
            out[i] = (s16)(v > 32767.0f ? 32767 : v < -32768.0f ? -32768 : (int)v);
        }
        DCStoreRange(out, GRAIN * sizeof(*out));
    }
}

static void on_ax_frame(void) { plat_event_signal(&g_block_event); }

static void mixer_main(void *arg)
{
    (void)arg;
    u32 write = AHEAD, wiped = 0; /* always at a block's start */
    while (g_running) {
        plat_event_wait_timeout(&g_block_event, 100000000LL);
        AXVoiceOffsets offsets;
        AXGetVoiceOffsets(g_voices[0], &offsets);
        const u32 playing = offsets.currentOffset % RING / GRAIN * GRAIN;
        /* What has played becomes silence, so that a late mixer leaves a gap
         * and not old sound again. */
        for (; wiped != playing; wiped = (wiped + GRAIN) % RING) {
            for (unsigned side = 0; side < 2; ++side) {
                memset(g_ring[side] + wiped, 0, GRAIN * sizeof(s16));
                DCStoreRange(g_ring[side] + wiped, GRAIN * sizeof(s16));
            }
            /* Too late: the reader caught up with the writer. */
            if (wiped == write) write = (playing + GRAIN) % RING;
        }
        while ((write + RING - playing) % RING <= AHEAD) {
            mix_block(write);
            write = (write + GRAIN) % RING;
        }
    }
}

static AXVoice *start_voice(unsigned side)
{
    AXVoice *voice = AXAcquireVoice(31, NULL, NULL);
    if (!voice) return NULL;
    AXVoiceBegin(voice);
    AXSetVoiceType(voice, 0);
    AXVoiceOffsets offsets = { AX_VOICE_FORMAT_LPCM16, AX_VOICE_LOOP_ENABLED, 0, RING - 1, 0, g_ring[side] };
    AXSetVoiceOffsets(voice, &offsets);
    AXSetVoiceSrcType(voice, AX_VOICE_SRC_TYPE_NONE);
    AXSetVoiceSrcRatio(voice, 1.0f);
    AXVoiceVeData volume = { 0x8000, 0 };
    AXSetVoiceVe(voice, &volume);
    AXVoiceDeviceMixData speakers[6];
    memset(speakers, 0, sizeof(speakers));
    speakers[side].bus[0].volume = 0x8000;
    AXSetVoiceDeviceMix(voice, AX_DEVICE_TYPE_TV, 0, speakers);
    AXSetVoiceDeviceMix(voice, AX_DEVICE_TYPE_DRC, 0, speakers);
    AXSetVoiceState(voice, AX_VOICE_STATE_PLAYING);
    AXVoiceEnd(voice);
    return voice;
}

bool plat_audio_init(void)
{
    if (g_running) return true;
    const char *problem = "no memory";
    for (unsigned side = 0; side < 2; ++side) {
        if (!g_ring[side]) g_ring[side] = memalign(0x40, RING * sizeof(s16));
        if (!g_ring[side]) goto failed;
        memset(g_ring[side], 0, RING * sizeof(s16));
        DCStoreRange(g_ring[side], RING * sizeof(s16));
    }
    if (!AXIsInit()) {
        AXInitParams params;
        memset(&params, 0, sizeof(params));
        params.renderer = AX_INIT_RENDERER_48KHZ;
        params.pipeline = AX_INIT_PIPELINE_SINGLE;
        AXInitWithParams(&params);
    }
    problem = "no voices";
    if (!(g_voices[0] = start_voice(0)) || !(g_voices[1] = start_voice(1))) goto failed;
    plat_event_init(&g_block_event, false);
    g_running = true;
    problem = "no thread";
    g_mixer = plat_thread_create(mixer_main, NULL, 0, 0x18, PLAT_CORE_ANY, false);
    if (!g_mixer) goto failed;
    AXRegisterAppFrameCallback(on_ax_frame);
    diagnostic_log("AUDIO", "mixer ready 48k stereo, %u-frame blocks", GRAIN);
    return true;
failed:
    g_running = false;
    diagnostic_log("AUDIO", "no output (%s): playing without sound", problem);
    for (unsigned side = 0; side < 2; ++side) {
        if (g_voices[side]) AXFreeVoice(g_voices[side]);
        g_voices[side] = NULL;
    }
    if (AXIsInit()) AXQuit();
    return false;
}

bool plat_audio_firmware_missing(void) { return false; }

void plat_audio_exit(void)
{
    if (!g_running) return;
    AXDeregisterAppFrameCallback(on_ax_frame);
    g_running = false;
    plat_event_signal(&g_block_event);
    plat_thread_join(g_mixer);
    g_mixer = NULL;
    for (unsigned side = 0; side < 2; ++side) {
        AXFreeVoice(g_voices[side]);
        g_voices[side] = NULL;
    }
    AXQuit();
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
