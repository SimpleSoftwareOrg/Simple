#include "lib/ds/moverule/tests/moverule_kit.h"

#include <stdbool.h>

typedef unsigned __int128 wide;

typedef struct plain_end_at {
    wide end_ms;
    uint32_t machine;
} plain_end_at;

moverule_machine moverule_kit_machine(uint64_t missing_bytes, uint64_t link_bytes_per_s, uint64_t wait_ms, uint32_t speed_milli) {
    return (moverule_machine){
        .missing_bytes = missing_bytes,
        .link_bytes_per_s = link_bytes_per_s,
        .wait_ms = wait_ms,
        .speed_milli = speed_milli,
        .open = true,
        .fits = true,
    };
}

static wide plain_quotient(wide value, wide parts) {
    return (value * 1000 + parts - 1) / parts;
}

static wide plain_stand_in(const moverule_question *question) {
    wide slowest = 0;
    for (uint32_t back = question->count; back > 0; back--) {
        uint64_t link = question->machines[back - 1].link_bytes_per_s;
        if (link == 0 || link == UINT64_MAX) continue;
        if (slowest == 0 || slowest > link) slowest = link;
    }
    return slowest == 0 ? 100000000 : slowest;
}

static wide plain_move(const moverule_question *question, const moverule_machine *machine) {
    wide need = machine->missing_bytes;
    wide pace = machine->link_bytes_per_s;
    if (need > question->job.input_bytes) need = question->job.input_bytes;
    if (pace == UINT64_MAX) pace = plain_stand_in(question);
    if (pace > 1000000000000000) pace = 1000000000000000;
    if (need == 0) return 0;
    return pace == 0 ? UINT64_MAX : plain_quotient(need, pace);
}

static wide plain_end(const moverule_question *question, const moverule_machine *machine) {
    wide sum = plain_quotient(question->job.work_ms, machine->speed_milli == 0 ? 1000 : machine->speed_milli);
    sum += machine->wait_ms;
    sum += plain_move(question, machine);
    return sum > UINT64_MAX ? UINT64_MAX : sum;
}

static void plain_keep(plain_end_at *kept, uint32_t machine, wide end_ms) {
    if (kept->machine != UINT32_MAX && kept->end_ms < end_ms) return;
    kept->machine = machine;
    kept->end_ms = end_ms;
}

static bool plain_leaves(wide home_ms, wide best_ms) {
    return 5 * (home_ms - best_ms) >= home_ms && home_ms - best_ms >= 1000;
}

moverule_answer moverule_kit_plain(const moverule_question *question) {
    plain_end_at best = {UINT64_MAX, UINT32_MAX};
    plain_end_at home = best;
    for (uint32_t back = question->count > 24 ? 0 : question->count; back > 0; back--) {
        const moverule_machine *machine = &question->machines[back - 1];
        wide end_ms = plain_end(question, machine);
        if (!(machine->open && machine->fits)) continue;
        plain_keep(&best, back - 1, end_ms);
        if (machine->missing_bytes == 0 || question->job.input_bytes == 0) plain_keep(&home, back - 1, end_ms);
    }
    if (home.machine != UINT32_MAX && !plain_leaves(home.end_ms, best.end_ms)) best = home;
    return (moverule_answer){.end_ms = best.end_ms & UINT64_MAX, .machine = best.machine};
}
