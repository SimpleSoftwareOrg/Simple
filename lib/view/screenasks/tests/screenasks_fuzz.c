#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#include "lib/view/screenasks/tests/screenasks_kit.h"

enum { ASKS_STEP_BYTES = 4, ASKS_STEPS = 400, ASKS_PERSONS = 10, ASKS_SEEDS = 96, ASKS_KINDS = 8, ASKS_LAST_MS = 1501, ASKS_FAR_MS = 20000 };

typedef struct asks_line {
    uint32_t seed;
    uint32_t parts;
    uint32_t part;
    uint64_t person;
    uint64_t made;
    uint64_t pressed;
    bool yes;
    bool over;
} asks_line;

typedef struct asks_step {
    uint32_t kind;
    uint32_t seed;
    uint32_t fresh;
    uint32_t parts;
    uint64_t person;
    bool yes;
} asks_step;

static screenasks_book asks_book;
static asks_line asks_log[ASKS_STEPS];
static uint32_t asks_lines;
static uint64_t asks_now;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void asks_require(bool holds) {
    if (!holds) abort();
}

static bool asks_open(const asks_line *line) {
    return !line->over && asks_now >= line->pressed && asks_now <= line->made + SCREENASKS_LIFE_MS;
}

static asks_line *asks_known(uint32_t seed) {
    asks_line *known = NULL;
    for (uint32_t index = 0; index < asks_lines; index++) {
        if (asks_log[index].seed == seed && !asks_log[index].over) known = &asks_log[index];
    }
    return known;
}

static uint32_t asks_count(uint64_t person) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < asks_lines; index++) {
        if (asks_open(&asks_log[index]) && (person == 0 || asks_log[index].person == person)) count++;
    }
    return count;
}

static void asks_drop_oldest(uint64_t person) {
    for (uint32_t index = 0; index < asks_lines; index++) {
        if (!asks_open(&asks_log[index]) || asks_log[index].person != person) continue;
        asks_log[index].over = true;
        return;
    }
}

static void asks_write(uint32_t seed, const asks_line *like) {
    asks_log[asks_lines] = *like;
    asks_log[asks_lines].seed = seed;
    asks_log[asks_lines].made = asks_now;
    asks_log[asks_lines].pressed = asks_now;
    asks_lines++;
}

static screenasks_opened asks_expect_open(const asks_step *step) {
    if (step->person == 0 || step->seed == 0 || step->parts == 0 || asks_known(step->seed) != NULL) return SCREENASKS_UNSOUND;
    for (uint32_t index = 0; index < asks_lines; index++) asks_log[index].over = !asks_open(&asks_log[index]);
    uint32_t own = asks_count(step->person);
    if (own == 0 && asks_count(0) == SCREENASKS_OPEN_MAX) return SCREENASKS_FULL;
    if (own == SCREENASKS_PERSON_MAX || asks_count(0) == SCREENASKS_OPEN_MAX) asks_drop_oldest(step->person);
    asks_write(step->seed, &(asks_line){.person = step->person, .parts = step->parts, .part = 1, .yes = step->yes});
    return SCREENASKS_OPENED;
}

static bool asks_fits(const asks_line *line, const asks_step *step, bool yes) {
    if (yes) return line->part == line->parts && line->yes;
    return line->part != line->parts && step->fresh != 0 && asks_known(step->fresh) == NULL;
}

static screenasks_answer asks_expect_press(const asks_step *step, bool yes) {
    asks_line *line = asks_known(step->seed);
    if (line == NULL || line->person != step->person) return SCREENASKS_GONE;
    line->over = !asks_open(line) || !asks_fits(line, step, yes);
    if (line->over) return SCREENASKS_GONE;
    if (asks_now < line->pressed + SCREENASKS_WAIT_MS) {
        line->pressed = asks_now;
        return SCREENASKS_EARLY;
    }
    line->over = true;
    if (yes) return SCREENASKS_DONE;
    line->part++;
    asks_write(step->fresh, line);
    asks_log[asks_lines - 1].over = false;
    return SCREENASKS_DONE;
}

static screenasks_answer asks_expect_no(const asks_step *step) {
    asks_line *line = asks_known(step->seed);
    if (line == NULL || line->person != step->person) return SCREENASKS_GONE;
    line->over = true;
    return asks_now >= line->pressed && asks_now <= line->made + SCREENASKS_LIFE_MS ? SCREENASKS_DONE : SCREENASKS_GONE;
}

static screenasks_number asks_number(uint32_t seed) {
    return seed == 0 ? (screenasks_number){0} : screenasks_kit_number(seed);
}

static void asks_try_open(const asks_step *step) {
    screenasks_question question = screenasks_kit_question(step->person, step->seed);
    screenasks_number number = asks_number(step->seed);
    question.parts = step->parts & UINT8_MAX;
    question.offers_yes = step->yes;
    asks_require(asks_expect_open(step) == screenasks_open(&asks_book, &question, &number, asks_now));
}

static void asks_try_press(const asks_step *step) {
    screenasks_press press = {.number = asks_number(step->seed), .person = step->person, .now = asks_now};
    screenasks_number fresh = asks_number(step->fresh);
    screenasks_question held;
    screenasks_answer wanted;
    screenasks_answer given;
    if (step->kind == 0) {
        wanted = asks_expect_no(step);
        given = screenasks_no(&asks_book, &press, &held);
    } else if (step->kind == 1) {
        wanted = asks_expect_press(step, false);
        given = screenasks_next(&asks_book, &press, &fresh, &held);
    } else {
        wanted = asks_expect_press(step, true);
        given = screenasks_yes(&asks_book, &press, &held);
    }
    asks_require(wanted == given && held.person == (given == SCREENASKS_DONE ? step->person : 0));
}

static void asks_compare(uint64_t person) {
    for (uint32_t seed = 1; seed < ASKS_SEEDS; seed++) {
        const asks_line *line = asks_known(seed);
        screenasks_press press = {.number = screenasks_kit_number(seed), .person = person, .now = asks_now};
        screenasks_question held;
        bool there = line != NULL && line->person == person && asks_open(line);
        asks_require(screenasks_look(&asks_book, &press, &held) == there);
        if (there) asks_require(held.part == line->part && held.parts == line->parts && held.offers_yes == line->yes);
    }
}

static asks_step asks_read(const uint8_t *bytes) {
    asks_step step = {.kind = bytes[0] % ASKS_KINDS, .person = bytes[1] % ASKS_PERSONS, .seed = bytes[2] % ASKS_SEEDS, .fresh = bytes[3] % ASKS_SEEDS};
    step.parts = bytes[3] % 4u;
    step.yes = bytes[3] < 224u;
    if (bytes[0] >= 128u) asks_now += bytes[1] / ASKS_PERSONS * (bytes[0] >= 240u ? ASKS_FAR_MS : ASKS_LAST_MS / 5);
    if (bytes[0] == 127u && asks_now > SCREENASKS_WAIT_MS) asks_now -= SCREENASKS_WAIT_MS;
    return step;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    asks_book = (screenasks_book){0};
    memset(asks_log, 0, sizeof asks_log);
    asks_lines = 0;
    asks_now = SCREENASKS_KIT_START;
    for (size_t place = 0; place + ASKS_STEP_BYTES <= size && asks_lines < ASKS_STEPS; place += ASKS_STEP_BYTES) {
        asks_step step = asks_read(data + place);
        if (step.kind <= 2) {
            asks_try_press(&step);
        } else {
            asks_try_open(&step);
        }
        asks_compare(step.person);
    }
    return 0;
}
