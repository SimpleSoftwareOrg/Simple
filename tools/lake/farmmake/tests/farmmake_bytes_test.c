#include "ctest/ctest.h"
#include "tools/lake/farmmake/tests/farmmake_kit.h"

static void row_is(ctest_t *test, farmmake_request request, uint32_t number, const char *wanted) {
    core_str_t rest = farmmake_kit_text(0, &request);
    core_str_t line = {NULL, 0};
    for (uint32_t index = 0; index < number; index++) CHECK(test, core_str_split_once(rest, core_str_from_cstr("\n"), &line, &rest));
    CHECK(test, core_str_eq(line, core_str_from_cstr(wanted)));
}

static void t_the_first_rows_are_known(ctest_t *test) {
    row_is(test, farmmake_kit_machines(20, 20), 2, "m01\t16000\t1000\t67108864\t1000000000\t100000\t1250000\t600");
    row_is(test, farmmake_kit_machines(20, 20), 3, "m02\t48000\t1700\t201326592\t2000000000\t100000\t1250000\t600");
    row_is(test, farmmake_kit_classes(1, 3), 2, "c01\t47398\t189592\t674478\t122015\t27742\t887727\t199556\t10808378\t2120474");
    row_is(test, farmmake_kit_day(0, 200, 8, 0), 2, "329494\t37\tc05\tm01\texit\t12413\t12413\t901604\t761603\t29249\t935949\t104742");
}

static void t_the_same_seed_gives_the_same_bytes(ctest_t *test) {
    farmmake_request day = farmmake_kit_day(1, 200, 8, 0);
    farmmake_request machines = farmmake_kit_machines(2, 24);
    core_str_t first = farmmake_kit_text(0, &day);
    CHECK(test, farmmake_kit_text(1, &machines).len > 0);
    farmmake_kit_soil();
    CHECK(test, first.len > 0 && core_str_eq(first, farmmake_kit_text(1, &day)));
}

static void differ(ctest_t *test, farmmake_request one, farmmake_request other) {
    core_str_t first = farmmake_kit_text(0, &one);
    core_str_t second = farmmake_kit_text(1, &other);
    CHECK(test, first.len > 0 && second.len > 0 && !core_str_eq(first, second));
}

static void t_another_seed_gives_other_bytes(ctest_t *test) {
    differ(test, farmmake_kit_machines(1, 5), farmmake_kit_machines(2, 5));
    differ(test, farmmake_kit_classes(1, 3), farmmake_kit_classes(2, 3));
    differ(test, farmmake_kit_day(1, 200, 8, 0), farmmake_kit_day(4, 200, 8, 0));
}

static void text_is(ctest_t *test, farmmake_request request, size_t length, const char *digest) {
    core_str_t text = farmmake_kit_text(0, &request);
    CHECK_EQ_U64(test, text.len, length);
    CHECK_EQ_STR(test, farmmake_kit_digest(text), digest);
}

static void t_the_set_twenty_never_changes(ctest_t *test) {
    char *arguments[] = {"farmmake", "machines", "twenty"};
    farmmake_request request;
    CHECK(test, farmmake_request_of(3, arguments, &request));
    text_is(test, request, 1125, "09fea23cff4def871162be1b6690d45231450121cbbf4040f5913f3981602c17");
}

static void t_machines_and_classes_never_change(ctest_t *test) {
    text_is(test, farmmake_kit_machines(1, 24), 1327, "bc6a372326330c51a520deac83d204aca6b9a9b651b0c8a8b94a98fd88ed64ac");
    text_is(test, farmmake_kit_classes(1, 3), 317, "25365c800711192b722a043cb28c70aa1ddc88a31030f20c19155d53af99d7c2");
}

static void t_days_never_change(ctest_t *test) {
    text_is(test, farmmake_kit_day(0, 200, 8, 0), 14467, "518073b25d2f4b75437516668735d90495779804fea251d4f257a2e3e0672391");
    text_is(test, farmmake_kit_day(1, 200, 8, 0), 14397, "db43006b0045fabd6199dcf2c10df1654fee798a197c4cf897fa84da413dc8b4");
    text_is(test, farmmake_kit_day(2, 200, 8, 0), 14345, "7b3468354effbbea2a2d4686f118549a6c4085999a94da612941d3acda00e45b");
    text_is(test, farmmake_kit_day(1, 200, 8, 30), 12509, "86e91b54eb48088e45e0a2736d519a5d16499d56eb41687b0dbad58adccf8e30");
}

static void t_the_largest_day_fits(ctest_t *test) {
    text_is(test, farmmake_kit_day(1, FARMMAKE_JOBS, FARMMAKE_CLASSES, 0), 4746333, "ad7356b8bc3cc0c1eae9aa6c81c78e60bb51ffafc273b237d6ab62cb55fc18e3");
}

CTEST_SUITE("farmmake_bytes",
            {"the_first_rows_are_known", t_the_first_rows_are_known},
            {"the_same_seed_gives_the_same_bytes", t_the_same_seed_gives_the_same_bytes},
            {"another_seed_gives_other_bytes", t_another_seed_gives_other_bytes},
            {"the_set_twenty_never_changes", t_the_set_twenty_never_changes},
            {"machines_and_classes_never_change", t_machines_and_classes_never_change},
            {"days_never_change", t_days_never_change},
            {"the_largest_day_fits", t_the_largest_day_fits})
