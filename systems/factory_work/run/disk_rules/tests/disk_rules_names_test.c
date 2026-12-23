#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/disk_rules/disk_rules.h"

static const int64_t NAME_BASE_TIME = 1772600000000000LL;
static const int64_t NAME_SEVEN_DAYS = 604800000000LL;
enum { NAME_WORDS_MAX = 60u };

static disk_facts name_facts;

static void disk_name_init(const char *text, uint8_t place) {
    (void)memset(&name_facts, 0, sizeof name_facts);
    name_facts.name = core_str_from_cstr(text);
    name_facts.place = place;
    name_facts.newest_us = NAME_BASE_TIME;
    name_facts.now_us = NAME_BASE_TIME + NAME_SEVEN_DAYS;
    name_facts.whole = true;
    name_facts.changed = false;
    name_facts.mirror_whole = true;
}

static void test_bad_run_names(ctest_t *test) {
    static const char *const bad_names[] = {
        "007", "0", "72057594037927936", "18446744073709551616", "12a", " 12", ""
    };
    for (size_t index = 0u; index < sizeof bad_names / sizeof bad_names[0]; index++) {
        disk_verdict got;
        disk_name_init(bad_names[index], DISK_PLACE_RUNS);
        got = disk_rules_judge(&name_facts, NULL);
        CHECK_EQ_U64(test, got.run_id, 0u);
        CHECK_EQ_U64(test, got.label, DISK_LABEL_UNKNOWN);
        CHECK_EQ_U64(test, got.reason, DISK_REASON_NOT_RUN_NUMBER);
    }
}

static void test_max_run_number(ctest_t *test) {
    disk_verdict got;
    uint64_t limit = (UINT64_C(1) << 56) - 1u;
    disk_name_init("72057594037927935", DISK_PLACE_RUNS);
    got = disk_rules_judge(&name_facts, NULL);
    CHECK_EQ_U64(test, got.run_id, limit);
    CHECK_EQ_U64(test, got.label, DISK_LABEL_UNKNOWN);
    CHECK_EQ_U64(test, got.reason, DISK_REASON_NO_LEDGER_ROW);
}

static void test_kept_work_names(ctest_t *test) {
    static const char *const kept_names[] = {
        "mirror", "gate-mirror", "hooks", "gh", "runs", "cache", "briefs", "publish"
    };
    for (size_t index = 0u; index < sizeof kept_names / sizeof kept_names[0]; index++) {
        disk_verdict got;
        disk_name_init(kept_names[index], DISK_PLACE_WORK);
        got = disk_rules_judge(&name_facts, NULL);
        CHECK_EQ_U64(test, got.run_id, 0u);
        CHECK_EQ_U64(test, got.label, DISK_LABEL_KEEP);
        CHECK_EQ_U64(test, got.reason, DISK_REASON_FACTORY_NEEDS);
    }
}

static void test_bad_aside_names(ctest_t *test) {
    static const char *const bad_aside[] = {
        "mirror.aside-",
        "mirror.aside-20261302T030405Z",
        "mirror.aside-20260002T030405Z",
        "mirror.aside-20260100T030405Z",
        "mirror.aside-20260132T030405Z",
        "mirror.aside-20260231T030405Z",
        "mirror.aside-20260229T030405Z",
        "mirror.aside-20260431T030405Z",
        "mirror.aside-19691231T235959Z",
        "mirror.aside-20260102T240405Z",
        "mirror.aside-20260102T036005Z",
        "mirror.aside-20260102T030460Z",
        "mirror.aside-20260102T030405Zx",
        "xmirror.aside-20260102T030405Z"
    };
    for (size_t index = 0u; index < sizeof bad_aside / sizeof bad_aside[0]; index++) {
        disk_verdict got;
        disk_name_init(bad_aside[index], DISK_PLACE_WORK);
        got = disk_rules_judge(&name_facts, NULL);
        CHECK_EQ_U64(test, got.run_id, 0u);
        CHECK_EQ_U64(test, got.label, DISK_LABEL_UNKNOWN);
        CHECK_EQ_U64(test, got.reason, DISK_REASON_NONE);
    }
}

static void test_real_moments(ctest_t *test) {
    static const char *const good_aside[] = {
        "mirror.aside-20240229T235959Z",
        "mirror.aside-20260228T000000Z",
        "gate-mirror.aside-19700101T000000Z"
    };
    for (size_t index = 0u; index < sizeof good_aside / sizeof good_aside[0]; index++) {
        disk_name_init(good_aside[index], DISK_PLACE_WORK);
        CHECK_EQ_U64(test, disk_rules_judge(&name_facts, NULL).label, DISK_LABEL_GARBAGE);
        CHECK_EQ_U64(test, disk_rules_judge(&name_facts, NULL).reason, DISK_REASON_MIRROR_ASIDE);
    }
}

static bool disk_name_printable(core_str_t text) {
    for (size_t index = 0u; index < text.len; index++) {
        unsigned char byte = (unsigned char)text.ptr[index];
        if (byte < 0x20u || byte > 0x7eu) {
            return false;
        }
    }
    return true;
}

static bool disk_name_has_folder(core_str_t text) {
    static const char *const folders[] = {
        "mirror", "gate-mirror", "hooks", "gh", "runs", "cache", "briefs", "publish"
    };
    for (size_t index = 0u; index < sizeof folders / sizeof folders[0]; index++) {
        if (core_str_find(text, core_str_from_cstr(folders[index])) != CORE_NPOS) {
            return true;
        }
    }
    return false;
}

static void test_words_valid_and_unique(ctest_t *test) {
    for (uint32_t first = 0u; first < DISK_REASON_COUNT; first++) {
        core_str_t text = disk_rules_words(first & UINT8_MAX);
        CHECK(test, text.len > 0u && text.len <= NAME_WORDS_MAX);
        CHECK(test, disk_name_printable(text));
        CHECK(test, !disk_name_has_folder(text));
        for (uint32_t second = first + 1u; second < DISK_REASON_COUNT; second++) {
            core_str_t other = disk_rules_words(second & UINT8_MAX);
            CHECK(test, !core_str_eq(text, other));
        }
    }
}

static void test_words_unknown_reasons(ctest_t *test) {
    core_str_t needle = core_str_from_cstr("unknown");
    for (uint32_t value = DISK_REASON_COUNT; value <= UINT8_MAX; value++) {
        core_str_t text = disk_rules_words(value & UINT8_MAX);
        CHECK(test, text.len > 0u && text.len <= NAME_WORDS_MAX);
        CHECK(test, core_str_find(text, needle) != CORE_NPOS);
    }
}

typedef struct name_reason {
    const char *words;
    uint8_t number;
    uint8_t reason;
} name_reason;

static const name_reason name_reasons[] = {
    {"No rule matches.", 0u, DISK_REASON_NONE},
    {"The name is not a valid run number.", 1u, DISK_REASON_NOT_RUN_NUMBER},
    {"The run is no longer in the ledger.", 2u, DISK_REASON_NO_LEDGER_ROW},
    {"The entry is older than the run of this number.", 3u, DISK_REASON_OLDER_THAN_RUN},
    {"The run is still at work.", 4u, DISK_REASON_AT_WORK},
    {"The run was discarded.", 5u, DISK_REASON_DISCARDED},
    {"The pull request is merged.", 6u, DISK_REASON_PULL_MERGED},
    {"The pull request is not merged.", 7u, DISK_REASON_PULL_NOT_MERGED},
    {"The run is ready and waiting to go out.", 8u, DISK_REASON_NOT_PUBLISHED},
    {"The run failed, so a person decides.", 9u, DISK_REASON_FAILED},
    {"The factory needs this entry.", 10u, DISK_REASON_FACTORY_NEEDS},
    {"A copy set aside and unchanged for seven days.", 11u, DISK_REASON_MIRROR_ASIDE},
    {"A copy set aside or changed in the last seven days.", 12u, DISK_REASON_MIRROR_TOO_NEW},
    {"The current copy was not read whole.", 13u, DISK_REASON_MIRROR_NOT_WHOLE},
    {"A run is currently preparing.", 14u, DISK_REASON_RUN_PREPARING},
    {"Most of the size can be rebuilt.", 15u, DISK_REASON_REBUILDABLE},
    {"The entry was not read to the end.", 16u, DISK_REASON_NOT_WHOLE},
    {"The entry changed since the last reading.", 17u, DISK_REASON_CHANGED},
};

static void test_stored_numbers_never_move(ctest_t *test) {
    CHECK_EQ_U64(test, DISK_REASON_COUNT, sizeof name_reasons / sizeof name_reasons[0]);
    for (size_t index = 0u; index < sizeof name_reasons / sizeof name_reasons[0]; index++) {
        const name_reason *pinned = &name_reasons[index];
        CHECK_EQ_U64(test, pinned->number, index);
        CHECK_EQ_U64(test, pinned->reason, pinned->number);
        CHECK(test, core_str_eq(disk_rules_words(pinned->number), core_str_from_cstr(pinned->words)));
    }
    CHECK_EQ_U64(test, DISK_LABEL_UNKNOWN, 0u);
    CHECK_EQ_U64(test, DISK_LABEL_GARBAGE, 1u);
    CHECK_EQ_U64(test, DISK_LABEL_REBUILD, 2u);
    CHECK_EQ_U64(test, DISK_LABEL_KEEP, 3u);
}

CTEST_SUITE("disk_rules_names",
            {"bad_run_names", test_bad_run_names},
            {"max_run_number", test_max_run_number},
            {"kept_work_names", test_kept_work_names},
            {"bad_aside_names", test_bad_aside_names},
            {"real_moments", test_real_moments},
            {"stored_numbers_never_move", test_stored_numbers_never_move},
            {"words_valid_and_unique", test_words_valid_and_unique},
            {"words_unknown_reasons", test_words_unknown_reasons})
