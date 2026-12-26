#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/landmark/tests/landmark_kit.h"

enum { BUFFER_BYTES = LANDMARK_MESSAGE_BYTES + 2 };

static landmark_mark mark;
static landmark_mark seen;
static landmark_kit_output output;
static char offer_room[BUFFER_BYTES];
static char author_room[BUFFER_BYTES];
static char large_message[BUFFER_BYTES];
static core_buf_t offer_buf;
static core_buf_t author_buf;

static const char bob_line[] = "Co-Authored-By: Bob <bob@example.invalid>\n";
static const char figures[] =
    "Landing: 412 2/3\n"
    "Landing-change: 57.2\n"
    "Landing-question: sha256:0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef\n";

static landmark_refusal read_offer(core_str_t offer) {
    memset(&mark, 1, sizeof mark);
    (void)core_buf_init(&author_buf, author_room, sizeof author_room);
    return landmark_read_offer(offer, &mark, &author_buf);
}

static void check_offer(ctest_t *test, const char *offer, const char *author, uint32_t breaks) {
    landmark_refusal refusal = read_offer(core_str_from_cstr(offer));
    CHECK_EQ_U64(test, refusal.fault, LANDMARK_FINE);
    CHECK_EQ_U64(test, refusal.line, 0u);
    CHECK_EQ_STR(test, core_buf_cstr(&author_buf), author);
    CHECK_EQ_U64(test, mark.break_count, breaks);
    CHECK_EQ_U64(test, mark.landing, 0u);
    CHECK_EQ_U64(test, mark.change_count, 0u);
}

static void check_refused(ctest_t *test, core_str_t offer, landmark_fault fault, uint32_t line) {
    landmark_refusal refusal = read_offer(offer);
    CHECK_EQ_U64(test, refusal.fault, fault);
    CHECK_EQ_U64(test, refusal.line, line);
    CHECK_EQ_U64(test, core_buf_len(&author_buf), 0u);
    CHECK_EQ_U64(test, mark.break_count, 0u);
    CHECK_EQ_U64(test, mark.landing, 0u);
}

static void fill_figures(void) {
    mark.landing = 412u;
    mark.place = 2u;
    mark.total = 3u;
    mark.change_count = 1u;
    mark.changes[0] = (landmark_change){57u, 2u};
    mark.question = (core_str_t){landmark_kit_question_hex, LANDMARK_QUESTION_HEX};
}

static void check_landed(ctest_t *test, const char *prefix, const char *breaks) {
    fill_figures();
    core_str_t landed = landmark_kit_write(&output, core_buf_str(&author_buf), &mark);
    CHECK_EQ_U64(test, output.refusal.fault, LANDMARK_FINE);
    (void)core_buf_init(&offer_buf, offer_room, sizeof offer_room);
    core_buf_put_str(&offer_buf, core_str_from_cstr(prefix));
    core_buf_put_str(&offer_buf, core_str_from_cstr(figures));
    core_buf_put_str(&offer_buf, core_str_from_cstr(breaks));
    CHECK_EQ_STR(test, core_buf_cstr(&output.buf), core_buf_cstr(&offer_buf));
    CHECK_EQ_U64(test, landmark_read(landed, &seen).fault, LANDMARK_FINE);
    CHECK(test, landmark_kit_marks_equal(&mark, &seen));
}

static void t_an_offer_lands_and_keeps_its_breaks(ctest_t *test) {
    check_offer(test, "fix\n\nLanding-breaks: lib/foo\n", "fix\n", 1u);
    check_landed(test, "fix\n\n", "Landing-breaks: lib/foo\n");
    check_offer(test, "two parents\n\nLanding-breaks: lib/mid/one\nLanding-breaks: lib/mid/two\n\n", "two parents\n",
                2u);
    check_landed(test, "two parents\n\n", "Landing-breaks: lib/mid/one\nLanding-breaks: lib/mid/two\n");
}

static void t_the_authors_trailers_stay_beside_the_breaks(ctest_t *test) {
    static const char trailers[] = "fix\n\nCo-Authored-By: Bob <bob@example.invalid>\n";
    check_offer(test,
                "fix\n\nLanding-breaks: lib/b\nCo-Authored-By: Bob <bob@example.invalid>\nLanding-breaks: lib/a\n",
                trailers, 2u);
    check_landed(test, trailers, "Landing-breaks: lib/b\nLanding-breaks: lib/a\n");
    check_offer(test, "fix\n\nCo-Authored-By: Bob <bob@example.invalid>\n\nLanding-breaks: lib/a", trailers, 1u);
    check_landed(test, trailers, "Landing-breaks: lib/a\n");
    check_offer(test, "fix\r\n\r\nLanding-breaks: lib/a\r\n", "fix\r\n", 1u);
    check_landed(test, "fix\r\n\n", "Landing-breaks: lib/a\n");
}

static void t_an_offer_without_breaks_is_the_message(ctest_t *test) {
    check_offer(test, "", "", 0u);
    check_offer(test, "\n \n", "", 0u);
    check_offer(test, "fix", "fix", 0u);
    check_offer(test, "fix\n\nwords\n\n", "fix\n\nwords\n", 0u);
    check_offer(test, "\nLanding-breaks: lib/a\n", "", 1u);
    CHECK_EQ_U64(test, landmark_read_offer((core_str_t){NULL, 0u}, &mark, &author_buf).fault, LANDMARK_FINE);
}

static void t_an_offer_brings_no_other_landing_line(ctest_t *test) {
    typedef struct offer_case {
        const char *text;
        uint32_t line;
    } offer_case;
    static const offer_case cases[] = {
        {"fix\n\nLanding-breaks: lib/a\nLanding: 1 1/1\n", 4u},
        {"fix\n\nLanding-breaks: lib/a\nLanding-change: 2.1\n", 4u},
        {"fix\n\nLanding-takes-back: 1\n", 3u},
        {"fix\n\nlanding-breaks: lib/a\n", 3u},
        {"fix\n\nLanding-breaks : lib/a\n", 3u},
        {"fix\n\nLanding-breaks:lib/a\n", 3u},
        {"fix\n\nLanding-breaks: lib/a\n\nwords\n", 3u},
        {"fix\nLanding-breaks: lib/a\n", 2u},
        {"Landing-breaks: lib/a", 1u},
    };
    for (size_t index = 0u; index < sizeof cases / sizeof cases[0]; index++) {
        check_refused(test, core_str_from_cstr(cases[index].text), LANDMARK_MESSAGE_HAS_LANDING, cases[index].line);
    }
}

static void t_bad_breaks_are_refused_with_their_line(ctest_t *test) {
    check_refused(test, core_str_from_cstr("fix\n\nLanding-breaks: lib/a\nLanding-breaks: ../out\n"),
                  LANDMARK_BAD_BREAK, 4u);
    check_refused(test, core_str_from_cstr("fix\n\nLanding-breaks: \n"), LANDMARK_BAD_BREAK, 3u);
    check_refused(test, core_str_from_cstr("fix\n\nLanding-breaks: lib/a\nBy: x\nLanding-breaks: lib/a\n"),
                  LANDMARK_BREAK_TWICE, 5u);
    check_refused(test, core_str_from_cstr("fix\n\nBy: x\nLanding-breaks: lib/a\n  /more\n"), LANDMARK_BAD_BREAK, 5u);
}

static core_str_t offer_of_breaks(uint32_t count) {
    (void)core_buf_init(&offer_buf, offer_room, sizeof offer_room);
    core_buf_put_str(&offer_buf, core_str_from_cstr("wide change\n\n"));
    for (uint32_t index = 0u; index < count; index++) {
        core_buf_put_str(&offer_buf, core_str_from_cstr("Landing-breaks: lib/p"));
        core_buf_put_u64(&offer_buf, index + 1u);
        core_buf_put_char(&offer_buf, '\n');
    }
    return core_buf_str(&offer_buf);
}

static void t_an_offer_holds_at_most_32_breaks(ctest_t *test) {
    CHECK_EQ_U64(test, read_offer(offer_of_breaks(LANDMARK_BREAKS_MOST)).fault, LANDMARK_FINE);
    CHECK_EQ_U64(test, mark.break_count, LANDMARK_BREAKS_MOST);
    CHECK(test, core_str_eq(mark.breaks[LANDMARK_BREAKS_MOST - 1u], core_str_from_cstr("lib/p32")));
    check_refused(test, offer_of_breaks(LANDMARK_BREAKS_MOST + 1u), LANDMARK_TOO_MANY_BREAKS, 35u);
}

static void t_offer_size_room_and_arguments(ctest_t *test) {
    memset(large_message, 'a', sizeof large_message);
    CHECK_EQ_U64(test, read_offer((core_str_t){large_message, LANDMARK_MESSAGE_BYTES}).fault, LANDMARK_FINE);
    CHECK_EQ_U64(test, core_buf_len(&author_buf), LANDMARK_MESSAGE_BYTES);
    check_refused(test, (core_str_t){large_message, LANDMARK_MESSAGE_BYTES + 1u}, LANDMARK_TOO_LONG, 0u);
    check_refused(test, (core_str_t){NULL, 1u}, LANDMARK_BAD_ARGUMENT, 0u);
    core_str_t offer = core_str_from_cstr(bob_line);
    CHECK_EQ_U64(test, landmark_read_offer(offer, NULL, &author_buf).fault, LANDMARK_BAD_ARGUMENT);
    CHECK_EQ_U64(test, landmark_read_offer(offer, &mark, NULL).fault, LANDMARK_BAD_ARGUMENT);
    (void)core_buf_init(&author_buf, author_room, 6u + offer.len);
    core_buf_put_str(&author_buf, core_str_from_cstr("before"));
    CHECK_EQ_U64(test, landmark_read_offer(offer, &mark, &author_buf).fault, LANDMARK_NO_ROOM);
    CHECK_EQ_STR(test, core_buf_cstr(&author_buf), "before");
    CHECK(test, !core_buf_overflow(&author_buf));
    (void)core_buf_init(&author_buf, author_room, 7u + offer.len);
    core_buf_put_str(&author_buf, core_str_from_cstr("before"));
    CHECK_EQ_U64(test, landmark_read_offer(offer, &mark, &author_buf).fault, LANDMARK_FINE);
    CHECK_EQ_STR(test, core_buf_cstr(&author_buf), "beforeCo-Authored-By: Bob <bob@example.invalid>\n");
}

CTEST_SUITE("landmark_offer",
            {"an_offer_lands_and_keeps_its_breaks", t_an_offer_lands_and_keeps_its_breaks},
            {"the_authors_trailers_stay_beside_the_breaks", t_the_authors_trailers_stay_beside_the_breaks},
            {"an_offer_without_breaks_is_the_message", t_an_offer_without_breaks_is_the_message},
            {"an_offer_brings_no_other_landing_line", t_an_offer_brings_no_other_landing_line},
            {"bad_breaks_are_refused_with_their_line", t_bad_breaks_are_refused_with_their_line},
            {"an_offer_holds_at_most_32_breaks", t_an_offer_holds_at_most_32_breaks},
            {"offer_size_room_and_arguments", t_offer_size_room_and_arguments})
