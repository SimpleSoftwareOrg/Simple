#ifndef SYSTEMS_POSTING_EDITORIAL_WEEK_RULE_SETUP_TESTS_WEEK_RULE_SETUP_BENCH_H
#define SYSTEMS_POSTING_EDITORIAL_WEEK_RULE_SETUP_TESTS_WEEK_RULE_SETUP_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evtest/evtest.h"
#include "systems/posting/editorial/editorial_rules/rules.h"
#include "systems/posting/editorial/posting_setup/posting_setup.h"
#include "systems/posting/editorial/week_rule_setup/week_rule_setup.h"

enum { WEEK_RULE_SETUP_BENCH_STEP = 65536 };

bool week_rule_setup_bench_open(void);
void week_rule_setup_bench_reset(void);
posting_setup_state *week_rule_setup_bench_owners(void);
rules_state *week_rule_setup_bench_rules(void);
void week_rule_setup_bench_seed_owner(const char *email);
evtest_rc week_rule_setup_bench_submit(const char *args, uint8_t caller, uint32_t person, uint16_t tool);
uint32_t week_rule_setup_bench_count(uint16_t kind);
bool week_rule_setup_bench_output(uint16_t kind, uint32_t index, ev_head *head, const unsigned char **payload);

#endif
