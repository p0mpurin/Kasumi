/* Offline wire test: encoder capture failure, recovery, and IDR requests.
 * Include the session implementation to drive the same decrypted messages
 * the host sends, with a fake UDP socket and clock. */
#include <assert.h>
#include <stdarg.h>
#include <stdio.h>
#ifdef _WIN32
#include <windows.h>
#include <bcrypt.h>
#endif
#include "../source/steam_session.c"

static uint64_t now_ms = 1000;
static uint8_t sent[SLOT_DATA];
static size_t sent_size;
static unsigned sent_count, pictures;
static uint8_t incoming[SLOT_DATA];
static size_t incoming_size;
static uint32_t incoming_ip;
static uint16_t incoming_port;
static uint8_t assembled[256];
static size_t assembled_size;

static void assembled_picture(void *user, const uint8_t *data, size_t size, bool keyframe)
{
    (void)user;
    assert(keyframe && size <= sizeof(assembled));
    memcpy(assembled, data, size);
    assembled_size = size;
    ++pictures;
}

/* Go through the outer Steam data header too: frame ID is distinct from
 * the delivery sequence, and all slices of a picture have the same ID. */
static void slice(SteamSession *s, uint16_t sequence, uint16_t first, uint16_t last,
                  uint8_t flags, const uint8_t *data, size_t size)
{
    uint8_t message[256] = {1};
    assert(size + 20 <= sizeof(message));
    put16(message + 1, 77);
    put16(message + 13, sequence);
    message[15] = flags;
    put16(message + 16, first);
    put16(message + 18, last);
    memcpy(message + 20, data, size);
    on_data_message(s, 4, message, size + 20);
}

static void test_parallel_slices(void)
{
    SteamSession *s = calloc(1, sizeof(*s));
    assert(s);
    s->video_channel = 4;
    s->cb.video = assembled_picture;
    pictures = 0;
    const uint8_t sps[] = {0x67, 0x4d, 0x00, 0x16};
    const uint8_t top[] = {0x65, 0x11};
    const uint8_t bottom[] = {0x65, 0x33};
    const uint8_t middle[] = {0x65, 0x22};
    const uint8_t expected[] = {0,0,0,1,0x67,0x4d,0,0x16,
                               0,0,0,1,0x65,0x11, 0,0,0,1,0x65,0x22, 0,0,0,1,0x65,0x33};
    /* 0x04 closes this slice range. The final slice can finish encoding
     * before the middle one, without any UDP packet loss or reordering. */
    slice(s, 100, 0, 9, VF_KEYFRAME | VF_ESCAPE | VF_START_SEQUENCE, sps, sizeof(sps));
    slice(s, 101, 0, 9, 0x04 | VF_ESCAPE | VF_START_SEQUENCE, top, sizeof(top));
    slice(s, 102, 20, 29, 0x04 | VF_FRAME_FINISH | VF_ESCAPE | VF_START_SEQUENCE, bottom, sizeof(bottom));
    assert(pictures == 0); /* Never publish an incomplete picture. */
    slice(s, 103, 10, 19, 0x04 | VF_ESCAPE | VF_START_SEQUENCE, middle, sizeof(middle));
    assert(pictures == 1 && assembled_size == sizeof(expected));
    assert(!memcmp(assembled, expected, sizeof(expected)));
    assert(!s->video_part_count && !s->video_part_bytes);

    /* A missing middle slice must expire, free its queued tail, and ask for
     * an IDR. A healthy audio connection must not keep this frame forever. */
    s->state = STEAM_SESSION_STREAMING;
    s->last_heard_at = now_ms;
    slice(s, 104, 0, 9, VF_KEYFRAME | VF_ESCAPE | VF_START_SEQUENCE | 0x04, top, sizeof(top));
    slice(s, 105, 20, 29, 0x04 | VF_FRAME_FINISH | VF_ESCAPE | VF_START_SEQUENCE, bottom, sizeof(bottom));
    const unsigned requests = s->stats.keyframe_requests;
    now_ms += 201;
    steam_session_tick(s);
    assert(s->waiting_key && !s->video_part_count && !s->video_part_bytes && !s->frame_size);
    assert(s->stats.keyframe_requests == requests + 1 && pictures == 1);

    /* A new IDR also clears an incomplete old picture, without combining
     * their bytes. Sequence wrap is valid. */
    slice(s, 65534, 0, 9, VF_KEYFRAME | VF_ESCAPE | VF_START_SEQUENCE | 0x04, top, sizeof(top));
    slice(s, 65535, 20, 29, 0x04 | VF_FRAME_FINISH | VF_ESCAPE | VF_START_SEQUENCE, bottom, sizeof(bottom));
    slice(s, 0, 0, 0, VF_KEYFRAME | VF_ESCAPE | VF_START_SEQUENCE | VF_FRAME_FINISH, top, sizeof(top));
    assert(pictures == 2 && assembled_size == 6 && !s->video_part_count);
    assert(!memcmp(assembled + 4, top, sizeof(top)));
    free(s);
}

static FILE *replay_output;
static void replay_picture(void *user, const uint8_t *data, size_t size, bool keyframe)
{
    (void)user; (void)keyframe;
    assert(fwrite(data, 1, size, replay_output) == size);
    ++pictures;
}

static int replay(const char *input_path, const char *output_path)
{
    FILE *input = fopen(input_path, "rb");
    replay_output = fopen(output_path, "wb");
    assert(input && replay_output);
    SteamSession *s = calloc(1, sizeof(*s));
    assert(s);
    s->video_channel = 4;
    s->cb.video = replay_picture;
    uint8_t length[4];
    while (fread(length, 1, 4, input) == 4) {
        const size_t size = get32(length);
        assert(size >= 20 && size <= FRAME_MAX + 20);
        uint8_t *message = malloc(size);
        assert(message && fread(message, 1, size, input) == size);
        on_data_message(s, 4, message, size);
        free(message);
    }
    assert(!s->video_part_count && !s->frame_size && !s->waiting_key);
    printf("Steam replay: %u complete pictures, %u reordered slices, %u lost\n",
           pictures, s->video_reordered, s->stats.video_lost);
    clear_video_frame(s);
    free(s);
    fclose(input);
    fclose(replay_output);
    return 0;
}

uint64_t steam_now_ms(void) { return now_ms; }
int steam_udp_open(void) { return 1; }
void steam_udp_close(int sock) { (void)sock; }
bool steam_udp_send(int sock, uint32_t ip, uint16_t port, const void *data, size_t size)
{
    (void)sock; (void)ip; (void)port;
    assert(size <= sizeof(sent));
    memcpy(sent, data, size);
    sent_size = size;
    ++sent_count;
    return true;
}
int steam_udp_recv(int sock, void *data, size_t cap, uint32_t *ip, uint16_t *port)
{
    (void)sock;
    if (!incoming_size || incoming_size > cap) return 0;
    const size_t n = incoming_size;
    memcpy(data, incoming, n);
    *ip = incoming_ip;
    if (port) *port = incoming_port;
    incoming_size = 0;
    return (int)n;
}
bool steam_udp_wait(int sock, int timeout_ms) { (void)sock; (void)timeout_ms; return false; }
void steam_ip_format(uint32_t ip, char *out, size_t size)
{ (void)ip; snprintf(out, size, "127.0.0.1"); }
void diagnostic_log(const char *component, const char *format, ...)
{ (void)component; (void)format; }
void diagnostic_flag(const char *code, const char *format, ...)
{ (void)code; (void)format; }
int mbedtls_hardware_poll(void *data, unsigned char *output, size_t len, size_t *olen)
{
    (void)data;
#ifdef _WIN32
    *olen = BCryptGenRandom(NULL, output, (ULONG)len, BCRYPT_USE_SYSTEM_PREFERRED_RNG) == 0 ? len : 0;
#else
    FILE *random = fopen("/dev/urandom", "rb");
    *olen = random ? fread(output, 1, len, random) : 0;
    if (random) fclose(random);
#endif
    return *olen == len ? 0 : -1;
}

static void encoder(SteamSession *s, const char *name)
{
    uint8_t plain[160], message[256];
    PbWriter p;
    pb_writer(&p, plain, sizeof(plain));
    pb_string(&p, 1, name);
    message[0] = CTL_VIDEO_ENCODER_INFO;
    const size_t n = steam_frame_encrypt(s->config.key, s->config.key_size,
                                         s->recv_sequence, plain, p.len, message + 1, sizeof(message) - 1);
    assert(n);
    on_control(s, message, n + 1);
}

static void picture(void *user, const uint8_t *data, size_t size, bool keyframe)
{
    (void)user;
    const uint8_t expected[] = { 0, 0, 0, 1, 0x65, 0x88 };
    assert(keyframe && size == sizeof(expected) && !memcmp(data, expected, size));
    ++pictures;
}

#define PC_IP 0xC0A80114u        /* 192.168.1.20 */
#define PC_OTHER_IP 0xC0A80132u  /* the same PC on Wi-Fi */
#define PC_PORT 27031

/* A session that reached streaming, asking for what the plan says. */
static SteamSession *streaming_session(void)
{
    const SteamStreamPlan plan = steam_session_plan(PC_IP);
    const SteamSessionConfig config = { .host_ip = PC_IP, .port = PC_PORT, .key_size = 16, .fps = 30, .kbps = 1400,
                                        .width = plan.width, .height = plan.height,
                                        .plain = plan.plain, .software = plan.software };
    const SteamSessionCallbacks callbacks = { .video = picture };
    SteamSession *s = steam_session_open(&config, &callbacks);
    assert(s);
    s->host_cid = 9;
    on_negotiation_set_config(s);
    assert(s->state == STEAM_SESSION_STREAMING);
    return s;
}

static void start_video(SteamSession *s)
{
    uint8_t data[16];
    PbWriter m;
    pb_writer(&m, data, sizeof(data));
    pb_varint(&m, 1, 4);
    pb_varint(&m, 2, 4);
    on_start_data(s, CTL_START_VIDEO, data, m.len);
}

/* The PC keeps talking (sound), so only the missing picture can end it. */
static void pass(SteamSession *s, unsigned ms)
{
    for (unsigned i = 0; i < ms; i += 100) {
        now_ms += 100;
        s->last_heard_at = now_ms;
        steam_session_tick(s);
    }
}

static void first_picture(SteamSession *s)
{
    const uint8_t idr[] = { 0, 0, VF_KEYFRAME | VF_START_SEQUENCE | VF_ESCAPE | VF_FRAME_FINISH,
                            0, 0, 0, 0, 0x65, 0x88 };
    video_frame(s, 0, idr, sizeof(idr));
}

/* What the settings message asks for: bits for caps fields 7..11. */
static unsigned caps_sent(SteamSession *s)
{
    uint8_t init[8];
    PbWriter w;
    pb_writer(&w, init, sizeof(init));
    pb_varint(&w, 2, 3);
    pb_varint(&w, 3, 4);
    memset(s->pending, 0, sizeof(s->pending));
    const uint64_t sequence_before = s->send_sequence;
    on_negotiation_init(s, init, w.len);
    assert(s->send_sequence == sequence_before + 1);
    uint8_t plain[SLOT_DATA];
    const uint8_t *message;
    uint64_t sequence;
    const Pending *p = &s->pending[0];
    assert(p->used && p->data[HEADER_SIZE] == CTL_NEGOTIATION_SET_CONFIG);
    const int n = steam_frame_decrypt(s->config.key, s->config.key_size, p->data + HEADER_SIZE + 1,
                                      p->size - HEADER_SIZE - 5, plain, sizeof(plain), &sequence, &message);
    assert(n > 0);
    PbReader r, c;
    PbField f, g;
    unsigned bits = 0;
    pb_reader(&r, message, (size_t)n);
    while (pb_next(&r, &f)) {
        if (f.field != 3) continue;
        pb_reader(&c, f.data, f.size);
        while (pb_next(&c, &g))
            if (g.field >= 7 && g.field <= 11 && g.value) bits |= 1u << g.field;
    }
    return bits;
}

static void test_no_picture(void)
{
    /* No StartVideo at all: 20 seconds, then the next plan. */
    SteamSession *s = streaming_session();
    assert(s->config.width == 800 && !s->config.plain && !s->config.software);
    assert(caps_sent(s) == (1u << 7 | 1u << 11));
    pass(s, 19000);
    assert(s->state == STEAM_SESSION_STREAMING);
    pass(s, 1500);
    assert(s->state == STEAM_SESSION_FAILED && strstr(steam_session_status(s), "no picture"));
    steam_session_close(s);

    /* Video announced (and stopped) without a picture must end too: before,
     * StartVideo alone switched the timeout off for good. */
    s = streaming_session();
    assert(s->config.plain && s->config.software);
    assert(caps_sent(s) == (1u << 8 | 1u << 9 | 1u << 10));
    start_video(s);
    s->video_channel = -1;
    pass(s, 20500);
    assert(s->state == STEAM_SESSION_FAILED);
    steam_session_close(s);

    /* The PC giving up before a picture is a failed start, not a goodbye. */
    s = streaming_session();
    assert(s->config.width == 960 && s->config.height == 540 && s->config.plain && !s->config.software);
    assert(caps_sent(s) == 0);
    incoming_size = build(s, incoming, PKT_DISCONNECT, CH_DISCOVERY, 0, 0, NULL, 0, true);
    incoming[2] = s->host_cid;
    put32(incoming + incoming_size - 4, steam_crc32c(incoming, incoming_size - 4));
    incoming_ip = PC_IP;
    incoming_port = PC_PORT;
    steam_session_receive(s);
    assert(s->state == STEAM_SESSION_FAILED);
    steam_session_close(s);

    /* Back at the first plan. The capture placeholder isn't a failure, and
     * the wait starts over when it goes. */
    s = streaming_session();
    assert(!s->config.plain);
    start_video(s);
    encoder(s, "Desktop Black Frame + libx264 main (4 threads)");
    pass(s, 60000);
    assert(s->state == STEAM_SESSION_STREAMING);
    encoder(s, "Desktop DXGI + NVENC H264");
    pass(s, 19000);
    assert(s->state == STEAM_SESSION_STREAMING);
    pass(s, 1500);
    assert(s->state == STEAM_SESSION_FAILED);
    steam_session_close(s);

    /* The plan that brings a picture is kept, and a later goodbye is one. */
    for (unsigned i = 0; i < 2; ++i) {
        s = streaming_session();
        assert(s->config.software);
        start_video(s);
        first_picture(s);
        pass(s, 60000);
        assert(s->state == STEAM_SESSION_STREAMING);
        incoming_size = build(s, incoming, PKT_DISCONNECT, CH_DISCOVERY, 0, 0, NULL, 0, true);
        incoming[2] = s->host_cid;
        put32(incoming + incoming_size - 4, steam_crc32c(incoming, incoming_size - 4));
        steam_session_receive(s);
        assert(s->state == STEAM_SESSION_CLOSED);
        steam_session_close(s);
    }
    /* Another PC starts from the usual settings. */
    assert(!steam_session_plan(PC_OTHER_IP).plain);
}

static void test_answer_from_other_address(void)
{
    const SteamSessionConfig config = { .host_ip = PC_IP, .port = PC_PORT, .key_size = 16 };
    SteamSession *s = steam_session_open(&config, NULL);
    assert(s);
    incoming_size = build(s, incoming, PKT_CONNECT_ACK, CH_DISCOVERY, 0, 0, NULL, 0, true);
    incoming[2] = 9;
    incoming[3] = s->cid;
    const size_t size = incoming_size;
    put32(incoming + size - 4, steam_crc32c(incoming, size - 4));
    incoming_ip = PC_OTHER_IP;
    /* The wrong port, a damaged packet and another client's answer: no. */
    incoming_port = PC_PORT + 1;
    steam_session_receive(s);
    assert(s->state == STEAM_SESSION_CONNECTING && s->config.host_ip == PC_IP);
    incoming_port = PC_PORT;
    incoming_size = size;
    incoming[size - 1] ^= 1;
    steam_session_receive(s);
    assert(s->state == STEAM_SESSION_CONNECTING);
    incoming_size = size;
    incoming[3] ^= 1;
    put32(incoming + size - 4, steam_crc32c(incoming, size - 4));
    steam_session_receive(s);
    assert(s->state == STEAM_SESSION_CONNECTING);
    incoming_size = size;
    incoming[3] ^= 1;
    put32(incoming + size - 4, steam_crc32c(incoming, size - 4));
    steam_session_receive(s);
    assert(s->state == STEAM_SESSION_HANDSHAKE && s->config.host_ip == PC_OTHER_IP);
    steam_session_close(s);
}

int main(int argc, char **argv)
{
    if (argc == 4 && !strcmp(argv[1], "replay")) return replay(argv[2], argv[3]);
    SteamSession *s = calloc(1, sizeof(*s));
    assert(s);
    s->state = STEAM_SESSION_STREAMING;
    s->config.key_size = 16;
    s->video_channel = -1;
    s->cb.video = picture;
    assert(!steam_session_request_keyframe(s) && !sent_count);
    s->video_channel = 4;
    assert(steam_session_request_keyframe(s));
    assert(sent_size == HEADER_SIZE + 1 + 4 && sent[4] == 4 && sent[HEADER_SIZE] == 2);
    assert(get32(sent + sent_size - 4) == steam_crc32c(sent, sent_size - 4));
    assert(!steam_session_request_keyframe(s) && sent_count == 1);
    now_ms += 200;
    assert(steam_session_request_keyframe(s) && sent_count == 2);

    encoder(s, "Desktop Black Frame + libx264 main (4 threads)");
    SteamSessionStats stats;
    steam_session_stats(s, &stats);
    assert(stats.capture_unavailable && strstr(steam_session_status(s), "capture"));
    uint8_t idr[] = { 0, 0, VF_KEYFRAME | VF_START_SEQUENCE | VF_ESCAPE | VF_FRAME_FINISH,
                      0, 0, 0, 0, 0x65, 0x88 };
    video_frame(s, 0, idr, sizeof(idr));
    assert(!pictures);
    now_ms += 200;
    encoder(s, "Desktop OpenGL NV12 + libx264 main (4 threads)");
    steam_session_stats(s, &stats);
    assert(!stats.capture_unavailable && s->waiting_key && sent_count == 3);
    uint8_t delta[] = { 1, 0, VF_START_SEQUENCE | VF_ESCAPE | VF_FRAME_FINISH,
                        0, 0, 0, 0, 0x41, 0x88 };
    video_frame(s, 1, delta, sizeof(delta));
    assert(!pictures);
    idr[0] = 2;
    video_frame(s, 2, idr, sizeof(idr));
    assert(pictures == 1 && !s->waiting_key);
    free(s);
    test_parallel_slices();
    test_no_picture();
    test_answer_from_other_address();
    puts("Steam video: IDR requests, capture recovery, slice ordering, timeout, IDR reset, sequence wrap, no-picture retries and a PC with two addresses passed");
    return 0;
}
