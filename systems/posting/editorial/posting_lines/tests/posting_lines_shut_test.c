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

static void t_shut_words_stand_behind_the_step(ctest_t *test) {
    CHECK(test, strstr(shut_todo(POSTING_SHUT_DISABLED, POSTING_SENDS),
                       " do=call withdraw; at the end switch the channel on in its settings with channel_set, until then nothing") != NULL);
    CHECK(test, strstr(shut_todo(POSTING_SHUT_OFF, POSTING_SENDS),
                       " do=call withdraw; at the end switch publishing on with switch_set, until then nothing goes out there") != NULL);
    CHECK(test, strstr(shut_todo(POSTING_SHUT_NO_KEY, POSTING_SENDS),
                       " do=call withdraw; at the end put the key for this channel in place on the server, until then") != NULL);
    CHECK(test, strstr(shut_todo(SHUT_ALL, POSTING_SENDS),
                       "; at the end switch the channel on in its settings with channel_set and put the key for this channel in place"
                       " on the server and switch publishing on with switch_set, until then nothing goes out there") != NULL);
}

static const char *shut_unread(uint8_t more, bool is_step) {
    static const uint8_t post[EDITORIAL_ID_BYTES] = {0x30u};
    memset(shut_room, 0, sizeof shut_room);
    posting_view_buf buf = {.data = shut_room, .cap = sizeof shut_room - 1u, .shut = POSTING_SHUT_OFF};
    posting_view_buf_keep_unread(&buf, post, more, false);
    if (is_step) (void)posting_view_buf_put_read_step(&buf);
    else posting_lines_put_todo(&buf, (core_str_t){0}, "call withdraw", POSTING_SENDS);
    return shut_room;
}

static void t_shut_an_unread_post_is_read_before_the_switch(ctest_t *test) {
    CHECK(test, strstr(shut_unread(0u, false), " do=call withdraw; nothing goes out there yet, and post 30000000000000000000000000000000"
                                               " has to be read before it does: see its row") != NULL);
    CHECK(test, strstr(shut_unread(0u, false), "switch_set") == NULL);
    CHECK(test, strstr(shut_unread(2u, true), " action=show post_id=30000000000000000000000000000000 do=first read post "
                                              "30000000000000000000000000000000 (and 2 more) with show: ") != NULL);
    CHECK(test, strstr(shut_unread(0u, true), "then edit, approve and schedule; then switch publishing on with switch_set") != NULL);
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
    posting_view_buf_cstr(&buf, "call withdraw");
    posting_view_buf_put_shut(&buf, POSTING_SENDS);
    posting_view_buf_part_end(&buf);
    const core_str_t part = posting_view_buf_part_of(&buf, POSTING_PART_DO);
    CHECK_EQ_U64(test, part.len + strlen(" do="), strlen(shut_room));
    CHECK(test, part.ptr != NULL && memcmp(part.ptr, shut_room + strlen(" do="), part.len) == 0);
}

static const uint8_t SHUT_ID[EDITORIAL_ID_BYTES] = {'i', 'd', ' ', 'm', 'u', 's', 't', ' ', 's', 't', 'a', 'y', ' ', 'i', 'n', '!'};

static bool shut_shows_the_raw_id(const posting_view_buf *buf) {
    for (size_t offset = 0u; offset + EDITORIAL_ID_BYTES <= buf->used; offset++) {
        if (memcmp(buf->data + offset, SHUT_ID, EDITORIAL_ID_BYTES) == 0) return true;
    }
    return false;
}

static bool shut_append_row(posting_view_buf *buf) {
    const size_t mark = buf->used;
    buf->shut = POSTING_SHUT_OFF;
    posting_view_buf_keep_unread(buf, SHUT_ID, 0u, false);
    posting_lines_put_todo(buf, (core_str_t){0}, "call withdraw", POSTING_SENDS);
    buf->shut = 0u;
    posting_view_buf_drop_unread(buf);
    if (!buf->overflow) return true;
    buf->used = mark;
    buf->overflow = false;
    return false;
}

static void t_shut_the_borrowed_room_is_given_back(ctest_t *test) {
    memset(shut_room, 0, sizeof shut_room);
    posting_view_buf buf = {.data = shut_room, .cap = sizeof shut_room - 1u};
    CHECK(test, shut_append_row(&buf));
    const size_t one = buf.used;
    CHECK(test, shut_append_row(&buf));
    CHECK_EQ_U64(test, buf.used, 2u * one);
    CHECK_EQ_U64(test, buf.cap, sizeof shut_room - 1u);
    CHECK(test, !shut_shows_the_raw_id(&buf));
}

static void t_shut_a_row_that_no_longer_fits_is_taken_back_whole(ctest_t *test) {
    memset(shut_room, 0, sizeof shut_room);
    posting_view_buf buf = {.data = shut_room, .cap = sizeof shut_room - 1u};
    CHECK(test, shut_append_row(&buf));
    const size_t one = buf.used;
    for (size_t spare = 0u; spare < one + EDITORIAL_ID_BYTES; spare++) {
        buf.used = one;
        buf.cap = one + spare;
        const bool fits = shut_append_row(&buf);
        CHECK_EQ_U64(test, buf.cap, one + spare);
        CHECK_EQ_U64(test, buf.used, fits ? 2u * one : one);
        CHECK(test, !shut_shows_the_raw_id(&buf));
    }
}

static void t_shut_an_answer_that_is_too_long_says_where_it_was_cut(ctest_t *test) {
    static const char end[] = "(cut here)\n";
    char room[24];
    posting_view_buf buf = {.data = room, .cap = sizeof room};
    posting_view_buf_cstr(&buf, "first line\n");
    posting_view_buf_end_cut(&buf, (core_str_t){end, sizeof end - 1u});
    CHECK_EQ_U64(test, buf.used, sizeof "first line\n" - 1u);
    posting_view_buf_cstr(&buf, "the next one");
    posting_view_buf_cstr(&buf, " is too long");
    posting_view_buf_cstr(&buf, "!");
    CHECK(test, buf.overflow);
    posting_view_buf_end_cut(&buf, (core_str_t){end, sizeof end - 1u});
    CHECK(test, !buf.overflow);
    CHECK_EQ_U64(test, buf.used, sizeof "first line\n(cut here)\n" - 1u);
    CHECK(test, memcmp(room, "first line\n(cut here)\n", buf.used) == 0);
}

CTEST_SUITE("posting_lines_shut",
            {"the_borrowed_room_is_given_back", t_shut_the_borrowed_room_is_given_back},
            {"a_row_that_no_longer_fits_is_taken_back_whole", t_shut_a_row_that_no_longer_fits_is_taken_back_whole},
            {"nothing_changes_without_a_mark_or_a_closed_gate", t_shut_nothing_changes_without_a_mark_or_a_closed_gate},
            {"words_stand_behind_the_step", t_shut_words_stand_behind_the_step},
            {"an_unread_post_is_read_before_the_switch", t_shut_an_unread_post_is_read_before_the_switch},
            {"a_gate_the_step_names_is_not_said_twice", t_shut_a_gate_the_step_names_is_not_said_twice},
            {"the_page_part_holds_the_words_of_the_row", t_shut_the_page_part_holds_the_words_of_the_row},
            {"an_answer_that_is_too_long_says_where_it_was_cut", t_shut_an_answer_that_is_too_long_says_where_it_was_cut})
