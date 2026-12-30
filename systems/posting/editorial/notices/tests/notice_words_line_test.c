#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/missed_words/missed_words.h"
#include "systems/posting/editorial/notices/tests/notice_words_bench.h"

static notice_words_bench line_bench;

static const char *line_title(const char *title) {
    const posting_content_event *event;
    posting_view_buf buf = {.data = line_bench.text, .cap = sizeof line_bench.text - 1u};
    notice_bench_open(&line_bench);
    event = notice_bench_event(1u, title);
    memset(line_bench.text, 0, sizeof line_bench.text);
    notice_words_put_title(&buf, event);
    return line_bench.text;
}

static uint32_t line_count(const char *text) {
    uint32_t count = 0u;
    for (const char *place = text; *place != '\0'; place++) count += *place == '\n' ? 1u : 0u;
    return count;
}

static void t_notice_line_says_what_happened_and_what_to_do(ctest_t *test) {
    posting_alert_record *record;
    notice_bench_open(&line_bench);
    (void)notice_bench_event(1u, "Winter ball");
    record = notice_bench_add(&line_bench, 1u, POSTING_ALERT_POST_MISSED, MISSED_WORDS_LATE);
    record->limit_s = 7200u;
    record->due_utc = NOTICE_BENCH_START_S - 86400;
    CHECK_EQ_STR(test, notice_bench_write(&line_bench),
                 "test_a, \"Winter ball\", Tuesday, 26 January 2027 at 21:46, planned for Monday, 25 January 2027 at 21:46: "
                 "not sent, it was more than 2 h late. Next: schedule it again with at=now or a new time, or withdraw it.\n"
                 "Open in all: 1.");
}

static void t_notice_line_names_only_a_public_event(ctest_t *test) {
    posting_content_event *event;
    notice_bench_open(&line_bench);
    event = notice_bench_event(1u, "Winter ball");
    (void)notice_bench_add(&line_bench, 1u, POSTING_ALERT_DRAFT_WAIT, 0u);
    CHECK(test, strstr(notice_bench_write(&line_bench), "Winter ball") != NULL);
    for (uint8_t status = 0u; status < 6u; status++) {
        bool open = status == POSTING_CONTENT_STATUS_PUBLISHED || status == POSTING_CONTENT_STATUS_COMPLETED;
        event->status = status;
        CHECK(test, (strstr(notice_bench_write(&line_bench), "Winter ball") != NULL) == open);
        CHECK(test, strstr(line_bench.text, "test_a, ") != NULL && strstr(line_bench.text, "26 January 2027") != NULL);
    }
}

static void t_notice_title_is_short_and_clean(ctest_t *test) {
    CHECK_EQ_STR(test, line_title("Winter\nball\r\n\tat  nine\x7f"), "Winter ball at nine");
    CHECK_EQ_STR(test, line_title("Win\xE2\x80\xAE" "ter\xC2\x85" "ball\xE2\x80\xA8"), "Win ter ball");
    CHECK_EQ_STR(test, line_title("a\xFF" "b"), "a b");
    CHECK_EQ_STR(test, line_title("1234567890123456789012345678901234567890"), "1234567890123456789012345678901234567890");
    CHECK_EQ_STR(test, line_title("12345678901234567890123456789012345678901"),
                 "1234567890123456789012345678901234567890...");
    CHECK_EQ_STR(test, line_title("\xD0\x96\xD0\x96\xD0\x96\xD0\x96\xD0\x96\xD0\x96\xD0\x96\xD0\x96\xD0\x96\xD0\x96"
                                        "\xD0\x96\xD0\x96\xD0\x96\xD0\x96\xD0\x96\xD0\x96\xD0\x96\xD0\x96\xD0\x96\xD0\x96"),
                 "\xD0\x96\xD0\x96\xD0\x96\xD0\x96\xD0\x96\xD0\x96\xD0\x96\xD0\x96\xD0\x96\xD0\x96"
                 "\xD0\x96\xD0\x96\xD0\x96\xD0\x96\xD0\x96\xD0\x96\xD0\x96\xD0\x96\xD0\x96\xD0\x96");
}

static void t_notice_title_keeps_an_emoji_whole(ctest_t *test) {
    CHECK_EQ_STR(test, line_title("Party \u2764\uFE0F"), "Party \u2764\uFE0F");
    CHECK_EQ_STR(test, line_title("Party \u2764\uFE0F!"), "Party \u2764\uFE0F!");
    CHECK_EQ_STR(test, line_title("\U0001F468\u200D\U0001F469\u200D\U0001F467 Night"), "\U0001F468\u200D\U0001F469\u200D\U0001F467 Night");
    CHECK_EQ_STR(test, line_title("a\uFE0Fb"), "a b");
    CHECK_EQ_STR(test, line_title("\u2764\uFE0F\uFE0F\uFE0F\uFE0F\uFE0F\uFE0F\uFE0F\uFE0F\uFE0F\uFE0Fb"), "\u2764\uFE0F b");
    CHECK_EQ_STR(test, line_title("12345678901234567890123456789012345678\U0001F468\u200D\U0001F469"),
                 "12345678901234567890123456789012345678\U0001F468...");
    CHECK_EQ_STR(test, line_title("1234567890123456789012345678901234567\U0001F468\u200D\U0001F469"),
                 "1234567890123456789012345678901234567\U0001F468\u200D\U0001F469");
}

static void t_notice_many_drafts_are_one_line(ctest_t *test) {
    notice_bench_open(&line_bench);
    for (uint32_t num = 1u; num <= 23u; num++) (void)notice_bench_add(&line_bench, num, POSTING_ALERT_DRAFT_WAIT, 0u);
    CHECK_EQ_STR(test, notice_bench_write(&line_bench),
                 "23 posts, the first event on Tuesday, 26 January 2027 at 21:46: waiting for approval. "
                 "Next: look at it with show; approve refuses it now, and show says why.\nOpen in all: 23.");
}

static void t_notice_posts_of_a_stopped_channel_stand_in_its_line(ctest_t *test) {
    notice_bench_open(&line_bench);
    for (uint32_t num = 1u; num <= 40u; num++) {
        (void)notice_bench_add(&line_bench, num, POSTING_ALERT_PUB_WAIT, EDITORIAL_WAIT_AUTH_FAILED);
    }
    (void)notice_bench_add(&line_bench, 41u, POSTING_ALERT_CHANNEL_HALTED, 1u);
    CHECK_EQ_U64(test, line_count(notice_bench_write(&line_bench)), 1u);
    CHECK(test, strstr(line_bench.text, "test_a: the channel is stopped, the key is wrong or has expired; "
                                        "posts that wait for it: 40. Next: put the right key in place") == line_bench.text);
    CHECK(test, strstr(line_bench.text, "Open in all: 41.") != NULL);
}

static void t_notice_shows_five_lines_and_counts_the_rest(ctest_t *test) {
    notice_bench_open(&line_bench);
    for (uint8_t reason = 0u; reason < 10u; reason++) {
        (void)notice_bench_add(&line_bench, reason + 1u, POSTING_ALERT_DESK_STOPPED, reason);
    }
    (void)notice_bench_write(&line_bench);
    CHECK(test, line_count(line_bench.text) <= NOTICE_WORDS_LINES_MAX + 1u);
    CHECK(test, strstr(line_bench.text, " more: ask for alerts.\n") != NULL);
    CHECK(test, strlen(line_bench.text) <= NOTICE_WORDS_TEXT_MAX);
}

static bool line_has_a_field(void) {
    const char *next = strstr(line_bench.text, " Next: ");
    const char *sign = strchr(line_bench.text, '=');
    return next == NULL || (sign != NULL && sign < next);
}

static void line_kinds(ctest_t *test, uint8_t first, uint8_t last) {
    for (uint8_t kind = first; kind <= last; kind++) {
        for (uint8_t reason = 0u; reason <= POSTING_ALERT_REASON_ATTENTION_MAX; reason++) {
            notice_bench_open(&line_bench);
            (void)notice_bench_event(1u, "Winter ball");
            (void)notice_bench_add(&line_bench, 1u, kind, reason);
            (void)notice_bench_write(&line_bench);
            CHECK(test, strstr(line_bench.text, "words of a post") == NULL);
            CHECK(test, strstr(line_bench.text, "00000000") == NULL);
            CHECK(test, strstr(line_bench.text, "://") == NULL && !line_has_a_field());
            CHECK(test, strstr(line_bench.text, "..\n") == NULL && strstr(line_bench.text, " Next: ") != NULL);
        }
    }
}

static void t_notice_holds_no_words_of_a_post_no_id_and_no_address(ctest_t *test) {
    line_kinds(test, 1u, POSTING_ALERT_MAX / 2u);
}

static void t_notice_asked_once_for_200_drafts(ctest_t *test) {
    notice_bench_open(&line_bench);
    for (uint32_t num = 1u; num <= 200u; num++) {
        (void)notice_bench_add(&line_bench, num, POSTING_ALERT_DRAFT_WAIT, 0u);
    }
    CHECK(test, strstr(notice_bench_write(&line_bench), "200 posts") != NULL);
    CHECK(test, line_bench.approve_ask.asked_count <= 200u);
    CHECK_EQ_U64(test, line_bench.approve_ask.asked_count, 200u);
}

static void t_notice_of_a_later_kind_holds_no_words_of_a_post(ctest_t *test) {
    line_kinds(test, POSTING_ALERT_MAX / 2u + 1u, POSTING_ALERT_MAX + 1u);
}

CTEST_SUITE("notice_words_line",
            {"says_what_happened_and_what_to_do", t_notice_line_says_what_happened_and_what_to_do},
            {"names_only_a_public_event", t_notice_line_names_only_a_public_event},
            {"title_is_short_and_clean", t_notice_title_is_short_and_clean},
            {"title_keeps_an_emoji_whole", t_notice_title_keeps_an_emoji_whole},
            {"many_drafts_are_one_line", t_notice_many_drafts_are_one_line},
            {"posts_of_a_stopped_channel_stand_in_its_line", t_notice_posts_of_a_stopped_channel_stand_in_its_line},
            {"shows_five_lines_and_counts_the_rest", t_notice_shows_five_lines_and_counts_the_rest},
            {"holds_no_words_of_a_post_no_id_and_no_address", t_notice_holds_no_words_of_a_post_no_id_and_no_address},
            {"of_a_later_kind_holds_no_words_of_a_post", t_notice_of_a_later_kind_holds_no_words_of_a_post},
            {"asked_once_for_200_drafts", t_notice_asked_once_for_200_drafts})
