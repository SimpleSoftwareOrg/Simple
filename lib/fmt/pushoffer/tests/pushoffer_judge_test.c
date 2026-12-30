#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/pushoffer/tests/pushoffer_kit.h"

static pushoffer_reader reader;
static pushoffer_kit_buf stream;
static pushoffer_offer offer;
static const pushoffer_offer zero_offer;
static char wide_option[PUSHOFFER_OPTION_BYTES + 2];

static pushoffer_refusal judge_push(const char *const *names, uint32_t name_count, const char *const *options, uint32_t option_count) {
    core_str_t bytes = pushoffer_kit_push(&stream, (pushoffer_kit_list){names, name_count}, (pushoffer_kit_list){options, option_count});
    (void)pushoffer_kit_read(&reader, bytes);
    return pushoffer_judge(&reader, &offer);
}

static pushoffer_refusal judge_one(const char *name, const char *const *options, uint32_t option_count) {
    return judge_push(&name, 1, options, option_count);
}

static void check_refused(ctest_t *test, pushoffer_refusal got, pushoffer_refusal want) {
    CHECK_EQ_I64(test, got, want);
    CHECK_EQ_MEM(test, &offer, sizeof offer, &zero_offer, sizeof zero_offer);
}

static void t_an_offer_is_understood(ctest_t *test) {
    static const char *const none_opt[] = {"class=none"};
    static const char *const prod_opt[] = {"class=repair-production"};
    static const char *const item_opt[] = {"item=42"};
    CHECK_EQ_I64(test, pushoffer_kit_read(&reader, pushoffer_kit_good(&stream)), PUSHOFFER_WHOLE);
    CHECK_EQ_I64(test, pushoffer_judge(&reader, &offer), PUSHOFFER_FINE);
    CHECK_EQ_I64(test, offer.word, PUSHOFFER_ITEM);
    CHECK_EQ_I64(test, offer.class, PUSHOFFER_CLASS_REPAIR_LATEST);
    CHECK_EQ_U64(test, offer.number, 500);
    CHECK_EQ_U64(test, offer.item, 500);
    CHECK_EQ_I64(test, judge_one("refs/for/latest/pr-7", NULL, 0), PUSHOFFER_FINE);
    CHECK(test, offer.word == PUSHOFFER_PULL && offer.number == 7 && offer.item == 0 && offer.class == PUSHOFFER_CLASS_NOT_SAID);
    CHECK_EQ_I64(test, judge_one("refs/for/latest/push-3", none_opt, 1), PUSHOFFER_FINE);
    CHECK(test, offer.word == PUSHOFFER_PUSH && offer.number == 3 && offer.class == PUSHOFFER_CLASS_NONE);
    CHECK_EQ_I64(test, judge_one("refs/for/latest/item-9", prod_opt, 1), PUSHOFFER_FINE);
    CHECK(test, offer.item == 9 && offer.class == PUSHOFFER_CLASS_REPAIR_PRODUCTION);
    CHECK_EQ_I64(test, judge_one("refs/for/latest/pr-7", item_opt, 1), PUSHOFFER_FINE);
    CHECK_EQ_U64(test, offer.item, 42);
}

static void t_only_three_forms_of_a_word_count(ctest_t *test) {
    static const char *const good[] = {"refs/for/latest/item-500", "refs/for/latest/pr-7", "refs/for/latest/push-3"};
    static const char *const bad[] = {
        "refs/for/latest/anna.example-fix",
        "refs/for/latest/item-",
        "refs/for/latest/item-0",
        "refs/for/latest/item-05",
        "refs/for/latest/item-5x",
        "refs/for/latest/ITEM-5",
        "refs/for/latest/",
        "refs/for/latest/item-5/x",
    };
    for (size_t index = 0; index < sizeof good / sizeof good[0]; index++) {
        CHECK_EQ_I64(test, judge_one(good[index], NULL, 0), PUSHOFFER_FINE);
    }
    for (size_t index = 0; index < sizeof bad / sizeof bad[0]; index++) {
        check_refused(test, judge_one(bad[index], NULL, 0), PUSHOFFER_BAD_WORD);
    }
}

static void t_a_push_to_latest_itself_is_refused(ctest_t *test) {
    static const char *const bad[] = {
        "refs/heads/latest",
        "refs/change/57/2",
        "refs/for/latest",
        "refs/for/latestitem-5",
    };
    for (size_t index = 0; index < sizeof bad / sizeof bad[0]; index++) {
        check_refused(test, judge_one(bad[index], NULL, 0), PUSHOFFER_OTHER_NAME);
    }
}

static void t_a_deletion_is_refused(ctest_t *test) {
    static const char *const names[] = {"refs/for/latest/item-500", "refs/heads/latest"};
    for (size_t index = 0; index < 2; index++) {
        CHECK(test, pushoffer_kit_init(&stream, sizeof stream.bytes));
        pushoffer_kit_packet(&stream, core_str_from_cstr("version=1"));
        pushoffer_kit_flush(&stream);
        pushoffer_kit_command(&stream, pushoffer_kit_aaa_id, pushoffer_kit_zero_id, core_str_from_cstr(names[index]));
        pushoffer_kit_flush(&stream);
        CHECK_EQ_I64(test, pushoffer_kit_read(&reader, core_buf_str(&stream.buf)), PUSHOFFER_WHOLE);
        check_refused(test, pushoffer_judge(&reader, &offer), PUSHOFFER_DELETES);
    }
}

static void t_more_than_one_change_is_refused(ctest_t *test) {
    static const char *names[17];
    for (uint32_t index = 0; index < 17; index++) {
        names[index] = "refs/for/latest/item-1";
    }
    check_refused(test, judge_push(names, 2, NULL, 0), PUSHOFFER_MANY_COMMANDS);
    CHECK_EQ_U64(test, reader.command_count, 2);
    check_refused(test, judge_push(names, 16, NULL, 0), PUSHOFFER_MANY_COMMANDS);
    CHECK_EQ_U64(test, reader.command_count, 16);
    check_refused(test, judge_push(names, 17, NULL, 0), PUSHOFFER_MANY_COMMANDS);
    CHECK_EQ_U64(test, reader.command_count, 17);
}

static void t_a_number_has_an_end(ctest_t *test) {
    CHECK_EQ_I64(test, judge_one("refs/for/latest/item-18446744073709551615", NULL, 0), PUSHOFFER_FINE);
    CHECK_EQ_U64(test, offer.number, UINT64_MAX);
    check_refused(test, judge_one("refs/for/latest/item-18446744073709551616", NULL, 0), PUSHOFFER_BAD_WORD);
}

static void t_each_wrong_option_is_refused(ctest_t *test) {
    static const char *const unknown[] = {"agree=yes", "breaks=lib/x", "takes-back=3", "item", "", "Item=5"};
    static const char *const twice[] = {"item=500", "item=500"};
    static const char *const class_twice[] = {"class=none", "class=none"};
    static const char *const bad_item[] = {"item=", "item=0", "item=0500", "item=501"};
    static const char *const bad_class[] = {"class=", "class=None"};
    for (size_t index = 0; index < sizeof unknown / sizeof unknown[0]; index++) {
        check_refused(test, judge_one("refs/for/latest/item-500", &unknown[index], 1), PUSHOFFER_UNKNOWN_OPTION);
    }
    check_refused(test, judge_one("refs/for/latest/item-500", twice, 2), PUSHOFFER_OPTION_TWICE);
    check_refused(test, judge_one("refs/for/latest/item-500", class_twice, 2), PUSHOFFER_OPTION_TWICE);
    for (size_t index = 0; index < sizeof bad_item / sizeof bad_item[0]; index++) {
        check_refused(test, judge_one("refs/for/latest/item-500", &bad_item[index], 1), PUSHOFFER_BAD_ITEM);
    }
    for (size_t index = 0; index < sizeof bad_class / sizeof bad_class[0]; index++) {
        check_refused(test, judge_one("refs/for/latest/item-500", &bad_class[index], 1), PUSHOFFER_BAD_CLASS);
    }
}

static void t_sixteen_options_and_256_bytes(ctest_t *test) {
    static const char *options[17];
    const char *one = wide_option;
    for (uint32_t index = 0; index < 17; index++) {
        options[index] = "item=500";
    }
    check_refused(test, judge_one("refs/for/latest/item-500", options, 17), PUSHOFFER_MANY_OPTIONS);
    check_refused(test, judge_one("refs/for/latest/item-500", options, 16), PUSHOFFER_OPTION_TWICE);
    memset(wide_option, 'x', sizeof wide_option);
    wide_option[257] = '\0';
    check_refused(test, judge_one("refs/for/latest/item-500", &one, 1), PUSHOFFER_LONG_OPTION);
    wide_option[256] = '\0';
    check_refused(test, judge_one("refs/for/latest/item-500", &one, 1), PUSHOFFER_UNKNOWN_OPTION);
}

static void t_a_push_that_is_not_whole_is_refused(ctest_t *test) {
    core_str_t good = pushoffer_kit_good(&stream);
    CHECK_EQ_I64(test, pushoffer_kit_read(&reader, (core_str_t){good.ptr, good.len - 1}), PUSHOFFER_READS_OPTIONS);
    memset(&offer, 1, sizeof offer);
    check_refused(test, pushoffer_judge(&reader, &offer), PUSHOFFER_NOT_WHOLE);
    check_refused(test, pushoffer_judge(NULL, &offer), PUSHOFFER_NOT_WHOLE);
}

CTEST_SUITE("pushoffer_judge",
            {"an_offer_is_understood", t_an_offer_is_understood},
            {"only_three_forms_of_a_word_count", t_only_three_forms_of_a_word_count},
            {"a_push_to_latest_itself_is_refused", t_a_push_to_latest_itself_is_refused},
            {"a_deletion_is_refused", t_a_deletion_is_refused},
            {"more_than_one_change_is_refused", t_more_than_one_change_is_refused},
            {"a_number_has_an_end", t_a_number_has_an_end},
            {"each_wrong_option_is_refused", t_each_wrong_option_is_refused},
            {"sixteen_options_and_256_bytes", t_sixteen_options_and_256_bytes},
            {"a_push_that_is_not_whole_is_refused", t_a_push_that_is_not_whole_is_refused})
