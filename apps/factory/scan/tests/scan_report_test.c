#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "apps/factory/scan/scan_report.h"
#include "systems/factory_work/run/report/report.h"

static const char fake[] = "fake-model-key-ABCDEFGHIJKLMNOPQRSTUVWXYZ/0123456789";
static scan_key key;
static scan_room room;

static uint8_t scanned(const char *text) {
    if (!scan_key_take((const unsigned char *)fake, sizeof fake - 1u, &key)) return UINT8_MAX;
    return scan_report(&key, &room, (const unsigned char *)text, strlen(text));
}

static bool finds(const char *const *texts, size_t count) {
    for (size_t index = 0; index < count; index++) {
        if (scanned(texts[index]) != SCAN_FOUND) return false;
    }
    return count > 0u;
}

static void t_one_escaped_letter_does_not_hide_the_key(ctest_t *test) {
    static const char *const texts[] = {
        "{\"checks\":[{\"command\":\"\\u0066ake-model-key-ABCDEFGHIJKLMNOPQRSTUVWXYZ/0123456789\",\"result\":\"passed\"}]}",
        "{\"checks\":[{\"command\":\"run fake-mode\\u006C-key-ABCD\\u0045FGHIJKLMNOPQRSTUVWX\\u0059Z/012\"}]}",
        "{\"checks\":[{\"command\":\"NOPQRSTUVWXYZ\\/0123456789\"}]}",
        "{\"done_when\":[{\"note\":\"\\u0066ake-model-key-AB\"}]}",
        "{\"open_questions\":[\"fake\\u002dmodel\\u002dkey\\u002dAB\"]}",
        "{\"fake\\u002dmodel-key-ABCD\":1}",
        "{\"note\":\"9876543210\\/ZYXWVUTSRQP\"}",
        "{\"note\":\"66616b652d6d6f64656c2d6b65792d\\u00341\"}",
        "{\"note\":\"ZmFrZS1tb2RlbC1rZXktQUJ\\u0044RA==\"}",
        "{\"note\":\"ZmFrZS1t\\nb2RlbC1r\\nZXktQUJD\\r\\nREVGR0hJ\"}",
        "[[[[[[\"\\u0066ake-model-key-ABCD\"]]]]]]",
    };
    CHECK(test, finds(texts, sizeof texts / sizeof texts[0]));
}

static void t_a_key_split_over_neighbours_is_found(ctest_t *test) {
    static const char *const texts[] = {
        "{\"checks\":[{\"command\":\"fake-model-key\",\"result\":\"passed\"},{\"command\":\"-ABCDEFGHIJK\",\"result\":\"passed\"}]}",
        "{\"checks\":[{\"result\":\"x\",\"command\":\"make fake-model\"},{\"result\":\"y\",\"command\":\"\\u002dkey-ABCDEF now\"}]}",
        "{\"open_questions\":[\"fake-mode\",\"l-key-AB\",\"CDEF\"]}",
        "{\"fake-model\":\"-key-ABCDE\"}",
        "{\"first\":\"fake-model\",\"second\":\"-key-ABCDE\"}",
        "{\"checks\":[{\"command\":\"1\"},{\"command\":\"2\"},{\"command\":\"3\"},{\"command\":\"4\"},{\"command\":\"5\"},"
        "{\"command\":\"6\"},{\"command\":\"7\"},{\"command\":\"8\"},{\"command\":\"fake-model\",\"result\":\"passed\"},"
        "{\"command\":\"-key-ABCDE\"}]}",
        "{\"done_when\":[{\"item\":\"1\",\"note\":\"fake-model\"},{\"item\":\"2\",\"note\":\"-key-ABCDE\"}]}",
        "{\"done_when\":[{\"item\":\"fake-model\",\"answer\":\"met\"},{\"item\":\"-key-ABCDE\",\"answer\":\"met\"}]}",
    };
    CHECK(test, finds(texts, sizeof texts / sizeof texts[0]));
}

static void t_the_commands_are_joined_as_the_request_shows_them(ctest_t *test) {
    static const char hidden[] =
        "{\"checks\":[{\"command\":\"0fake-model-key and words that go on behind the place where the command is cut, unseen\"},"
        "{\"command\":\"-ABCDEFGHI\"}]}";
    static const char twice[] = "{\"checks\":[{\"command\":\"first\",\"command\":\"fake-model\"},"
                                "{\"command\":\"second\",\"command\":\"-key-ABCDE\"}]}";
    static const char cut[] = "{\"checks\":[{\"command\":\"..................................................fake-model-k"
                              "ZZZZ\"},{\"command\":\"ey-ABCDEFG\"}]}";
    CHECK_EQ_U64(test, scanned(hidden), SCAN_CLEAN);
    CHECK_EQ_U64(test, scanned(twice), SCAN_FOUND);
    CHECK_EQ_U64(test, scanned(cut), SCAN_FOUND);
}

_Static_assert((int)SCAN_REPORT_MAX == (int)REPORT_BYTES_MAX, "the scan takes every report that is read");
_Static_assert((int)SCAN_SHOWN_BYTES == (int)REPORT_COMMAND, "a command is cut at the same place");

static bool starts_as_read(const char *text) {
    static report_reader reader;
    static report got;
    size_t used = 0;
    if (!report_read(&reader, (const unsigned char *)text, strlen(text), &got)) return false;
    if (!scan_report_shown(&room, (const unsigned char *)text, strlen(text))) return false;
    for (uint32_t row = 0; row < got.checks && row < REPORT_CHECKS; row++) {
        if (memcmp(room.text + used, got.rows[row].command, got.rows[row].len) != 0) return false;
        used += got.rows[row].len;
    }
    return got.checks <= REPORT_CHECKS ? used == room.used : used <= room.used;
}

static void t_the_shown_commands_are_the_start_of_the_scanned_ones(ctest_t *test) {
    CHECK(test, starts_as_read("{\"checks\":[{\"command\":\"one\"},{\"result\":\"passed\"},{\"command\":\"two\",\"command\":\"three\"}]}"));
    CHECK(test, starts_as_read("{\"checks\":[{\"command\":\"one\",\"command\":4},[\"command\",\"five\"],\"six\",{\"command\":[\"seven\"]}]}"));
    CHECK(test, starts_as_read("{\"command\":\"one\",\"other\":[{\"command\":\"two\"}],\"checks\":[{\"command\":\"three\"}],"
                              "\"checks\":[{\"command\":\"four\"}]}"));
    CHECK(test, starts_as_read("{\"checks\":[{\"command\":\"1\"},{\"command\":\"2\"},{\"command\":\"3\"},{\"command\":\"4\"},"
                              "{\"command\":\"5\"},{\"command\":\"6\"},{\"command\":\"7\"},{\"command\":\"8\"},{\"command\":\"9\"}]}"));
    CHECK(test, starts_as_read("{\"checks\":[[],1,\"x\",null,{\"command\":{\"command\":\"y\"}},[{\"command\":\"z\"}],[],[],[],[],[],"
                               "{\"command\":\"one\"},{\"command\":\"two\"}]}"));
    CHECK_EQ_U64(test, room.used, 6u);
    CHECK(test, starts_as_read("{\"checks\":[{\"command\":\"a\"},[\"b\"],{\"command\":\"c\"}]}"));
    CHECK(test, starts_as_read("{\"checks\":[{\"command\":\"0123456789012345678901234567890123456789012345678901234567890123456789\"}]}"));
    CHECK_EQ_U64(test, room.used, REPORT_COMMAND);
}

static void t_lists_among_the_checks_hide_no_command(ctest_t *test) {
    static const char lists[] =
        "{\"checks\":[[],[],[],[],[],[],[],[],{\"command\":\"xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxfake-model-k zz zz\"},"
        "{\"command\":\"ey-ABCDEFGHIJKL\"}]}";
    CHECK_EQ_U64(test, scanned(lists), SCAN_FOUND);
    CHECK(test, starts_as_read(lists));
}

static void t_a_report_that_cannot_be_decoded_is_unchecked(ctest_t *test) {
    static const char *const texts[] = {"", " ", "no json", "{", "{\"checks\":[}", "{\"note\":\"\\x41\"}", "{\"note\":\"\\ud800\"}",
                                        "{\"note\":\"\xff\"}", "{} {}", "{\"note\":\"a\nb\"}", "diff --git a/b b/b\n"};
    static char large[SCAN_REPORT_MAX + 2];
    for (size_t index = 0; index < sizeof texts / sizeof texts[0]; index++) {
        CHECK_EQ_U64(test, scanned(texts[index]), SCAN_UNCHECKED);
    }
    memset(large, ' ', sizeof large - 1u);
    memcpy(large, "{}", 2u);
    CHECK_EQ_U64(test, scanned(large), SCAN_UNCHECKED);
    large[SCAN_REPORT_MAX] = 0;
    CHECK_EQ_U64(test, scanned(large), SCAN_CLEAN);
    CHECK_EQ_U64(test, scanned("no json fake-model-key-A"), SCAN_FOUND);
    CHECK_EQ_U64(test, scan_report(&key, &room, NULL, 0u), SCAN_UNCHECKED);
    CHECK_EQ_U64(test, scan_report(&key, NULL, (const unsigned char *)"{}", 2u), SCAN_UNCHECKED);
}

static void t_a_plain_report_is_clean(ctest_t *test) {
    CHECK_EQ_U64(test, scanned("{}"), SCAN_CLEAN);
    CHECK_EQ_U64(test, scanned("{\"files_changed\":[\"src/a.c\"],\"checks\":[{\"command\":\"make test \\u00e9 fake-model-key-\","
                               "\"result\":\"passed\"}],\"done_when\":[{\"item\":\"It builds\",\"answer\":\"met\",\"note\":\"yes\"}],"
                               "\"open_questions\":[]}"),
                 SCAN_CLEAN);
}

static void t_a_patch_is_told_from_a_report(ctest_t *test) {
    CHECK(test, scan_is_patch((const unsigned char *)"diff --git a/b b/b\n", 19u));
    CHECK(test, !scan_is_patch((const unsigned char *)"diff --git", 10u));
    CHECK(test, !scan_is_patch((const unsigned char *)"{\"note\":\"diff --git \"}", 22u));
    CHECK(test, !scan_is_patch(NULL, 0u));
}

CTEST_SUITE("scan_report", {"one_escaped_letter_does_not_hide_the_key", t_one_escaped_letter_does_not_hide_the_key},
            {"a_key_split_over_neighbours_is_found", t_a_key_split_over_neighbours_is_found},
            {"the_commands_are_joined_as_the_request_shows_them", t_the_commands_are_joined_as_the_request_shows_them},
            {"the_shown_commands_are_the_start_of_the_scanned_ones", t_the_shown_commands_are_the_start_of_the_scanned_ones},
            {"lists_among_the_checks_hide_no_command", t_lists_among_the_checks_hide_no_command},
            {"a_report_that_cannot_be_decoded_is_unchecked", t_a_report_that_cannot_be_decoded_is_unchecked},
            {"a_plain_report_is_clean", t_a_plain_report_is_clean},
            {"a_patch_is_told_from_a_report", t_a_patch_is_told_from_a_report})
