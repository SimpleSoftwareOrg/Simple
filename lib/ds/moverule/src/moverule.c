#include "lib/ds/moverule/moverule.h"

#include <stdbool.h>
#include <stdint.h>

enum { PER_S = 1000, WHOLE_SPEED = 1000, GAIN_PARTS = 5 };

static uint64_t plus(uint64_t left, uint64_t right) {
    return left <= UINT64_MAX - right ? left + right : UINT64_MAX;
}

static uint64_t smaller(uint64_t left, uint64_t right) {
    return left < right ? left : right;
}

static uint64_t missing_of(const moverule_job *job, const moverule_machine *machine) {
    return smaller(machine->missing_bytes, job->input_bytes);
}

static uint64_t slowest_link(const moverule_question *question) {
    uint64_t slowest = MOVERULE_UNKNOWN;
    for (uint32_t index = 0; index < question->count; index++) {
        uint64_t given = question->machines[index].link_bytes_per_s;
        if (given != 0 && given < slowest) slowest = given;
    }
    return slowest != MOVERULE_UNKNOWN ? slowest : MOVERULE_LINK_USUAL;
}

static uint64_t move_ms(uint64_t bytes, uint64_t link_bytes_per_s) {
    uint64_t pace = smaller(link_bytes_per_s, MOVERULE_LINK_MOST);
    uint64_t whole_s;
    if (bytes == 0) return 0;
    if (pace == 0) return UINT64_MAX;
    whole_s = bytes / pace;
    if (whole_s > UINT64_MAX / PER_S) return UINT64_MAX;
    return plus(whole_s * PER_S, (bytes % pace * PER_S + pace - 1u) / pace);
}

static uint64_t run_ms(uint32_t work_ms, uint32_t speed_milli) {
    uint64_t speed = speed_milli != 0 ? speed_milli : WHOLE_SPEED;
    return ((uint64_t)work_ms * WHOLE_SPEED + speed - 1u) / speed;
}

static uint64_t end_of(const moverule_job *job, const moverule_machine *machine, uint64_t unknown_link) {
    uint64_t link = machine->link_bytes_per_s != MOVERULE_UNKNOWN ? machine->link_bytes_per_s : unknown_link;
    uint64_t start_ms = plus(machine->wait_ms, move_ms(missing_of(job, machine), link));
    return plus(start_ms, run_ms(job->work_ms, machine->speed_milli));
}

static moverule_answer earliest(const moverule_question *question, bool holders_only) {
    moverule_answer best = {UINT64_MAX, MOVERULE_NO_MACHINE};
    uint64_t unknown_link = slowest_link(question);
    for (uint32_t index = 0; index < question->count; index++) {
        const moverule_machine *machine = &question->machines[index];
        uint64_t end_ms;
        if (!machine->open || !machine->fits) continue;
        if (holders_only && missing_of(&question->job, machine) != 0) continue;
        end_ms = end_of(&question->job, machine, unknown_link);
        if (best.machine == MOVERULE_NO_MACHINE || end_ms < best.end_ms) best = (moverule_answer){end_ms, index};
    }
    return best;
}

static bool is_worth_leaving(uint64_t home_ms, uint64_t other_ms) {
    uint64_t gain_ms = home_ms - other_ms;
    uint64_t fifth_ms = home_ms / GAIN_PARTS + (home_ms % GAIN_PARTS != 0 ? 1u : 0u);
    return gain_ms >= MOVERULE_GAIN_MS && gain_ms >= fifth_ms;
}

moverule_answer moverule_place(const moverule_question *question) {
    moverule_answer best = {UINT64_MAX, MOVERULE_NO_MACHINE};
    moverule_answer home;
    if (question->count > MOVERULE_MACHINES) return best;
    best = earliest(question, false);
    home = earliest(question, true);
    if (home.machine == MOVERULE_NO_MACHINE) return best;
    return is_worth_leaving(home.end_ms, best.end_ms) ? best : home;
}
