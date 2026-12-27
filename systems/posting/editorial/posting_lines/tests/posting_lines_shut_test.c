#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/posting_lines/posting_lines.h"

enum { SHUT_ALL = POSTING_SHUT_DISABLED | POSTING_SHUT_OFF | POSTING_SHUT_NO_KEY, SHUT_ROOM = 512 };

static char shut_room[SHUT_ROOM];
static char shut_plain[SHUT_ROOM];

static const char *shut_todo(uint8_t shut, uint8_t sends) {
    memset(shut_room, 0, sizeof shut_room);
    posting_view_buf buf = {.data = shut_room, .cap = sizeof shut_room - 1u, .shut = shut};
    posting_lines_put_todo(&buf, (core_str_t){0}, "call withdraw", sends);
    return shut_room;
}

static const char *shut_as_before(void) {
    memset(shut_plain, 0, sizeof shut_plain);
    posting_view_buf buf = {.data = shut_plain, .cap = sizeof shut_plain - 1u};
    posting_lines_put_todo(&buf, (core_str_t){0}, "call withdraw", POSTING_SENDS);
    return shut_plain;
}

static void t_shut_nothing_changes_without_a_mark_or_a_closed_gate(ctest_t *test) {
    CHECK(test, strstr(shut_as_before(), " do=call withdraw") != NULL);
    for (uint8_t shut = 0u; shut <= SHUT_ALL; shut++) {
        for (uint8_t sends = 0u; sends <= SHUT_ALL; sends++) {
            if ((shut & sends) != 0u) continue;
            CHECK_EQ_STR(test, shut_todo(shut, sends), shut_as_before());
        }
    }
}

static void t_shut_words_stand_before_the_step(ctest_t *test) {
    CHECK(test, strstr(shut_todo(POSTING_SHUT_DISABLED, POSTING_SENDS),
                       " do=first switch the channel on in its settings with channel_set; call withdraw") != NULL);
    CHECK(test, strstr(shut_todo(POSTING_SHUT_OFF, POSTING_SENDS), " do=first switch publishing on with switch_set; call withdraw") != NULL);
    CHECK(test, strstr(shut_todo(POSTING_SHUT_NO_KEY, POSTING_SENDS),
                       " do=first put the key for this channel in place on the server; call withdraw") != NULL);
    CHECK(test, strstr(shut_todo(SHUT_ALL, POSTING_SENDS),
                       " do=first switch the channel on in its settings with channel_set and switch publishing on with switch_set"
                       " and put the key for this channel in place on the server; call withdraw") != NULL);
}

static void t_shut_a_gate_the_step_names_is_not_said_twice(ctest_t *test) {
    CHECK(test, strstr(shut_todo(SHUT_ALL, POSTING_SENDS_NAMES_OFF), "switch_set") == NULL);
    CHECK(test, strstr(shut_todo(SHUT_ALL, POSTING_SENDS_NAMES_DISABLED), "channel_set") == NULL);
    CHECK(test, strstr(shut_todo(SHUT_ALL, POSTING_SENDS_NAMES_KEY), "the key") == NULL);
}

static void t_shut_the_page_part_holds_the_words_of_the_row(ctest_t *test) {
    posting_parts parts = {0};
    memset(shut_room, 0, sizeof shut_room);
    posting_view_buf buf = {.data = shut_room, .cap = sizeof shut_room - 1u, .shut = POSTING_SHUT_OFF, .parts = &parts};
    posting_view_buf_part(&buf, POSTING_PART_DO, " do=");
    posting_view_buf_put_shut(&buf, POSTING_SENDS);
    posting_view_buf_cstr(&buf, "call withdraw");
    posting_view_buf_part_end(&buf);
    const core_str_t part = posting_view_buf_part_of(&buf, POSTING_PART_DO);
    CHECK_EQ_U64(test, part.len + strlen(" do="), strlen(shut_room));
    CHECK(test, part.ptr != NULL && memcmp(part.ptr, shut_room + strlen(" do="), part.len) == 0);
}

CTEST_SUITE("posting_lines_shut",
            {"nothing_changes_without_a_mark_or_a_closed_gate", t_shut_nothing_changes_without_a_mark_or_a_closed_gate},
            {"words_stand_before_the_step", t_shut_words_stand_before_the_step},
            {"a_gate_the_step_names_is_not_said_twice", t_shut_a_gate_the_step_names_is_not_said_twice},
            {"the_page_part_holds_the_words_of_the_row", t_shut_the_page_part_holds_the_words_of_the_row})
