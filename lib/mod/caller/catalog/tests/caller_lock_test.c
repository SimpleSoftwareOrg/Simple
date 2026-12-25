#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/caller/catalog/caller_catalog.h"
#include "lib/mod/caller/catalog/caller_lock.h"
#include "lib/rt/evcat/evcat.h"

typedef struct range_expect {
    const char *line;
    size_t times;
} range_expect;

static const range_expect range_lines[] = {
    {"range field email_bytes 0 254\n", 3},
    {"range field name_bytes 0 64\n", 1},
    {"range field reader 0 1\n", 1},
    {"range field reason 1 3\n", 1},
    {"range field conn 4294967296 9223372036854775807\n", 3},
    {"range field digest_key 1 65535\n", 3},
    {"range field address_bytes 0 294\n", 2},
    {"range field name_bytes 0 168\n", 2},
    {"range field person 1 4294967295\n", 1},
    {"range field key_sort 3 3\n", 1},
    {"range field key_sort 1 3\n", 1},
    {"range field caller 1 4\n", 1},
    {"range field is_owner 0 2\n", 1},
    {"range field reason 1 6\n", 1},
    {"range field spare_byte 0 0\n", 3},
    {"range field spare 0 0\n", 1},
    {"range field spare_short 0 0\n", 1},
};

typedef struct old_entry {
    const ev_entry *entry;
    const char *line;
} old_entry;

static const old_entry old_entries[] = {
    {&caller_ask_entry, "0 caller.ask bb41264b79d2b72cd922b8fce910aea5b9b2ca2e3acf3f775a5540632e53597f\n"},
    {&caller_known_entry, "1 caller.known 3ab1f0610c6d7ab2351acddec412d2b2205af684ac11463148621bb580551ff4\n"},
    {&caller_gone_entry, "2 caller.gone 40aaaf63a2d1cbdae45461f6e62713d8aa31b9ee43ae66be74ee2a51a59c9c78\n"},
    {&caller_refused_entry, "3 caller.refused c69397a3078459bdc56670eafc352a717ba1d4bba083d9e445672627245caee2\n"},
};

static const char old_head[] = "82e9549a436b19e7067716bfaa9a517f0e3b90881d19f2a7d9e49e4077200b88";

static size_t count_lines(const char *line) {
    size_t found = 0;
    size_t length = strlen(line);
    for (size_t position = 0; position + length <= caller_lock_len; position++) {
        bool starts_line = position == 0 || caller_lock[position - 1] == '\n';
        if (starts_line && memcmp(caller_lock + position, line, length) == 0) found++;
    }
    return found;
}

static void t_caller_catalog_layout_holds(ctest_t *test) {
    evcat_report report;
    CHECK_EQ_I64(test, evcat_check(&caller_library, &report), EVCAT_OK);
    CHECK_EQ_U64(test, report.entry, EVCAT_NO_INDEX);
}

static void t_caller_lock_matches_catalog(ctest_t *test) {
    evcat_lock_report report;
    evcat_lock_rc result = evcat_lock_check(&caller_library, caller_lock, caller_lock_len, &report);
    CHECK_EQ_STR(test, report.expected, "");
    CHECK_EQ_I64(test, result, EVCAT_LOCK_OK);
}

static void t_caller_lock_names_the_library_and_each_entry_once(ctest_t *test) {
    CHECK_EQ_STR(test, caller_library.name, "caller");
    CHECK_EQ_U64(test, caller_library.scope, EV_SCOPE_LIBRARY);
    CHECK_EQ_U64(test, caller_library.entry_count, 7);
    CHECK_EQ_U64(test, caller_library.library_count, 0);
    CHECK_EQ_U64(test, count_lines("lock 1 caller library\n"), 1);
    CHECK_EQ_U64(test, count_lines("0 caller.ask "), 1);
    CHECK_EQ_U64(test, count_lines("1 caller.known "), 1);
    CHECK_EQ_U64(test, count_lines("2 caller.gone "), 1);
    CHECK_EQ_U64(test, count_lines("3 caller.refused "), 1);
    CHECK_EQ_U64(test, count_lines("4 caller.ask_sealed "), 1);
    CHECK_EQ_U64(test, count_lines("5 caller.known_sealed "), 1);
    CHECK_EQ_U64(test, count_lines("6 caller.refused_sealed "), 1);
    CHECK_EQ_U64(test, count_lines("head 7 "), 1);
}

static void t_caller_lock_holds_every_range_line_as_often_as_it_applies(ctest_t *test) {
    size_t total = 0;
    for (size_t index = 0; index < sizeof range_lines / sizeof range_lines[0]; index++) {
        CHECK_EQ_U64(test, count_lines(range_lines[index].line), range_lines[index].times);
        total += range_lines[index].times;
    }
    CHECK_EQ_U64(test, total, 27);
    CHECK_EQ_U64(test, count_lines("range "), 27);
}

static void t_caller_lock_head_is_the_chain_of_its_hashes(ctest_t *test) {
    uint8_t first[EVCAT_HASH_BYTES];
    uint8_t whole[EVCAT_HASH_BYTES];
    uint8_t beyond[EVCAT_HASH_BYTES];
    CHECK(test, evcat_head(&caller_library, 0, first));
    CHECK(test, evcat_head(&caller_library, 7, whole));
    CHECK(test, !evcat_head(&caller_library, 8, beyond));
    CHECK(test, memcmp(first, whole, sizeof first) != 0);
}

static const char *hex_of(const uint8_t hash[EVCAT_HASH_BYTES]) {
    static const char digits[] = "0123456789abcdef";
    static char text[2 * EVCAT_HASH_BYTES + 1];
    for (size_t index = 0; index < EVCAT_HASH_BYTES; index++) {
        text[2 * index] = digits[hash[index] >> 4];
        text[2 * index + 1] = digits[hash[index] & 15u];
    }
    return text;
}

static void t_the_four_old_hashes_stay(ctest_t *test) {
    uint8_t hash[EVCAT_HASH_BYTES];
    for (size_t index = 0; index < sizeof old_entries / sizeof old_entries[0]; index++) {
        const old_entry *old = &old_entries[index];
        CHECK_EQ_U64(test, count_lines(old->line), 1);
        CHECK(test, caller_library.entries[index] == old->entry);
        CHECK(test, evcat_entry_hash(old->entry, hash));
        CHECK(test, strstr(old->line, hex_of(hash)) != NULL);
    }
    CHECK(test, evcat_head(&caller_library, 4, hash));
    CHECK_EQ_STR(test, hex_of(hash), old_head);
}

CTEST_SUITE("caller_lock",
            {"caller_catalog_layout_holds", t_caller_catalog_layout_holds},
            {"caller_lock_matches_catalog", t_caller_lock_matches_catalog},
            {"caller_lock_names_the_library_and_each_entry_once", t_caller_lock_names_the_library_and_each_entry_once},
            {"caller_lock_holds_every_range_line_as_often_as_it_applies", t_caller_lock_holds_every_range_line_as_often_as_it_applies},
            {"caller_lock_head_is_the_chain_of_its_hashes", t_caller_lock_head_is_the_chain_of_its_hashes},
            {"the_four_old_hashes_stay", t_the_four_old_hashes_stay})
