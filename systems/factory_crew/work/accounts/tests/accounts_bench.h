#ifndef SYSTEMS_FACTORY_CREW_WORK_ACCOUNTS_TESTS_ACCOUNTS_BENCH_H
#define SYSTEMS_FACTORY_CREW_WORK_ACCOUNTS_TESTS_ACCOUNTS_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evtest/evtest.h"
#include "systems/factory_crew/work/accounts/accounts.h"

enum { BENCH_OWNER = 1, BENCH_SECOND_OWNER = 2, BENCH_GUEST = 7, BENCH_STRANGER = 8 };

enum { BENCH_SECOND_US = 1000000, BENCH_HOUR_S = 3600, BENCH_DAY_S = 86400, BENCH_DIGEST_FILL = 0xA7 };

typedef struct bench_rule {
    uint8_t vendor;
    uint8_t login_on_server;
    uint8_t account_change;
} bench_rule;

__attribute__((warn_unused_result)) bool accounts_bench_open(void);
__attribute__((warn_unused_result)) const accounts_book *accounts_bench_book(void);
__attribute__((warn_unused_result)) int64_t accounts_bench_now(void);
void accounts_bench_pass(uint32_t seconds);
void accounts_bench_lose_time(void);
void accounts_bench_find_time(int64_t time_us);

__attribute__((warn_unused_result)) uint64_t accounts_bench_next_number(void);
__attribute__((warn_unused_result)) uint8_t accounts_bench_ask(const crew_asked *asked, const char *text);
__attribute__((warn_unused_result)) uint8_t accounts_bench_say(uint8_t what, uint64_t person, uint64_t account, uint64_t value);
__attribute__((warn_unused_result)) uint8_t accounts_bench_lend(uint64_t account, uint64_t person, uint64_t goal, int64_t until_us);
__attribute__((warn_unused_result)) uint8_t accounts_bench_bind(uint64_t person, uint64_t account, uint64_t goal);
__attribute__((warn_unused_result)) uint64_t accounts_bench_add(uint64_t person, uint8_t vendor);
__attribute__((warn_unused_result)) uint8_t accounts_bench_rule(const bench_rule *rule);
__attribute__((warn_unused_result)) bool accounts_bench_seat(const crew_seat_asked *seat);
__attribute__((warn_unused_result)) bool accounts_bench_goal(uint64_t person, uint64_t goal);
__attribute__((warn_unused_result)) bool accounts_bench_tick(void);
__attribute__((warn_unused_result)) bool accounts_bench_restart(void);

__attribute__((warn_unused_result)) bool accounts_bench_output(uint16_t kind, uint32_t which, void *payload, uint32_t bytes);
__attribute__((warn_unused_result)) uint32_t accounts_bench_count(uint16_t kind);
__attribute__((warn_unused_result)) uint32_t accounts_bench_outputs(void);
__attribute__((warn_unused_result)) uint64_t accounts_bench_bound(uint64_t person, uint64_t goal, uint8_t vendor);
__attribute__((warn_unused_result)) bool accounts_bench_may_use(uint64_t account, uint64_t person, uint64_t goal);
__attribute__((warn_unused_result)) bool accounts_bench_folds_again(void);

#endif
