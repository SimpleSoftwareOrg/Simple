#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/credfile/credfile.h"
#include "lib/fmt/credfile/tests/credkit.h"

static void t_a_value_is_a_view_into_the_given_bytes(ctest_t *test) {
    const char *room = credkit_room();
    CHECK_EQ_I64(test, credkit_load("AB=fake\nC=x\n"), CREDFILE_OK);
    CHECK(test, credkit_value("AB").ptr == room + 3 && credkit_value("AB").len == 4);
    CHECK(test, credkit_value("C").ptr == room + 10 && credkit_value("C").len == 1);
    CHECK(test, credkit_file()->bytes == room);
    CHECK_EQ_U64(test, credkit_file()->entry[0].line, 1);
    CHECK_EQ_U64(test, credkit_file()->entry[1].line, 2);
}

static void t_a_value_keeps_every_byte_but_nul_cr_and_lf(ctest_t *test) {
    static const char odd[] = "A= spaced \t\nB=#not a comment\nC=\x01\x7f\xff\xc3\xa9\n";
    CHECK_EQ_I64(test, credkit_load_bytes(odd, sizeof odd - 1u), CREDFILE_OK);
    CHECK(test, credkit_value_is("A", " spaced \t"));
    CHECK(test, credkit_value_is("B", "#not a comment"));
    CHECK(test, credkit_value_is("C", "\x01\x7f\xff\xc3\xa9"));
}

static void t_a_name_is_matched_byte_for_byte(ctest_t *test) {
    CHECK_EQ_I64(test, credkit_load("KEY_1=fake\n"), CREDFILE_OK);
    CHECK(test, credkit_value_is("KEY_1", "fake"));
    CHECK(test, credkit_missing("key_1") && credkit_missing("KEY_") && credkit_missing("KEY_12"));
    CHECK(test, credkit_missing(""));
    CHECK(test, credfile_value(credkit_file(), (core_str_t){NULL, 5}).ptr == NULL);
    CHECK(test, credfile_value(NULL, core_str_from_cstr("KEY_1")).ptr == NULL);
}

static void t_an_index_with_a_count_over_the_limit_finds_nothing(ctest_t *test) {
    credfile *file = credkit_file_to_change();
    CHECK_EQ_I64(test, credkit_load("S=fake\nS_HOSTS=a.example\n"), CREDFILE_OK);
    file->count = CREDFILE_KEYS + 1u;
    CHECK(test, credkit_missing("S"));
    CHECK_EQ_U64(test, credkit_hosts("S").count, 0);
}

static void t_a_faulty_worker_setting_refuses_no_file(ctest_t *test) {
    static const char *const files[] = {
        "ACCESS_DESK_CLIENT_ID=\nS=fake\n",       "ACCESS_DESK_CLIENT_ID\nS=fake\n",
        "ACCESS_DESK_CLIENT_ID = abc\nS=fake\n",  "ACCESS_DESK_CLIENT_ID=abc\r\nS=fake\n",
        "ACCESS_DESK_CLIENT_ID=abc\nS=fake\nACCESS_DESK_CLIENT_ID=abc\n"};
    for (size_t index = 0; index < sizeof files / sizeof files[0]; index++) {
        CHECK_EQ_I64(test, credkit_load(files[index]), CREDFILE_OK);
        CHECK(test, credkit_value("ACCESS_DESK_CLIENT_ID").ptr != NULL);
        CHECK_EQ_U64(test, credkit_value("ACCESS_DESK_CLIENT_ID").len, 0);
        CHECK(test, credkit_value_is("S", "fake"));
        CHECK_EQ_U64(test, credkit_file()->count, 2);
    }
    CHECK_EQ_I64(test, credkit_load_bytes("ACCESS_INBOX_CLIENT_ID=a\0b\n", 27), CREDFILE_OK);
    CHECK_EQ_U64(test, credkit_value("ACCESS_INBOX_CLIENT_ID").len, 0);
}

static void t_a_sound_worker_setting_is_a_value_like_any_other(ctest_t *test) {
    CHECK_EQ_I64(test, credkit_load("ACCESS_DESK_CLIENT_ID=abc\nACCESS_INBOX_CLIENT_ID=d=e"), CREDFILE_OK);
    CHECK(test, credkit_value_is("ACCESS_DESK_CLIENT_ID", "abc"));
    CHECK(test, credkit_value_is("ACCESS_INBOX_CLIENT_ID", "d=e"));
}

static void t_only_the_two_whole_names_are_forgiven(ctest_t *test) {
    CHECK_EQ_I64(test, credkit_load("ACCESS_DESK_CLIENT_ID2=\n"), CREDFILE_E_INVALID);
    CHECK_EQ_I64(test, credkit_load("ACCESS_DESK_CLIENT_I=\n"), CREDFILE_E_INVALID);
    CHECK_EQ_I64(test, credkit_load("ACCESS_READER_CLIENT_ID=\n"), CREDFILE_E_INVALID);
    CHECK_EQ_I64(test, credkit_load(" ACCESS_DESK_CLIENT_ID=abc\n"), CREDFILE_E_INVALID);
}

static void t_a_comment_or_empty_file_holds_no_key(ctest_t *test) {
    CHECK_EQ_I64(test, credkit_load("# only=a comment\n#\n\n"), CREDFILE_OK);
    CHECK_EQ_U64(test, credkit_file()->count, 0);
    CHECK(test, credkit_missing("# only"));
    CHECK_EQ_I64(test, credkit_load("\n"), CREDFILE_OK);
    CHECK_EQ_U64(test, credkit_file()->count, 0);
}

CTEST_SUITE("credfile_lookup",
            {"a_value_is_a_view_into_the_given_bytes", t_a_value_is_a_view_into_the_given_bytes},
            {"a_value_keeps_every_byte_but_nul_cr_and_lf", t_a_value_keeps_every_byte_but_nul_cr_and_lf},
            {"a_name_is_matched_byte_for_byte", t_a_name_is_matched_byte_for_byte},
            {"an_index_with_a_count_over_the_limit_finds_nothing", t_an_index_with_a_count_over_the_limit_finds_nothing},
            {"a_faulty_worker_setting_refuses_no_file", t_a_faulty_worker_setting_refuses_no_file},
            {"a_sound_worker_setting_is_a_value_like_any_other", t_a_sound_worker_setting_is_a_value_like_any_other},
            {"only_the_two_whole_names_are_forgiven", t_only_the_two_whole_names_are_forgiven},
            {"a_comment_or_empty_file_holds_no_key", t_a_comment_or_empty_file_holds_no_key})
