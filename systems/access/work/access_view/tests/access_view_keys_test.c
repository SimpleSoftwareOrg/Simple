#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "systems/access/work/access_view/tests/access_view_bench.h"

static char g_keys_text[ROWS_TEXT_MAX];

static void t_a_stale_key_says_what_to_do(ctest_t *test) {
    static const char expected[] =
        "3 keys.\n"
        "Key 3, MAIL_KEY, version 2, fingerprint 01020304, set by person 1 on 2026-12-23 10:00 UTC.\n"
        "  used at place 2, last on 2026-12-24 10:00 UTC\n"
        "Login 4, BANK_LOGIN, version not known, no value, found at the start on 2026-12-23 10:00 UTC.\n"
        "  not used yet\n"
        "  replace it at its source\n"
        "Key 5, name sealed, version 1, fingerprint abababab, brought back by person 1 on 2026-12-23 10:00 UTC.\n"
        "  not used yet\n";
    core_str_t shown;
    access_view_bench_load_fixture();
    access_view_bench_ask_list(ACCESS_TOOL_KEYS_LIST, 1, CALL_CALLER_PERSON, 0);
    CHECK(test, access_view_bench_text_is(expected, false, 77));
    CHECK(test, access_view_bench_render(g_keys_text, sizeof g_keys_text, &shown));
    CHECK(test, core_str_find(shown, core_str_from_cstr("SECRET_NAME")) == CORE_NPOS);
    CHECK(test, core_str_find(shown, core_str_from_cstr("abababababababab")) == CORE_NPOS);
}

static void t_openers_and_one_machine_key(ctest_t *test) {
    static const char expected_openers[] =
        "2 openers.\n"
        "Opener 1: machine 12, added by person 1 on 2026-12-23 10:00 UTC.\n"
        "Opener 2: paper, added by person 1 on 2026-12-23 10:00 UTC.\n";
    core_str_t shown;
    access_view_bench_load_fixture();
    access_view_bench_ask_list(ACCESS_TOOL_OPENERS_LIST, 1, CALL_CALLER_PERSON, 0);
    CHECK(test, access_view_bench_text_is(expected_openers, false, 77));
    access_view_bench_get_world()->book.rows[0].copies = 0;
    access_view_bench_ask_list(ACCESS_TOOL_KEYS_LIST, 1, CALL_CALLER_PERSON, 0);
    CHECK(test, access_view_bench_render(g_keys_text, sizeof g_keys_text, &shown));
    CHECK(test, core_str_find(shown, core_str_from_cstr("  only on one machine yet\n")) != CORE_NPOS);
}

static bool one_key_is(const char *change) {
    core_buf_t buffer;
    (void)core_buf_init(&buffer, g_keys_text, sizeof g_keys_text);
    core_buf_put_str(&buffer, core_str_from_cstr("1 key.\nKey 3, MAIL_KEY, version 2, fingerprint 01020304, "));
    core_buf_put_str(&buffer, core_str_from_cstr(change));
    core_buf_put_str(&buffer, core_str_from_cstr(" on 2026-12-23 10:00 UTC.\n  used at place 2, last on 2026-12-24 10:00 UTC\n"));
    access_view_bench_ask_list(ACCESS_TOOL_KEYS_LIST, 1, CALL_CALLER_PERSON, 0);
    return access_view_bench_text_is(core_buf_cstr(&buffer), false, 77);
}

static void t_every_change_of_a_key_has_its_words(ctest_t *test) {
    static const struct {
        uint8_t action;
        uint32_t person;
        const char *words;
    } cases[] = {
        {KEYRING_SET, 1, "set by person 1"},
        {KEYRING_BACK, 1, "brought back by person 1"},
        {KEYRING_REMOVED, 1, "removed by person 1"},
        {KEYRING_RENEWED, 1, "renewed by person 1"},
        {KEYRING_FOUND_AT_START, 0, "found at the start"},
        {KEYRING_MISSING_AT_START, 0, "missing at the start"},
        {0, 0, "changed"},
        {7, 1, "changed by person 1"},
    };
    access_view_bench_load_fixture();
    access_view_bench_get_world()->book.count = 1;
    for (uint32_t index = 0; index < sizeof cases / sizeof cases[0]; index++) {
        access_view_bench_get_world()->book.rows[0].action = cases[index].action;
        access_view_bench_get_world()->book.rows[0].person = cases[index].person;
        CHECK(test, one_key_is(cases[index].words));
    }
}

static void t_a_long_page_of_keys_names_where_to_go_on(ctest_t *test) {
    keyring_keys *book = &access_view_bench_get_world()->book;
    access_view_bench_load_fixture();
    for (uint32_t place = 0; place < KEYRING_PLACES_MOST; place++) book->rows[0].uses[place] = book->rows[0].uses[2];
    book->rows[0].key = 10;
    book->count = KEYRING_KEYS_MOST;
    for (uint32_t index = 1; index < KEYRING_KEYS_MOST; index++) {
        book->rows[index] = book->rows[index - 1u];
        book->rows[index].key++;
    }
    access_view_bench_ask_list(ACCESS_TOOL_KEYS_LIST, 1, CALL_CALLER_PERSON, 0);
    CHECK(test, access_view_bench_page_is("64 keys.\nKey 10, MAIL_KEY, ",
                                          "  used at place 15, last on 2026-12-24 10:00 UTC\n37 more; ask again with after 36.\n"));
    access_view_bench_ask_list(ACCESS_TOOL_KEYS_LIST, 1, CALL_CALLER_PERSON, 36);
    CHECK(test, access_view_bench_page_is("64 keys.\nKey 37, MAIL_KEY, ", "\n10 more; ask again with after 63.\n"));
    access_view_bench_ask_list(ACCESS_TOOL_KEYS_LIST, 1, CALL_CALLER_PERSON, 63);
    CHECK(test, access_view_bench_page_is("64 keys.\nKey 64, MAIL_KEY, ", "  used at place 15, last on 2026-12-24 10:00 UTC\n"));
}

CTEST_SUITE("access_view_keys",
            {"a_stale_key_says_what_to_do", t_a_stale_key_says_what_to_do},
            {"every_change_of_a_key_has_its_words", t_every_change_of_a_key_has_its_words},
            {"openers_and_one_machine_key", t_openers_and_one_machine_key},
            {"a_long_page_of_keys_names_where_to_go_on", t_a_long_page_of_keys_names_where_to_go_on})
