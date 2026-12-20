#include <string.h>

#include "systems/posting/assist/desk_ask/src/desk_ask_internal.h"

static const char DESK_ASK_HEX_DIGITS[16] = "0123456789abcdef";

bool desk_ask_all_zero(const void *bytes, size_t len) {
    const uint8_t *raw = bytes;
    for (size_t idx = 0; idx < len; idx++) {
        if (raw[idx] != 0) return false;
    }
    return true;
}

static uint8_t desk_ask_hex_nibble(unsigned char byte) {
    uint32_t value;
    uint8_t out = 255u;
    if (byte >= '0' && byte <= '9') {
        value = (uint32_t)(byte - '0');
        (void)desk_ask_narrow_u8(value, &out);
    } else if (byte >= 'a' && byte <= 'f') {
        value = (uint32_t)(byte - 'a') + 10u;
        (void)desk_ask_narrow_u8(value, &out);
    }
    return out;
}

bool desk_ask_parse_hex(core_str_t text, uint8_t *out, size_t out_bytes, bool allow_zero) {
    if (text.ptr == NULL || out == NULL || text.len != out_bytes * 2u) return false;
    for (size_t idx = 0; idx < out_bytes; idx++) {
        uint8_t high = desk_ask_hex_nibble((unsigned char)text.ptr[idx * 2u]);
        uint8_t low = desk_ask_hex_nibble((unsigned char)text.ptr[idx * 2u + 1u]);
        uint32_t joined;
        if (high == 255u || low == 255u) return false;
        joined = ((uint32_t)high << 4) | (uint32_t)low;
        if (!desk_ask_narrow_u8(joined, &out[idx])) return false;
    }
    return allow_zero || !desk_ask_all_zero(out, out_bytes);
}

void desk_ask_format_hex(const uint8_t *bytes, size_t len, char *out) {
    for (size_t idx = 0; idx < len; idx++) {
        out[idx * 2u] = DESK_ASK_HEX_DIGITS[(bytes[idx] >> 4) & 0x0Fu];
        out[idx * 2u + 1u] = DESK_ASK_HEX_DIGITS[bytes[idx] & 0x0Fu];
    }
}

bool desk_ask_narrow_u8(uint64_t value, uint8_t *out) {
    if (value > UINT8_MAX) return false;
    memcpy(out, &value, sizeof *out);
    return true;
}

bool desk_ask_narrow_u16(size_t value, uint16_t *out) {
    if (value > UINT16_MAX) return false;
    memcpy(out, &value, sizeof *out);
    return true;
}

bool desk_ask_narrow_u32(size_t value, uint32_t *out) {
    if (value > UINT32_MAX) return false;
    memcpy(out, &value, sizeof *out);
    return true;
}

bool desk_ask_url_valid(const char *url, uint16_t url_bytes) {
    if (url_bytes == 0) return true;
    if (url == NULL || url_bytes > DESK_ASK_URL_MAX) return false;
    for (uint16_t idx = 0; idx < url_bytes; idx++) {
        unsigned char byte;
        memcpy(&byte, &url[idx], 1);
        if (byte < 0x20u || byte >= 0x7Fu) return false;
    }
    return true;
}

int64_t desk_ask_now_utc(const ev_head *head) {
    if (head == NULL || head->time_us <= 0) return -1;
    return head->time_us / 1000000;
}

uint32_t desk_ask_effective_lease_minutes(const desk_ask_state *state) {
    if (state == NULL || state->lease_minutes < DESK_ASK_LEASE_MIN || state->lease_minutes > DESK_ASK_LEASE_MAX) {
        return DESK_ASK_LEASE_DEFAULT_MIN;
    }
    return state->lease_minutes;
}

uint64_t desk_ask_next_lease_seq(const desk_ask_state *state, const desk_jobs_state *jobs) {
    uint64_t top = state->next_lease_seq;
    if (jobs->next_lease_seq > top) top = jobs->next_lease_seq;
    return top >= (uint64_t)INT64_MAX ? 0 : top + 1u;
}

bool desk_ask_calc_lease_end(int64_t now_utc, uint32_t minutes, int64_t *out_end) {
    int64_t span = (int64_t)minutes * DESK_ASK_SECONDS_PER_MIN;
    if (now_utc <= 0 || out_end == NULL || now_utc > INT64_MAX - span) return false;
    *out_end = now_utc + span;
    return true;
}

uint32_t desk_ask_find_lease_by_job(const desk_ask_state *state, const uint8_t job_id[ASSIST_ID_BYTES]) {
    for (uint32_t idx = 0; idx < DESK_ASK_LEASES_CAP; idx++) {
        if (state->leases[idx].used != 0 && memcmp(state->leases[idx].job_id, job_id, ASSIST_ID_BYTES) == 0) {
            return idx;
        }
    }
    return DESK_ASK_NO_SLOT;
}

uint32_t desk_ask_find_lease_by_worker(const desk_ask_state *state, uint32_t worker_id) {
    for (uint32_t idx = 0; idx < DESK_ASK_LEASES_CAP; idx++) {
        if (state->leases[idx].used != 0 && state->leases[idx].worker_id == worker_id) return idx;
    }
    return DESK_ASK_NO_SLOT;
}

uint32_t desk_ask_find_history_by_job(const desk_ask_state *state, const uint8_t job_id[ASSIST_ID_BYTES]) {
    uint32_t limit = state->history_count > DESK_ASK_HISTORY_CAP ? DESK_ASK_HISTORY_CAP : state->history_count;
    for (uint32_t idx = 0; idx < limit; idx++) {
        if (state->history[idx].state == DESK_ASK_HIST_EMPTY) continue;
        if (memcmp(state->history[idx].job_id, job_id, ASSIST_ID_BYTES) == 0) return idx;
    }
    return DESK_ASK_NO_SLOT;
}

uint32_t desk_ask_find_open_job(const desk_jobs_state *jobs, const uint8_t job_id[ASSIST_ID_BYTES]) {
    for (uint32_t idx = 0; idx < DESK_JOBS_OPEN_CAP; idx++) {
        uint8_t status = jobs->open_jobs[idx].state;
        if (status != DESK_JOB_UNCLAIMED && status != DESK_JOB_CLAIMED) continue;
        if (memcmp(jobs->open_jobs[idx].job_id, job_id, ASSIST_ID_BYTES) == 0) return idx;
    }
    return DESK_ASK_NO_SLOT;
}

bool desk_ask_job_active_for(const desk_ask_run *run, const uint8_t job_id[ASSIST_ID_BYTES],
                             desk_job_summary *out_job) {
    desk_summary_page page = {.items = run->scratch->summaries, .cap = DESK_JOBS_OPEN_CAP};
    (void)desk_jobs_open_list(run->facts.jobs, &page);
    for (size_t idx = 0; idx < page.total && idx < page.cap; idx++) {
        if (memcmp(page.items[idx].job_id, job_id, ASSIST_ID_BYTES) != 0) continue;
        *out_job = page.items[idx];
        return true;
    }
    return false;
}

static clockwake_need desk_ask_one_lease_need(const desk_ask_lease *lease, int64_t now_utc) {
    int64_t left;
    uint32_t secs = 0;
    if (now_utc <= 0) return (clockwake_need){.seconds = CLOCKWAKE_UNKNOWN_S, .data_time = true};
    if (lease->lease_end_utc <= now_utc) return (clockwake_need){.seconds = 1u, .data_time = false};
    left = lease->lease_end_utc - now_utc;
    if (left > CLOCKWAKE_DATA_MAX_S) left = CLOCKWAKE_DATA_MAX_S;
    if (!desk_ask_narrow_u32((size_t)left, &secs)) secs = CLOCKWAKE_DATA_MAX_S;
    return (clockwake_need){.seconds = secs, .data_time = true};
}

clockwake_need desk_ask_lease_need(const desk_ask_state *state, int64_t now_utc, const uint8_t *skip_job) {
    clockwake_need best = {.seconds = 0, .data_time = false};
    for (uint32_t idx = 0; idx < DESK_ASK_LEASES_CAP; idx++) {
        const desk_ask_lease *lease = &state->leases[idx];
        if (lease->used == 0) continue;
        if (skip_job != NULL && memcmp(lease->job_id, skip_job, ASSIST_ID_BYTES) == 0) continue;
        best = clockwake_least(best, desk_ask_one_lease_need(lease, now_utc));
    }
    return best;
}
