#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/fmt/alarmline/alarmline.h"
#include "lib/sim/simrng/simrng.h"

enum {
    RECORDS = 10000,
    IN_LOOK = 64,
    LETTERS = 26,
    SUBJECT_ROOM = 8
};

typedef struct rooms {
    char kind[ALARMLINE_NAME_MOST + 1];
    char subject[ALARMLINE_SUBJECT_MOST + 1];
    char title[ALARMLINE_TITLE_MOST + 1];
    char words[ALARMLINE_WORDS_MOST + 1];
} rooms;

static const char signs[] = "abcdefghijklmnopqrstuvwxyz0123456789-_";
static const char *const pieces[] = {"a", " ", "~", "\xD0\xB6", "\xE2\x82\xAC", "\xF0\x9F\x98\x80"};

static rooms texts;
static char first_room[ALARMLINE_LONGEST + 1];
static char second_room[ALARMLINE_LONGEST + 1];
static char look_room[ALARMLINE_LOOK_LONGEST + 1];
static alarmline alarm;
static alarmline again;

static core_str_t random_kind(simrng_t *random) {
    core_str_t kind = {texts.kind, 1u + simrng_below(random, ALARMLINE_NAME_MOST)};
    texts.kind[0] = signs[simrng_below(random, LETTERS)];
    for (size_t place = 1; place < kind.len; place++) {
        texts.kind[place] = signs[simrng_below(random, sizeof signs - 1u)];
    }
    return kind;
}

static core_str_t random_text(simrng_t *random, char *room, size_t length) {
    core_buf_t into;
    if (!core_buf_init(&into, room, length + 1u)) return core_str_from_cstr(NULL);
    while (!core_buf_overflow(&into) && core_buf_len(&into) < length) {
        core_buf_put_str(&into, core_str_from_cstr(pieces[simrng_below(random, sizeof pieces / sizeof pieces[0])]));
    }
    return core_buf_len(&into) == 0u ? core_str_from_cstr("a") : core_buf_str(&into);
}

static uint64_t random_number(simrng_t *random) {
    uint64_t number = simrng_u64(random);
    return number >> simrng_below(random, 64u);
}

static void random_record(simrng_t *random) {
    alarm.kind = random_kind(random);
    alarm.subject = random_text(random, texts.subject, 1u + simrng_below(random, ALARMLINE_SUBJECT_MOST));
    alarm.title = random_text(random, texts.title, 1u + simrng_below(random, ALARMLINE_TITLE_MOST));
    alarm.words = random_text(random, texts.words, simrng_below(random, ALARMLINE_WORDS_MOST + 1u));
    if (simrng_below(random, 8u) == 0u) alarm.words.len = 0u;
    alarm.since_ms = random_number(random);
    alarm.until_ms = random_number(random);
    alarm.run = random_number(random);
}

static void is_equal(ctest_t *test) {
    CHECK(test, core_str_eq(again.kind, alarm.kind));
    CHECK(test, core_str_eq(again.subject, alarm.subject));
    CHECK(test, core_str_eq(again.title, alarm.title));
    CHECK(test, core_str_eq(again.words, alarm.words));
    CHECK_EQ_U64(test, again.since_ms, alarm.since_ms);
    CHECK_EQ_U64(test, again.until_ms, alarm.until_ms);
    CHECK_EQ_U64(test, again.run, alarm.run);
}

static void comes_back(ctest_t *test) {
    core_buf_t first;
    core_buf_t second;
    CHECK(test, core_buf_init(&first, first_room, sizeof first_room));
    CHECK(test, core_buf_init(&second, second_room, sizeof second_room));
    CHECK(test, alarmline_write(&first, &alarm));
    CHECK(test, alarmline_read(core_buf_str(&first), &again));
    is_equal(test);
    CHECK(test, alarmline_write(&second, &again));
    CHECK(test, core_str_eq(core_buf_str(&second), core_buf_str(&first)));
}

static void a_random_record_comes_back(ctest_t *test) {
    simrng_t random;
    simrng_seed(&random, 1u);
    for (uint32_t index = 0; index < RECORDS; index++) {
        random_record(&random);
        comes_back(test);
    }
}

static void random_records_make_a_look(ctest_t *test) {
    alarmline_look look = {.watcher = core_str_from_cstr("random"), .at_ms = 7u, .count = IN_LOOK};
    simrng_t random;
    core_buf_t into;
    simrng_seed(&random, 2u);
    CHECK(test, core_buf_init(&into, look_room, sizeof look_room));
    CHECK(test, alarmline_write_head(&into, &look));
    for (uint32_t index = 0; index < IN_LOOK; index++) {
        char subject[SUBJECT_ROOM];
        core_buf_t name;
        random_record(&random);
        CHECK(test, core_buf_init(&name, subject, sizeof subject));
        core_buf_put_u64(&name, index);
        alarm.subject = core_buf_str(&name);
        CHECK(test, alarmline_write(&into, &alarm));
    }
    CHECK(test, alarmline_read_look(core_buf_str(&into), &look));
    CHECK_EQ_U64(test, look.count, IN_LOOK);
}

CTEST_SUITE(
    "alarmline_random",
    {"a_random_record_comes_back", a_random_record_comes_back},
    {"random_records_make_a_look", random_records_make_a_look})
