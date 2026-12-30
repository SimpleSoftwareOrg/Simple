#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#include "lib/sim/appjudge/tests/appjudge_toy.h"

enum { STEPS_MOST = 24, WAIT_MS = 777, ORDERS = 10, ROUNDS = 3, DUE_S = 5, CLIENTS_PER_ORDER = 5 };

typedef struct fuzz_case {
    judgetoy_plan plan;
    appjudge_rule may_break;
    appjudge_rule or_this;
} fuzz_case;

static const fuzz_case cases[] = {
    {{0}, APPJUDGE_RULES, APPJUDGE_RULES},
    {{.answer_after_s = 3}, APPJUDGE_RULES, APPJUDGE_RULES},
    {{.wake_s = 30}, APPJUDGE_RULES, APPJUDGE_RULES},
    {{.chains = JUDGETOY_CHAINS}, APPJUDGE_TOO_MANY_EVENTS, APPJUDGE_RULES},
    {{.grows = true}, APPJUDGE_GROWS, APPJUDGE_RULES},
    {{.odd_record = true}, APPJUDGE_OTHER_REPLAY, APPJUDGE_RULES},
    {{.odd_state = true}, APPJUDGE_OTHER_REPLAY, APPJUDGE_OTHER_AFTER_RESTART},
    {{.odd_screen = true}, APPJUDGE_OTHER_AFTER_RESTART, APPJUDGE_RULES},
    {{.lost_call = true}, APPJUDGE_NO_END, APPJUDGE_RULES},
    {{.deaf = true}, APPJUDGE_NO_END, APPJUDGE_RULES},
    {{.due_us = ((int64_t)HOSTSIM_WALL_START + DUE_S) * 1000000}, APPJUDGE_RULES, APPJUDGE_RULES},
    {{.start_loses = true}, APPJUDGE_RULES, APPJUDGE_RULES},
    {{.counts_visits = true}, APPJUDGE_RULES, APPJUDGE_RULES},
    {{.shows_guests = true}, APPJUDGE_RULES, APPJUDGE_RULES},
    {{.hides_nothing = true, .wake_s = 2}, APPJUDGE_RULES, APPJUDGE_RULES},
    {{.shows_guests = true, .due_us = ((int64_t)HOSTSIM_WALL_START + DUE_S) * 1000000}, APPJUDGE_RULES, APPJUDGE_RULES},
    {{.forgets = true}, APPJUDGE_OTHER_AFTER_RESTART, APPJUDGE_OTHER_REPLAY},
};

static const char *const lines[] = {"add\n", "call\n", "other\n", "away\nback\n", "add\ncall\nadd\n"};

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static bool asks;
static bool marks;

static bool open_case(const fuzz_case *chosen) {
    const appjudge_limit limits[] = {{APPJUDGE_GROWS, ROUNDS, "short rounds"}, {APPJUDGE_NO_END, 5, "short waits"}};
    return judgetoy_open(&chosen->plan, limits, sizeof limits / sizeof limits[0]);
}

static core_str_t screen_of(void) {
    return asks ? judgetoy_ask() : judgetoy_visit();
}

static void note(uint8_t value) {
    core_str_t screen;
    uint32_t guest = 0;
    asks = (value & 1u) != 0 && !judgetoy_given.odd_screen;
    marks = (value & 64u) == 0;
    if ((value & 2u) != 0) guest = judgetoy_guest_comes();
    if (!appjudge_visit(&judgetoy_judge, &judgetoy_sim)) abort();
    if ((value & 4u) != 0) guest = judgetoy_guest_comes();
    if ((value & 8u) != 0) (void)judgetoy_press("away\n");
    screen = screen_of();
    if ((value & 8u) != 0) (void)judgetoy_press("back\n");
    (void)hostsim_run_for(&judgetoy_sim, (uint64_t)(value >> 5u) * WAIT_MS);
    if ((value & 16u) != 0 && guest != 0) judgetoy_guest_leaves(guest);
    (void)appjudge_screen(&judgetoy_judge, &judgetoy_sim, screen);
}

static void come_back(void) {
    if (hostsim_running(&judgetoy_sim)) return;
    (void)appjudge_replay(&judgetoy_judge, &judgetoy_sim);
    if (!judgetoy_start()) abort();
    if (marks) (void)judgetoy_back(screen_of);
    else (void)appjudge_back(&judgetoy_judge, &judgetoy_sim, screen_of());
}

static void order(uint8_t which, uint8_t value) {
    switch (which % ORDERS) {
        case 0:
        case 1:
        case 2: (void)judgetoy_step_answered(lines[value % (sizeof lines / sizeof lines[0])]); return;
        case 3: (void)appjudge_begin(&judgetoy_judge, &judgetoy_sim); return;
        case 4: (void)appjudge_end(&judgetoy_judge, &judgetoy_sim); return;
        case 5: (void)judgetoy_rounds(value % (ROUNDS + 1)); return;
        case 6: note(value); return;
        case 7: (void)judgetoy_stop(); return;
        case 8: (void)judgetoy_crash(); return;
        default: (void)hostsim_run_for(&judgetoy_sim, (uint64_t)value * WAIT_MS); return;
    }
}

static bool room_for_visitors(void) {
    return judgetoy_unix.client_count + CLIENTS_PER_ORDER <= HOSTSIM_UNIX_CLIENTS &&
           judgetoy_sim.client_count + CLIENTS_PER_ORDER <= HOSTSIM_CLIENTS;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    const fuzz_case *chosen;
    if (size < 3) return 0;
    chosen = &cases[data[0] % (sizeof cases / sizeof cases[0])];
    asks = false;
    marks = true;
    if (!open_case(chosen)) abort();
    for (size_t index = 1; index + 1 < size && index < 2 * STEPS_MOST && room_for_visitors(); index += 2) {
        order(data[index], data[index + 1]);
        come_back();
    }
    for (uint32_t rule = 0; rule < APPJUDGE_RULES; rule++) {
        if (rule == chosen->may_break || rule == chosen->or_this) continue;
        if (judgetoy_row(rule)->state == APPJUDGE_BROKEN) abort();
    }
    return 0;
}
