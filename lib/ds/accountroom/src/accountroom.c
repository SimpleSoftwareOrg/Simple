#include "lib/ds/accountroom/accountroom.h"

#include <stdbool.h>
#include <stdint.h>

enum { ACCOUNTROOM_HOUR_MS = 3600000, ACCOUNTROOM_MS_US = 1000 };

static uint64_t passed(int64_t from_us, int64_t until_us) {
    return until_us > from_us ? (uint64_t)until_us - (uint64_t)from_us : 0;
}

static uint64_t smaller(uint64_t left, uint64_t right) {
    return left < right ? left : right;
}

static uint64_t whole_ms(uint64_t time_us) {
    return time_us / ACCOUNTROOM_MS_US + (time_us % ACCOUNTROOM_MS_US != 0 ? 1u : 0u);
}

static bool is_fresh(const accountroom_window *window, const accountroom_question *question) {
    if (!window->left_known) return false;
    if (window->reset_us <= question->now_us || window->sampled_us > question->now_us) return false;
    if (passed(window->sampled_us, question->now_us) > question->fresh_us) return false;
    if (window->length_us > ACCOUNTROOM_LENGTH_MOST_US) return false;
    return passed(window->sampled_us, window->reset_us) <= window->length_us;
}

static bool has_figures(const accountroom_window *window, uint32_t kind) {
    if (window->left_ppm > ACCOUNTROOM_WHOLE_PPM || window->fresh_ppm > ACCOUNTROOM_WHOLE_PPM) return false;
    return window->hour_known[kind] && window->hour_ppm[kind] <= ACCOUNTROOM_HOUR_MOST_PPM;
}

static bool run_is_known(const accountroom_question *question) {
    return question->run_us != 0 && question->run_us <= ACCOUNTROOM_LENGTH_MOST_US;
}

static uint64_t fit(uint32_t share_ppm, uint64_t hour_ppm, uint64_t part_ms) {
    if (part_ms == 0) return UINT64_MAX;
    return (uint64_t)share_ppm * ACCOUNTROOM_HOUR_MS / (hour_ppm * part_ms);
}

static uint64_t side_by_side(const accountroom_window *window, uint64_t hour_ppm, const accountroom_question *question) {
    uint64_t first_us = smaller(question->run_us, passed(question->now_us, window->reset_us));
    uint64_t rest_us = smaller(question->run_us - first_us, window->length_us);
    uint64_t before = fit(window->left_ppm, hour_ppm, whole_ms(first_us));
    return smaller(before, fit(window->fresh_ppm, hour_ppm, whole_ms(rest_us)));
}

static bool is_narrower(const accountroom_answer *answer, uint32_t place, uint64_t side) {
    if (answer->narrowest == ACCOUNTROOM_NO_WINDOW || side < answer->side_by_side) return true;
    return side == answer->side_by_side && answer->agent_ms[place] < answer->agent_ms[answer->narrowest];
}

static bool look_at(const accountroom_window *window, const accountroom_question *question, uint32_t place,
                    accountroom_answer *answer) {
    uint64_t hour_ppm = window->hour_ppm[question->kind] != 0 ? window->hour_ppm[question->kind] : 1;
    uint64_t side = 0;
    if (!is_fresh(window, question) || !has_figures(window, question->kind)) return false;
    answer->known[place] = true;
    answer->agent_ms[place] = (uint64_t)window->left_ppm * ACCOUNTROOM_HOUR_MS / hour_ppm;
    if (!run_is_known(question)) return false;
    side = side_by_side(window, hour_ppm, question);
    if (is_narrower(answer, place, side)) {
        answer->narrowest = place;
        answer->side_by_side = side;
    }
    return true;
}

static uint32_t look_at_all(const accountroom_account *account, const accountroom_question *question,
                            accountroom_answer *answer) {
    uint32_t known = 0;
    for (uint32_t place = 0; place < account->window_count; place++) {
        known += look_at(&account->window[place], question, place, answer) ? 1u : 0u;
    }
    return known;
}

accountroom_answer accountroom_of(const accountroom_account *account, const accountroom_question *question) {
    accountroom_answer answer = {.verdict = ACCOUNTROOM_UNKNOWN, .narrowest = ACCOUNTROOM_NO_WINDOW};
    if (!question->needs_agent) {
        answer.verdict = ACCOUNTROOM_NOT_NEEDED;
        return answer;
    }
    if (question->kind >= ACCOUNTROOM_KINDS || account->window_count == 0) return answer;
    if (account->window_count > ACCOUNTROOM_WINDOWS) return answer;
    if (look_at_all(account, question, &answer) != account->window_count) {
        answer.narrowest = ACCOUNTROOM_NO_WINDOW;
        answer.side_by_side = 0;
        return answer;
    }
    answer.verdict = answer.side_by_side != 0 ? ACCOUNTROOM_ROOM : ACCOUNTROOM_FULL;
    return answer;
}

bool accountroom_of_all(const accountroom_account *accounts, uint32_t count, const accountroom_question *question,
                        accountroom_answer *answers) {
    if (count > ACCOUNTROOM_ACCOUNTS) return false;
    for (uint32_t index = 0; index < count; index++) answers[index] = accountroom_of(&accounts[index], question);
    return true;
}
