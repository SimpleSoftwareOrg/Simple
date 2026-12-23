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

CTEST_SUITE("disk_rules_names",
            {"bad_run_names", test_bad_run_names},
            {"max_run_number", test_max_run_number},
            {"kept_work_names", test_kept_work_names},
            {"bad_aside_names", test_bad_aside_names},
            {"real_moments", test_real_moments},
            {"words_valid_and_unique", test_words_valid_and_unique},
            {"words_unknown_reasons", test_words_unknown_reasons})
