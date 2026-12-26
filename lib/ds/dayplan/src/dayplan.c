#include "lib/ds/dayplan/dayplan.h"

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

static uint64_t later(uint64_t time_ms, uint64_t more_ms) {
    return more_ms <= DAYPLAN_NO_TIME - time_ms ? time_ms + more_ms : DAYPLAN_NO_TIME;
}

static bool is_waiting(const dayplan_work *work) {
    return work->state != DAYPLAN_RUNNING && work->state != DAYPLAN_FOR_PERSON;
}

static bool has_forecast(const dayplan_work *work) {
    return work->runs_left == 0 || (work->run_ms != DAYPLAN_NO_FORECAST && work->agent_ms != DAYPLAN_NO_FORECAST);
}

static uint64_t whole_ms(const dayplan_work *work) {
    return (uint64_t)work->runs_left * work->run_ms;
}

static uint64_t agent_need_ms(const dayplan_work *work, uint64_t left_ms) {
    if (work->runs_left == 0) return 0;
    if (work->agent_ms != DAYPLAN_NO_FORECAST) return (uint64_t)work->runs_left * work->agent_ms;
    return left_ms != 0 ? left_ms : 1;
}

static void take_agent_time(dayplan_table *table, const dayplan_work *work) {
    uint64_t need_ms = agent_need_ms(work, table->agent_left_ms);
    table->agent_left_ms -= need_ms < table->agent_left_ms ? need_ms : table->agent_left_ms;
}

static void put_running(dayplan_table *table, const dayplan_question *question, uint32_t index) {
    const dayplan_work *work = &question->works[index];
    dayplan_laid *laid = &table->laid[index];
    laid->begun = true;
    take_agent_time(table, work);
    if (work->runs_left == 0 || !has_forecast(work) || work->ran_ms >= work->run_ms) return;
    laid->start_ms = question->now_ms > work->ran_ms ? question->now_ms - work->ran_ms : 0;
    laid->end_ms = later(question->now_ms, whole_ms(work) - work->ran_ms);
}

static void begin(dayplan_table *table, const dayplan_question *question) {
    table->agent_left_ms = question->agent_left_ms;
    for (uint32_t index = 0; index < question->count; index++) {
        table->laid[index] = (dayplan_laid){.start_ms = DAYPLAN_NO_TIME, .end_ms = DAYPLAN_NO_TIME};
        if (question->works[index].state == DAYPLAN_RUNNING) put_running(table, question, index);
    }
}

static uint64_t count_free(const dayplan_table *table, const dayplan_question *question) {
    uint64_t places = question->free_places;
    uint64_t busy = 0;
    for (uint32_t index = 0; index < question->count; index++) {
        const dayplan_laid *laid = &table->laid[index];
        places += question->works[index].state == DAYPLAN_RUNNING ? 1u : 0u;
        busy += laid->begun && laid->end_ms > table->time_ms ? 1u : 0u;
    }
    return places - busy;
}

static dayplan_holder holder_of(const dayplan_table *table, const dayplan_question *question, const dayplan_work *work) {
    bool limited = table->time_ms < question->reset_ms;
    if (work->runs_left == 0) return DAYPLAN_NOTHING;
    if (limited && agent_need_ms(work, table->agent_left_ms) > table->agent_left_ms) return DAYPLAN_ACCOUNT;
    return table->free_places == 0 ? DAYPLAN_MACHINE : DAYPLAN_NOTHING;
}

static void lay_one(dayplan_table *table, const dayplan_question *question, uint32_t index) {
    const dayplan_work *work = &question->works[index];
    dayplan_laid *laid = &table->laid[index];
    dayplan_holder holder = holder_of(table, question, work);
    if (holder != DAYPLAN_NOTHING) {
        laid->held_by = holder;
        return;
    }
    laid->begun = true;
    if (has_forecast(work)) {
        laid->start_ms = table->time_ms;
        laid->end_ms = later(table->time_ms, whole_ms(work));
    }
    if (table->time_ms < question->reset_ms) take_agent_time(table, work);
    if (laid->end_ms > table->time_ms) table->free_places--;
}

static void lay_at(dayplan_table *table, const dayplan_question *question) {
    table->free_places = count_free(table, question);
    for (uint32_t index = 0; index < question->count; index++) {
        if (is_waiting(&question->works[index]) && !table->laid[index].begun) lay_one(table, question, index);
    }
}

static uint64_t next_time(const dayplan_table *table, const dayplan_question *question) {
    uint64_t next_ms = question->reset_ms > table->time_ms ? question->reset_ms : DAYPLAN_NO_TIME;
    for (uint32_t index = 0; index < question->count; index++) {
        uint64_t end_ms = table->laid[index].end_ms;
        if (end_ms > table->time_ms && end_ms < next_ms) next_ms = end_ms;
    }
    return next_ms;
}

static void put_rows(const dayplan_table *table, const dayplan_question *question, bool person, dayplan_answer *answer) {
    for (uint32_t index = 0; index < question->count && answer->count < DAYPLAN_ROWS; index++) {
        const dayplan_work *work = &question->works[index];
        const dayplan_laid *laid = &table->laid[index];
        dayplan_row *row = &answer->rows[answer->count];
        if ((work->state == DAYPLAN_FOR_PERSON) != person) continue;
        row->start_ms = laid->end_ms != DAYPLAN_NO_TIME ? laid->start_ms : DAYPLAN_NO_TIME;
        row->end_ms = laid->end_ms;
        row->work = index;
        row->runs_left = work->runs_left;
        row->held_by = person ? DAYPLAN_PERSON : laid->held_by;
        answer->count++;
    }
}

bool dayplan_lay(dayplan_table *table, const dayplan_question *question, dayplan_answer *answer) {
    memset(answer, 0, sizeof *answer);
    if (question->count > DAYPLAN_WORKS) return false;
    begin(table, question);
    table->time_ms = question->now_ms;
    while (table->time_ms != DAYPLAN_NO_TIME) {
        lay_at(table, question);
        table->time_ms = next_time(table, question);
    }
    put_rows(table, question, false, answer);
    put_rows(table, question, true, answer);
    return true;
}
