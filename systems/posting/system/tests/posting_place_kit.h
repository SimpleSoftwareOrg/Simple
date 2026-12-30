#ifndef SYSTEMS_POSTING_SYSTEM_TESTS_POSTING_PLACE_KIT_H
#define SYSTEMS_POSTING_SYSTEM_TESTS_POSTING_PLACE_KIT_H

#include "systems/posting/system/tests/posting_approval_kit.h"

enum {
    PLACE_KIT_SOON = POSTING_BENCH_START_UTC + 120
};

extern const char PLACE_KIT_MAIN[];
extern const char PLACE_KIT_OWN[];
extern const char PLACE_KIT_OTHER[];

__attribute__((warn_unused_result)) editorial_route_set place_kit_rule(uint8_t brand, uint8_t flags);
void place_kit_route(ctest_t *test, const editorial_route_set *rule);
void place_kit_ids(ctest_t *test, uint16_t route_id, const char *value);
void place_kit_event(ctest_t *test, uint8_t brand, uint8_t extra_brands, uint8_t kind);
void place_kit_drafting_on(ctest_t *test, uint8_t enabled);
__attribute__((warn_unused_result)) bool place_kit_drafted_tool(ctest_t *test, uint16_t tool, const char *more);
__attribute__((warn_unused_result)) bool place_kit_drafted_approve(ctest_t *test);
__attribute__((warn_unused_result)) bool place_kit_drafted_schedule(ctest_t *test);
__attribute__((warn_unused_result)) bool place_kit_went_to(const char *value);

#endif
