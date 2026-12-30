#ifndef SYSTEMS_POSTING_SYSTEM_TESTS_POSTING_NAMES_STORY_HELPERS_H
#define SYSTEMS_POSTING_SYSTEM_TESTS_POSTING_NAMES_STORY_HELPERS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/posting/shared/posting_approval/posting_approval.h"
#include "systems/posting/system/tests/posting_names_kit.h"

enum {
    POSTING_NAMES_STORY_MOVED = 0,
    POSTING_NAMES_STORY_ENDS_LATER = 1,
    POSTING_NAMES_STORY_RENAMED = 2,
    POSTING_NAMES_STORY_CANCELLED = 3,
    POSTING_NAMES_STORY_HIDDEN = 4,
    POSTING_NAMES_STORY_REMOVED = 5,
    POSTING_NAMES_STORY_CHANGE_COUNT = 6,
    POSTING_NAMES_STORY_SECOND = 52,
    POSTING_NAMES_STORY_SECOND_DAY = 3,
    POSTING_NAMES_STORY_EVENT_COUNT = 9,
    POSTING_NAMES_STORY_EIGHT = 8,
    POSTING_NAMES_STORY_WATCHED = 32,
    POSTING_NAMES_STORY_SEEK_S = 2606500,
    POSTING_NAMES_STORY_EVENT_LIST = 480
};

extern char posting_names_story_eight_list[POSTING_NAMES_STORY_EVENT_LIST];
extern char posting_names_story_nine_list[POSTING_NAMES_STORY_EVENT_LIST];
extern char posting_names_story_two_list[POSTING_NAMES_STORY_EVENT_LIST];

__attribute__((warn_unused_result)) uint32_t posting_names_story_count(const char *text, const char *needle);
void posting_names_story_no_name(ctest_t *test, const char *name);
void posting_names_story_no_hidden(ctest_t *test);
void posting_names_story_open(ctest_t *test);
void posting_names_story_start_named(ctest_t *test);
void posting_names_story_change(ctest_t *test, uint32_t variant);
__attribute__((warn_unused_result)) bool posting_names_story_change_is_named(uint32_t variant);
__attribute__((warn_unused_result)) bool posting_names_story_change_takes_it_out(uint32_t variant);
void posting_names_story_finish_change(ctest_t *test, uint32_t variant);
void posting_names_story_change_case(ctest_t *test, uint32_t variant);
void posting_names_story_nine_lists(ctest_t *test);
void posting_names_story_two_lists(ctest_t *test);
void posting_names_story_plan_restarted(ctest_t *test);
void posting_names_story_send_restarted(ctest_t *test);
void posting_names_story_begin_named_again(ctest_t *test);
void posting_names_story_moved_restarted(ctest_t *test);
void posting_names_story_second_event_restarted(ctest_t *test);
void posting_names_story_compose_two_restarted(ctest_t *test);
void posting_names_story_second_move_restarted(ctest_t *test);
void posting_names_story_second_restarted(ctest_t *test);
void posting_names_story_manual_setup(ctest_t *test);
void posting_names_story_desk_setup(ctest_t *test);
void posting_names_story_list_edit_renews_mark(ctest_t *test);

#endif
