#ifndef SYSTEMS_POSTING_CHANNELS_GBP_TESTS_GBP_REQUEST_BENCH_H
#define SYSTEMS_POSTING_CHANNELS_GBP_TESTS_GBP_REQUEST_BENCH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/fmt/cred/cred.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/channels/gbp/gbp.h"

enum {
    GBP_BENCH_SYSTEM = 7,
    GBP_BENCH_CALL_NUM = 17,
    GBP_BENCH_BUDGET_MS = 10000,
    GBP_BENCH_START_UTC = 1769889600,
    GBP_BENCH_END_UTC = 1769911200,
    GBP_BENCH_OFFSET_S = 7200,
    GBP_BENCH_SECRETS = 6,
    GBP_BENCH_PATH_ROOM = 2 * CRED_PATH_MAX,
    GBP_BENCH_AUTH_ROOM = 2 * CRED_AUTHORIZATION_MAX,
    GBP_BENCH_BODY_ROOM = 2 * CRED_BODY_MAX
};

typedef struct gbp_bench_parts {
    core_str_t method;
    core_str_t host;
    core_str_t path;
    core_str_t type;
    core_str_t auth;
    core_str_t capture;
    core_str_t body;
} gbp_bench_parts;

typedef struct gbp_bench_sent {
    outcall_request fixed;
    gbp_bench_parts parts;
    core_str_t path;
    core_str_t auth;
    core_str_t body;
} gbp_bench_sent;

typedef struct gbp_bench_secrets {
    const char *name[GBP_BENCH_SECRETS];
    const char *value[GBP_BENCH_SECRETS];
    bool taken[GBP_BENCH_SECRETS];
} gbp_bench_secrets;

extern const char gbp_fx_account[];
extern const char gbp_fx_location[];
extern const char gbp_fx_client_id[];
extern const char gbp_fx_client_secret[];
extern const char gbp_fx_refresh_token[];
extern const char gbp_fx_access_token[];
extern const char gbp_fx_remote_name[];

__attribute__((warn_unused_result)) gbp_request_call gbp_bench_call_of(uint16_t operation, uint64_t go_seq);
__attribute__((warn_unused_result)) gbp_post_input gbp_bench_post(void);
__attribute__((warn_unused_result)) bool gbp_bench_parts_of(const outcall_request *fixed, const unsigned char *tail, uint32_t tail_len,
                                                            gbp_bench_parts *parts);
__attribute__((warn_unused_result)) bool gbp_bench_fill_parts(const gbp_bench_secrets *secrets, gbp_bench_sent *sent);
__attribute__((warn_unused_result)) const gbp_bench_secrets *gbp_bench_default_secrets(void);
__attribute__((warn_unused_result)) bool gbp_bench_holds(const void *bytes, size_t count, const char *needle);
__attribute__((warn_unused_result)) bool gbp_bench_str_is(core_str_t text, const char *want);

__attribute__((warn_unused_result)) bool gbp_bench_open(void);
void gbp_bench_set_small_scratch(bool enabled);
void gbp_bench_seed(const gbp_post_input *input, bool with_ids, bool approved);
void gbp_bench_fill_pub(outcall_go *outgoing);
void gbp_bench_known(const char *remote_id);
void gbp_bench_bare(void);
void gbp_bench_link(const char *base, const char *slug);
void gbp_bench_pictures(uint8_t count, const char *url);
void gbp_bench_set_now_us(int64_t now_us);
__attribute__((warn_unused_result)) evtest_rc gbp_bench_step_go(const outcall_go *outgoing);
__attribute__((warn_unused_result)) uint32_t gbp_bench_outputs(void);
__attribute__((warn_unused_result)) bool gbp_bench_output(uint32_t index, ev_head *head, const unsigned char **payload);
void gbp_bench_move_place(void);
void gbp_bench_place_id(uint8_t kind, const char *value);
__attribute__((warn_unused_result)) bool gbp_bench_is_refused(uint64_t go_seq);
__attribute__((warn_unused_result)) bool gbp_bench_is_refused_code(uint64_t go_seq, uint32_t code);
__attribute__((warn_unused_result)) uint64_t gbp_bench_last_seq(void);

#endif
