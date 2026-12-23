#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/factory_work/run/run_book/run_book_screen.h"

enum { AGE_SECOND_US = 1000000 };

static const int64_t age_starts_s[] = {60, 300, 900, 3600};

_Static_assert(sizeof age_starts_s / sizeof age_starts_s[0] == RUN_SCREEN_AGES - 1u, "each age but the first has a start");

static int64_t age_s(int64_t now_us, const run_issues_book *issues) {
    return now_us > issues->at_us ? (now_us - issues->at_us) / AGE_SECOND_US : 0;
}

uint32_t run_screen_age(int64_t now_us, const run_issues_book *issues) {
    uint32_t age = RUN_SCREEN_AGE_NOW;
    if (issues == NULL || issues->at_us == 0) return RUN_SCREEN_AGES;
    while (age < RUN_SCREEN_AGE_HOUR && age_s(now_us, issues) >= age_starts_s[age]) age++;
    return age;
}

clockwake_need run_screen_fresh_need(void) {
    return clockwake_data(age_starts_s[RUN_SCREEN_AGE_NOW], true);
}

clockwake_need run_screen_age_need(int64_t now_us, const run_issues_book *issues) {
    clockwake_need need = {.seconds = 0, .data_time = false};
    uint32_t age = run_screen_age(now_us, issues);
    if (age >= RUN_SCREEN_AGE_HOUR) return need;
    return clockwake_data(age_starts_s[age] - age_s(now_us, issues), true);
}
