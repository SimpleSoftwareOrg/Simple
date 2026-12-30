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

__attribute__((warn_unused_result)) gbp_parse_input gbp_pbench_input(uint16_t operation, uint16_t status, const char *body);
__attribute__((warn_unused_result)) channels_done_arg gbp_pbench_done_of(const outcall_result *result);

__attribute__((warn_unused_result)) bool gbp_pbench_open(void);
__attribute__((warn_unused_result)) evwire_report gbp_pbench_last_report(void);
__attribute__((warn_unused_result)) evtest_rc gbp_pbench_last_open_rc(void);
__attribute__((warn_unused_result)) bool gbp_pbench_start(uint64_t starts);
__attribute__((warn_unused_result)) uint64_t gbp_pbench_fold_go(uint16_t service, uint16_t operation, uint32_t call);
__attribute__((warn_unused_result)) uint64_t gbp_pbench_fold_go_ref(uint16_t service, uint16_t operation, uint32_t call, const char *ref);
void gbp_pbench_seed_start(int64_t from_utc);
__attribute__((warn_unused_result)) posting_content_state *gbp_pbench_content(void);
void gbp_pbench_seed_content(const char *title, uint8_t approved);
__attribute__((warn_unused_result)) bool gbp_pbench_seed_service(void);
__attribute__((warn_unused_result)) evtest_rc gbp_pbench_step_answered(const outcall_answered *event, core_str_t body);
__attribute__((warn_unused_result)) evtest_rc gbp_pbench_step_answered_declared(const outcall_answered *event, core_str_t tail,
                                                                                uint32_t declared_bytes);
__attribute__((warn_unused_result)) uint32_t gbp_pbench_outputs(void);
__attribute__((warn_unused_result)) bool gbp_pbench_output(uint32_t index, ev_head *head, const unsigned char **payload);
__attribute__((warn_unused_result)) bool gbp_pbench_result(outcall_result *out);
__attribute__((warn_unused_result)) const gbp_parse_state *gbp_pbench_state(void);

#endif
