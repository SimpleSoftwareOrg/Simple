#ifndef APPS_DEMO_HOST_TESTS_NEXT_KIT_H
#define APPS_DEMO_HOST_TESTS_NEXT_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "apps/demo/host/tests/order_kit.h"
#include "lib/drv/rootload/src/rootload_internal.h"

extern rootload_next next_kit;
extern const rawfile_place next_kit_place;
extern uint64_t next_kit_skipped;

__attribute__((warn_unused_result)) bool next_kit_let_write(bool allowed);
__attribute__((warn_unused_result)) const char *next_kit_start(void);
__attribute__((warn_unused_result)) const char *next_kit_start_again(void);
__attribute__((warn_unused_result)) bool next_kit_counts(void);
__attribute__((warn_unused_result)) rootswap_found next_kit_look(uint64_t now_ms);
__attribute__((warn_unused_result)) rootswap_found next_kit_look_once(uint64_t now_ms);
__attribute__((warn_unused_result)) bool next_kit_begin(uint64_t now_ms);
__attribute__((warn_unused_result)) bool next_kit_settle(uint64_t now_ms, const rootswap_ended *how);
__attribute__((warn_unused_result)) bool next_kit_stop(uint64_t now_ms);
__attribute__((warn_unused_result)) bool next_kit_instead(void);
__attribute__((warn_unused_result)) bool next_kit_wants_back(uint64_t now_ms);
__attribute__((warn_unused_result)) bool next_kit_switch(uint64_t now_ms);
void next_kit_end(rootswap_ended how);
__attribute__((warn_unused_result)) bool next_kit_runs(order_kit_file file);
__attribute__((warn_unused_result)) const rootanswer *next_kit_answer(void);

#endif
