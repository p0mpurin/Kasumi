#ifndef AGENT_H_
#define AGENT_H_

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "base64.h"
#include "ice.h"
#include "socket.h"
#include "stun.h"
#include "utils.h"

#ifndef AGENT_MAX_DESCRIPTION
#define AGENT_MAX_DESCRIPTION 40960
#endif

#ifndef AGENT_MAX_CANDIDATES
#define AGENT_MAX_CANDIDATES 10
#endif

#ifndef AGENT_MAX_CANDIDATE_PAIRS
#define AGENT_MAX_CANDIDATE_PAIRS 100
#endif

typedef enum AgentState {

  AGENT_STATE_GATHERING_ENDED = 0,
  AGENT_STATE_GATHERING_STARTED,
  AGENT_STATE_GATHERING_COMPLETED,

} AgentState;

typedef enum AgentMode {

  AGENT_MODE_CONTROLLED = 0,
  AGENT_MODE_CONTROLLING

} AgentMode;

typedef struct Agent Agent;

struct Agent {
  char remote_ufrag[ICE_UFRAG_LENGTH + 1];
  char remote_upwd[ICE_UPWD_LENGTH + 1];

  char local_ufrag[ICE_UFRAG_LENGTH + 1];
  char local_upwd[ICE_UPWD_LENGTH + 1];

  IceCandidate local_candidates[AGENT_MAX_CANDIDATES];
  IceCandidate remote_candidates[AGENT_MAX_CANDIDATES];

  int local_candidates_count;
  int remote_candidates_count;

  UdpSocket udp_sockets[2];

  Address host_addr;
  int b_host_addr;
  uint64_t binding_request_time;
  uint32_t last_binding_request_sent_ms;
  /* Answer an inbound check with our own at once and learn peer-reflexive
   * remotes (Kasumi: Xbox Remote Play only; off for every other stream). */
  int triggered_checks;
  uint32_t smoothed_binding_rtt_ms;
  uint32_t gather_requests_sent;
  uint32_t gather_responses_received;
  uint32_t connectivity_requests_sent;
  uint32_t connectivity_requests_attempted;
  uint32_t connectivity_send_failures;
  int connectivity_last_errno;
  uint32_t udp_datagrams_received;
  uint32_t stun_datagrams_received;
  uint32_t valid_binding_responses;
  AgentState state;

  AgentMode mode;

  IceCandidatePair candidate_pairs[AGENT_MAX_CANDIDATE_PAIRS];
  IceCandidatePair* selected_pair;
  IceCandidatePair* nominated_pair;

  int candidate_pairs_num;
  int use_candidate;
  uint32_t transaction_id[3];
};

typedef struct AgentCandidatePairStats {
  int total;
  int frozen;
  int inprogress;
  int succeeded;
  int failed;
} AgentCandidatePairStats;

void agent_gather_candidate(Agent* agent, const char* urls, const char* username, const char* credential);

void agent_create_ice_credential(Agent* agent);

void agent_get_local_description(Agent* agent, char* description, int length);

int agent_send(Agent* agent, const uint8_t* buf, int len);

int agent_recv(Agent* agent, uint8_t* buf, int len);

int agent_recv_nonblocking(Agent* agent, uint8_t* buf, int len);

void agent_set_remote_description(Agent* agent, char* description);

int agent_select_candidate_pair(Agent* agent);

int agent_fail_nominated_remote(Agent* agent);

int agent_connectivity_check(Agent* agent);

/* A binding request on the selected pair once connected (consent
 * freshness); its response updates the smoothed round-trip time. */
void agent_send_consent_check(Agent* agent);

void agent_clear_candidates(Agent* agent);

int agent_create(Agent* agent);

void agent_destroy(Agent* agent);

void agent_update_candidate_pairs(Agent* agent);

void agent_sort_candidate_pairs(Agent* agent);

void agent_get_candidate_pair_stats(Agent* agent, AgentCandidatePairStats* stats);

int agent_get_rtt_ms(Agent* agent);

void agent_get_io_stats(Agent* agent, uint32_t* gather_sent, uint32_t* gather_received,
                        uint32_t* checks_sent, uint32_t* udp_received,
                        uint32_t* stun_received, uint32_t* valid_responses,
                        uint32_t* checks_attempted, uint32_t* send_failures,
                        int* last_send_errno);

/* Kasumi: select() timing on the media socket (3DS builds). */
extern unsigned agent_select_calls;
extern uint64_t agent_select_us_total, agent_select_us_max;

#endif  // AGENT_H_
