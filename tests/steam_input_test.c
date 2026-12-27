/* Steam Link input through a Wi-Fi freeze: a fake PC that takes the control
 * channel in order, as Steam does, and a link that can be cut. Includes the
 * session's source to start it already streaming. */
#include "../source/steam_session.c"

#define CHECK(cond) do { if (!(cond)) { fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); exit(1); } } while (0)

static uint64_t g_now = 1000000;
static bool g_link = true;

/* The PC: packets by id, delivered in order; the last pad it was given. */
static bool g_have[65536];
static uint8_t g_pad[65536][18];
static uint8_t g_type[65536];
static uint16_t g_next;
static uint64_t g_sequence;
static uint8_t g_game[18];
static unsigned g_clicks_down, g_clicks_up;

void diagnostic_log(const char *component, const char *format, ...) { (void)component; (void)format; }
void diagnostic_flag(const char *code, const char *format, ...) { (void)code; (void)format; }
uint64_t steam_now_ms(void) { return g_now; }
int steam_udp_open(void) { return 1; }
void steam_udp_close(int sock) { (void)sock; }
/* One packet from the PC, when a test has put one here. */
static uint8_t g_incoming[64];
static size_t g_incoming_size;
int steam_udp_recv(int sock, void *data, size_t cap, uint32_t *ip, uint16_t *port)
{
    (void)sock; (void)port;
    const size_t size = g_incoming_size;
    if (!size || size > cap) return 0;
    memcpy(data, g_incoming, size);
    *ip = 1;
    g_incoming_size = 0;
    return (int)size;
}
bool steam_udp_wait(int sock, int ms) { (void)sock; (void)ms; return false; }
void steam_ip_format(uint32_t ip, char *out, size_t size) { (void)ip; if (size) out[0] = '\0'; }
bool steam_random(void *out, size_t size) { memset(out, 7, size); return true; }
uint32_t steam_crc32c(const void *data, size_t size) { (void)data; (void)size; return 0; }
bool steam_hmac_sha256(const uint8_t *key, size_t key_size, const void *in, size_t size, uint8_t out[32])
{ (void)key; (void)key_size; (void)in; (void)size; memset(out, 0, 32); return true; }
int steam_cbc_decrypt(const uint8_t *key, size_t key_size, const uint8_t iv[16], const uint8_t *in, size_t size,
                      uint8_t *out, size_t cap)
{ (void)key; (void)key_size; (void)iv; (void)in; (void)size; (void)out; (void)cap; return -1; }
int steam_sym_decrypt(const uint8_t *key, size_t key_size, const uint8_t *in, size_t size, uint8_t *out, size_t cap)
{ (void)key; (void)key_size; (void)in; (void)size; (void)out; (void)cap; return -1; }
int steam_frame_decrypt(const uint8_t *key, size_t key_size, const uint8_t *in, size_t size, uint8_t *out, size_t cap,
                        uint64_t *sequence, const uint8_t **message)
{ (void)key; (void)key_size; (void)in; (void)size; (void)out; (void)cap; (void)sequence; (void)message; return -1; }
/* "Encrypted": the sequence number, then the message as it is. */
size_t steam_frame_encrypt(const uint8_t *key, size_t key_size, uint64_t sequence, const void *in, size_t size,
                           uint8_t *out, size_t cap)
{
    (void)key; (void)key_size;
    if (size + 8 > cap) return 0;
    memcpy(out, &sequence, 8);
    memcpy(out + 8, in, size);
    return size + 8;
}

/* The field `path` leads to, one nested message at a time. */
static bool dig(const uint8_t *data, size_t size, const unsigned *path, unsigned depth, PbField *out)
{
    PbReader r;
    pb_reader(&r, data, size);
    while (pb_next(&r, out))
        if (out->field == path[0]) return depth == 1 || dig(out->data, out->size, path + 1, depth - 1, out);
    return false;
}

static SteamSession *g_session;

bool steam_udp_send(int sock, uint32_t ip, uint16_t port, const void *data, size_t size)
{
    (void)sock; (void)ip; (void)port;
    const uint8_t *p = data;
    if (!g_link || p[4] != CH_CONTROL || (p[0] & 0x7f) != PKT_RELIABLE) return true;
    const uint16_t id = get16(p + 7);
    if ((uint16_t)(id - g_next) < 0x8000 && !g_have[id]) {
        static const unsigned path[] = { 1, 3, 1, 2, 1 };
        const uint8_t *body = p + HEADER_SIZE;
        PbField f;
        uint64_t sequence;
        memcpy(&sequence, body + 1, 8);
        g_have[id] = true;
        g_type[id] = body[0];
        /* Numbers follow the packets: a skipped one would end all input. */
        CHECK(sequence == g_sequence + (uint16_t)(id - g_next));
        if (body[0] == CTL_REMOTE_HID) {
            CHECK(dig(body + 9, size - HEADER_SIZE - 13, path, 5, &f) && f.size == HID_REPORT_SIZE);
            memcpy(g_pad[id], f.data, 18);
        }
    }
    while (g_have[g_next]) {
        if (g_type[g_next] == CTL_REMOTE_HID) memcpy(g_game, g_pad[g_next], 18);
        g_clicks_down += g_type[g_next] == CTL_MOUSE_DOWN;
        g_clicks_up += g_type[g_next] == CTL_MOUSE_UP;
        g_have[g_next++] = false;
        ++g_sequence;
    }
    return true;
}

static void step(const SteamPad *pad, bool link)
{
    g_link = link;
    g_now += 4;
    if (pad) steam_session_set_pad(g_session, pad);
    if (link) {
        g_session->last_heard_at = g_now;
        on_ack(g_session, CH_CONTROL, (uint16_t)(g_next - 1), NULL, 0);
    }
    steam_session_tick(g_session);
}

static uint16_t game_buttons(void) { return get16(g_game + 16); }

static void start(void)
{
    const SteamSessionConfig config = { .host_ip = 1, .port = 1, .key_size = 16 };
    memset(g_have, 0, sizeof(g_have));
    memset(g_game, 0, sizeof(g_game));
    g_next = 0;
    g_sequence = 0;
    g_link = true;
    g_session = steam_session_open(&config, NULL);
    CHECK(g_session);
    g_session->state = STEAM_SESSION_STREAMING;
    g_session->video_seen = true;
    g_session->waiting_key = false;
    g_session->last_keepalive_at = g_now;
    g_session->hid_started = true;
}

/* A held with the stick moving when the Wi-Fi freezes; A let go during it. */
static void test_release_in_freeze(unsigned freeze_ms)
{
    start();
    SteamPad pad = { .buttons = STEAM_PAD_A };
    for (unsigned i = 0; i < 100; ++i) { pad.axes[0] = (int16_t)(i * 100); step(&pad, true); }
    CHECK(game_buttons() == STEAM_PAD_A);
    for (unsigned t = 0; t < freeze_ms; t += 4) {
        pad.axes[0] = (int16_t)(t * 7);
        if (t > freeze_ms / 2) pad.buttons = 0;
        if (t > freeze_ms * 3 / 4) pad.axes[0] = 0;
        step(&pad, false);
    }
    /* Back: the game must see the release, and a new press, within a second. */
    pad.buttons = STEAM_PAD_B;
    unsigned waited = 0;
    for (; waited < 10000 && game_buttons() != STEAM_PAD_B; waited += 4) step(&pad, true);
    printf("steam: %u ms freeze, new input in the game after %u ms\n", freeze_ms, waited);
    CHECK(waited <= 1000);
    CHECK(get16(g_game) == 0);
    steam_session_close(g_session);
}

/* The state at the end of the freeze is the last one ever: nothing changes
 * afterwards to carry it. */
static void test_release_then_still(void)
{
    start();
    SteamPad pad = { .buttons = STEAM_PAD_A };
    for (unsigned i = 0; i < 100; ++i) step(&pad, true);
    for (unsigned t = 0; t < 4000; t += 4) {
        pad.axes[0] = (int16_t)(t < 3900 ? t * 7 : 0);
        if (t >= 3900) pad.buttons = 0;
        step(&pad, false);
    }
    for (unsigned t = 0; t < 1000; t += 4) step(&pad, true);
    CHECK(game_buttons() == 0 && get16(g_game) == 0);
    steam_session_close(g_session);
}

/* Clicks made during a freeze with the pointer moving still arrive in pairs. */
static void test_clicks_in_freeze(void)
{
    start();
    g_clicks_down = g_clicks_up = 0;
    for (unsigned t = 0; t < 4000; t += 4) {
        step(NULL, false);
        steam_session_mouse_move(g_session, 3, 1);
        if (t == 3000) CHECK(steam_session_mouse_button(g_session, true));
        if (t == 3100) CHECK(steam_session_mouse_button(g_session, false));
    }
    for (unsigned t = 0; t < 1000; t += 4) step(NULL, true);
    CHECK(g_clicks_down == 1 && g_clicks_up == 1);
    steam_session_close(g_session);
}

/* A burst of NACKs must not use up the retries of a packet: giving up on it
 * leaves a gap in an ordered channel, and no input after it arrives. */
static void test_nack_burst(void)
{
    start();
    SteamPad pad = { .buttons = STEAM_PAD_A };
    step(&pad, true);
    pad.buttons = 0;
    for (unsigned t = 0; t < 2000; t += 4) {
        step(&pad, false);
        memset(g_incoming, 0, sizeof(g_incoming));
        g_incoming[0] = PKT_NACK;
        g_incoming[4] = CH_CONTROL;
        g_incoming_size = HEADER_SIZE;
        CHECK(steam_session_receive(g_session) == 1);
    }
    CHECK(g_session->stats.abandoned == 0);
    for (unsigned t = 0; t < 1000; t += 4) step(&pad, true);
    CHECK(game_buttons() == 0);
    steam_session_close(g_session);
}

/* HOME Menu: everything is let go at once, however recent the last state. */
static void test_release_pad(void)
{
    start();
    SteamPad pad = { .buttons = STEAM_PAD_A, .axes = { 30000 } };
    for (unsigned i = 0; i < 10; ++i) step(&pad, true);
    pad.axes[0] = 20000;
    steam_session_set_pad(g_session, &pad);
    steam_session_release_pad(g_session);
    CHECK(game_buttons() == 0 && get16(g_game) == 0);
    for (unsigned i = 0; i < 10; ++i) step(&pad, true);
    CHECK(game_buttons() == STEAM_PAD_A);
    steam_session_close(g_session);
}

int main(void)
{
    test_release_in_freeze(1000);
    test_release_in_freeze(3000);
    test_release_in_freeze(8000);
    test_release_then_still();
    test_clicks_in_freeze();
    test_nack_burst();
    test_release_pad();
    puts("steam_input_test: ok");
    return 0;
}
