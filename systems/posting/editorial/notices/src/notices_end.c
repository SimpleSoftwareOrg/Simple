#include <string.h>

#include "systems/posting/editorial/notices/src/notices_internal.h"
#include "systems/posting/shared/posting_keys/posting_keys_store.h"

_Static_assert((int)POSTING_KEYS_PLACES == (int)CHANNELS_KEYS_MAX && (int)POSTING_KEYS_THERE == (int)CHANNELS_STORE_KEY_THERE, "held is held");

static const int64_t MICROS = 1000000;

static uint16_t sum_of(uint32_t left, uint32_t right) {
    uint32_t sum = left + right;
    uint16_t small = UINT16_MAX;
    if (sum < UINT16_MAX) memcpy(&small, &sum, sizeof small);
    return small;
}

bool notices_in_flight(const notices_state *state, int64_t now_us) {
    return state->is_waiting != 0u && now_us >= state->last_us && now_us - state->last_us < NOTICES_FLIGHT_S * MICROS;
}

uint32_t notices_unsure(const notices_state *state, int64_t now_us) {
    uint32_t lost = (uint32_t)state->last_alerts + state->before_unsure;
    if (state->is_waiting == 0u || notices_in_flight(state, now_us)) return state->unsure;
    return sum_of(state->unsure, lost);
}

static void lose(notices_state *state) {
    state->unsure = sum_of(state->unsure, (uint32_t)state->last_alerts + state->before_unsure);
    state->before_unsure = 0u;
    state->is_waiting = 0u;
}

static void forget_chat(notices_state *state) {
    memset(state->told, 0, sizeof state->told);
    state->told_count = 0u;
    state->unsure = 0u;
}

static bool is_only_a_time(const editorial_notices_set *before, const editorial_notices_set *after) {
    if (after->enabled != 0u || after->chat_id != before->chat_id) return false;
    return after->daily_min != before->daily_min || after->quiet_from_min != before->quiet_from_min ||
           after->quiet_to_min != before->quiet_to_min;
}

void notices_note_set(notices_state *state, const editorial_notices_set *event) {
    bool is_other = event->chat_id != state->settings.chat_id;
    if (!is_only_a_time(&state->settings, event)) state->comes_back = NOTICES_STAYS_OFF;
    if (!is_other && (event->enabled == 0u || state->settings.enabled != 0u)) return;
    if (state->is_waiting != 0u) lose(state);
    if (is_other) forget_chat(state);
    state->switched_on_at = state->number + 1u;
    state->is_started = 0u;
    state->stop_why = 0u;
    state->new_chat_id = 0;
}

void notices_note_wanted(notices_state *state, const editorial_notice_wanted *event) {
    uint8_t is_daily = event->is_daily;
    if (event->local_day != state->last_day) {
        state->today = 0u;
        state->tries = 0u;
    }
    if (state->is_waiting != 0u) lose(state);
    state->before_unsure = is_daily != 0u ? state->unsure : 0u;
    state->unsure = is_daily != 0u ? 0u : state->unsure;
    state->before_daily_us = state->last_daily_us;
    state->before_daily_day = state->last_daily_day;
    state->last_is_daily = is_daily;
    state->last_is_first = event->is_first;
    state->is_waiting = 1u;
    state->last_result = 0u;
    state->last_why = 0u;
    state->last_status = 0u;
    state->hold_us = 0;
}

static void untell(notices_state *state) {
    uint32_t kept = 0u;
    for (uint32_t index = 0; index < state->told_count; index++) {
        if (state->told[index].told_us == state->last_us) continue;
        state->told[kept] = state->told[index];
        kept += 1u;
    }
    memset(&state->told[kept], 0, (EDITORIAL_NOTICES_ROWS_MAX - kept) * sizeof state->told[0]);
    state->told_count = kept;
}

static void take_back(notices_state *state, int64_t now_us) {
    untell(state);
    state->unsure = sum_of(state->unsure, state->before_unsure);
    state->last_daily_us = state->before_daily_us;
    state->last_daily_day = state->before_daily_day;
    if (state->switched_on_at == state->number) state->switched_on_at = state->number + 1u;
    if (state->last_why != CHANNELS_NOTICE_WHY_KEY_WAITS && state->tries < NOTICES_TRIES_MAX) state->tries += 1u;
    state->hold_us = now_us;
}

static void stop(notices_state *state, const channels_notice_ended *event) {
    const bool was_on = state->settings.enabled != 0u;
    state->settings.enabled = 0u;
    state->is_started = 0u;
    state->stop_why = event->why;
    state->comes_back = was_on && event->why == CHANNELS_NOTICE_WHY_NO_KEY ? NOTICES_WAITS_FOR_KEY : NOTICES_STAYS_OFF;
    state->new_chat_id = event->new_chat_id;
}

void notices_state_on_notice_ended(notices_state *state, const ev_head *head, const channels_notice_ended *event) {
    if (event->number == state->number && event->stopped != 0u) stop(state, event);
    if (state->is_waiting == 0u || event->number != state->number) return;
    if (state->last_is_first != 0u && event->result == CHANNELS_NOTICE_ARRIVED) state->is_started = 1u;
    state->last_result = event->result;
    state->last_why = event->why;
    state->last_status = event->http_status;
    if (event->result == CHANNELS_NOTICE_NOT_SENT) take_back(state, head->time_us);
    else state->tries = 0u;
    if (event->result == CHANNELS_NOTICE_UNSURE) lose(state);
    state->before_unsure = 0u;
    state->is_waiting = 0u;
}

bool notices_uses_its_key(const notices_state *state) {
    return state->settings.enabled != 0u || state->comes_back != NOTICES_STAYS_OFF;
}

bool notices_goes_on_alone(const notices_state *state) {
    if (state->comes_back == NOTICES_COMES_NOW) return true;
    return state->comes_back == NOTICES_WAITS_FOR_KEY && state->key_facts == (NOTICES_KEY_IS_LACKING | NOTICES_STORE_RUNS);
}

static uint32_t staff_bit(void) {
    return posting_keys_bit(POSTING_KEYS_TELEGRAM_BOT_STAFF);
}

static posting_keys_told told_of(const notices_state *state) {
    posting_keys_told told = {.lacking = (state->key_facts & NOTICES_KEY_IS_LACKING) != 0u ? staff_bit() : 0u};
    told.version[POSTING_KEYS_TELEGRAM_BOT_STAFF - 1] = state->key_version;
    return told;
}

static bool is_held_by_store(const notices_state *state) {
    return state->settings.enabled != 0u && state->hold_us != 0 && state->last_why == CHANNELS_NOTICE_WHY_KEY_WAITS;
}

static bool ends_wait(const notices_state *state, const channels_store_seen *event, uint32_t came) {
    if (is_held_by_store(state)) return event->state == CHANNELS_STORE_OPEN;
    return state->comes_back != NOTICES_STAYS_OFF && (came & staff_bit()) != 0u;
}

bool notices_key_comes(const notices_state *state, const channels_store_seen *event) {
    posting_keys_told told = told_of(state);
    if (!channels_store_seen_valid(event)) return false;
    return ends_wait(state, event, posting_keys_hear(&told, event->held, event->version));
}

void notices_state_on_store_seen(notices_state *state, const ev_head *head, const channels_store_seen *event) {
    posting_keys_told told = told_of(state);
    (void)head;
    if (!channels_store_seen_valid(event)) return;
    if (ends_wait(state, event, posting_keys_hear(&told, event->held, event->version))) {
        if (state->comes_back != NOTICES_STAYS_OFF) state->comes_back = NOTICES_COMES_NOW;
        state->hold_us = 0;
    }
    if (event->state == CHANNELS_STORE_REFUSES) posting_keys_refuse(&told);
    state->key_version = told.version[POSTING_KEYS_TELEGRAM_BOT_STAFF - 1];
    state->key_facts = (told.lacking & staff_bit()) != 0u ? NOTICES_STORE_RUNS | NOTICES_KEY_IS_LACKING : NOTICES_STORE_RUNS;
}

void notices_state_on_started(notices_state *state, const ev_head *head, const ev_started *event) {
    (void)head;
    (void)event;
    state->key_facts &= NOTICES_KEY_IS_LACKING;
}
