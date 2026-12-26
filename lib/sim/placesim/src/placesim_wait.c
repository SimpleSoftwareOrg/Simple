#include <stdbool.h>
#include <stdint.h>

#include "lib/sim/placesim/src/placesim_internal.h"

static uint64_t runs_for_us(uint32_t share_ppm, uint64_t hour_ppm) {
    return (uint64_t)share_ppm * PLACESIM_HOUR_MS / (hour_ppm != 0 ? hour_ppm : 1u) * PLACESIM_WHOLE;
}

static uint64_t windows_too_long_us(const accountroom_window *window, uint64_t after_us, uint64_t later_us) {
    if (after_us <= later_us || later_us >= window->length_us) return 0;
    return (after_us - later_us - 1u) / window->length_us * window->length_us;
}

static uint64_t window_wait_us(const accountroom_window *window, const accountroom_question *question, uint32_t later_ppm,
                               bool run_shrinks) {
    uint64_t until_us = placesim_passed_us(question->now_us, window->reset_us);
    uint64_t first_us = placesim_smaller(question->run_us, until_us);
    uint64_t left_us = runs_for_us(window->left_ppm, window->hour_ppm[question->kind]);
    uint64_t fresh_us = runs_for_us(window->fresh_ppm, window->hour_ppm[question->kind]);
    uint64_t later_us = runs_for_us(later_ppm, window->hour_ppm[question->kind]);
    uint64_t skipped_us = run_shrinks ? windows_too_long_us(window, question->run_us - first_us, later_us) : 0;
    if (window->sampled_us > question->now_us) return placesim_passed_us(question->now_us, window->sampled_us);
    if (until_us > window->length_us) return until_us - window->length_us;
    if (skipped_us > 0) return until_us + skipped_us;
    if (first_us > left_us) return (run_shrinks ? first_us : until_us) - left_us;
    return placesim_smaller(question->run_us - first_us, window->length_us) > fresh_us ? until_us : 0;
}

uint64_t placesim_account_wait_ms(const placesim_account_state *acct, const accountroom_question *question, bool run_shrinks) {
    uint64_t longest_us = 0;
    for (uint32_t win = 0; win < acct->check.window_count; win++) {
        uint32_t later_ppm = placesim_less_ppm(acct->view.window[win].fresh_ppm, acct->reserved_later_ppm[win]);
        uint64_t wait_us = window_wait_us(&acct->check.window[win], question, later_ppm, run_shrinks);
        if (wait_us > longest_us) longest_us = wait_us;
    }
    return longest_us / PLACESIM_WHOLE + (longest_us % PLACESIM_WHOLE != 0 ? 1u : 0u);
}
