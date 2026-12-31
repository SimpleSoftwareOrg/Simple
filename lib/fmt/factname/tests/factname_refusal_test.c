#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/factname/tests/factname_kit.h"

enum { LONG_BYTES = 256, LARGE_EVENT = 2, LARGE_RUN = 6, EVENT_CUTS = 44, RUN_CUTS = 112 };

static const char *const event_texts[] = {
    "c01.l3.w12.s2.88413", "c1.l03.w12.s2.88413", "c1.l3.w00.s2.88413", "c1.l3.w012.s2.88413", "c1.l3.w12.s02.88413",
    "c1.l3.w12.s2.088413",
    "", "c", "c1", "l3.w12.s2.88413", "c1.w12.s2.88413", "c1.l3.s2.88413", "c1.l3.w12.88413", "c1.l3.w12.s2", "c1.l3.w12.s2.",
    "c.l3.w12.s2.88413", "c1.l3.w.s2.88413",
    "c0.l3.w12.s2.88413", "c1.l0.w12.s2.88413", "c1.l3.w12.s0.88413", "c1.l3.w12.s2.0",
    "c4294967296.l3.w12.s2.88413", "c1.l4294967296.w12.s2.88413", "c1.l3.w4294967296.s2.88413", "c1.l3.w12.s65536.88413",
    "c1.l3.w12.s2.18446744073709551616", "c1.l3.w12.s2.99999999999999999999",
    "c1.l3.w12.s2.88413.", "l3.c1.w12.s2.88413", "C1.l3.w12.s2.88413", " c1.l3.w12.s2.88413", "c1.l3.w12.s2.88413 ",
    "c1.l3.w12.s2.88413\n", "c1.l3.w12.s2.+88413", "c1.l3.w-1.s2.88413", "c1..l3.w12.s2.88413", "c1.l3.w12.s2.0x5",
    "c1.l3.w12.s2.8a", "c1,l3.w12.s2.88413",
};

static const char *const run_ends[] = {
    "@", "@p4", "@p4.m2.b1", "@p4.good.b1", "@p4.good.m2", "@p4.good.m2.b", "@p4.change.m2.b1", "@p.good.m2.b1",
    "@p04.good.m2.b1", "@p4.good.m02.b1", "@p4.good.m2.b01", "@p4.good.m2.b00", "@p4.change07.m2.b1",
    "@p0.good.m2.b1", "@p4.change0.m2.b1",
    "@p4294967296.good.m2.b1", "@p4.good.m65536.b1", "@p4.good.m2.b10000000000000000", "@p4.change18446744073709551616.m2.b1",
    "@p4.good.m2.b9F3C0A1", "@p4.good.m2.b1g", "@p4.Good.m2.b1", "@p4.goods.m2.b1", "@p4.latest1.m2.b1", "@p4.77.m2.b1",
    "@p4.good.b1.m2", ".p4.good.m2.b1", "@p4.good.m2.b1@p4.good.m2.b1", "@p4.good.m2.b1.", "@p4.good.m2.b1 ",
};

static void t_another_form_is_refused(ctest_t *test) {
    for (size_t place = 0; place < sizeof event_texts / sizeof event_texts[0]; place++) {
        core_str_t text = core_str_from_cstr(event_texts[place]);
        CHECK(test, factname_kit_event_refused(text));
        CHECK(test, factname_kit_run_refused(text));
    }
}

static void t_another_form_of_a_run_is_refused(ctest_t *test) {
    for (size_t place = 0; place < sizeof run_ends / sizeof run_ends[0]; place++) {
        char text[LONG_BYTES];
        (void)snprintf(text, sizeof text, "%s%s", factname_kit_names[0].text, run_ends[place]);
        CHECK(test, factname_kit_run_refused(core_str_from_cstr(text)));
        CHECK(test, factname_kit_event_refused(core_str_from_cstr(text)));
    }
    CHECK(test, factname_kit_run_refused(core_str_from_cstr("@p4.good.m2.b1")));
}

static void t_a_run_of_an_impossible_event_is_refused(ctest_t *test) {
    for (size_t place = 0; place < sizeof event_texts / sizeof event_texts[0]; place++) {
        char text[LONG_BYTES];
        (void)snprintf(text, sizeof text, "%s@p4.good.m2.b1", event_texts[place]);
        CHECK(test, factname_kit_run_refused(core_str_from_cstr(text)));
    }
}

static void expect_refused(ctest_t *test, core_str_t text) {
    CHECK(test, factname_kit_event_refused(text));
    CHECK(test, factname_kit_run_refused(text));
}

static void t_a_long_text_is_refused(ctest_t *test) {
    char text[LONG_BYTES];
    (void)snprintf(text, sizeof text, "%sf", factname_kit_names[LARGE_RUN].text);
    CHECK_EQ_U64(test, strlen(text), FACTNAME_BYTES);
    expect_refused(test, core_str_from_cstr(text));
    memset(text, '1', sizeof text);
    expect_refused(test, (core_str_t){text, FACTNAME_TEXT_BYTES});
}

static void t_a_zero_byte_and_no_text_are_refused(ctest_t *test) {
    const char *run = factname_kit_names[FACTNAME_KIT_EVENTS].text;
    const char *event = factname_kit_names[0].text;
    CHECK(test, factname_kit_event_refused((core_str_t){event, strlen(event) + 1u}));
    CHECK(test, factname_kit_run_refused((core_str_t){run, strlen(run) + 1u}));
    expect_refused(test, (core_str_t){NULL, 0});
}

static void t_every_cut_is_refused(ctest_t *test) {
    const char *event = factname_kit_names[LARGE_EVENT].text;
    const char *run = factname_kit_names[LARGE_RUN].text;
    factname_event shorter_event;
    factname_run shorter_run;
    for (size_t len = 0; len < EVENT_CUTS; len++) {
        CHECK(test, factname_kit_event_refused((core_str_t){event, len}));
    }
    for (size_t len = 0; len < RUN_CUTS; len++) {
        CHECK(test, factname_kit_run_refused((core_str_t){run, len}));
    }
    CHECK(test, factname_event_read((core_str_t){event, EVENT_CUTS}, &shorter_event));
    CHECK_EQ_U64(test, shorter_event.number, 1);
    CHECK(test, factname_run_read((core_str_t){run, RUN_CUTS}, &shorter_run));
    CHECK_EQ_U64(test, shorter_run.boot, 15);
}

static void t_overflow_values_zero_every_output_byte(ctest_t *test) {
    static const char *const bad_runs[] = {
        "c4294967296.l3.w12.s2.88413@p4.good.m2.b1",
        "c1.l3.w12.s2.88413@p4294967296.change77.m2.b1",
        "c1.l3.w12.s2.88413@p4.good.m4294967296.b1",
        "c1.l3.w12.s2.88413@p4.good.m65536.b1",
    };
    static const factname_run zero_run;
    static const factname_event zero_event;
    for (size_t place = 0; place < sizeof bad_runs / sizeof bad_runs[0]; place++) {
        factname_run run;
        factname_event event;
        memset(&run, 0xA5, sizeof run);
        memset(&event, 0xA5, sizeof event);
        CHECK(test, !factname_run_read(core_str_from_cstr(bad_runs[place]), &run));
        CHECK_EQ_MEM(test, &run, sizeof run, &zero_run, sizeof zero_run);
        CHECK(test, !factname_event_read(core_str_from_cstr(bad_runs[place]), &event));
        CHECK_EQ_MEM(test, &event, sizeof event, &zero_event, sizeof zero_event);
    }
}

CTEST_SUITE("factname_refusal", {"another_form_is_refused", t_another_form_is_refused},
            {"another_form_of_a_run_is_refused", t_another_form_of_a_run_is_refused},
            {"a_run_of_an_impossible_event_is_refused", t_a_run_of_an_impossible_event_is_refused},
            {"a_long_text_is_refused", t_a_long_text_is_refused},
            {"a_zero_byte_and_no_text_are_refused", t_a_zero_byte_and_no_text_are_refused},
            {"every_cut_is_refused", t_every_cut_is_refused},
            {"overflow_values_zero_every_output_byte", t_overflow_values_zero_every_output_byte})
