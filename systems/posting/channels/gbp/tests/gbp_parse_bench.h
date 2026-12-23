#ifndef SYSTEMS_POSTING_CHANNELS_GBP_TESTS_GBP_PARSE_BENCH_H
#define SYSTEMS_POSTING_CHANNELS_GBP_TESTS_GBP_PARSE_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/channels/gbp/gbp.h"

enum {
    GBP_PBENCH_SYSTEM = 7,
    GBP_PBENCH_CALL = 23,
    GBP_PBENCH_START_UTC = 1769889600,
    GBP_PBENCH_EVENT_UTC = 1769976000,
    GBP_PBENCH_OFFSET_S = 7200
};

gbp_parse_input gbp_pbench_input(uint16_t operation, uint16_t status, const char *body);
channels_done_arg gbp_pbench_done_of(const outcall_result *result);

bool gbp_pbench_open(void);
evwire_report gbp_pbench_last_report(void);
evtest_rc gbp_pbench_last_open_rc(void);
bool gbp_pbench_start(uint64_t starts);
uint64_t gbp_pbench_fold_go(uint16_t service, uint16_t operation, uint32_t call);
uint64_t gbp_pbench_fold_go_ref(uint16_t service, uint16_t operation, uint32_t call, const char *ref);
void gbp_pbench_seed_start(int64_t from_utc);
posting_content_state *gbp_pbench_content(void);
void gbp_pbench_seed_content(const char *title, uint8_t approved);
bool gbp_pbench_seed_service(void);
evtest_rc gbp_pbench_step_answered(const outcall_answered *event, core_str_t body);
evtest_rc gbp_pbench_step_answered_declared(const outcall_answered *event, core_str_t tail,
                                            uint32_t declared_bytes);
uint32_t gbp_pbench_outputs(void);
bool gbp_pbench_output(uint32_t index, ev_head *head, const unsigned char **payload);
bool gbp_pbench_result(outcall_result *out);
const gbp_parse_state *gbp_pbench_state(void);

#endif
