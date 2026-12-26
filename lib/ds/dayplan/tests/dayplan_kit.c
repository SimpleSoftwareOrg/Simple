#include "lib/ds/dayplan/tests/dayplan_kit.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

typedef struct plain_day {
    uint64_t places;
    uint64_t left_ms;
    bool begun[DAYPLAN_KIT_WORKS];
    uint64_t start_ms[DAYPLAN_KIT_WORKS];
    uint64_t end_ms[DAYPLAN_KIT_WORKS];
    dayplan_holder why[DAYPLAN_KIT_WORKS];
} plain_day;

static plain_day g_day;

dayplan_work dayplan_kit_work(uint32_t runs_left, uint32_t run_ms, uint32_t agent_ms) {
    return (dayplan_work){.runs_left = runs_left, .run_ms = run_ms, .agent_ms = agent_ms};
}

dayplan_work dayplan_kit_running(uint32_t runs_left, uint32_t run_ms, uint32_t agent_ms, uint32_t ran_ms) {
    return (dayplan_work){DAYPLAN_RUNNING, runs_left, run_ms, agent_ms, ran_ms};
}

dayplan_work dayplan_kit_person(uint32_t runs_left) {
    return (dayplan_work){.state = DAYPLAN_FOR_PERSON, .runs_left = runs_left, .run_ms = 100};
}

const dayplan_answer *dayplan_kit_ask(const dayplan_question *question) {
    static dayplan_table table;
    static dayplan_answer answer;
    memset(&table, 0xA5, sizeof table);
    memset(&answer, 0xA5, sizeof answer);
    return dayplan_lay(&table, question, &answer) ? &answer : NULL;
}

bool dayplan_kit_same_row(const dayplan_row *left, const dayplan_row *right) {
    bool times = left->start_ms == right->start_ms && left->end_ms == right->end_ms;
    return times && left->work == right->work && left->runs_left == right->runs_left && left->held_by == right->held_by;
}

uint32_t dayplan_kit_equal_rows(const dayplan_answer *answer, const dayplan_row *rows, uint32_t count) {
    uint32_t equal = 0;
    if (answer == NULL || answer->count != count) return DAYPLAN_KIT_OTHER_COUNT;
    while (equal < count && dayplan_kit_same_row(&answer->rows[equal], &rows[equal])) equal++;
    return equal;
}

static void plain_take(const dayplan_work *work) {
    uint64_t wanted_ms = work->agent_ms == UINT32_MAX ? g_day.left_ms : work->runs_left * work->agent_ms;
    if (work->runs_left == 0) return;
    g_day.left_ms = wanted_ms < g_day.left_ms ? g_day.left_ms - wanted_ms : 0;
}

static bool plain_known(const dayplan_work *work) {
    return work->runs_left == 0 || (work->run_ms != UINT32_MAX && work->agent_ms != UINT32_MAX);
}

static void plain_running(const dayplan_question *question, uint32_t index) {
    const dayplan_work *work = &question->works[index];
    uint64_t now_ms = question->now_ms;
    g_day.begun[index] = true;
    g_day.places++;
    plain_take(work);
    if (work->runs_left == 0 || !plain_known(work) || work->ran_ms >= work->run_ms) return;
    g_day.start_ms[index] = now_ms < work->ran_ms ? 0 : now_ms - work->ran_ms;
    g_day.end_ms[index] = now_ms + work->runs_left * work->run_ms - work->ran_ms;
}

static bool plain_full(const dayplan_question *question, uint64_t time_ms) {
    uint64_t busy = 0;
    for (uint32_t index = 0; index < question->count; index++) {
        if (g_day.begun[index] && g_day.end_ms[index] > time_ms) busy++;
    }
    return busy >= g_day.places;
}

static bool plain_poor(const dayplan_work *work) {
    return work->agent_ms == UINT32_MAX ? g_day.left_ms == 0 : work->runs_left * work->agent_ms > g_day.left_ms;
}

static dayplan_holder plain_holder(const dayplan_question *question, const dayplan_work *work, uint64_t time_ms) {
    if (work->runs_left == 0) return DAYPLAN_NOTHING;
    if (time_ms < question->reset_ms && plain_poor(work)) return DAYPLAN_ACCOUNT;
    return plain_full(question, time_ms) ? DAYPLAN_MACHINE : DAYPLAN_NOTHING;
}

static void plain_step(const dayplan_question *question, uint32_t index, uint64_t time_ms) {
    const dayplan_work *work = &question->works[index];
    dayplan_holder holder = plain_holder(question, work, time_ms);
    if (work->state != DAYPLAN_WAITING || g_day.begun[index]) return;
    if (holder != DAYPLAN_NOTHING) {
        g_day.why[index] = holder;
        return;
    }
    g_day.begun[index] = true;
    if (time_ms < question->reset_ms) plain_take(work);
    if (!plain_known(work)) return;
    g_day.start_ms[index] = time_ms;
    g_day.end_ms[index] = time_ms + work->runs_left * work->run_ms;
}

static void plain_rows(const dayplan_question *question, bool person, dayplan_answer *answer) {
    for (uint32_t index = 0; index < question->count; index++) {
        const dayplan_work *work = &question->works[index];
        dayplan_holder why = person ? DAYPLAN_PERSON : g_day.why[index];
        if ((work->state == DAYPLAN_FOR_PERSON) != person || answer->count == DAYPLAN_ROWS) continue;
        answer->rows[answer->count] = (dayplan_row){g_day.start_ms[index], g_day.end_ms[index], index, work->runs_left, why};
        answer->count++;
    }
}

void dayplan_kit_plain(const dayplan_question *question, dayplan_answer *answer) {
    memset(&g_day, 0, sizeof g_day);
    memset(answer, 0, sizeof *answer);
    memset(g_day.start_ms, 0xFF, sizeof g_day.start_ms);
    memset(g_day.end_ms, 0xFF, sizeof g_day.end_ms);
    g_day.places = question->free_places;
    g_day.left_ms = question->agent_left_ms;
    for (uint32_t index = 0; index < question->count; index++) {
        if (question->works[index].state == DAYPLAN_RUNNING) plain_running(question, index);
    }
    for (uint64_t time_ms = question->now_ms; time_ms < DAYPLAN_KIT_LAST_MS; time_ms++) {
        for (uint32_t index = 0; index < question->count; index++) plain_step(question, index, time_ms);
    }
    plain_rows(question, false, answer);
    plain_rows(question, true, answer);
}
