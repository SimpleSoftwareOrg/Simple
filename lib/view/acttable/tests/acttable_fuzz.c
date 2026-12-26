#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/view/acttable/acttable.h"

enum { SHAPES = 17, OFTEN = 4, FEW = 3, SETS = 128, ACTS = 14, REACHES = 6, KINDS = 5, QUESTIONS = 9, WHYS = 6 };

typedef struct shape {
    uint32_t question;
    uint32_t act;
    uint32_t who;
    uint32_t level;
} shape;

typedef struct fuzz_input {
    uint8_t pick;
    uint8_t change;
    uint8_t who;
    uint8_t level;
    uint8_t question;
    uint8_t act;
    uint8_t event;
    uint8_t person;
    uint8_t kind;
    uint8_t token;
    uint8_t owner;
    uint8_t team;
    uint8_t whose;
    uint8_t reach;
    uint8_t why;
} fuzz_input;

static const shape g_shapes[SHAPES] = {
    {1, 9, 6, 2}, {2, 1, 8, 2}, {3, 1, 14, 3}, {3, 0, 14, 1},  {4, 7, 4, 2},  {5, 2, 4, 2}, {5, 3, 4, 2}, {5, 4, 4, 2},
    {5, 5, 4, 2}, {5, 6, 2, 2}, {5, 10, 4, 2}, {5, 11, 4, 2}, {6, 0, 4, 1}, {7, 12, 4, 2}, {0, 8, 4, 2}, {0, 0, 1, 1},
    {0, 0, 16, 1},
};

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static uint32_t changed(const fuzz_input *input, uint32_t bit, uint32_t usual, uint32_t other) {
    return (input->change >> bit) % OFTEN == 0 ? other : usual;
}

static shape shape_of(const fuzz_input *input) {
    const shape *usual = &g_shapes[input->pick % SHAPES];
    return (shape){.question = changed(input, 0, usual->question, input->question % QUESTIONS),
                   .act = changed(input, 2, usual->act, input->act % ACTS),
                   .who = changed(input, 4, usual->who, input->who % SETS),
                   .level = changed(input, 6, usual->level, input->level % (OFTEN + 1u))};
}

static bool listed(const shape *row) {
    for (uint32_t index = 0; index < SHAPES - FEW; index++) {
        if (memcmp(&g_shapes[index], row, sizeof *row) == 0) return true;
    }
    return false;
}

static bool sound(const shape *row) {
    bool free = row->question == 0 && row->who != 0;
    bool plain = free && row->act == 0 && row->level == 1 && row->who < 64;
    bool standing = free && row->act == 8 && row->level == 2 && row->who < 16;
    return plain || standing || listed(row);
}

static uint32_t words_of_person(const acttable_asker *asker, const acttable_facts *facts) {
    uint32_t words = 1;
    if (asker->person == 0) return 0;
    words |= asker->person == facts->whose ? 2u : 0u;
    words |= asker->owner ? 12u : 0u;
    return words | (facts->team ? 8u : 0u);
}

static uint32_t words_of(const acttable_asker *asker, const acttable_facts *facts) {
    static const uint32_t programs[2][KINDS] = {{0, 0, 16, 32, 0}, {0, 16, 16, 16, 0}};
    if (asker->kind == 1 && !asker->token) return words_of_person(asker, facts);
    return programs[asker->token ? 1 : 0][asker->kind];
}

static bool let_in(uint32_t who, const acttable_asker *asker, const acttable_facts *facts) {
    return (who & words_of(asker, facts)) != 0;
}

static acttable_verdict verdict_of(const shape *row, const acttable_asker *asker, const acttable_facts *facts) {
    bool all = row->level == 3 && facts->reach == 3;
    if (row->level == 3 && (facts->reach < 1 || facts->reach > 3)) return ACTTABLE_NO;
    if (!let_in(all ? 8 : row->who, asker, facts)) return ACTTABLE_NO;
    return row->level == 2 || all ? ACTTABLE_TOUCH_FIRST : ACTTABLE_YES;
}

static void check_answer(acttable_answer answer, acttable_verdict verdict, uint32_t act) {
    require(answer.verdict == verdict);
    require((answer.reason == ACTTABLE_NO_REASON) == (verdict != ACTTABLE_NO));
    require(answer.act == (verdict == ACTTABLE_TOUCH_FIRST ? act : 0));
}

static void check_row(const fuzz_input *input, const acttable_asker *asker, const acttable_facts *facts) {
    shape made = shape_of(input);
    acttable_row row = {.name = "row", .event = input->event, .who = made.who, .level = (acttable_level)made.level,
                        .question = (acttable_question)made.question, .act = made.act};
    acttable_fault fault;
    bool good = sound(&made) && input->event != 0;
    require(acttable_ok(&(acttable){.rows = &row, .count = 1}, &fault) == good);
    require((fault.problem == ACTTABLE_FINE) == good);
    check_answer(acttable_may(&row, asker, facts), good ? verdict_of(&made, asker, facts) : ACTTABLE_NO, made.act);
}

static void check_question(const fuzz_input *input, const acttable_asker *asker, const acttable_facts *facts) {
    const shape *made = &g_shapes[input->pick % (SHAPES - FEW)];
    bool live = made->question == 3;
    shape asked = {.question = made->question, .act = live ? 0 : made->act, .who = made->who, .level = live ? 3 : made->level};
    acttable_answer answer = acttable_question_may((acttable_question)asked.question, asked.act, asker, facts);
    check_answer(answer, verdict_of(&asked, asker, facts), live ? 1 : made->act);
    bool covered = input->question % QUESTIONS == 2 && input->why % WHYS == 1;
    require(acttable_standing_may((acttable_question)(input->question % QUESTIONS), (acttable_why)(input->why % WHYS)) == covered);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    fuzz_input input = {0};
    memcpy(&input, data, size < sizeof input ? size : sizeof input);
    acttable_asker asker = {.person = input.person % FEW, .kind = input.kind % KINDS, .token = input.token % 2 == 1, .owner = input.owner % 2 == 1};
    acttable_facts facts = {.whose = input.whose % FEW, .reach = (acttable_reach)(input.reach % REACHES), .team = input.team % 2 == 1};
    check_row(&input, &asker, &facts);
    check_question(&input, &asker, &facts);
    return 0;
}
