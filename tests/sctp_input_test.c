/* Controller states through a Wi-Fi freeze on the data channel (GeForce NOW
 * and Xbox): the built-in SCTP against a fake peer that acknowledges with
 * SACKs and takes FORWARD-TSN, over a link that can be cut. */
#include "../vendor/libpeer/src/sctp.c"

#define CHECK(cond) do { if (!(cond)) { fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); exit(1); } } while (0)

static uint32_t g_now = 1000000;
static int g_link = 1, g_prsctp = 1;
static uint32_t g_cum;            /* the peer's cumulative TSN */
static unsigned char g_seen[1 << 20];
static int g_state;               /* the newest state the game was given */
static int g_oldest_late;         /* how far back a late state reached */
static unsigned g_reliable;

void diagnostic_log(const char* component, const char* format, ...) { (void)component; (void)format; }
uint32_t ports_get_monotonic_time(void) { return g_now; }
uint32_t ports_get_epoch_time(void) { return g_now; }

int dtls_srtp_write(DtlsSrtp* dtls, const uint8_t* buf, size_t len) {
  (void)dtls;
  if (!g_link)
    return (int)len;
  const uint8_t* chunk = buf + sizeof(SctpHeader);
  uint32_t tsn;
  memcpy(&tsn, chunk + 4, 4);
  tsn = ntohl(tsn);
  if (chunk[0] == SCTP_FORWARD_TSN) {
    CHECK(g_prsctp);
    if ((int32_t)(tsn - g_cum) > 0)
      g_cum = tsn;
  } else if (chunk[0] == SCTP_DATA && (int32_t)(tsn - g_cum) > 0 && !g_seen[tsn]) {
    const SctpDataChunk* data = (const SctpDataChunk*)chunk;
    int value;
    memcpy(&value, data->data, sizeof(value));
    g_seen[tsn] = 1;
    if (value < 0)
      ++g_reliable;
    else {
      if (g_state - value > g_oldest_late)
        g_oldest_late = g_state - value;
      g_state = value;
    }
  }
  while (g_seen[g_cum + 1])
    ++g_cum;
  return (int)len;
}

static void sack(Sctp* sctp) {
  uint8_t chunk[sizeof(SctpSackChunk)] = {0};
  SctpSackChunk* s = (SctpSackChunk*)chunk;
  s->cumulative_tsn_ack = htonl(g_cum);
  sctp_rtx_ack(sctp, s, sizeof(chunk));
}

static int g_value;

/* One main loop: 4 ms, a new state each time (a stick on the move). */
static int step(Sctp* sctp, int link) {
  g_link = link;
  g_now += 4;
  sctp_tick(sctp);
  ++g_value;
  const int sent = sctp_outgoing_data_lossy(sctp, (char*)&g_value, sizeof(g_value), PPID_BINARY, 0) >= 0;
  if (link)
    sack(sctp);
  return sent;
}

static void run(unsigned freeze_ms, int reliable_first) {
  static Sctp sctp;
  static int dummy;
  memset(&sctp, 0, sizeof(sctp));
  memset(g_seen, 0, sizeof(g_seen));
  sctp.connected = 1;
  sctp.tsn = 1234;
  sctp.dtls_srtp = (DtlsSrtp*)&dummy;
  sctp_rtx(&sctp)->peer_prsctp = 1;
  g_cum = 1233;
  g_state = g_value = g_oldest_late = 0;
  g_reliable = 0;
  for (unsigned i = 0; i < 100; i++)
    CHECK(step(&sctp, 1));
  /* What the Xbox stream asks for during a freeze: a keyframe, reliably. */
  int message = -1;
  if (reliable_first) {
    g_link = 0;
    CHECK(sctp_outgoing_data(&sctp, (char*)&message, sizeof(message), PPID_BINARY, 0) >= 0);
  }
  for (unsigned t = 0; t < freeze_ms; t += 4)
    step(&sctp, 0);
  /* A click or key during the freeze always finds room. */
  CHECK(sctp_outgoing_data(&sctp, (char*)&message, sizeof(message), PPID_BINARY, 0) >= 0);
  g_oldest_late = 0;
  unsigned waited = 0;
  const int before = g_value;
  for (; waited < 10000 && g_state <= before; waited += 4)
    step(&sctp, 1);
  unsigned refused = 0;
  for (unsigned t = 0; t < 3000; t += 4)
    refused += !step(&sctp, 1);
  printf("sctp: %u ms freeze%s: new input after %u ms, %u states refused in the next 3 s\n", freeze_ms,
         reliable_first ? " with a reliable message" : "", waited, refused);
  CHECK(waited <= 100);
  CHECK(refused <= 25);
  CHECK(g_oldest_late == 0);
  CHECK(g_reliable == 1u + (unsigned)reliable_first);
  CHECK(g_state == g_value);
  CHECK((int32_t)(g_cum - (sctp.tsn - 1)) == 0);
  sctp_destroy_association(&sctp);
}

int main(void) {
  const unsigned freezes[] = {500, 2000, 5000, 9000};
  for (unsigned i = 0; i < 4; i++) {
    run(freezes[i], 0);
    run(freezes[i], 1);
  }
  puts("sctp_input_test: ok");
  return 0;
}
