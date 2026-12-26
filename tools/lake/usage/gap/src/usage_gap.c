#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "tools/lake/usage/gap/usage_gap.h"
#include "tools/lake/usage/window/usage_window.h"

void usage_gap_start(usage_gap *gap, int64_t now_ms) {
    memset(gap, 0, sizeof *gap);
    gap->now_step = now_ms / USAGE_GAP_STEP_MS;
    gap->count = 1;
}

static int64_t age_of(const usage_gap *gap, int64_t time_ms) {
    return gap->now_step - time_ms / USAGE_GAP_STEP_MS;
}

static usage_gap_account *find_or_add(usage_gap *gap, const char *name) {
    usage_gap_account *account;
    uint32_t index;
    for (index = 0; index < gap->count; index++) {
        if (strcmp(gap->accounts[index].name, name) == 0) return &gap->accounts[index];
    }
    if (gap->count > USAGE_GAP_ACCOUNTS) return NULL;
    account = &gap->accounts[gap->count];
    memcpy(account->name, name, strlen(name) + 1);
    gap->count++;
    return account;
}

const usage_gap_account *usage_gap_account_of(usage_gap *gap, const char *name) {
    return find_or_add(gap, name);
}

bool usage_gap_answer(usage_gap *gap, const char *account, const usage_answer *answer) {
    usage_gap_account *place = find_or_add(gap, account);
    int64_t age = age_of(gap, answer->time_ms);
    if (place == NULL) return false;
    if (age >= USAGE_GAP_STEPS) {
        gap->outside++;
    } else if (answer->time_from == USAGE_TIME_OF_FILE) {
        place->file_times = true;
    } else if (age < 0) {
        gap->outside++;
    } else {
        place->steps[age / 8] = (uint8_t)(place->steps[age / 8] | 1u << (age % 8));
    }
    return true;
}

static bool ran_between(const usage_gap_account *account, int64_t newest, int64_t oldest) {
    int64_t age;
    for (age = newest; age <= oldest; age++) {
        if ((account->steps[age / 8] & 1u << (age % 8)) != 0) return true;
    }
    return false;
}

static uint32_t rise_of(uint32_t before_ppm, uint32_t after_ppm) {
    if (usage_window_drops(before_ppm, after_ppm)) return after_ppm;
    return after_ppm > before_ppm ? after_ppm - before_ppm : 0;
}

static void add_rise(const usage_gap *gap, usage_gap_sums *sums, const usage_limit *limit) {
    uint32_t rise = rise_of(sums->last_ppm, limit->used_ppm);
    int64_t oldest = age_of(gap, sums->last_ms) + USAGE_GAP_STEPS_BEFORE;
    int64_t newest = age_of(gap, limit->time_ms);
    if (newest < 0 || oldest >= USAGE_GAP_STEPS) return;
    sums->used_ppm += rise;
    if (ran_between(sums->account, newest, oldest)) return;
    sums->unexplained_ppm += rise;
    if (ran_between(&gap->accounts[0], newest, oldest)) sums->no_account_ppm += rise;
}

void usage_gap_sample(const usage_gap *gap, usage_gap_sums *sums, const usage_limit *limit) {
    if (limit->refused || !limit->used_known) return;
    if (sums->sampled && limit->time_ms == sums->last_ms) return;
    if (sums->sampled) add_rise(gap, sums, limit);
    sums->sampled = true;
    sums->last_ms = limit->time_ms;
    sums->last_ppm = limit->used_ppm;
}
