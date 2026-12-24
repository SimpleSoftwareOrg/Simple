#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/desksite/tests/desksite_fixture.h"

static desksite_t parse_site;
static desksite_fixture_t parse_room;

static void desksite_expect(ctest_t *test, core_str_t text, desksite_rc want, uint32_t line) {
    desksite_error_t err = {DESKSITE_OK, 99};
    desksite_rc got = desksite_parse(text, &parse_site, &err);
    CHECK_EQ_U64(test, got, want);
    CHECK_EQ_U64(test, err.reason, want);
    CHECK_EQ_U64(test, err.line, line);
    if (want != DESKSITE_OK) {
        CHECK_EQ_U64(test, parse_site.format_ver, 0);
        CHECK_EQ_U64(test, parse_site.path_count, 0);
    }
}

static void desksite_change(ctest_t *test, const char *from, const char *into, desksite_error_t want) {
    core_str_t text = desksite_fixture_swap(&parse_room, desksite_fixture_example(), from, into);
    CHECK(test, text.len > 0);
    desksite_expect(test, text, want.reason, want.line);
}

static void desksite_test_example_is_taken(ctest_t *test) {
    desksite_expect(test, desksite_fixture_example(), DESKSITE_OK, 0);
    CHECK_EQ_U64(test, parse_site.format_ver, 1);
    CHECK_EQ_U64(test, parse_site.host_count, 3);
    CHECK_EQ_U64(test, parse_site.refused_count, 1);
    CHECK_EQ_U64(test, parse_site.path_count, 5);
    CHECK_EQ_U64(test, parse_site.never_count, 2);
    CHECK_EQ_U64(test, parse_site.forbidden_count, 2);
    CHECK_EQ_U64(test, parse_site.untargeted_count, 1);
    CHECK_EQ_U64(test, parse_site.form_count, 3);
    CHECK_EQ_U64(test, parse_site.hosts[1].use, 4);
    CHECK_EQ_U64(test, parse_site.forms[0].focus, 1);
    CHECK_EQ_U64(test, parse_site.forms[1].focus, 2);
    CHECK_EQ_U64(test, parse_site.forms[2].focus, 0);
}

static void desksite_test_unknown_fields_are_refused(ctest_t *test) {
    desksite_change(test, "path /new\n", "paths /new\n", (desksite_error_t){DESKSITE_BAD_SYNTAX, 6});
    desksite_change(test, "path /new\n", "script /new\n", (desksite_error_t){DESKSITE_BAD_SYNTAX, 6});
    desksite_change(test, "path /new\n", "Path /new\n", (desksite_error_t){DESKSITE_BAD_SYNTAX, 6});
    desksite_change(test, " picture ", " film ", (desksite_error_t){DESKSITE_BAD_USE, 3});
    desksite_change(test, "/new stays", "/new often", (desksite_error_t){DESKSITE_BAD_FOCUS, 16});
    desksite_change(test, "/new stays", "/new stays yes", (desksite_error_t){DESKSITE_BAD_FOCUS, 16});
    desksite_change(test, "\"Delete\"", "\"Delete\" \"gone\"", (desksite_error_t){DESKSITE_BAD_SYNTAX, 13});
    desksite_change(test, "\"advertising\"", "\"advertising\" now", (desksite_error_t){DESKSITE_BAD_REASON, 5});
}

static void desksite_test_every_host_needs_a_reason(ctest_t *test) {
    desksite_change(test, " \"our own test form\"", "", (desksite_error_t){DESKSITE_BAD_REASON, 2});
    desksite_change(test, "\"our own test form\"", "\"\"", (desksite_error_t){DESKSITE_BAD_REASON, 2});
    desksite_change(test, " \"pictures of the form\"", "", (desksite_error_t){DESKSITE_BAD_REASON, 3});
    desksite_change(test, " \"advertising\"", "", (desksite_error_t){DESKSITE_BAD_REASON, 5});
    desksite_change(test, " \"opens a part of the same page\"", "", (desksite_error_t){DESKSITE_BAD_REASON, 15});
}

static void desksite_test_a_refused_host_is_never_allowed(ctest_t *test) {
    desksite_error_t want = {DESKSITE_CONFLICT, 0};
    desksite_change(test, "ads.test.example", "form.test.example", want);
    desksite_change(test, "ads.test.example", "ads.media.test.example", want);
    desksite_change(test, "ads.test.example", "*.test.example", want);
    desksite_change(test, "ads.test.example", "media.test.example", (desksite_error_t){DESKSITE_OK, 0});
}

static void desksite_test_never_wins_over_path(ctest_t *test) {
    desksite_error_t want = {DESKSITE_CONFLICT, 0};
    desksite_change(test, "never /event/close\n", "never /new\n", want);
    desksite_change(test, "never /event/close\n", "never /NEW/\n", want);
    desksite_change(test, "never /event/close\n", "never /event/\n", want);
    desksite_change(test, "form /new stays\n", "form /event/close stays\n", want);
    desksite_change(test, "form /new stays\n", "form /other stays\n", want);
}

static void desksite_test_names_do_not_repeat(ctest_t *test) {
    desksite_change(test, "\"Pay now\"", "\"DELETE\"", (desksite_error_t){DESKSITE_DUPLICATE, 0});
    desksite_change(test, "\"Show more\"", "\"delete\"", (desksite_error_t){DESKSITE_CONFLICT, 0});
    desksite_change(test, "path /pay\n", "path /new\n", (desksite_error_t){DESKSITE_DUPLICATE, 0});
    desksite_change(test, "form /pay moves\n", "form /new moves\n", (desksite_error_t){DESKSITE_DUPLICATE, 0});
    desksite_change(test, "\"player.test.example\"", "\"form.test.example\"", (desksite_error_t){DESKSITE_DUPLICATE, 0});
}

static void desksite_test_lines_keep_their_order(ctest_t *test) {
    desksite_change(test, "desksite local_form 1\n", "", (desksite_error_t){DESKSITE_BAD_ORDER, 1});
    desksite_change(test, "path /home\n", "desksite local_form 1\n", (desksite_error_t){DESKSITE_BAD_ORDER, 9});
    desksite_change(test, "form /new stays\n", "path /new\n", (desksite_error_t){DESKSITE_BAD_ORDER, 16});
    desksite_change(test, "path /pay\n", "\n", (desksite_error_t){DESKSITE_BAD_SYNTAX, 8});
    desksite_change(test, "path /pay\n", "path  /pay\n", (desksite_error_t){DESKSITE_BAD_SYNTAX, 8});
    desksite_change(test, "path /pay\n", "path /pay \n", (desksite_error_t){DESKSITE_BAD_PATH, 8});
    desksite_change(test, "path /pay\n", "path /pay\r\n", (desksite_error_t){DESKSITE_BAD_PATH, 8});
    desksite_change(test, "unknown\n", "unknown", (desksite_error_t){DESKSITE_BAD_SYNTAX, 18});
}

static void desksite_test_header_is_exact(ctest_t *test) {
    desksite_change(test, "local_form 1", "local_form 2", (desksite_error_t){DESKSITE_BAD_VERSION, 1});
    desksite_change(test, "local_form 1", "local_form 1 1", (desksite_error_t){DESKSITE_BAD_VERSION, 1});
    desksite_change(test, "local_form 1", "local_form", (desksite_error_t){DESKSITE_BAD_SYNTAX, 1});
    desksite_change(test, "local_form 1", "Local 1", (desksite_error_t){DESKSITE_BAD_NAME, 1});
    desksite_change(test, "local_form 1", "ab 1", (desksite_error_t){DESKSITE_BAD_NAME, 1});
    desksite_change(test, "local_form 1", "a23456789012345678901234567890123 1", (desksite_error_t){DESKSITE_BAD_NAME, 1});
}

static void desksite_test_whole_needs_own_host_and_path(ctest_t *test) {
    desksite_fixture_t *room = &parse_room;
    desksite_change(test, "\" site \"", "\" data \"", (desksite_error_t){DESKSITE_INCOMPLETE, 0});
    room->len = 0;
    desksite_fixture_add(room, "desksite local_form 1\nhost \"form.test.example\" site \"own\"\n");
    desksite_expect(test, desksite_fixture_str(room), DESKSITE_INCOMPLETE, 0);
    desksite_fixture_add(room, "path /new\n");
    desksite_expect(test, desksite_fixture_str(room), DESKSITE_OK, 0);
    room->len = 0;
    desksite_fixture_add(room, "desksite local_form 1\nhost \"*.test.example\" site \"own\"\npath /new\n");
    desksite_expect(test, desksite_fixture_str(room), DESKSITE_INCOMPLETE, 0);
}

typedef struct desksite_repeat_t {
    const char *head;
    const char *tail;
    uint32_t most;
    bool path_first;
} desksite_repeat_t;

static void desksite_add_numbered(ctest_t *test, const desksite_repeat_t *repeat, uint32_t count) {
    char line[96];
    for (uint32_t idx = 0; idx < count; idx++) {
        CHECK(test, snprintf(line, sizeof line, "%s%u%s\n", repeat->head, idx, repeat->tail) > 0);
        desksite_fixture_add(&parse_room, line);
    }
}

static void desksite_expect_most(ctest_t *test, desksite_repeat_t repeat) {
    const char *first = "desksite local_form 1\nhost \"form.test.example\" site \"own\"\n";
    uint32_t line = repeat.most + (repeat.path_first ? 4u : 3u);
    for (uint32_t extra = 0; extra < 2u; extra++) {
        parse_room.len = 0;
        desksite_fixture_add(&parse_room, first);
        desksite_fixture_add(&parse_room, repeat.path_first ? "path /p/\n" : "");
        desksite_add_numbered(test, &repeat, repeat.most + extra);
        desksite_fixture_add(&parse_room, repeat.head[0] == 'h' || repeat.head[0] == 'r' ? "path /p/\n" : "");
        desksite_expect(test, desksite_fixture_str(&parse_room), extra == 0 ? DESKSITE_OK : DESKSITE_TOO_MANY, extra * line);
    }
}

static void desksite_test_counts_have_a_limit(ctest_t *test) {
    desksite_expect_most(test, (desksite_repeat_t){"host \"h", ".test.example\" font \"letters\"", 63, false});
    desksite_expect_most(test, (desksite_repeat_t){"refuse \"r", ".test.example\" \"counter\"", 64, false});
    desksite_expect_most(test, (desksite_repeat_t){"path /p/", "", 64, false});
    desksite_expect_most(test, (desksite_repeat_t){"never /p/n", "", 32, true});
    desksite_expect_most(test, (desksite_repeat_t){"forbidden \"Name ", "\"", 16, true});
    desksite_expect_most(test, (desksite_repeat_t){"untargeted \"Name ", "\" \"same page\"", 16, true});
    desksite_expect_most(test, (desksite_repeat_t){"form /p/f", " stays", 16, true});
}

static void desksite_test_sizes_have_a_limit(ctest_t *test) {
    desksite_error_t err = {DESKSITE_OK, 0};
    char path[320];
    memset(path, 'a', sizeof path);
    memcpy(path, "path /", 6);
    memcpy(path + 261, "\n", 2);
    desksite_change(test, "path /pay\n", path, (desksite_error_t){DESKSITE_CONFLICT, 0});
    path[261] = 'a';
    memcpy(path + 262, "\n", 2);
    desksite_change(test, "path /pay\n", path, (desksite_error_t){DESKSITE_BAD_PATH, 8});
    memset(parse_room.bytes, 'a', sizeof parse_room.bytes);
    desksite_expect(test, (core_str_t){parse_room.bytes, 32769}, DESKSITE_BAD_SIZE, 0);
    desksite_expect(test, (core_str_t){parse_room.bytes, 32768}, DESKSITE_BAD_SYNTAX, 1);
    parse_room.bytes[513] = '\n';
    desksite_expect(test, (core_str_t){parse_room.bytes, 514}, DESKSITE_BAD_SIZE, 1);
    desksite_expect(test, (core_str_t){parse_room.bytes, 0}, DESKSITE_BAD_SIZE, 0);
    desksite_expect(test, (core_str_t){NULL, 0}, DESKSITE_BAD_ARG, 0);
    CHECK_EQ_U64(test, desksite_parse(desksite_fixture_example(), NULL, &err), DESKSITE_BAD_ARG);
    CHECK_EQ_U64(test, desksite_parse(desksite_fixture_example(), &parse_site, NULL), DESKSITE_BAD_ARG);
}

CTEST_SUITE("desksite_parse",
            {"example_is_taken", desksite_test_example_is_taken},
            {"unknown_fields_are_refused", desksite_test_unknown_fields_are_refused},
            {"every_host_needs_a_reason", desksite_test_every_host_needs_a_reason},
            {"a_refused_host_is_never_allowed", desksite_test_a_refused_host_is_never_allowed},
            {"never_wins_over_path", desksite_test_never_wins_over_path},
            {"names_do_not_repeat", desksite_test_names_do_not_repeat},
            {"lines_keep_their_order", desksite_test_lines_keep_their_order},
            {"header_is_exact", desksite_test_header_is_exact},
            {"whole_needs_own_host_and_path", desksite_test_whole_needs_own_host_and_path},
            {"counts_have_a_limit", desksite_test_counts_have_a_limit},
            {"sizes_have_a_limit", desksite_test_sizes_have_a_limit})
