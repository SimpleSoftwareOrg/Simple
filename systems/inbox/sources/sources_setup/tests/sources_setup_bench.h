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

bool sources_setup_bench_open(sources_setup_bench *bench);
bool sources_setup_bench_seed_owner(sources_setup_bench *bench, const char *email);
bool sources_setup_bench_add_person(sources_setup_bench *bench, uint32_t person, const char *name, const char *email);
bool sources_setup_bench_remove_person(sources_setup_bench *bench, uint32_t person);
typedef struct sources_setup_call_spec {
    uint8_t caller;
    uint8_t reserved[3];
    uint32_t person;
    uint16_t tool;
    uint16_t pad[3];
    const char *args_json;
} sources_setup_call_spec;

bool sources_setup_bench_call(sources_setup_bench *bench, const sources_setup_call_spec *spec);
bool sources_setup_bench_last_reply(call_reply *fixed, char *text, size_t cap);
bool sources_setup_bench_last_viewed(sources_setup_viewed *viewed);
uint32_t sources_setup_bench_viewed_count(void);
uint32_t sources_setup_bench_enabled_count(void);
uint32_t sources_setup_bench_settings_count(void);
const telegram_in_poll *sources_setup_bench_telegram(void);
const reviews_in_poll *sources_setup_bench_reviews(void);
const hooks_in_book *sources_setup_bench_hooks(void);
const submit_ask_book *sources_setup_bench_submit(void);
const sources_setup_audit_book *sources_setup_bench_audit(void);
const sources_setup_config_book *sources_setup_bench_config(void);
void sources_setup_bench_hex(const uint8_t *bytes, size_t count, char *out);

#endif
