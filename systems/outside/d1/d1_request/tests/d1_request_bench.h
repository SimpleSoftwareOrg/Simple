#ifndef SYSTEMS_OUTSIDE_D1_D1_REQUEST_TESTS_D1_REQUEST_BENCH_H
#define SYSTEMS_OUTSIDE_D1_D1_REQUEST_TESTS_D1_REQUEST_BENCH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/fmt/cred/cred.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/outside/d1/catalog/d1_catalog.h"
#include "systems/outside/d1/d1_request/d1_request.h"
#include "systems/outside/foreign/outside_foreign.h"
#include "systems/outside/shared/outside_venue/outside_venue.h"
#include "systems/venue/reservations/catalog/reservations_catalog.h"

enum {
    BENCH_SYSTEM = 3,
    BENCH_CALL = 41,
    BENCH_BUDGET_MS = 10000,
    BENCH_TEXT_FIELDS = 5,
    BENCH_SECRETS = 4,
    BENCH_BODY_ROOM = 2 * CRED_BODY_MAX,
    BENCH_PATH_ROOM = 2 * CRED_PATH_MAX,
    BENCH_AUTH_ROOM = 2 * CRED_AUTHORIZATION_MAX
};

static const int64_t BENCH_AT_UTC = 1796497200;

typedef struct bench_parts {
    core_str_t method;
    core_str_t host;
    core_str_t path;
    core_str_t type;
    core_str_t auth;
    core_str_t capture;
    core_str_t body;
} bench_parts;

typedef struct bench_sent {
    outcall_request fixed;
    bench_parts parts;
    core_str_t path;
    core_str_t auth;
    core_str_t body;
} bench_sent;

typedef struct bench_secrets {
    const char *name[BENCH_SECRETS];
    const char *value[BENCH_SECRETS];
} bench_secrets;

extern const char fx_account[];
extern const char fx_database[];
extern const char d1_request_fx_token[];
extern const char fx_manage_key[];
extern const char fx_event_a[];
extern const char fx_event_b[];
extern const char fx_resv_a[];
extern const char fx_resv_b[];

extern const char fx_sql_resv_changed[];
extern const char fx_sql_resv_all[];
extern const char fx_sql_missing[];
extern const char fx_sql_check[];
extern const char fx_sql_series[];
extern const char fx_sql_events[];
extern const char fx_sql_event_content_head[];
extern const char fx_sql_event_content_tail[];
__attribute__((warn_unused_result)) core_str_t fx_sql_event_content_join(char room[5008]);
extern const char fx_sql_update[];
extern const char fx_sql_cancel[];
extern const char fx_sql_reinstate[];
extern const char fx_sql_book[];

__attribute__((warn_unused_result)) bool d1_request_bench_open(void);
__attribute__((warn_unused_result)) evtest_kit *d1_request_bench_kit(void);
__attribute__((warn_unused_result)) const outside_venue_venue *d1_request_bench_venue(void);
void d1_request_bench_at(int64_t utc_s);
__attribute__((warn_unused_result)) evtest_rc d1_request_bench_fold(uint16_t kind, const void *payload, uint32_t length);
__attribute__((warn_unused_result)) outcall_go d1_request_bench_go_of(uint16_t operation, const void *arg);
__attribute__((warn_unused_result)) evtest_rc d1_request_bench_step_go(const outcall_go *outgoing);
__attribute__((warn_unused_result)) evtest_rc d1_request_bench_go(uint16_t operation, const void *arg);
__attribute__((warn_unused_result)) uint64_t d1_request_bench_go_seq(void);
__attribute__((warn_unused_result)) uint32_t d1_request_bench_outputs(void);
__attribute__((warn_unused_result)) bool d1_request_bench_output(uint32_t index, ev_head *head, const unsigned char **payload);
__attribute__((warn_unused_result)) bool d1_request_bench_refused(void);
__attribute__((warn_unused_result)) bool d1_request_bench_fill_sent(bench_sent *sent);
__attribute__((warn_unused_result)) bool d1_request_bench_sent_of(bench_sent *sent);
__attribute__((warn_unused_result)) bool d1_request_bench_built(uint16_t operation, const void *arg, bench_sent *sent);
__attribute__((warn_unused_result)) const char *bench_body_of(const char *sql, const char *params);
__attribute__((warn_unused_result)) bool bench_body_is(const bench_sent *sent, const char *sql, const char *params);

void d1_request_fx_id(const char *uuid, uint8_t identity[D1_ID_BYTES]);
__attribute__((warn_unused_result)) core_str_t fx_str(const char *text);
__attribute__((warn_unused_result)) bool fx_contains(const void *bytes, size_t count, const char *needle);
__attribute__((warn_unused_result)) const char *d1_request_fx_repeat(const char *unit, size_t times);
__attribute__((warn_unused_result)) const char *d1_request_fx_numbered_id(const char *prefix, size_t number);
__attribute__((warn_unused_result)) reservations_requested fx_request(uint8_t kind, const char *resv, uint8_t fields);
__attribute__((warn_unused_result)) uint32_t fx_requested(reservations_requested *fixed, uint32_t change, const char *const texts[BENCH_TEXT_FIELDS]);
__attribute__((warn_unused_result)) bool fx_mirror(const char *uuid, const char *event, uint8_t status);
__attribute__((warn_unused_result)) bool fx_applied(uint32_t change);
__attribute__((warn_unused_result)) bool fx_change_arg(uint32_t change, uint8_t rounds, d1_arg_change *arg);
__attribute__((warn_unused_result)) uint32_t fx_prepared(reservations_requested *request, const char *const texts[BENCH_TEXT_FIELDS]);
__attribute__((warn_unused_result)) bool fx_change_built(uint16_t operation, uint32_t change, uint8_t rounds, bench_sent *sent);
__attribute__((warn_unused_result)) bool fx_param_is(core_str_t body, size_t place, const char *want);
__attribute__((warn_unused_result)) bool fx_sql_is(core_str_t body, const char *want);

__attribute__((warn_unused_result)) bool d1_request_bench_parts_of(const unsigned char *tail, uint32_t length, const outcall_request *fixed,
                                                                   bench_parts *parts);
__attribute__((warn_unused_result)) cred_rc d1_request_bench_fill(core_str_t template_bytes, uint32_t most, const bench_secrets *secrets, core_str_t *out);
__attribute__((warn_unused_result)) const bench_secrets *bench_default_secrets(void);

#endif
