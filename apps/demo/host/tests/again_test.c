#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include "apps/demo/file/demo_a_so_bytes.h"
#include "apps/demo/host/tests/harm_kit.h"
#include "apps/demo/host/tests/life.h"
#include "ctest/ctest.h"
#include "lib/drv/rootanswer/rootanswer.h"
#include "lib/drv/rootsetup/rootsetup.h"

enum { STOPS = 8, END_SHARES = 24, FULL_SHARES = 8, KILLS_LEAST = 20, WRITES_LEAST = 3, CALLS_AFTER = 8 };
enum { ENDS_WITHIN = 5000, RESTS_MOST = 50, PATH_BYTES = 2000, FULL_AT = 40, FULL_ENDS = 4 };

static life_answer said;

static const rootanswer *answer_now(void) {
    static rootanswer answer;
    static char path[PATH_BYTES];
    static char text[ROOTANSWER_TEXT_BYTES];
    size_t length = 0;
    FILE *file;
    (void)snprintf(path, sizeof path, "%s/data/application", order_kit_folder);
    file = fopen(path, "rb");
    if (file != NULL) {
        length = fread(text, 1, sizeof text, file);
        (void)fclose(file);
    }
    if (!rootanswer_read((core_str_t){text, length}, &answer)) memset(&answer, 0, sizeof answer);
    return &answer;
}

static bool version_is(const char *version) {
    return life_ask(life_hello, &said) && strstr(said.text, version) != NULL;
}

static bool goes_on_with_the_new_one(void) {
    if (!life_start() || !life_serves() || !version_is("\"0.2.0\"")) return false;
    return strstr(life_words(), "newer build") == NULL && strstr(life_words(), "exchanged; ") == NULL;
}

static void t_every_stop_goes_on_with_the_new_one(ctest_t *test) {
    CHECK(test, harm_lay_settled());
    for (uint32_t again = 0; again < STOPS; again++) {
        CHECK(test, goes_on_with_the_new_one());
        CHECK_EQ_I64(test, life_stop(), 0);
    }
    CHECK(test, answer_now()->state == ROOTANSWER_SERVING && answer_now()->tries == 0);
}

static bool the_one_before_says_what_it_skips(void) {
    const rootanswer *answer;
    if (!life_start() || !life_serves() || !version_is("\"0.1.0\"") || !life_said(" records skipped") || !life_watch()) return false;
    while (answer_now()->skipped == 0) {
        if (!life_next_change()) return false;
    }
    answer = answer_now();
    return answer->state == ROOTANSWER_REFUSED && answer->skipped > 0 && strcmp(answer->sentence, "the program ended twice with this application") == 0;
}

static void t_after_two_kills_the_one_before_says_what_it_skips(ctest_t *test) {
    CHECK(test, harm_lay_settled());
    CHECK(test, goes_on_with_the_new_one());
    life_kill();
    CHECK(test, goes_on_with_the_new_one());
    life_kill();
    CHECK(test, the_one_before_says_what_it_skips());
    CHECK_EQ_I64(test, life_stop(), 0);
}

static void t_a_taken_port_is_no_verdict_on_the_new_one(ctest_t *test) {
    int32_t held;
    CHECK(test, harm_lay_settled());
    held = life_hold_port();
    CHECK(test, held >= 0);
    for (uint32_t start = 0; start < FULL_ENDS; start++) {
        CHECK(test, life_start());
        CHECK_EQ_I64(test, life_ended(), ROOT_EXIT_AGAIN);
    }
    CHECK_EQ_I64(test, close(held), 0);
    CHECK(test, answer_now()->state == ROOTANSWER_SERVING && answer_now()->tries == 0);
    CHECK(test, goes_on_with_the_new_one());
    CHECK_EQ_I64(test, life_stop(), 0);
}

static bool waits_to_retry_the_order(void) {
    while (answer_now()->state != ROOTANSWER_TRYING || answer_now()->sentence[0] == '\0') {
        if (!life_next_change()) return false;
    }
    return true;
}

static void t_a_way_back_without_its_file_changes_nothing(ctest_t *test) {
    const order_kit_file gone = {.bytes = demo_a_so_bytes, .size = demo_a_so_bytes_len, .number = 3};
    CHECK(test, harm_lay_settled());
    CHECK(test, goes_on_with_the_new_one());
    CHECK(test, life_watch() && order_kit_give_without_file(gone) && waits_to_retry_the_order());
    CHECK_EQ_I64(test, life_stop(), 0);
    CHECK(test, goes_on_with_the_new_one());
    CHECK_EQ_I64(test, life_stop(), 0);
}

static bool ends_by_a_full_disk(void) {
    const steps_order order = {.harm = STEPS_FULL, .harm_at = FULL_AT, .runs_on = ENDS_WITHIN, .rests_on = RESTS_MOST,
                               .after_exchange = HARM_POINTS_MOST, .until_ready = true};
    steps_seen steps;
    int32_t process = life_start_traced();
    if (process < 0 || !harm_client_begins()) return false;
    steps = steps_follow(process, order);
    return harm_client_ends() && steps.by_itself && steps.code == ROOT_EXIT_HOST;
}

static void t_a_full_disk_is_no_verdict_on_the_new_one(ctest_t *test) {
    CHECK(test, harm_lay_settled());
    for (uint32_t again = 0; again < FULL_ENDS; again++) CHECK(test, ends_by_a_full_disk());
    CHECK(test, answer_now()->state == ROOTANSWER_SERVING && answer_now()->tries == 0);
    CHECK(test, goes_on_with_the_new_one());
    CHECK_EQ_I64(test, life_stop(), 0);
}

static void check_start(ctest_t *test, harm_share kind) {
    const steps_order order = {.harm = kind.order.harm, .runs_on = kind.order.runs_on, .rests_on = RESTS_MOST,
                               .after_exchange = CALLS_AFTER, .until_ready = true};
    CHECK_EQ_STR(test, harm_over((harm_share){.order = order, .settled = true, .first = kind.first, .shares = kind.shares, .least = kind.least}), "right");
}

static void check_kill(ctest_t *test, uint32_t first) {
    check_start(test, (harm_share){.order = {.harm = STEPS_KILL}, .first = first, .shares = END_SHARES, .least = KILLS_LEAST});
}

static void check_stop(ctest_t *test, uint32_t first) {
    check_start(test, (harm_share){.order = {.harm = STEPS_STOP, .runs_on = ENDS_WITHIN}, .first = first, .shares = END_SHARES, .least = KILLS_LEAST});
}

static void check_full(ctest_t *test, uint32_t first) {
    check_start(test, (harm_share){.order = {.harm = STEPS_FULL, .runs_on = ENDS_WITHIN}, .first = first, .shares = FULL_SHARES, .least = WRITES_LEAST});
}

static void t_kill_00(ctest_t *test) { check_kill(test, 0); }
static void t_kill_01(ctest_t *test) { check_kill(test, 1); }
static void t_kill_02(ctest_t *test) { check_kill(test, 2); }
static void t_kill_03(ctest_t *test) { check_kill(test, 3); }
static void t_kill_04(ctest_t *test) { check_kill(test, 4); }
static void t_kill_05(ctest_t *test) { check_kill(test, 5); }
static void t_kill_06(ctest_t *test) { check_kill(test, 6); }
static void t_kill_07(ctest_t *test) { check_kill(test, 7); }
static void t_kill_08(ctest_t *test) { check_kill(test, 8); }
static void t_kill_09(ctest_t *test) { check_kill(test, 9); }
static void t_kill_10(ctest_t *test) { check_kill(test, 10); }
static void t_kill_11(ctest_t *test) { check_kill(test, 11); }
static void t_kill_12(ctest_t *test) { check_kill(test, 12); }
static void t_kill_13(ctest_t *test) { check_kill(test, 13); }
static void t_kill_14(ctest_t *test) { check_kill(test, 14); }
static void t_kill_15(ctest_t *test) { check_kill(test, 15); }
static void t_kill_16(ctest_t *test) { check_kill(test, 16); }
static void t_kill_17(ctest_t *test) { check_kill(test, 17); }
static void t_kill_18(ctest_t *test) { check_kill(test, 18); }
static void t_kill_19(ctest_t *test) { check_kill(test, 19); }
static void t_kill_20(ctest_t *test) { check_kill(test, 20); }
static void t_kill_21(ctest_t *test) { check_kill(test, 21); }
static void t_kill_22(ctest_t *test) { check_kill(test, 22); }
static void t_kill_23(ctest_t *test) { check_kill(test, 23); }
static void t_stop_00(ctest_t *test) { check_stop(test, 0); }
static void t_stop_01(ctest_t *test) { check_stop(test, 1); }
static void t_stop_02(ctest_t *test) { check_stop(test, 2); }
static void t_stop_03(ctest_t *test) { check_stop(test, 3); }
static void t_stop_04(ctest_t *test) { check_stop(test, 4); }
static void t_stop_05(ctest_t *test) { check_stop(test, 5); }
static void t_stop_06(ctest_t *test) { check_stop(test, 6); }
static void t_stop_07(ctest_t *test) { check_stop(test, 7); }
static void t_stop_08(ctest_t *test) { check_stop(test, 8); }
static void t_stop_09(ctest_t *test) { check_stop(test, 9); }
static void t_stop_10(ctest_t *test) { check_stop(test, 10); }
static void t_stop_11(ctest_t *test) { check_stop(test, 11); }
static void t_stop_12(ctest_t *test) { check_stop(test, 12); }
static void t_stop_13(ctest_t *test) { check_stop(test, 13); }
static void t_stop_14(ctest_t *test) { check_stop(test, 14); }
static void t_stop_15(ctest_t *test) { check_stop(test, 15); }
static void t_stop_16(ctest_t *test) { check_stop(test, 16); }
static void t_stop_17(ctest_t *test) { check_stop(test, 17); }
static void t_stop_18(ctest_t *test) { check_stop(test, 18); }
static void t_stop_19(ctest_t *test) { check_stop(test, 19); }
static void t_stop_20(ctest_t *test) { check_stop(test, 20); }
static void t_stop_21(ctest_t *test) { check_stop(test, 21); }
static void t_stop_22(ctest_t *test) { check_stop(test, 22); }
static void t_stop_23(ctest_t *test) { check_stop(test, 23); }
static void t_full_00(ctest_t *test) { check_full(test, 0); }
static void t_full_01(ctest_t *test) { check_full(test, 1); }
static void t_full_02(ctest_t *test) { check_full(test, 2); }
static void t_full_03(ctest_t *test) { check_full(test, 3); }
static void t_full_04(ctest_t *test) { check_full(test, 4); }
static void t_full_05(ctest_t *test) { check_full(test, 5); }
static void t_full_06(ctest_t *test) { check_full(test, 6); }
static void t_full_07(ctest_t *test) { check_full(test, 7); }

static const ctest_case_t cases[] = {
            {"every_stop_goes_on_with_the_new_one", t_every_stop_goes_on_with_the_new_one},
            {"after_two_kills_the_one_before_says_what_it_skips", t_after_two_kills_the_one_before_says_what_it_skips},
            {"a_taken_port_is_no_verdict_on_the_new_one", t_a_taken_port_is_no_verdict_on_the_new_one},
            {"a_way_back_without_its_file_changes_nothing", t_a_way_back_without_its_file_changes_nothing},
            {"a_full_disk_is_no_verdict_on_the_new_one", t_a_full_disk_is_no_verdict_on_the_new_one},
            {"kill_00", t_kill_00},
            {"kill_01", t_kill_01},
            {"kill_02", t_kill_02},
            {"kill_03", t_kill_03},
            {"kill_04", t_kill_04},
            {"kill_05", t_kill_05},
            {"kill_06", t_kill_06},
            {"kill_07", t_kill_07},
            {"kill_08", t_kill_08},
            {"kill_09", t_kill_09},
            {"kill_10", t_kill_10},
            {"kill_11", t_kill_11},
            {"kill_12", t_kill_12},
            {"kill_13", t_kill_13},
            {"kill_14", t_kill_14},
            {"kill_15", t_kill_15},
            {"kill_16", t_kill_16},
            {"kill_17", t_kill_17},
            {"kill_18", t_kill_18},
            {"kill_19", t_kill_19},
            {"kill_20", t_kill_20},
            {"kill_21", t_kill_21},
            {"kill_22", t_kill_22},
            {"kill_23", t_kill_23},
            {"stop_00", t_stop_00},
            {"stop_01", t_stop_01},
            {"stop_02", t_stop_02},
            {"stop_03", t_stop_03},
            {"stop_04", t_stop_04},
            {"stop_05", t_stop_05},
            {"stop_06", t_stop_06},
            {"stop_07", t_stop_07},
            {"stop_08", t_stop_08},
            {"stop_09", t_stop_09},
            {"stop_10", t_stop_10},
            {"stop_11", t_stop_11},
            {"stop_12", t_stop_12},
            {"stop_13", t_stop_13},
            {"stop_14", t_stop_14},
            {"stop_15", t_stop_15},
            {"stop_16", t_stop_16},
            {"stop_17", t_stop_17},
            {"stop_18", t_stop_18},
            {"stop_19", t_stop_19},
            {"stop_20", t_stop_20},
            {"stop_21", t_stop_21},
            {"stop_22", t_stop_22},
            {"stop_23", t_stop_23},
            {"full_00", t_full_00},
            {"full_01", t_full_01},
            {"full_02", t_full_02},
            {"full_03", t_full_03},
            {"full_04", t_full_04},
            {"full_05", t_full_05},
            {"full_06", t_full_06},
            {"full_07", t_full_07},
};

int main(int count, char **words) {
    return ctest_run(count, words, "again", cases, sizeof cases / sizeof cases[0]);
}
