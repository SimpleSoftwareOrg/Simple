#ifndef SYSTEMS_POSTING_SYSTEM_TESTS_POSTING_APPROVAL_KIT_H
#define SYSTEMS_POSTING_SYSTEM_TESTS_POSTING_APPROVAL_KIT_H

#include "systems/posting/system/tests/posting_e2e_helpers.h"
#include "systems/posting/system/tests/posting_kit_type.h"

enum {
    APPROVAL_KIT_EVENT = 41,
    APPROVAL_KIT_PERSON = 20,
    APPROVAL_KIT_PICTURES = 3,
    APPROVAL_KIT_START = POSTING_BENCH_START_UTC + 7200
};

extern const char APPROVAL_KIT_BASE[];
extern const char APPROVAL_KIT_OTHER_BASE[];

__attribute__((warn_unused_result)) posting_bench *approval_kit_bench(void);
__attribute__((warn_unused_result)) size_t approval_kit_parts(posting_bench_part *parts, size_t cap);
void approval_kit_open(ctest_t *test, uint8_t channel, uint16_t flags);
void approval_kit_mode(ctest_t *test, uint8_t mode);
void approval_kit_address(ctest_t *test, const char *base);
void approval_kit_move_place(ctest_t *test);
void approval_kit_set_place(ctest_t *test, const char *value);
void approval_kit_slug(ctest_t *test, const char *slug);
void approval_kit_slug_of(ctest_t *test, uint32_t event_num, const char *slug);
void approval_kit_name(ctest_t *test, const char *name);
void approval_kit_name_of(ctest_t *test, uint32_t event_num, const char *name);
void approval_kit_restart(ctest_t *test);
void approval_kit_approve_in_the_old_form(void);
void approval_kit_event(ctest_t *test, int64_t start_utc, uint8_t status);
void approval_kit_event_until(ctest_t *test, int64_t start_utc, int64_t end_utc, uint8_t status);
void approval_kit_event_until_of(ctest_t *test, uint32_t event_num, int64_t start_utc, uint8_t status);
void approval_kit_other_brand_event(ctest_t *test, int64_t start_utc, uint8_t status);
void approval_kit_remove_event(ctest_t *test);
void approval_kit_remove_event_of(ctest_t *test, uint32_t event_num);
void approval_kit_schedule(ctest_t *test, uint8_t channel, int64_t due_utc);
void approval_kit_draft(ctest_t *test, uint8_t channel);
void approval_kit_draft_pictures(ctest_t *test, uint8_t channel, uint8_t count);
void approval_kit_schedule_pictures(ctest_t *test, uint8_t channel, uint8_t count, int64_t due_utc);
void approval_kit_run_to_call(ctest_t *test);
void approval_kit_answer(ctest_t *test, const char *body);
void approval_kit_no_send_leaves(ctest_t *test);
void approval_kit_one_send_leaves(ctest_t *test);
__attribute__((warn_unused_result)) uint32_t approval_kit_calls(void);
__attribute__((warn_unused_result)) bool approval_kit_repeat_call(uint16_t operation);
__attribute__((warn_unused_result)) uint32_t approval_kit_count(uint16_t kind);

__attribute__((warn_unused_result)) bool approval_kit_tool(ctest_t *test, uint16_t tool, const char *args);
__attribute__((warn_unused_result)) bool approval_kit_post_tool(ctest_t *test, uint16_t tool, const char *more);
__attribute__((warn_unused_result)) bool approval_kit_approve(ctest_t *test);
__attribute__((warn_unused_result)) bool approval_kit_deleted_by_hand(ctest_t *test);
__attribute__((warn_unused_result)) bool approval_kit_says(const char *needle);
__attribute__((warn_unused_result)) const char *approval_kit_reply(void);
__attribute__((warn_unused_result)) const posts_entry *approval_kit_post(void);

#endif
