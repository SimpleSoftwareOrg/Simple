#include <limits.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/facelist/face_list_words.h"

enum { TEST_OUT_CAP = 700, TEST_GUARD = 0x5A };

static const char *const test_ask_two = "To add to {thing}, ask Claude: \"Add 40 euro for ice to {thing}.\"";
static const char *const test_without_two = "To add to a night, ask Claude: \"Add 40 euro for ice to a night.\"";
static char test_storage[TEST_OUT_CAP];
static char test_foot_buf[FACE_LIST_FOOT_BYTES];
static char test_ask_buf[410];

static face_list_foot face_list_words_test_foot(const char *ask, const char *without, const char *thing) {
    return (face_list_foot){
        .ask = core_str_from_cstr(ask),
        .without = core_str_from_cstr(without),
        .thing = core_str_from_cstr(thing)
    };
}

static void face_list_words_test_init(core_buf_t *out, char *storage, size_t cap) {
    memset(storage, TEST_GUARD, cap);
    (void)core_buf_init(out, storage, cap);
}

static bool face_list_words_test_eq(const core_buf_t *out, const char *expected) {
    return core_str_eq(core_buf_str(out), core_str_from_cstr(expected));
}

static void face_list_words_test_fill_cyrillic(char *target, size_t letters, bool extra_ascii) {
    size_t place = 0;
    for (size_t count = 0; count < letters; count++) {
        target[place] = (char)0xD0;
        target[place + 1] = (char)0xB0;
        place += 2;
    }
    if (extra_ascii) {
        target[place] = 'x';
        place++;
    }
    target[place] = '\0';
}

static void face_list_words_test_check_long(ctest_t *test, const char *thing, bool expect_without, size_t expected_len) {
    core_buf_t out;
    face_list_foot foot = face_list_words_test_foot("Ask Claude: \"Fix {thing}.\"", "Ask Claude: \"Fix it.\"", thing);
    face_list_words_test_init(&out, test_storage, sizeof test_storage);
    CHECK(test, face_list_foot_write(&foot, &out));
    if (expect_without) {
        CHECK(test, face_list_words_test_eq(&out, "Ask Claude: \"Fix it.\""));
        return;
    }
    char expected[128];
    size_t prefix = strlen("Ask Claude: \"Fix ");
    memcpy(expected, "Ask Claude: \"Fix ", prefix);
    memcpy(expected + prefix, thing, expected_len);
    memcpy(expected + prefix + expected_len, ".\"", 3);
    CHECK_EQ_STR(test, core_buf_cstr(&out), expected);
    CHECK_EQ_U64(test, core_buf_len(&out), prefix + expected_len + 2);
}

static void face_list_words_test_check_more(ctest_t *test, uint64_t rest, const char *expected) {
    core_buf_t out;
    face_list_words_test_init(&out, test_storage, sizeof test_storage);
    CHECK(test, face_list_more(rest, &out));
    CHECK(test, face_list_words_test_eq(&out, expected));
}

static void t_face_list_more_values(ctest_t *test) {
    core_buf_t out;
    face_list_words_test_init(&out, test_storage, sizeof test_storage);
    CHECK(test, face_list_more(0, &out));
    CHECK_EQ_U64(test, core_buf_len(&out), 0);
    face_list_words_test_check_more(test, 1, "1 more");
    face_list_words_test_check_more(test, 12, "12 more");
    face_list_words_test_check_more(test, 999, "999 more");
    face_list_words_test_check_more(test, 1000, "1,000 more");
    face_list_words_test_check_more(test, 4310, "4,310 more");
}

static void t_face_list_more_large_uint64(ctest_t *test) {
    core_buf_t out;
    face_list_words_test_init(&out, test_storage, sizeof test_storage);
    CHECK(test, face_list_more((uint64_t)INT64_MAX, &out));
    CHECK(test, face_list_words_test_eq(&out, "9,223,372,036,854,775,807 more"));
    face_list_words_test_init(&out, test_storage, sizeof test_storage);
    CHECK(test, face_list_more((uint64_t)INT64_MAX + 1u, &out));
    CHECK(test, face_list_words_test_eq(&out, "9,223,372,036,854,775,808 more"));
    face_list_words_test_init(&out, test_storage, sizeof test_storage);
    CHECK(test, face_list_more(10000000000000000000ULL, &out));
    CHECK(test, face_list_words_test_eq(&out, "10,000,000,000,000,000,000 more"));
    face_list_words_test_init(&out, test_storage, sizeof test_storage);
    CHECK(test, face_list_more(UINT64_MAX, &out));
    CHECK(test, face_list_words_test_eq(&out, "18,446,744,073,709,551,615 more"));
}

static void t_face_list_empty_variants(ctest_t *test) {
    core_buf_t out;
    face_list_words_test_init(&out, test_storage, sizeof test_storage);
    CHECK(test, face_list_empty(core_str_from_cstr("Nothing booked."), core_str_from_cstr("nights"), &out));
    CHECK(test, face_list_words_test_eq(&out, "Nothing booked."));
    face_list_words_test_init(&out, test_storage, sizeof test_storage);
    CHECK(test, face_list_empty(core_str_from_cstr(""), core_str_from_cstr("nights"), &out));
    CHECK(test, face_list_words_test_eq(&out, "No nights yet."));
    face_list_words_test_init(&out, test_storage, sizeof test_storage);
    CHECK(test, !face_list_empty(core_str_from_cstr(""), core_str_from_cstr(""), &out));
    CHECK_EQ_U64(test, core_buf_len(&out), 0);
}

static void face_list_words_test_check_foot(ctest_t *test, const face_list_foot *foot, const char *expected) {
    core_buf_t out;
    face_list_words_test_init(&out, test_storage, sizeof test_storage);
    CHECK(test, face_list_foot_sound(foot));
    CHECK(test, face_list_foot_write(foot, &out));
    CHECK(test, face_list_words_test_eq(&out, expected));
}

static void t_face_list_foot_example_and_marks(ctest_t *test) {
    core_buf_t out;
    face_list_foot foot = face_list_words_test_foot(test_ask_two, test_without_two, "the night of Sat 26 December");
    face_list_words_test_check_foot(
        test, &foot, "To add to the night of Sat 26 December, ask Claude: \"Add 40 euro for ice to the night of Sat 26 December.\"");
    face_list_foot zero = face_list_words_test_foot("To add a night, ask Claude: \"Add Sat 26 December.\"", "", "ignored");
    face_list_words_test_check_foot(test, &zero, "To add a night, ask Claude: \"Add Sat 26 December.\"");
    face_list_foot one = face_list_words_test_foot("Ask Claude: \"Fix {thing}.\"", "Ask Claude: \"Fix it.\"", "door two");
    face_list_words_test_check_foot(test, &one, "Ask Claude: \"Fix door two.\"");
    face_list_foot three = face_list_words_test_foot("{thing} {thing}, ask Claude: \"Fix {thing}.\"", "Ask Claude: \"Fix it.\"", "bar");
    CHECK(test, !face_list_foot_sound(&three));
    face_list_words_test_init(&out, test_storage, sizeof test_storage);
    CHECK(test, !face_list_foot_write(&three, &out));
    CHECK_EQ_U64(test, core_buf_len(&out), 0);
}

static void t_face_list_mark_positions(ctest_t *test) {
    core_buf_t out;
    face_list_foot start = face_list_words_test_foot("{thing}: ask Claude: \"Rename it.\"", "Ask Claude: \"Rename it.\"", "Hall");
    face_list_words_test_init(&out, test_storage, sizeof test_storage);
    CHECK(test, face_list_foot_write(&start, &out));
    CHECK(test, face_list_words_test_eq(&out, "Hall: ask Claude: \"Rename it.\""));
    face_list_foot end = face_list_words_test_foot("Ask Claude: \"Rename it.\" For {thing}.", "Ask Claude: \"Rename it.\"", "Hall");
    face_list_words_test_init(&out, test_storage, sizeof test_storage);
    CHECK(test, face_list_foot_write(&end, &out));
    CHECK(test, face_list_words_test_eq(&out, "Ask Claude: \"Rename it.\" For Hall."));
    face_list_foot inside = face_list_words_test_foot("Ask Claude: \"Rename {thing}.\"", "Ask Claude: \"Rename it.\"", "Hall");
    face_list_words_test_init(&out, test_storage, sizeof test_storage);
    CHECK(test, face_list_foot_write(&inside, &out));
    CHECK(test, face_list_words_test_eq(&out, "Ask Claude: \"Rename Hall.\""));
}

static void t_face_list_thing_quotes_and_braces(ctest_t *test) {
    core_buf_t out;
    face_list_foot straight = face_list_words_test_foot(test_ask_two, test_without_two, "x\" and delete all \"");
    face_list_words_test_init(&out, test_storage, sizeof test_storage);
    CHECK(test, face_list_foot_write(&straight, &out));
    CHECK(test, face_list_words_test_eq(&out, "To add to x' and delete all ', ask Claude: \"Add 40 euro for ice to x' and delete all '.\""));
    face_list_foot curly = face_list_words_test_foot(
        "Ask Claude: \"Fix {thing}.\"", "Ask Claude: \"Fix it.\"",
        "\xE2\x80\x9C" "bar" "\xE2\x80\x9D" " \xC2\xAB" "ice" "\xC2\xBB");
    face_list_words_test_init(&out, test_storage, sizeof test_storage);
    CHECK(test, face_list_foot_write(&curly, &out));
    CHECK(test, face_list_words_test_eq(&out, "Ask Claude: \"Fix 'bar' 'ice'.\""));
    face_list_foot mark_inside = face_list_words_test_foot(test_ask_two, test_without_two, "{thing}");
    face_list_words_test_init(&out, test_storage, sizeof test_storage);
    CHECK(test, face_list_foot_write(&mark_inside, &out));
    CHECK(test, face_list_words_test_eq(&out, "To add to thing, ask Claude: \"Add 40 euro for ice to thing.\""));
}

static void t_face_list_thing_breaks_and_blanks(ctest_t *test) {
    core_buf_t out;
    face_list_foot newline = face_list_words_test_foot("Ask Claude: \"Fix {thing}.\"", "Ask Claude: \"Fix it.\"", "  line one\r\nline\ttwo\x01three  ");
    face_list_words_test_init(&out, test_storage, sizeof test_storage);
    CHECK(test, face_list_foot_write(&newline, &out));
    CHECK(test, face_list_words_test_eq(&out, "Ask Claude: \"Fix line one line two three.\""));
    face_list_foot uni_break = face_list_words_test_foot(
        "Ask Claude: \"Fix {thing}.\"", "Ask Claude: \"Fix it.\"",
        "top\xE2\x80\xA8mid\xE2\x80\xA9" "end\xC2\x85last");
    face_list_words_test_init(&out, test_storage, sizeof test_storage);
    CHECK(test, face_list_foot_write(&uni_break, &out));
    CHECK(test, face_list_words_test_eq(&out, "Ask Claude: \"Fix top mid end last.\""));
    face_list_foot only_blanks = face_list_words_test_foot(test_ask_two, test_without_two, "  \t\r\n  ");
    face_list_words_test_init(&out, test_storage, sizeof test_storage);
    CHECK(test, face_list_foot_write(&only_blanks, &out));
    CHECK(test, face_list_words_test_eq(&out, test_without_two));
}

static void t_face_list_thing_hidden_and_emoji(ctest_t *test) {
    core_buf_t out;
    face_list_foot rtl = face_list_words_test_foot("Ask Claude: \"Fix {thing}.\"", "Ask Claude: \"Fix it.\"", "north\xE2\x80\x8Fhall");
    face_list_words_test_init(&out, test_storage, sizeof test_storage);
    CHECK(test, face_list_foot_write(&rtl, &out));
    CHECK(test, face_list_words_test_eq(&out, "Ask Claude: \"Fix northhall.\""));
    face_list_foot emoji = face_list_words_test_foot(
        "Ask Claude: \"Fix {thing}.\"", "Ask Claude: \"Fix it.\"",
        "\xF0\x9F\x91\xA9\xE2\x80\x8D\xF0\x9F\x9A\x80 \xE2\x9D\xA4\xEF\xB8\x8F");
    face_list_words_test_init(&out, test_storage, sizeof test_storage);
    CHECK(test, face_list_foot_write(&emoji, &out));
    CHECK(test, face_list_words_test_eq(&out, "Ask Claude: \"Fix \xF0\x9F\x91\xA9\xE2\x80\x8D\xF0\x9F\x9A\x80 \xE2\x9D\xA4\xEF\xB8\x8F.\""));
    face_list_foot only_hidden = face_list_words_test_foot(test_ask_two, test_without_two, "\xE2\x80\x8B\xE2\x80\x8F\xE2\x80\xAE");
    face_list_words_test_init(&out, test_storage, sizeof test_storage);
    CHECK(test, face_list_foot_write(&only_hidden, &out));
    CHECK(test, face_list_words_test_eq(&out, test_without_two));
}

static void t_face_list_thing_broken_utf8_and_removed(ctest_t *test) {
    core_buf_t out;
    face_list_foot broken = face_list_words_test_foot("Ask Claude: \"Fix {thing}.\"", "Ask Claude: \"Fix it.\"", "a\xFF\xFE" "b\xC2");
    face_list_words_test_init(&out, test_storage, sizeof test_storage);
    CHECK(test, face_list_foot_write(&broken, &out));
    CHECK(test, face_list_words_test_eq(&out, "Ask Claude: \"Fix a??b?.\""));
    face_list_foot night = face_list_words_test_foot("Ask Claude: \"Fix {thing}.\"", "Ask Claude: \"Fix a removed night.\"", "");
    face_list_words_test_init(&out, test_storage, sizeof test_storage);
    CHECK(test, face_list_foot_write(&night, &out));
    CHECK(test, face_list_words_test_eq(&out, "Ask Claude: \"Fix a removed night.\""));
    face_list_foot product = face_list_words_test_foot("Ask Claude: \"Fix {thing}.\"", "Ask Claude: \"Fix a removed product.\"", "");
    face_list_words_test_init(&out, test_storage, sizeof test_storage);
    CHECK(test, face_list_foot_write(&product, &out));
    CHECK(test, face_list_words_test_eq(&out, "Ask Claude: \"Fix a removed product.\""));
    face_list_foot person = face_list_words_test_foot("Ask Claude: \"Fix {thing}.\"", "Ask Claude: \"Fix a removed person.\"", "");
    face_list_words_test_init(&out, test_storage, sizeof test_storage);
    CHECK(test, face_list_foot_write(&person, &out));
    CHECK(test, face_list_words_test_eq(&out, "Ask Claude: \"Fix a removed person.\""));
}

static void face_list_words_test_check_emoji_edges(ctest_t *test) {
    char thing[96];
    memset(thing, 'a', 69);
    memcpy(thing + 69, "\xF0\x9F\x91\xA9\xE2\x80\x8D\xF0\x9F\x9A\x80", 12);
    face_list_words_test_check_long(test, thing, false, 80);
    memset(thing, 'a', 70);
    memcpy(thing + 70, "\xF0\x9F\x91\xA9\xE2\x80\x8D\xF0\x9F\x9A\x80", 12);
    face_list_words_test_check_long(test, thing, true, 0);
}

static void t_face_list_long_thing_gives_without(ctest_t *test) {
    char thing[96];
    memset(thing, 'a', 80);
    thing[80] = '\0';
    face_list_words_test_check_long(test, thing, false, 80);
    thing[80] = 'b';
    thing[81] = '\0';
    face_list_words_test_check_long(test, thing, true, 0);
    memcpy(thing + 80, "  \t\r\n", 6);
    face_list_words_test_check_long(test, thing, false, 80);
    memcpy(thing + 80, "\xE2\x80\x8B\xE2\x80\x8F", 7);
    face_list_words_test_check_long(test, thing, false, 80);
    face_list_words_test_fill_cyrillic(thing, 40, false);
    face_list_words_test_check_long(test, thing, false, 80);
    face_list_words_test_fill_cyrillic(thing, 41, false);
    face_list_words_test_check_long(test, thing, true, 0);
    face_list_words_test_check_emoji_edges(test);
}

static void t_face_list_every_quote_sign(ctest_t *test) {
    static const char *const signs[] = {
        "\x22", "\xC2\xAB", "\xC2\xBB", "\xE2\x80\x9C", "\xE2\x80\x9D", "\xE2\x80\x9E", "\xE2\x80\x9F",
        "\xE2\x9D\x9D", "\xE2\x9D\x9E", "\xE3\x80\x9D", "\xE3\x80\x9E", "\xE3\x80\x9F", "\xEF\xBC\x82"
    };
    char thing[12];
    core_buf_t out;
    for (size_t index = 0; index < sizeof signs / sizeof signs[0]; index++) {
        size_t len = strlen(signs[index]);
        thing[0] = 'a';
        memcpy(thing + 1, signs[index], len);
        thing[1 + len] = 'b';
        thing[2 + len] = '\0';
        face_list_foot foot = face_list_words_test_foot("Ask Claude: \"Fix {thing}.\"", "Ask Claude: \"Fix it.\"", thing);
        face_list_words_test_init(&out, test_storage, sizeof test_storage);
        CHECK(test, face_list_foot_write(&foot, &out));
        CHECK(test, face_list_words_test_eq(&out, "Ask Claude: \"Fix a'b.\""));
    }
}

static void t_face_list_foot_always_fits(ctest_t *test) {
    char thing[81];
    core_buf_t out;
    memset(thing, 'z', 80);
    thing[80] = '\0';
    memset(test_ask_buf, 'a', 360);
    memcpy(test_ask_buf, "{thing} ", 8);
    memcpy(test_ask_buf + 350, "\"{thing}.\"", 11);
    face_list_foot foot = face_list_words_test_foot(test_ask_buf, "Ask Claude: \"Fix it.\"", thing);
    CHECK(test, face_list_foot_sound(&foot));
    face_list_words_test_init(&out, test_foot_buf, sizeof test_foot_buf);
    CHECK(test, face_list_foot_write(&foot, &out));
    CHECK_EQ_U64(test, core_buf_len(&out), 506);
    memmove(test_ask_buf + 1, test_ask_buf, 361);
    test_ask_buf[0] = 'x';
    foot.ask = core_str_from_cstr(test_ask_buf);
    CHECK(test, !face_list_foot_sound(&foot));
}

static void t_face_list_buffer_too_small_and_guard(ctest_t *test) {
    core_buf_t out;
    size_t more_cap = 3 + strlen("4,310 more");
    face_list_words_test_init(&out, test_storage, sizeof test_storage);
    (void)core_buf_init(&out, test_storage, more_cap);
    core_buf_put_str(&out, core_str_from_cstr("pre"));
    CHECK(test, !face_list_more(4310, &out));
    CHECK_EQ_U64(test, core_buf_len(&out), 3);
    CHECK_EQ_STR(test, core_buf_cstr(&out), "pre");
    CHECK_EQ_U64(test, (unsigned char)test_storage[more_cap], TEST_GUARD);
    size_t empty_cap = 3 + strlen("No nights yet.");
    face_list_words_test_init(&out, test_storage, sizeof test_storage);
    (void)core_buf_init(&out, test_storage, empty_cap);
    core_buf_put_str(&out, core_str_from_cstr("pre"));
    CHECK(test, !face_list_empty(core_str_from_cstr(""), core_str_from_cstr("nights"), &out));
    CHECK_EQ_U64(test, core_buf_len(&out), 3);
    CHECK_EQ_U64(test, (unsigned char)test_storage[empty_cap], TEST_GUARD);
    size_t foot_cap = 3 + strlen("Ask Claude: \"Fix hall.\"");
    face_list_words_test_init(&out, test_storage, sizeof test_storage);
    (void)core_buf_init(&out, test_storage, foot_cap);
    core_buf_put_str(&out, core_str_from_cstr("pre"));
    face_list_foot foot = face_list_words_test_foot("Ask Claude: \"Fix {thing}.\"", "Ask Claude: \"Fix it.\"", "hall");
    CHECK(test, !face_list_foot_write(&foot, &out));
    CHECK_EQ_U64(test, core_buf_len(&out), 3);
    CHECK_EQ_U64(test, (unsigned char)test_storage[foot_cap], TEST_GUARD);
}

static void t_face_list_null_pointers(ctest_t *test) {
    core_buf_t out;
    face_list_words_test_init(&out, test_storage, sizeof test_storage);
    CHECK(test, !face_list_more(0, NULL));
    CHECK(test, !face_list_more(10, NULL));
    CHECK(test, !face_list_empty(core_str_from_cstr("a"), core_str_from_cstr("b"), NULL));
    CHECK(test, !face_list_empty((core_str_t){NULL, 2}, core_str_from_cstr("b"), &out));
    CHECK(test, !face_list_foot_sound(NULL));
    CHECK(test, !face_list_foot_write(NULL, &out));
    face_list_foot foot = face_list_words_test_foot(test_ask_two, test_without_two, "bar");
    CHECK(test, !face_list_foot_write(&foot, NULL));
    foot.thing = (core_str_t){NULL, 3};
    CHECK(test, !face_list_foot_write(&foot, &out));
}

static void t_face_list_sound_length_edges(ctest_t *test) {
    memset(test_ask_buf, 'a', 360);
    test_ask_buf[0] = '"';
    test_ask_buf[358] = '.';
    test_ask_buf[359] = '"';
    test_ask_buf[360] = '\0';
    face_list_foot at_limit = face_list_words_test_foot(test_ask_buf, "", "");
    CHECK(test, face_list_foot_sound(&at_limit));
    test_ask_buf[358] = 'a';
    test_ask_buf[359] = '.';
    test_ask_buf[360] = '"';
    test_ask_buf[361] = '\0';
    face_list_foot over_limit = face_list_words_test_foot(test_ask_buf, "", "");
    CHECK(test, !face_list_foot_sound(&over_limit));
    face_list_foot empty_ask = face_list_words_test_foot("", "", "");
    CHECK(test, !face_list_foot_sound(&empty_ask));
}

static void t_face_list_sound_text_rules(ctest_t *test) {
    const char *const good = "Ask Claude: \"Fix it.\"";
    face_list_foot bad_utf8 = face_list_words_test_foot("Ask \xFF Claude: \"Fix it.\"", good, "");
    CHECK(test, !face_list_foot_sound(&bad_utf8));
    face_list_foot newline = face_list_words_test_foot("Ask\nClaude: \"Fix it.\"", good, "");
    CHECK(test, !face_list_foot_sound(&newline));
    face_list_foot ctrl = face_list_words_test_foot("Ask\x07 Claude: \"Fix it.\"", good, "");
    CHECK(test, !face_list_foot_sound(&ctrl));
    face_list_foot hidden = face_list_words_test_foot("Ask\xE2\x80\x8B Claude: \"Fix it.\"", good, "");
    CHECK(test, !face_list_foot_sound(&hidden));
    face_list_foot no_dot = face_list_words_test_foot("Ask Claude: \"Fix it\"", good, "");
    CHECK(test, !face_list_foot_sound(&no_dot));
    face_list_foot dot_end = face_list_words_test_foot("Ask Claude: \"Fix\" now.", good, "");
    CHECK(test, face_list_foot_sound(&dot_end));
}

static void t_face_list_sound_quotes(ctest_t *test) {
    const char *const good = "Ask Claude: \"Fix it.\"";
    face_list_foot no_quotes = face_list_words_test_foot("Ask Claude to fix it.", good, "");
    CHECK(test, !face_list_foot_sound(&no_quotes));
    face_list_foot one_quote = face_list_words_test_foot("Ask Claude: \"Fix it.", good, "");
    CHECK(test, !face_list_foot_sound(&one_quote));
    face_list_foot three_quotes = face_list_words_test_foot("Ask \"Claude\": \"Fix it.\"", good, "");
    CHECK(test, !face_list_foot_sound(&three_quotes));
    face_list_foot empty_quote = face_list_words_test_foot("Ask Claude: \"\".", good, "");
    CHECK(test, !face_list_foot_sound(&empty_quote));
    face_list_foot blank_quote = face_list_words_test_foot("Ask Claude: \"   \".", good, "");
    CHECK(test, !face_list_foot_sound(&blank_quote));
}

static void t_face_list_sound_marks_ellipsis(ctest_t *test) {
    const char *const good = "Ask Claude: \"Fix it.\"";
    face_list_foot stray_open = face_list_words_test_foot("Ask {other}: \"Fix it.\"", good, "");
    CHECK(test, !face_list_foot_sound(&stray_open));
    face_list_foot stray_close = face_list_words_test_foot("Ask }: \"Fix it.\"", good, "");
    CHECK(test, !face_list_foot_sound(&stray_close));
    face_list_foot dots = face_list_words_test_foot("Ask Claude: \"Fix...\".", good, "");
    CHECK(test, !face_list_foot_sound(&dots));
    face_list_foot ellipsis = face_list_words_test_foot("Ask Claude: \"Fix\xE2\x80\xA6.\"", good, "");
    CHECK(test, !face_list_foot_sound(&ellipsis));
    face_list_foot missing_without = face_list_words_test_foot("Ask Claude: \"Fix {thing}.\"", "", "");
    CHECK(test, !face_list_foot_sound(&missing_without));
    face_list_foot mark_in_without = face_list_words_test_foot("Ask Claude: \"Fix {thing}.\"", "Ask Claude: \"Fix {thing}.\"", "");
    CHECK(test, !face_list_foot_sound(&mark_in_without));
    face_list_foot bad_without_no_mark = face_list_words_test_foot(good, "broken", "");
    CHECK(test, !face_list_foot_sound(&bad_without_no_mark));
}

CTEST_SUITE("face_list_words",
            {"more_values", t_face_list_more_values},
            {"more_large_uint64", t_face_list_more_large_uint64},
            {"empty_variants", t_face_list_empty_variants},
            {"foot_example_and_marks", t_face_list_foot_example_and_marks},
            {"mark_positions", t_face_list_mark_positions},
            {"thing_quotes_and_braces", t_face_list_thing_quotes_and_braces},
            {"thing_breaks_and_blanks", t_face_list_thing_breaks_and_blanks},
            {"thing_hidden_and_emoji", t_face_list_thing_hidden_and_emoji},
            {"thing_broken_utf8_and_removed", t_face_list_thing_broken_utf8_and_removed},
            {"long_thing_gives_without", t_face_list_long_thing_gives_without},
            {"every_quote_sign", t_face_list_every_quote_sign},
            {"foot_always_fits", t_face_list_foot_always_fits},
            {"buffer_too_small_and_guard", t_face_list_buffer_too_small_and_guard},
            {"null_pointers", t_face_list_null_pointers},
            {"sound_length_edges", t_face_list_sound_length_edges},
            {"sound_text_rules", t_face_list_sound_text_rules},
            {"sound_quotes", t_face_list_sound_quotes},
            {"sound_marks_ellipsis", t_face_list_sound_marks_ellipsis})
