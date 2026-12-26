#include "lib/ds/accountroom/tests/accountroom_kit.h"

#include <stdint.h>
#include <string.h>

#include "lib/ds/accountroom/accountroom.h"

static const int64_t kit_now_us = 1800000000000000;
static const int64_t kit_minute_us = 60000000;

static accountroom_account g_account;

int64_t accountroom_kit_at(int64_t minutes) {
    return kit_now_us + minutes * kit_minute_us;
}

accountroom_account *accountroom_kit_account(void) {
    return &g_account;
}

void accountroom_kit_empty(void) {
    memset(&g_account, 0, sizeof g_account);
}

accountroom_window *accountroom_kit_add(uint32_t left_ppm, uint64_t hour_ppm, uint32_t reset_minutes, uint32_t length_minutes) {
    accountroom_window *window = &g_account.window[g_account.window_count++];
    window->sampled_us = kit_now_us;
    window->reset_us = accountroom_kit_at(reset_minutes);
    window->length_us = length_minutes * (uint64_t)kit_minute_us;
    window->left_ppm = left_ppm;
    window->fresh_ppm = ACCOUNTROOM_WHOLE_PPM;
    window->left_known = true;
    window->hour_ppm[0] = hour_ppm;
    window->hour_known[0] = true;
    return window;
}

accountroom_question accountroom_kit_run(uint32_t minutes) {
    return (accountroom_question){
        .now_us = kit_now_us,
        .fresh_us = ACCOUNTROOM_KIT_HOUR * (uint64_t)kit_minute_us,
        .run_us = minutes * (uint64_t)kit_minute_us,
        .needs_agent = true,
    };
}

accountroom_answer accountroom_kit_ask(uint32_t minutes) {
    accountroom_question question = accountroom_kit_run(minutes);
    return accountroom_of(&g_account, &question);
}
