#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/posting_lines/posting_lines.h"

static char posting_lines_parts_room[256];
static char posting_lines_parts_plain[256];

static void posting_lines_parts_check(ctest_t *test, const posting_view_buf *buf, posting_part part, const char *expected) {
    core_str_t got = posting_view_buf_part_of(buf, part);
    size_t want_len = strlen(expected);
    CHECK_EQ_U64(test, got.len, want_len);
    if (want_len == 0u) return;
    CHECK(test, got.ptr != NULL && memcmp(got.ptr, expected, want_len) == 0);
}

static void posting_lines_parts_put_more(posting_view_buf *buf) {
    posting_view_buf_part_cstr(buf, POSTING_PART_STATE, " state=", "draft");
    posting_view_buf_part_cstr(buf, POSTING_PART_HASH, " hash=", "abcd");
    posting_view_buf_part_cstr(buf, POSTING_PART_BUTTON, " button=", "none");
    posting_view_buf_part_cstr(buf, POSTING_PART_PLACE, " place=", "chat");
    posting_view_buf_part_cstr(buf, POSTING_PART_AFTER, " after=", "soon");
    posting_view_buf_part_cstr(buf, POSTING_PART_WRITTEN, " written=", "person");
    posting_view_buf_part_cstr(buf, POSTING_PART_ONLINE, " online=", "live");
}

static void posting_lines_parts_check_more(ctest_t *test, const posting_view_buf *buf) {
    posting_lines_parts_check(test, buf, POSTING_PART_STATE, "draft");
    posting_lines_parts_check(test, buf, POSTING_PART_HASH, "abcd");
    posting_lines_parts_check(test, buf, POSTING_PART_BUTTON, "none");
    posting_lines_parts_check(test, buf, POSTING_PART_PLACE, "chat");
    posting_lines_parts_check(test, buf, POSTING_PART_AFTER, "soon");
    posting_lines_parts_check(test, buf, POSTING_PART_WRITTEN, "person");
    posting_lines_parts_check(test, buf, POSTING_PART_ONLINE, "live");
}

static void t_posting_lines_parts_in_order_and_closed(ctest_t *test) {
    posting_parts parts = {0};
    posting_view_buf buf = {.data = posting_lines_parts_room, .cap = sizeof posting_lines_parts_room - 1u, .parts = &parts};
    uint8_t pub_id[EDITORIAL_ID_BYTES] = {0x30u};
    posting_view_buf_part_cstr(&buf, POSTING_PART_OTHER, " rev=", "2");
    posting_view_buf_part_cstr(&buf, POSTING_PART_REASON, " reason=", "late");
    posting_view_buf_part_cstr(&buf, POSTING_PART_ACTION, " action=", "resolve");
    posting_view_buf_part_id(&buf, POSTING_PART_PUB, " pub_id=", pub_id);
    posting_view_buf_part_cstr(&buf, POSTING_PART_DO, " do=", "check it");
    posting_view_buf_part_cstr(&buf, POSTING_PART_PROPOSED, " proposed=", "2027-01-20 09:00");
    posting_view_buf_part_cstr(&buf, POSTING_PART_CHANNEL, " channel=", "news");
    posting_lines_parts_put_more(&buf);
    posting_view_buf_part_end(&buf);
    posting_lines_parts_room[buf.used] = '\0';
    CHECK_EQ_U64(test, parts.twice, 0u);
    CHECK_EQ_U64(test, parts.open, POSTING_PART_NONE);
    posting_lines_parts_check(test, &buf, POSTING_PART_OTHER, "2");
    posting_lines_parts_check(test, &buf, POSTING_PART_REASON, "late");
    posting_lines_parts_check(test, &buf, POSTING_PART_ACTION, "resolve");
    posting_lines_parts_check(test, &buf, POSTING_PART_PUB, "30000000000000000000000000000000");
    posting_lines_parts_check(test, &buf, POSTING_PART_DO, "check it");
    posting_lines_parts_check(test, &buf, POSTING_PART_PROPOSED, "2027-01-20 09:00");
    posting_lines_parts_check(test, &buf, POSTING_PART_CHANNEL, "news");
    posting_lines_parts_check_more(test, &buf);
}

static void t_posting_lines_parts_empty_and_twice(ctest_t *test) {
    posting_parts parts = {0};
    posting_view_buf buf = {.data = posting_lines_parts_room, .cap = sizeof posting_lines_parts_room - 1u, .parts = &parts};
    posting_view_buf_part(&buf, POSTING_PART_REASON, " reason=");
    posting_view_buf_part_cstr(&buf, POSTING_PART_ACTION, " action=", "first");
    posting_view_buf_part_cstr(&buf, POSTING_PART_ACTION, " action=", "second");
    posting_view_buf_part_cstr(&buf, POSTING_PART_OTHER, " rev=", "1");
    posting_view_buf_part_cstr(&buf, POSTING_PART_OTHER, " ts=", "9");
    posting_view_buf_part_end(&buf);
    posting_lines_parts_check(test, &buf, POSTING_PART_REASON, "");
    posting_lines_parts_check(test, &buf, POSTING_PART_ACTION, "first");
    posting_lines_parts_check(test, &buf, POSTING_PART_OTHER, "1");
    CHECK_EQ_U64(test, parts.twice, (uint64_t)(1u << POSTING_PART_ACTION));
    CHECK(test, (parts.twice & (1u << POSTING_PART_OTHER)) == 0u);
    CHECK_EQ_STR(test, posting_lines_parts_room, " reason= action=first action=second rev=1 ts=9");
}

static void t_posting_lines_parts_null_and_unknown(ctest_t *test) {
    posting_parts parts = {0};
    posting_view_buf with_parts = {.data = posting_lines_parts_room, .cap = sizeof posting_lines_parts_room - 1u, .parts = &parts};
    posting_view_buf no_parts = {.data = posting_lines_parts_plain, .cap = sizeof posting_lines_parts_plain - 1u, .parts = NULL};
    posting_view_buf_part(NULL, POSTING_PART_REASON, " reason=");
    posting_view_buf_part_end(NULL);
    CHECK_EQ_U64(test, posting_view_buf_part_of(NULL, POSTING_PART_REASON).len, 0u);
    CHECK_EQ_U64(test, posting_view_buf_part_of(&no_parts, POSTING_PART_REASON).len, 0u);
    posting_view_buf_part_cstr(&with_parts, POSTING_PART_REASON, " reason=", "ok");
    posting_view_buf_part_cstr(&with_parts, POSTING_PART_NONE, " bad=", "x");
    posting_view_buf_part_cstr(&with_parts, POSTING_PARTS, " over=", "y");
    posting_view_buf_part_cstr(&no_parts, POSTING_PART_REASON, " reason=", "ok");
    posting_view_buf_cstr(&no_parts, " bad=x over=y");
    posting_lines_parts_room[with_parts.used] = '\0';
    posting_lines_parts_plain[no_parts.used] = '\0';
    CHECK_EQ_STR(test, posting_lines_parts_room, posting_lines_parts_plain);
    posting_lines_parts_check(test, &with_parts, POSTING_PART_REASON, "ok");
    CHECK_EQ_U64(test, posting_view_buf_part_of(&with_parts, POSTING_PART_NONE).len, 0u);
    CHECK_EQ_U64(test, posting_view_buf_part_of(&with_parts, POSTING_PARTS).len, 0u);
    CHECK_EQ_U64(test, posting_view_buf_part_of(&with_parts, POSTING_PART_PROPOSED).len, 0u);
}

static void t_posting_lines_parts_exact_fit_and_overflow(ctest_t *test) {
    static posting_parts exact_parts;
    static posting_parts over_parts;
    static posting_parts label_parts;
    posting_view_buf exact = {.data = posting_lines_parts_room, .cap = 22u, .parts = &exact_parts};
    posting_view_buf over = {.data = posting_lines_parts_plain, .cap = 21u, .parts = &over_parts};
    posting_view_buf label_over = {.data = posting_lines_parts_plain, .cap = 17u, .parts = &label_parts};
    memset(&exact_parts, 0, sizeof exact_parts);
    memset(&over_parts, 0, sizeof over_parts);
    memset(&label_parts, 0, sizeof label_parts);
    posting_view_buf_part_cstr(&exact, POSTING_PART_ACTION, " action=", "ok");
    posting_view_buf_part_cstr(&exact, POSTING_PART_REASON, " reason=", "four");
    CHECK(test, !exact.overflow);
    CHECK_EQ_U64(test, exact.used, 22u);
    posting_lines_parts_check(test, &exact, POSTING_PART_ACTION, "ok");
    posting_lines_parts_check(test, &exact, POSTING_PART_REASON, "four");
    posting_view_buf_part_cstr(&over, POSTING_PART_ACTION, " action=", "ok");
    posting_view_buf_part_cstr(&over, POSTING_PART_REASON, " reason=", "four");
    CHECK(test, over.overflow);
    CHECK_EQ_U64(test, posting_view_buf_part_of(&over, POSTING_PART_ACTION).len, 0u);
    CHECK_EQ_U64(test, posting_view_buf_part_of(&over, POSTING_PART_REASON).len, 0u);
    posting_view_buf_part_cstr(&label_over, POSTING_PART_ACTION, " action=", "ok");
    posting_view_buf_part_cstr(&label_over, POSTING_PART_REASON, " reason=", "four");
    CHECK(test, label_over.overflow);
    CHECK_EQ_U64(test, posting_view_buf_part_of(&label_over, POSTING_PART_ACTION).len, 0u);
    CHECK_EQ_U64(test, posting_view_buf_part_of(&label_over, POSTING_PART_REASON).len, 0u);
}

static void t_posting_lines_parts_open_and_rewind(ctest_t *test) {
    posting_parts parts = {0};
    posting_view_buf buf = {.data = posting_lines_parts_room, .cap = sizeof posting_lines_parts_room - 1u, .parts = &parts};
    size_t mark;
    posting_view_buf_part_cstr(&buf, POSTING_PART_REASON, " reason=", "keep");
    mark = buf.used;
    posting_view_buf_part_cstr(&buf, POSTING_PART_ACTION, " action=", "drop");
    posting_lines_parts_check(test, &buf, POSTING_PART_ACTION, "drop");
    buf.used = mark;
    posting_lines_parts_check(test, &buf, POSTING_PART_REASON, "keep");
    CHECK_EQ_U64(test, posting_view_buf_part_of(&buf, POSTING_PART_ACTION).len, 0u);
    buf.used = 4u;
    CHECK_EQ_U64(test, posting_view_buf_part_of(&buf, POSTING_PART_REASON).len, 0u);
}

static void t_posting_lines_parts_numbers_and_online_twice(ctest_t *test) {
    posting_parts parts = {0};
    posting_view_buf buf = {.data = posting_lines_parts_room, .cap = sizeof posting_lines_parts_room - 1u, .parts = &parts};
    CHECK_EQ_U64(test, POSTING_PART_STATE, 8u);
    CHECK_EQ_U64(test, POSTING_PART_HASH, 9u);
    CHECK_EQ_U64(test, POSTING_PART_BUTTON, 10u);
    CHECK_EQ_U64(test, POSTING_PART_PLACE, 11u);
    CHECK_EQ_U64(test, POSTING_PART_AFTER, 12u);
    CHECK_EQ_U64(test, POSTING_PART_WRITTEN, 13u);
    CHECK_EQ_U64(test, POSTING_PART_ONLINE, 14u);
    CHECK_EQ_U64(test, POSTING_PARTS, 15u);
    CHECK_EQ_U64(test, sizeof(posting_parts), 128u);
    posting_view_buf_part_cstr(&buf, POSTING_PART_ONLINE, "online: ", "first");
    posting_view_buf_part_cstr(&buf, POSTING_PART_ONLINE, "online: ", "second");
    posting_view_buf_part_cstr(&buf, (posting_part)15, "bad: ", "x");
    posting_view_buf_part_end(&buf);
    posting_lines_parts_check(test, &buf, POSTING_PART_ONLINE, "first");
    CHECK_EQ_U64(test, parts.twice, 1u << 14u);
    CHECK_EQ_U64(test, posting_view_buf_part_of(&buf, (posting_part)15).len, 0u);
}

static void posting_lines_parts_apply_step(posting_view_buf *buf, uint8_t kind) {
    posting_view_buf_part_cstr(buf, POSTING_PART_DO, "do: ", kind == 1u ? "approve" : "step");
    if (kind == 1u) {
        posting_view_buf_mark_step(buf, "approve");
    } else if (kind == 2u) {
        posting_view_buf_mark_step(buf, "reject");
    }
}

static void t_posting_lines_parts_step_pairs(ctest_t *test) {
    static const uint8_t expected[3][3] = {
        {2u, 2u, 2u},
        {0u, 1u, 2u},
        {2u, 2u, 2u},
    };
    for (uint8_t first = 0u; first < 3u; first++) {
        for (uint8_t second = 0u; second < 3u; second++) {
            posting_parts parts = {0};
            posting_view_buf buf = {.data = posting_lines_parts_room,
                                    .cap = sizeof posting_lines_parts_room - 1u, .parts = &parts};
            posting_lines_parts_apply_step(&buf, first);
            posting_lines_parts_apply_step(&buf, second);
            CHECK_EQ_U64(test, parts.against_yes, expected[first][second]);
        }
    }
}

static void posting_lines_parts_check_mark(ctest_t *test, const posting_view_buf *buf, uint8_t want_mark) {
    CHECK(test, posting_view_buf_part_of(buf, POSTING_PART_DO).len > 0u);
    CHECK_EQ_U64(test, buf->parts->against_yes, want_mark);
    CHECK(test, buf->parts->against_yes != 0u);
}

static void t_posting_lines_parts_writer_marks(ctest_t *test) {
    uint8_t pub_id[EDITORIAL_ID_BYTES] = {0x31u};
    uint8_t post_id[EDITORIAL_ID_BYTES] = {0x11u};
    posting_parts parts = {0};
    posting_view_buf buf = {.data = posting_lines_parts_room,
                            .cap = sizeof posting_lines_parts_room - 1u, .parts = &parts};
    posting_view_put_no_step(&buf, "do: ", "nothing to do", "\n");
    posting_lines_parts_check_mark(test, &buf, 2u);
    parts = (posting_parts){0};
    buf = (posting_view_buf){.data = posting_lines_parts_room, .cap = sizeof posting_lines_parts_room - 1u, .parts = &parts};
    posting_lines_put_missing(&buf, 1u, post_id, true);
    posting_lines_parts_check_mark(test, &buf, 2u);
    parts = (posting_parts){0};
    buf = (posting_view_buf){.data = posting_lines_parts_room, .cap = sizeof posting_lines_parts_room - 1u, .parts = &parts};
    posting_lines_put_leaving_step(&buf, pub_id, true, false);
    posting_lines_parts_check_mark(test, &buf, 2u);
    parts = (posting_parts){0};
    buf = (posting_view_buf){.data = posting_lines_parts_room, .cap = sizeof posting_lines_parts_room - 1u, .parts = &parts};
    posting_lines_put_leaving_step(&buf, pub_id, false, true);
    posting_lines_parts_check_mark(test, &buf, 2u);
    parts = (posting_parts){0};
    buf = (posting_view_buf){.data = posting_lines_parts_room, .cap = sizeof posting_lines_parts_room - 1u, .parts = &parts};
    posting_lines_put_too_late(&buf);
    posting_lines_parts_check_mark(test, &buf, 2u);
}

CTEST_SUITE("posting_lines_parts",
            {"in_order_and_closed", t_posting_lines_parts_in_order_and_closed},
            {"empty_and_twice", t_posting_lines_parts_empty_and_twice},
            {"null_and_unknown", t_posting_lines_parts_null_and_unknown},
            {"exact_fit_and_overflow", t_posting_lines_parts_exact_fit_and_overflow},
            {"open_and_rewind", t_posting_lines_parts_open_and_rewind},
            {"numbers_and_online_twice", t_posting_lines_parts_numbers_and_online_twice},
            {"step_pairs", t_posting_lines_parts_step_pairs},
            {"writer_marks", t_posting_lines_parts_writer_marks})
