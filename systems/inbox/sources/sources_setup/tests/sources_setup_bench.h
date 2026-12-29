#ifndef SYSTEMS_INBOX_SOURCES_SOURCES_SETUP_TESTS_SOURCES_SETUP_BENCH_H
#define SYSTEMS_INBOX_SOURCES_SOURCES_SETUP_TESTS_SOURCES_SETUP_BENCH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/inbox/foreign/inbox_foreign.h"
#include "systems/inbox/sources/catalog/sources_catalog.h"
#include "systems/inbox/sources/hooks_in/hooks_in.h"
#include "systems/inbox/sources/reviews_in/reviews_in.h"
#include "systems/inbox/sources/sources_setup/sources_setup.h"
#include "systems/inbox/sources/submit_ask/submit_ask.h"
#include "systems/inbox/sources/telegram_in/telegram_in.h"

enum {
    SOURCES_SETUP_BENCH_AREA = 1048576,
    SOURCES_SETUP_BENCH_JOURNAL = 2097152,
    SOURCES_SETUP_BENCH_START_S = 1769940000
};

typedef struct sources_setup_bench {
    evtest_kit kit;
    uint64_t next_conn;
    int64_t time_us;
} sources_setup_bench;

__attribute__((warn_unused_result)) bool sources_setup_bench_open(sources_setup_bench *bench);
__attribute__((warn_unused_result)) bool sources_setup_bench_seed_owner(sources_setup_bench *bench, const char *email);
__attribute__((warn_unused_result)) bool sources_setup_bench_add_person(sources_setup_bench *bench, uint32_t person, const char *name, const char *email);
__attribute__((warn_unused_result)) bool sources_setup_bench_remove_person(sources_setup_bench *bench, uint32_t person);
typedef struct sources_setup_call_spec {
    uint8_t caller;
    uint8_t reserved[3];
    uint32_t person;
    uint16_t tool;
    uint16_t pad[3];
    const char *args_json;
} sources_setup_call_spec;

__attribute__((warn_unused_result)) bool sources_setup_bench_call(sources_setup_bench *bench, const sources_setup_call_spec *spec);
__attribute__((warn_unused_result)) bool sources_setup_bench_last_reply(call_reply *fixed, char *text, size_t cap);
__attribute__((warn_unused_result)) bool sources_setup_bench_last_viewed(sources_setup_viewed *viewed);
__attribute__((warn_unused_result)) uint32_t sources_setup_bench_viewed_count(void);
__attribute__((warn_unused_result)) uint32_t sources_setup_bench_enabled_count(void);
__attribute__((warn_unused_result)) uint32_t sources_setup_bench_settings_count(void);
__attribute__((warn_unused_result)) const telegram_in_poll *sources_setup_bench_telegram(void);
__attribute__((warn_unused_result)) const reviews_in_poll *sources_setup_bench_reviews(void);
__attribute__((warn_unused_result)) const hooks_in_book *sources_setup_bench_hooks(void);
__attribute__((warn_unused_result)) const submit_ask_book *sources_setup_bench_submit(void);
__attribute__((warn_unused_result)) const sources_setup_audit_book *sources_setup_bench_audit(void);
__attribute__((warn_unused_result)) const sources_setup_config_book *sources_setup_bench_config(void);
void sources_setup_bench_hex(const uint8_t *bytes, size_t count, char *out);

typedef struct sources_setup_audit_actor {
    uint8_t caller;
    uint8_t reserved[3];
    uint32_t person;
} sources_setup_audit_actor;

typedef struct sources_setup_audit_case {
    uint16_t tool;
    uint8_t outcome;
    uint8_t reserved;
    const char *args;
    const char *reply;
} sources_setup_audit_case;

__attribute__((warn_unused_result)) bool sources_setup_audit_open(sources_setup_bench *bench);
__attribute__((warn_unused_result)) bool sources_setup_audit_call(sources_setup_bench *bench, uint16_t tool, const char *args);
__attribute__((warn_unused_result)) bool sources_setup_audit_call_as(sources_setup_bench *bench, const sources_setup_audit_actor *actor,
                                                                     uint16_t tool, const char *args);
__attribute__((warn_unused_result)) bool sources_setup_audit_raw_call(sources_setup_bench *bench, const call_request *request,
                                                                      const char *tail, uint32_t tail_bytes);
__attribute__((warn_unused_result)) bool sources_setup_audit_save(const sources_setup_bench *bench);
__attribute__((warn_unused_result)) bool sources_setup_audit_unchanged(const sources_setup_bench *bench);
__attribute__((warn_unused_result)) bool sources_setup_audit_refuse(void *test, sources_setup_bench *bench,
                                                                    const sources_setup_audit_case *spec);
__attribute__((warn_unused_result)) bool sources_setup_audit_last_reply(const sources_setup_bench *bench, call_reply *fixed,
                                                                        char *text, size_t cap);
__attribute__((warn_unused_result)) bool sources_setup_audit_last_viewed(const sources_setup_bench *bench, sources_setup_viewed *viewed);
__attribute__((warn_unused_result)) uint32_t sources_setup_audit_kind_count(const sources_setup_bench *bench, uint16_t kind);
__attribute__((warn_unused_result)) bool sources_setup_audit_only_reply_viewed(const sources_setup_bench *bench);
__attribute__((warn_unused_result)) bool sources_setup_audit_roles_copy(const sources_setup_bench *bench, sources_setup_roles_book *copy);

#endif
