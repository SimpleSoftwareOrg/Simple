#include "apps/demo/host/tests/harm_shares.h"

#include "apps/demo/host/tests/harm_kit.h"

enum { SHARES = 360, STEPS_LEAST = 40, ENDS_WITHIN = 5000, RESTS_MOST = 50 };
enum { FAIL_SHARES = 96, FAIL_LEAST = 10, RUNS_ON = 250, RESTS_ON = 3 };

const char *harm_kill(uint32_t first) {
    const steps_order order = {.after_exchange = HARM_AFTER_EXCHANGE, .files_before = HARM_FILES_BEFORE, .from_its_opening = true};
    return harm_over((harm_share){.order = order, .first = first, .shares = SHARES, .least = STEPS_LEAST});
}

const char *harm_stop(uint32_t first) {
    const steps_order order = {.harm = STEPS_STOP, .runs_on = ENDS_WITHIN, .rests_on = RESTS_MOST, .after_exchange = HARM_AFTER_EXCHANGE,
                               .files_before = HARM_FILES_BEFORE, .from_its_opening = true};
    return harm_over((harm_share){.order = order, .first = first, .shares = SHARES, .least = STEPS_LEAST});
}

static const char *fails(harm_share kind) {
    kind.order.runs_on = RUNS_ON;
    kind.order.rests_on = RESTS_ON;
    kind.order.after_exchange = HARM_AFTER_EXCHANGE;
    kind.order.files_before = HARM_FILES_BEFORE;
    kind.order.from_its_opening = true;
    kind.shares = FAIL_SHARES;
    kind.least = FAIL_LEAST;
    return harm_over(kind);
}

const char *harm_fail(uint32_t first) {
    return fails((harm_share){.order = {.harm = STEPS_FAIL}, .first = first});
}

const char *harm_fail_and_give_way(uint32_t first) {
    return fails((harm_share){.order = {.harm = STEPS_FAIL}, .gives_way = true, .first = first});
}

const char *harm_full(uint32_t first) {
    return fails((harm_share){.order = {.harm = STEPS_FULL}, .first = first});
}
