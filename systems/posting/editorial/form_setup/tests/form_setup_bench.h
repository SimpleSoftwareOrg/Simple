#ifndef SYSTEMS_POSTING_EDITORIAL_FORM_SETUP_TESTS_FORM_SETUP_BENCH_H
#define SYSTEMS_POSTING_EDITORIAL_FORM_SETUP_TESTS_FORM_SETUP_BENCH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evtest/evtest.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/editorial/drafting/drafting.h"
#include "systems/posting/editorial/editorial_inputs/editorial_forms.h"
#include "systems/posting/editorial/editorial_rules/rules.h"
#include "systems/posting/editorial/form_setup/form_setup.h"
#include "systems/posting/editorial/posting_setup/posting_setup.h"
#include "systems/posting/shared/posting_content/posting_content.h"

enum { FORM_SETUP_BENCH_STEP = 131072, FORM_SETUP_BENCH_REPLY = 1024 };

bool form_setup_bench_open(void);
posting_content_state *form_setup_bench_content(void);
drafting_state *form_setup_bench_drafting(void);
rules_state *form_setup_bench_rules(void);
void form_setup_bench_route(uint16_t route_id, uint8_t channel, const char *lang);
void form_setup_bench_channel(uint8_t channel, const editorial_channel_desc *desc);
evtest_rc form_setup_bench_call_as(uint8_t caller, const char *args, uint32_t person, uint16_t tool);
evtest_rc form_setup_bench_call(const char *args, uint32_t person, uint16_t tool);
evtest_rc form_setup_bench_submit(const char *args);
uint32_t form_setup_bench_count(uint16_t kind);
bool form_setup_bench_output(uint16_t kind, ev_head *head, const unsigned char **payload);
bool form_setup_bench_output_at(uint16_t kind, uint32_t index, ev_head *head, const unsigned char **payload);
const char *form_setup_bench_reply(void);
bool form_setup_bench_failed(void);
bool form_setup_bench_audit(editorial_setup_audited *audit);

#endif
