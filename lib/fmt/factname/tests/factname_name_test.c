#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/factname/tests/factname_kit.h"

enum { GOOD_RUN = 3, CHANGE_RUN = 5 };

static factname_run others[FACTNAME_PARTS];

static void t_every_name_reads_back_equal(ctest_t *test) {
    for (uint32_t place = 0; place < FACTNAME_KIT_NAMES; place++) {
        const factname_kit_name *name = &factname_kit_names[place];
        bool is_event = place < FACTNAME_KIT_EVENTS;
        char text[FACTNAME_TEXT_BYTES];
        factname_run back = {0};
        memset(text, 'x', sizeof text);
        CHECK(test, is_event ? factname_event_write(text, &name->run.event) : factname_run_write(text, &name->run));
        CHECK_EQ_MEM(test, text, strlen(name->text) + 1u, name->text, strlen(name->text) + 1u);
        CHECK(test, is_event ? factname_event_read(core_str_from_cstr(text), &back.event)
                             : factname_run_read(core_str_from_cstr(text), &back));
        CHECK(test, factname_kit_run_same(&back, &name->run));
    }
    CHECK_EQ_U64(test, strlen(factname_kit_names[FACTNAME_KIT_NAMES - 1].text), FACTNAME_BYTES - 1);
}

static void t_an_event_is_no_run(ctest_t *test) {
    for (uint32_t place = 0; place < FACTNAME_KIT_NAMES; place++) {
        core_str_t text = core_str_from_cstr(factname_kit_names[place].text);
        CHECK(test, place < FACTNAME_KIT_EVENTS ? factname_kit_run_refused(text) : factname_kit_event_refused(text));
    }
}

static void t_the_same_event_has_the_same_key(ctest_t *test) {
    for (uint32_t place = 0; place < FACTNAME_KIT_NAMES; place++) {
        uint8_t key[FACTNAME_KEY_BYTES];
        char hex[FACTNAME_KIT_HEX_BYTES];
        CHECK(test, factname_key(core_str_from_cstr(factname_kit_names[place].text), key));
        factname_kit_hex(hex, key);
        CHECK_EQ_STR(test, hex, factname_kit_names[place].key);
    }
}

static void t_a_text_that_is_no_name_has_no_key(ctest_t *test) {
    static const char *const texts[] = {"", "hello", "c1.l3.w12.s2.88413."};
    static const uint8_t zeros[FACTNAME_KEY_BYTES];
    for (size_t place = 0; place < sizeof texts / sizeof texts[0]; place++) {
        uint8_t key[FACTNAME_KEY_BYTES];
        memset(key, 'x', sizeof key);
        CHECK(test, !factname_key(core_str_from_cstr(texts[place]), key));
        CHECK_EQ_MEM(test, key, sizeof key, zeros, sizeof zeros);
    }
}

static void fill_others(void) {
    for (uint32_t part = 0; part < FACTNAME_PARTS; part++) {
        others[part] = factname_kit_names[CHANGE_RUN].run;
    }
    others[FACTNAME_CLUSTER].event.cluster++;
    others[FACTNAME_LIST].event.list++;
    others[FACTNAME_WRITER].event.writer++;
    others[FACTNAME_SYSTEM].event.system++;
    others[FACTNAME_NUMBER].event.number++;
    others[FACTNAME_PROJECT].project++;
    others[FACTNAME_LINE].change++;
    others[FACTNAME_MACHINE].machine++;
    others[FACTNAME_BOOT].boot++;
}

static void t_the_first_other_part_is_named(ctest_t *test) {
    fill_others();
    for (uint32_t left = 0; left < FACTNAME_PARTS; left++) {
        for (uint32_t right = left + 1u; right < FACTNAME_PARTS; right++) {
            uint32_t first = left == 0u ? right : left;
            CHECK_EQ_U64(test, factname_run_other(&others[left], &others[right]), first);
            CHECK_EQ_U64(test, factname_run_other(&others[right], &others[left]), first);
            CHECK_EQ_U64(test, factname_event_other(&others[left].event, &others[right].event),
                         first <= FACTNAME_NUMBER ? first : FACTNAME_SAME);
        }
        CHECK_EQ_U64(test, factname_run_other(&others[left], &others[left]), FACTNAME_SAME);
        CHECK_EQ_U64(test, factname_event_other(&others[left].event, &others[left].event), FACTNAME_SAME);
    }
}

static void t_another_line_is_another_part(ctest_t *test) {
    const factname_run good = factname_kit_names[GOOD_RUN].run;
    factname_run latest = good;
    factname_run change = good;
    latest.line = FACTNAME_LATEST;
    change.line = FACTNAME_CHANGE;
    change.change = 78;
    CHECK_EQ_U64(test, factname_run_other(&good, &latest), FACTNAME_LINE);
    CHECK_EQ_U64(test, factname_run_other(&good, &change), FACTNAME_LINE);
    latest.machine++;
    CHECK_EQ_U64(test, factname_run_other(&good, &latest), FACTNAME_LINE);
    latest.project++;
    CHECK_EQ_U64(test, factname_run_other(&good, &latest), FACTNAME_PROJECT);
}

static void t_an_impossible_event_is_not_written(ctest_t *test) {
    static const factname_event events[] = {
        {.number = 88413, .cluster = 0, .list = 3, .writer = 12, .system = 2},
        {.number = 88413, .cluster = 1, .list = 0, .writer = 12, .system = 2},
        {.number = 88413, .cluster = 1, .list = 3, .writer = 12, .system = 0},
        {.number = 88413, .cluster = 1, .list = 3, .writer = 12, .system = 65536},
        {.number = 0, .cluster = 1, .list = 3, .writer = 12, .system = 2},
    };
    for (size_t place = 0; place < sizeof events / sizeof events[0]; place++) {
        factname_run run = factname_kit_names[GOOD_RUN].run;
        char text[FACTNAME_TEXT_BYTES] = "x";
        CHECK(test, !factname_event_write(text, &events[place]));
        CHECK_EQ_STR(test, text, "");
        run.event = events[place];
        text[0] = 'x';
        CHECK(test, !factname_run_write(text, &run));
        CHECK_EQ_STR(test, text, "");
    }
}

static void t_an_impossible_run_is_not_written(ctest_t *test) {
    static const factname_run runs[] = {
        {.project = 0, .machine = 2, .line = FACTNAME_GOOD},
        {.project = 4, .machine = 65536, .line = FACTNAME_GOOD},
        {.project = 4, .machine = 2, .line = FACTNAME_NO_LINE},
        {.project = 4, .machine = 2, .line = (factname_line)4},
        {.project = 4, .machine = 2, .line = FACTNAME_GOOD, .change = 1},
        {.project = 4, .machine = 2, .line = FACTNAME_LATEST, .change = 1},
        {.project = 4, .machine = 2, .line = FACTNAME_CHANGE, .change = 0},
    };
    for (size_t place = 0; place < sizeof runs / sizeof runs[0]; place++) {
        factname_run run = runs[place];
        char text[FACTNAME_TEXT_BYTES] = "x";
        run.event = factname_kit_names[GOOD_RUN].run.event;
        CHECK(test, !factname_run_write(text, &run));
        CHECK_EQ_STR(test, text, "");
    }
}

CTEST_SUITE("factname_name", {"every_name_reads_back_equal", t_every_name_reads_back_equal},
            {"an_event_is_no_run", t_an_event_is_no_run},
            {"the_same_event_has_the_same_key", t_the_same_event_has_the_same_key},
            {"a_text_that_is_no_name_has_no_key", t_a_text_that_is_no_name_has_no_key},
            {"the_first_other_part_is_named", t_the_first_other_part_is_named},
            {"another_line_is_another_part", t_another_line_is_another_part},
            {"an_impossible_event_is_not_written", t_an_impossible_event_is_not_written},
            {"an_impossible_run_is_not_written", t_an_impossible_run_is_not_written})
