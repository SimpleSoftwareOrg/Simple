#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/cred/cred.h"
#include "systems/posting/channels/chan_picture/tests/chan_picture_bench.h"

static const char PIC_ONE[] = "https://media.example.test/poster/One_1.jpg";
static const char PIC_TWO[] = "https://media.example.test/poster/Two_2.jpg";
static const char PIC_THREE[] = "https://media.example.test/poster/Three_3.jpg";
static const char PIC_FOUR[] = "https://media.example.test/poster/Four_4.jpg";
static const char *const PIC_SET[] = {PIC_ONE, PIC_TWO, PIC_THREE, PIC_FOUR};

static pic_bench pic;

static void pic_start(const char *const *addresses, uint8_t count) {
    pic_bench_open(&pic);
    pic_bench_pictures(addresses, count);
    pic_bench_wanted(&pic, 1u, 1u);
}

static void pic_check_said(ctest_t *test, uint8_t said, uint32_t requests) {
    CHECK_EQ_U64(test, pic.saids, 1);
    CHECK_EQ_U64(test, pic.said.said, said);
    CHECK_EQ_U64(test, pic.requests, requests);
}

static void t_picture_asks_one_byte_since_the_moment(ctest_t *test) {
    pic_start(PIC_SET, 1);
    pic_bench_round(&pic, 304u);
    pic_check_said(test, CHANNELS_PICTURE_SAME, 1);
    CHECK_EQ_U64(test, pic.fixed.header_count, 2);
    CHECK_EQ_U64(test, pic.fixed.auth_bytes + pic.fixed.type_bytes + pic.fixed.body_bytes + pic.fixed.capture_bytes, 0);
    CHECK_EQ_U64(test, pic.fixed.answer_max, CHAN_PICTURE_ANSWER_MAX);
    CHECK(test, pic_bench_find(&pic, "GETmedia.example.test"));
    CHECK(test, pic_bench_find(&pic, "/poster/One_1.jpg?once="));
    CHECK(test, pic_bench_find(&pic, "RangeIf-Modified-Sincebytes=0-0Fri, 15 Jan 2027 11:59:59 GMT"));
    CHECK_EQ_U64(test, pic.want.service, CHANNELS_SERVICE_PICTURE);
    CHECK_EQ_U64(test, pic.want.attempts_max, 1);
}

static void t_picture_every_status_class_is_said(ctest_t *test) {
    static const uint16_t statuses[] = {304u, 200u, 206u, 404u, 410u, 403u, 500u, 301u, 0u};
    static const uint8_t said[] = {CHANNELS_PICTURE_SAME, CHANNELS_PICTURE_REPLACED, CHANNELS_PICTURE_REPLACED,
                                   CHANNELS_PICTURE_MISSING, CHANNELS_PICTURE_MISSING, CHANNELS_PICTURE_SILENT,
                                   CHANNELS_PICTURE_SILENT, CHANNELS_PICTURE_SILENT, CHANNELS_PICTURE_SILENT};
    for (uint32_t index = 0; index < sizeof said; index++) {
        pic_start(PIC_SET, 1);
        pic_bench_round(&pic, statuses[index]);
        CHECK_EQ_U64(test, pic.said.said, said[index]);
    }
}

static void t_picture_a_large_answer_means_replaced(ctest_t *test) {
    pic_start(PIC_SET, 1);
    pic_bench_tick(&pic, 1u);
    pic_bench_go(&pic, &pic.want);
    pic_bench_answer(&pic, 0u, CHAN_PICTURE_DRIVER_TOO_LARGE);
    pic_bench_done(&pic, pic.result.outcome);
    pic_check_said(test, CHANNELS_PICTURE_REPLACED, 1);
}

static void t_picture_too_many_requests_is_silent_and_limited(ctest_t *test) {
    pic_start(PIC_SET, 1);
    pic_bench_round(&pic, 429u);
    CHECK_EQ_U64(test, pic.result.outcome, OUTCALL_OUTCOME_LIMITED);
    pic_check_said(test, CHANNELS_PICTURE_SILENT, 1);
}

static void t_picture_outside_the_store_nothing_leaves(ctest_t *test) {
    static const char *const outside[] = {"https://media.example.test.other.invalid/one.jpg", "http://media.example.test/one.jpg",
                                          "https://other.example.test/one.jpg", "https://media.example.test:444/one.jpg"};
    for (uint32_t index = 0; index < 4; index++) {
        pic_start(&outside[index], 1);
        pic_bench_tick(&pic, 1u);
        CHECK_EQ_U64(test, pic.wants, 0);
        pic_check_said(test, CHANNELS_PICTURE_SILENT, 0);
    }
}

static void t_picture_a_base_moved_before_the_call_is_refused(ctest_t *test) {
    static const char *const outside = "https://other.example.test/one.jpg";
    pic_start(PIC_SET, 1);
    pic_bench_tick(&pic, 1u);
    CHECK_EQ_U64(test, pic.wants, 1);
    pic_bench_pictures(&outside, 1);
    pic_bench_go(&pic, &pic.want);
    CHECK_EQ_U64(test, pic.requests, 0);
    CHECK_EQ_U64(test, pic.result.outcome, OUTCALL_OUTCOME_REFUSED);
}

static void t_picture_braces_name_no_secret(ctest_t *test) {
    static const char *const braces = "https://media.example.test/{{secret:NAME}}.jpg";
    pic_start(&braces, 1);
    pic_bench_round(&pic, 304u);
    const char *path = pic.request + pic.fixed.method_bytes + pic.fixed.host_bytes;
    CHECK(test, pic_bench_find(&pic, "/{{secret:NAME}}.jpg?once="));
    CHECK_EQ_U64(test, (uint8_t)path[0], CRED_LITERAL);
    CHECK_EQ_U64(test, (uint8_t)path[2] + 4u, pic.fixed.path_bytes);
}

static void t_picture_four_the_same_are_asked_one_after_another(ctest_t *test) {
    static const char *const names[] = {"One_1", "Two_2", "Three_3", "Four_4"};
    pic_start(PIC_SET, 4);
    for (uint32_t index = 0; index < 4; index++) {
        CHECK_EQ_U64(test, pic.saids, 0);
        pic_bench_round(&pic, 304u);
        CHECK(test, pic_bench_find(&pic, names[index]));
    }
    pic_check_said(test, CHANNELS_PICTURE_SAME, 4);
    pic_bench_tick(&pic, 1u);
    CHECK_EQ_U64(test, pic.wants, 4);
}

static void t_picture_one_replaced_ends_the_set(ctest_t *test) {
    static const uint32_t bad[] = {0, 2, 3};
    for (uint32_t turn = 0; turn < 3; turn++) {
        pic_start(PIC_SET, 4);
        for (uint32_t index = 0; index <= bad[turn]; index++) pic_bench_round(&pic, index == bad[turn] ? 200u : 304u);
        pic_bench_tick(&pic, 1u);
        pic_check_said(test, CHANNELS_PICTURE_REPLACED, bad[turn] + 1u);
        CHECK_EQ_U64(test, pic.wants, bad[turn] + 1u);
    }
}

static void t_picture_one_gone_or_silent_ends_the_set(ctest_t *test) {
    pic_start(PIC_SET, 4);
    pic_bench_round(&pic, 304u);
    pic_bench_round(&pic, 404u);
    pic_check_said(test, CHANNELS_PICTURE_MISSING, 2);
    pic_start(PIC_SET, 4);
    pic_bench_round(&pic, 304u);
    pic_bench_round(&pic, 500u);
    pic_check_said(test, CHANNELS_PICTURE_SILENT, 2);
}

static void t_picture_restart_while_the_third_is_asked(ctest_t *test) {
    pic_start(PIC_SET, 4);
    pic_bench_round(&pic, 304u);
    pic_bench_round(&pic, 304u);
    pic_bench_tick(&pic, 1u);
    pic_bench_go(&pic, &pic.want);
    pic_bench_restart(&pic);
    pic_bench_pictures(PIC_SET, 4);
    pic_bench_answer(&pic, 304u, 0u);
    pic_bench_done(&pic, pic.result.outcome);
    pic_bench_round(&pic, 304u);
    pic_check_said(test, CHANNELS_PICTURE_SAME, 4);
}

static void t_picture_an_older_question_changes_nothing(ctest_t *test) {
    outcall_want old;
    pic_start(PIC_SET, 4);
    pic_bench_tick(&pic, 1u);
    old = pic.want;
    pic_bench_go(&pic, &old);
    pic_bench_answer(&pic, 304u, 0u);
    pic_bench_wanted(&pic, 1u, 2u);
    pic_bench_done(&pic, pic.result.outcome);
    CHECK_EQ_U64(test, pic.saids, 0);
    pic_bench_go(&pic, &old);
    CHECK_EQ_U64(test, pic.requests, 1);
    CHECK_EQ_U64(test, pic.result.outcome, OUTCALL_OUTCOME_REFUSED);
    for (uint32_t index = 0; index < 4; index++) pic_bench_round(&pic, 304u);
    pic_check_said(test, CHANNELS_PICTURE_SAME, 5);
    CHECK_EQ_U64(test, pic.said.pub_id[0], 2);
}

static void t_picture_channels_take_turns(ctest_t *test) {
    pic_start(PIC_SET, 1);
    pic_bench_wanted(&pic, 2u, 2u);
    pic_bench_tick(&pic, 1u);
    pic_bench_tick(&pic, 1u);
    CHECK_EQ_U64(test, pic.wants, 1);
    pic_bench_go(&pic, &pic.want);
    pic_bench_answer(&pic, 304u, 0u);
    pic_bench_done(&pic, pic.result.outcome);
    CHECK_EQ_U64(test, pic.said.channel, 1);
    pic_bench_round(&pic, 304u);
    CHECK_EQ_U64(test, pic.said.channel, 2);
    CHECK_EQ_U64(test, pic.saids, 2);
}

CTEST_SUITE("chan_picture",
            {"asks_one_byte_since_the_moment", t_picture_asks_one_byte_since_the_moment},
            {"every_status_class_is_said", t_picture_every_status_class_is_said},
            {"a_large_answer_means_replaced", t_picture_a_large_answer_means_replaced},
            {"too_many_requests_is_silent_and_limited", t_picture_too_many_requests_is_silent_and_limited},
            {"outside_the_store_nothing_leaves", t_picture_outside_the_store_nothing_leaves},
            {"a_base_moved_before_the_call_is_refused", t_picture_a_base_moved_before_the_call_is_refused},
            {"braces_name_no_secret", t_picture_braces_name_no_secret},
            {"four_the_same_are_asked_one_after_another", t_picture_four_the_same_are_asked_one_after_another},
            {"one_replaced_ends_the_set", t_picture_one_replaced_ends_the_set},
            {"one_gone_or_silent_ends_the_set", t_picture_one_gone_or_silent_ends_the_set},
            {"restart_while_the_third_is_asked", t_picture_restart_while_the_third_is_asked},
            {"an_older_question_changes_nothing", t_picture_an_older_question_changes_nothing},
            {"channels_take_turns", t_picture_channels_take_turns})
