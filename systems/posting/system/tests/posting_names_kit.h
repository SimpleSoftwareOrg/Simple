#ifndef SYSTEMS_POSTING_SYSTEM_TESTS_POSTING_NAMES_KIT_H
#define SYSTEMS_POSTING_SYSTEM_TESTS_POSTING_NAMES_KIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/posting/shared/posting_approval/posting_approval.h"
#include "systems/posting/system/tests/posting_approval_kit.h"

enum {
    POSTING_NAMES_COMPOSE = 22,
    POSTING_NAMES_WEEK = APPROVAL_KIT_START - 86400,
    POSTING_NAMES_FAR = APPROVAL_KIT_START + 2592000,
    POSTING_NAMES_PUBLISHED = 1,
    POSTING_NAMES_CANCELLED = 3,
    POSTING_NAMES_HIDDEN = 4,
    POSTING_NAMES_OTHER = 42,
    POSTING_NAMES_DAY = 86400,
    POSTING_NAMES_WITNESS = 90,
    POSTING_NAMES_MOST = 8,
    POSTING_NAMES_HASH_TEXT = 2 * EDITORIAL_HASH_BYTES + 1
};

extern const uint16_t POSTING_NAMES_FLAGS;
extern const char POSTING_NAMES_SENT[];
extern const char POSTING_NAMES_WITNESS_NAME[];
extern char posting_names_post[2 * EDITORIAL_ID_BYTES + 1];
extern char posting_names_night[2 * EDITORIAL_ID_BYTES + 1];

void posting_names_kit_hex(char *out, const uint8_t *bytes);
void posting_names_kit_event_hex(uint32_t event_num, char *out);
void posting_names_kit_events_from(char *out, size_t cap, const char *const *ids, uint32_t count);
void posting_names_kit_note_post(ctest_t *test);
__attribute__((warn_unused_result)) bool posting_names_kit_compose(ctest_t *test, const char *events);
__attribute__((warn_unused_result)) bool posting_names_kit_compose_numbered(ctest_t *test, uint32_t number, int64_t start_utc, const char *events);
void posting_names_kit_open(ctest_t *test);
void posting_names_kit_witness(ctest_t *test);
__attribute__((warn_unused_result)) const char *posting_names_kit_events(void);
void posting_names_kit_start_bare(ctest_t *test);
void posting_names_kit_start_named(ctest_t *test);
__attribute__((warn_unused_result)) bool posting_names_kit_tool(ctest_t *test, uint16_t tool, const char *more);
__attribute__((warn_unused_result)) bool posting_names_kit_hash(ctest_t *test, char *out);
__attribute__((warn_unused_result)) bool posting_names_kit_approve(ctest_t *test);
__attribute__((warn_unused_result)) bool posting_names_kit_approve_period(ctest_t *test, int64_t from_utc, int64_t to_utc, const char *hash);
void posting_names_kit_plan(ctest_t *test);
void posting_names_kit_send(ctest_t *test);
__attribute__((warn_unused_result)) bool posting_names_kit_alerts_say(ctest_t *test, const char *needle);

#endif
