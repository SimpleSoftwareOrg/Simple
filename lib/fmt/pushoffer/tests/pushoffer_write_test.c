#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/pushoffer/tests/pushoffer_kit.h"

static pushoffer_reader reader;
static pushoffer_kit_buf stream;
static pushoffer_kit_buf out;
static char long_name[PUSHOFFER_NAME_BYTES + 2];
static char long_reason[PUSHOFFER_REASON_BYTES + 2];

static void t_the_greeting_repeats_only_what_was_offered(ctest_t *test) {
    static const char *const names[] = {"refs/for/latest/pr-7"};
    core_str_t with_opt = pushoffer_kit_good(&stream);
    pushoffer_start(&reader);
    CHECK(test, pushoffer_kit_init(&out, PUSHOFFER_ANSWER_BYTES));
    CHECK(test, !pushoffer_greet(&reader, &out.buf));
    CHECK_EQ_U64(test, core_buf_len(&out.buf), 0);
    CHECK_EQ_I64(test, pushoffer_feed(&reader, with_opt), PUSHOFFER_WHOLE);
    CHECK(test, pushoffer_greet(&reader, &out.buf));
    CHECK_EQ_MEM(test, core_buf_str(&out.buf).ptr, core_buf_len(&out.buf), "001aversion=1\0push-options0000", 30);
    (void)pushoffer_kit_read(&reader, pushoffer_kit_push(&stream, (pushoffer_kit_list){names, 1}, (pushoffer_kit_list){NULL, 0}));
    CHECK(test, pushoffer_kit_init(&out, PUSHOFFER_ANSWER_BYTES));
    CHECK(test, pushoffer_greet(&reader, &out.buf));
    CHECK_EQ_MEM(test, core_buf_str(&out.buf).ptr, core_buf_len(&out.buf), "000dversion=10000", 17);
}

static void t_an_offer_is_taken_under_another_name(ctest_t *test) {
    static const char want[] =
        "001fok refs/for/latest/item-500"
        "0023option refname refs/change/57/2"
        "003boption new-oid aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"
        "0000";
    pushoffer_place place = {core_str_from_cstr("refs/change/57/2"), {pushoffer_kit_aaa_id, PUSHOFFER_ID_BYTES}};
    (void)pushoffer_kit_read(&reader, pushoffer_kit_good(&stream));
    CHECK(test, pushoffer_kit_init(&out, PUSHOFFER_ANSWER_BYTES));
    CHECK(test, pushoffer_take(&reader, &place, &out.buf));
    CHECK_EQ_U64(test, core_buf_len(&out.buf), 129);
    CHECK_EQ_MEM(test, core_buf_str(&out.buf).ptr, core_buf_len(&out.buf), want, 129);
}

static void t_a_refusal_names_each_pushed_name(ctest_t *test) {
    static const char *const names[] = {"refs/for/latest/a", "refs/for/latest/b"};
    static const char want[] = "001bng refs/for/latest/a no001bng refs/for/latest/b no0000";
    (void)pushoffer_kit_read(&reader, pushoffer_kit_push(&stream, (pushoffer_kit_list){names, 2}, (pushoffer_kit_list){NULL, 0}));
    CHECK(test, pushoffer_kit_init(&out, PUSHOFFER_ANSWER_BYTES));
    CHECK(test, pushoffer_refuse(&reader, core_str_from_cstr("no"), &out.buf));
    CHECK_EQ_MEM(test, core_buf_str(&out.buf).ptr, core_buf_len(&out.buf), want, sizeof want - 1);
}

static void t_a_refused_push_is_never_taken(ctest_t *test) {
    static const char *const two_names[] = {"refs/for/latest/item-1", "refs/for/latest/item-2"};
    static const char *const one_name[] = {"refs/for/latest/item-1"};
    static const char *const bad_opt[] = {"agree=yes"};
    pushoffer_place place = {core_str_from_cstr("refs/change/57/2"), {pushoffer_kit_aaa_id, PUSHOFFER_ID_BYTES}};
    CHECK(test, pushoffer_kit_init(&out, PUSHOFFER_ANSWER_BYTES));
    core_buf_put(&out.buf, "keep", 4);
    (void)pushoffer_kit_read(&reader, pushoffer_kit_push(&stream, (pushoffer_kit_list){two_names, 2}, (pushoffer_kit_list){NULL, 0}));
    CHECK(test, !pushoffer_take(&reader, &place, &out.buf));
    (void)pushoffer_kit_read(&reader, pushoffer_kit_push(&stream, (pushoffer_kit_list){one_name, 1}, (pushoffer_kit_list){bad_opt, 1}));
    CHECK(test, !pushoffer_take(&reader, &place, &out.buf));
    CHECK(test, pushoffer_kit_init(&stream, sizeof stream.bytes));
    pushoffer_kit_packet(&stream, core_str_from_cstr("version=1"));
    pushoffer_kit_flush(&stream);
    pushoffer_kit_command(&stream, pushoffer_kit_aaa_id, pushoffer_kit_zero_id, core_str_from_cstr(one_name[0]));
    pushoffer_kit_flush(&stream);
    (void)pushoffer_kit_read(&reader, core_buf_str(&stream.buf));
    CHECK(test, !pushoffer_take(&reader, &place, &out.buf));
    CHECK_EQ_MEM(test, core_buf_str(&out.buf).ptr, core_buf_len(&out.buf), "keep", 4);
}

static void read_good_and_open(ctest_t *test) {
    (void)pushoffer_kit_read(&reader, pushoffer_kit_good(&stream));
    CHECK(test, pushoffer_kit_init(&out, PUSHOFFER_ANSWER_BYTES));
}

static void t_each_wrong_answer_is_refused(ctest_t *test) {
    pushoffer_place place = {core_str_from_cstr("latest"), {pushoffer_kit_aaa_id, PUSHOFFER_ID_BYTES}};
    read_good_and_open(test);
    CHECK(test, !pushoffer_take(&reader, &place, &out.buf));
    place.name = core_str_from_cstr("refs/a b");
    CHECK(test, !pushoffer_take(&reader, &place, &out.buf));
    memcpy(long_name, "refs/", 5);
    memset(long_name + 5, 'x', 251);
    place.name = (core_str_t){long_name, 256};
    CHECK(test, !pushoffer_take(&reader, &place, &out.buf));
    place.name = core_str_from_cstr("refs/change/57/2");
    place.commit = (core_str_t){pushoffer_kit_zero_id, PUSHOFFER_ID_BYTES};
    CHECK(test, !pushoffer_take(&reader, &place, &out.buf));
    place.commit = (core_str_t){pushoffer_kit_aaa_id, 39};
    CHECK(test, !pushoffer_take(&reader, &place, &out.buf));
    CHECK(test, !pushoffer_refuse(&reader, core_str_from_cstr(""), &out.buf));
    memset(long_reason, 'r', 201);
    CHECK(test, !pushoffer_refuse(&reader, (core_str_t){long_reason, 201}, &out.buf));
    CHECK(test, !pushoffer_refuse(&reader, core_str_from_cstr("bad\nline"), &out.buf));
    CHECK(test, pushoffer_refuse(&reader, (core_str_t){long_reason, 200}, &out.buf));
}

static void t_the_largest_answer_fits(ctest_t *test) {
    static const char *names[PUSHOFFER_COMMANDS];
    memset(long_name, 'n', PUSHOFFER_NAME_BYTES);
    long_name[PUSHOFFER_NAME_BYTES] = '\0';
    memset(long_reason, 'r', PUSHOFFER_REASON_BYTES);
    for (uint32_t index = 0; index < PUSHOFFER_COMMANDS; index++) {
        names[index] = long_name;
    }
    (void)pushoffer_kit_read(&reader, pushoffer_kit_push(&stream, (pushoffer_kit_list){names, PUSHOFFER_COMMANDS}, (pushoffer_kit_list){NULL, 0}));
    CHECK(test, pushoffer_kit_init(&out, PUSHOFFER_ANSWER_BYTES));
    CHECK(test, pushoffer_refuse(&reader, (core_str_t){long_reason, PUSHOFFER_REASON_BYTES}, &out.buf));
    CHECK_EQ_U64(test, core_buf_len(&out.buf), PUSHOFFER_ANSWER_BYTES - 1);
    CHECK(test, pushoffer_kit_init(&out, PUSHOFFER_ANSWER_BYTES - 1));
    CHECK(test, !pushoffer_refuse(&reader, (core_str_t){long_reason, PUSHOFFER_REASON_BYTES}, &out.buf));
    CHECK_EQ_U64(test, core_buf_len(&out.buf), 0);
}

static void t_every_refusal_has_its_reason(ctest_t *test) {
    static const char *const table[PUSHOFFER_REFUSALS] = {
        "",
        "the push did not arrive whole",
        "one push offers one change",
        "nothing can be deleted by a push",
        "offer a change under refs/for/latest/, no other name can be pushed",
        "the word must be item-N, pr-N or push-N",
        "at most 16 options",
        "an option has at most 256 bytes",
        "only the options item= and class= are known",
        "an option stands twice",
        "item= must be the number of the piece of work",
        "class= must be none, repair-latest or repair-production",
    };
    for (int code = 1; code < PUSHOFFER_REFUSALS; code++) {
        const char *text = pushoffer_reason((pushoffer_refusal)code);
        size_t length = strlen(text);
        CHECK_EQ_STR(test, text, table[code]);
        CHECK(test, length >= 1 && length <= PUSHOFFER_REASON_BYTES);
        for (int other = 1; other < code; other++) {
            CHECK(test, strcmp(text, pushoffer_reason((pushoffer_refusal)other)) != 0);
        }
    }
    CHECK_EQ_STR(test, pushoffer_reason(PUSHOFFER_FINE), "");
    CHECK_EQ_STR(test, pushoffer_reason(PUSHOFFER_REFUSALS), "");
}

CTEST_SUITE("pushoffer_write",
            {"the_greeting_repeats_only_what_was_offered", t_the_greeting_repeats_only_what_was_offered},
            {"an_offer_is_taken_under_another_name", t_an_offer_is_taken_under_another_name},
            {"a_refusal_names_each_pushed_name", t_a_refusal_names_each_pushed_name},
            {"a_refused_push_is_never_taken", t_a_refused_push_is_never_taken},
            {"each_wrong_answer_is_refused", t_each_wrong_answer_is_refused},
            {"the_largest_answer_fits", t_the_largest_answer_fits},
            {"every_refusal_has_its_reason", t_every_refusal_has_its_reason})
