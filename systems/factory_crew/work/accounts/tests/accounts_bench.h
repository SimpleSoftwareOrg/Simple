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

bool accounts_bench_open(void);
const accounts_book *accounts_bench_book(void);
int64_t accounts_bench_now(void);
void accounts_bench_pass(uint32_t seconds);
void accounts_bench_lose_time(void);
void accounts_bench_find_time(int64_t time_us);

uint64_t accounts_bench_next_number(void);
uint8_t accounts_bench_ask(const crew_asked *asked, const char *text);
uint8_t accounts_bench_say(uint8_t what, uint64_t person, uint64_t account, uint64_t value);
uint8_t accounts_bench_lend(uint64_t account, uint64_t person, uint64_t goal, int64_t until_us);
uint8_t accounts_bench_bind(uint64_t person, uint64_t account, uint64_t goal);
uint64_t accounts_bench_add(uint64_t person, uint8_t vendor);
uint8_t accounts_bench_rule(const bench_rule *rule);
bool accounts_bench_seat(const crew_seat_asked *seat);
bool accounts_bench_goal(uint64_t person, uint64_t goal);
bool accounts_bench_tick(void);
bool accounts_bench_restart(void);

bool accounts_bench_output(uint16_t kind, uint32_t which, void *payload, uint32_t bytes);
uint32_t accounts_bench_count(uint16_t kind);
uint32_t accounts_bench_outputs(void);
uint64_t accounts_bench_bound(uint64_t person, uint64_t goal, uint8_t vendor);
bool accounts_bench_may_use(uint64_t account, uint64_t person, uint64_t goal);
bool accounts_bench_folds_again(void);

#endif
