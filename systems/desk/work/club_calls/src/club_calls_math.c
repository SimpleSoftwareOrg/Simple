#include <string.h>

#include "lib/fmt/url/url.h"
#include "systems/desk/work/club_calls/src/club_calls_internal.h"

uint8_t club_calls_u8_of(uint32_t value) {
    uint8_t out = 0u; if (value > UINT8_MAX) return 0u; memcpy(&out, &value, sizeof out); return out; }
uint16_t club_calls_u16_of(uint32_t value) {
    uint16_t out = 0u; if (value > UINT16_MAX) return 0u; memcpy(&out, &value, sizeof out); return out; }
uint32_t club_calls_u32_of(size_t value) {
    uint32_t out = 0u; if (value > UINT32_MAX) return 0u; memcpy(&out, &value, sizeof out); return out; }
uint32_t club_calls_sat_sub_u32(uint32_t left, uint64_t right) {
    uint64_t diff; uint32_t result = 0u;
    if (right >= (uint64_t)left) return 0u;
    diff = (uint64_t)left - right; memcpy(&result, &diff, sizeof result); return result;
}
uint32_t club_calls_inc_u32(uint32_t value) { return value == UINT32_MAX ? UINT32_MAX : value + 1u; }
bool club_calls_all_zero(const uint8_t *bytes, size_t count) {
    for (size_t index = 0; index < count; index++) if (bytes[index] != 0u) return false;
    return true;
}
bool club_calls_str_lit(core_str_t text, const char *lit) {
    size_t len = strlen(lit); return text.ptr != NULL && text.len == len && memcmp(text.ptr, lit, len) == 0;
}
uint8_t club_calls_lookup_key(const club_calls_key_row *rows, size_t count, core_str_t key) {
    for (size_t index = 0u; index < count; index++) if (club_calls_str_lit(key, rows[index].name)) return rows[index].code;
    return 0u;
}
void club_calls_hex_encode(const uint8_t *src, size_t count, char *dst) {
    static const char hex_chars[] = "0123456789abcdef";
    for (size_t index = 0; index < count; index++) {
        dst[index * 2u] = hex_chars[(src[index] >> 4u) & 0x0Fu];
        dst[index * 2u + 1u] = hex_chars[src[index] & 0x0Fu];
    }
}
static bool club_calls_hex_nibble(unsigned char byte, uint8_t *nibble) {
    if (byte >= 48u && byte <= 57u) { *nibble = club_calls_u8_of((uint32_t)byte - 48u); return true; }
    if (byte >= 97u && byte <= 102u) { *nibble = club_calls_u8_of((uint32_t)byte - 87u); return true; }
    if (byte >= 65u && byte <= 70u) { *nibble = club_calls_u8_of((uint32_t)byte - 55u); return true; }
    return false;
}
bool club_calls_hex_decode(core_str_t text, uint8_t *dst, size_t expected_bytes) {
    if (text.ptr == NULL || text.len != expected_bytes * 2u) return false;
    for (size_t index = 0; index < expected_bytes; index++) {
        uint8_t high = 0u; uint8_t low = 0u;
        if (!club_calls_hex_nibble((unsigned char)text.ptr[index * 2u], &high) ||
            !club_calls_hex_nibble((unsigned char)text.ptr[index * 2u + 1u], &low)) return false;
        dst[index] = club_calls_u8_of(((uint32_t)high << 4u) | low);
    }
    return true;
}

bool club_calls_parse_u64(core_str_t text, uint64_t *value) {
    uint64_t accum = 0u;
    if (text.ptr == NULL || text.len == 0u || text.len > 20u) return false;
    for (size_t index = 0; index < text.len; index++) {
        unsigned char byte = (unsigned char)text.ptr[index]; uint64_t digit;
        if (byte < 48u || byte > 57u) return false;
        digit = (uint64_t)(byte - 48u);
        if (accum > (UINT64_MAX - digit) / 10u) return false;
        accum = accum * 10u + digit;
    }
    *value = accum; return true;
}

bool club_calls_parse_i64(core_str_t text, int64_t *value) {
    bool negative = false; size_t start = 0u; uint64_t magnitude = 0u; uint64_t limit = (uint64_t)INT64_MAX;
    if (text.ptr == NULL || text.len == 0u) return false;
    if (text.ptr[0] == '-') { negative = true; start = 1u; limit += 1u; }
    if (!club_calls_parse_u64((core_str_t){text.ptr + start, text.len - start}, &magnitude) || magnitude > limit) return false;
    *value = (negative && magnitude == (uint64_t)INT64_MAX + 1u) ? INT64_MIN : (negative ? -(int64_t)magnitude : (int64_t)magnitude);
    return true;
}

bool club_calls_path_valid(core_str_t path) {
    if (path.ptr == NULL || path.len == 0u || path.len > WORK_CLUB_PATH_MAX || path.ptr[0] != '/') return false;
    for (size_t index = 0; index < path.len; index++) if (http_url_byte_bad((unsigned char)path.ptr[index])) return false;
    return true;
}

static bool club_calls_name_byte_ok(unsigned char byte) {
    if ((byte >= 65u && byte <= 90u) || (byte >= 97u && byte <= 122u)) return true;
    return (byte >= 48u && byte <= 57u) || byte == 95u || byte == 45u || byte == 46u;
}

bool club_calls_secret_name_valid(core_str_t name) {
    if (name.ptr == NULL || name.len == 0u || name.len > WORK_CLUB_SECRET_MAX) return false;
    for (size_t index = 0; index < name.len; index++) {
        if (!club_calls_name_byte_ok((unsigned char)name.ptr[index])) return false;
    }
    return true;
}

bool club_calls_url_valid(core_str_t url) {
    http_url_t split;
    return url.ptr != NULL && url.len > 0u && url.len <= WORK_CLUB_URL_MAX && http_url_split(url, &split) == HTTP_OK;
}

static bool club_calls_config_bounds_ok(const work_club_config_set *header) {
    return header->lease_renew_s <= WORK_CLUB_RENEW_MAX_S && header->report_backoff_base_s <= WORK_CLUB_BACKOFF_BASE_MAX_S &&
           header->report_backoff_max_s <= WORK_CLUB_BACKOFF_MAX_LIMIT_S && header->budget_ms <= WORK_CLUB_BUDGET_MAX_MS &&
           header->host_bytes > 0u && header->host_bytes <= WORK_CLUB_HOST_MAX &&
           header->path_bytes <= WORK_CLUB_PATH_MAX && header->secret_name_bytes <= WORK_CLUB_SECRET_MAX;
}

bool club_calls_config_valid(const work_club_config_set *header, ev_bytes tail, club_calls_config_text *parts) {
    size_t sum;
    if (header == NULL || parts == NULL || !club_calls_config_bounds_ok(header)) return false;
    sum = (size_t)header->host_bytes + (size_t)header->path_bytes + (size_t)header->secret_name_bytes;
    if (tail.bytes == NULL || tail.len != sum) return false;
    parts->host = (core_str_t){(const char *)tail.bytes, header->host_bytes};
    parts->path = (core_str_t){(const char *)(tail.bytes + header->host_bytes), header->path_bytes};
    parts->secret_name = (core_str_t){(const char *)(tail.bytes + header->host_bytes + header->path_bytes), header->secret_name_bytes};
    if (!http_host_valid(parts->host)) return false;
    return (parts->path.len == 0u || club_calls_path_valid(parts->path)) &&
           (parts->secret_name.len == 0u || club_calls_secret_name_valid(parts->secret_name));
}

static bool club_calls_parts_match(const work_club_config_set *header, const club_calls_config_text *parts) {
    return parts->host.len == header->host_bytes && parts->path.len == header->path_bytes &&
           parts->secret_name.len == header->secret_name_bytes && (header->host_bytes == 0u || parts->host.ptr != NULL) &&
           (header->path_bytes == 0u || parts->path.ptr != NULL) && (header->secret_name_bytes == 0u || parts->secret_name.ptr != NULL);
}

uint32_t club_calls_pack_config(const work_club_config_set *header, const club_calls_config_text *parts,
                                unsigned char *buffer, uint32_t buffer_bytes) {
    size_t total; size_t cursor = WORK_CLUB_CONFIG_SET_BYTES;
    if (header == NULL || parts == NULL || buffer == NULL || !club_calls_config_bounds_ok(header)) return 0u;
    total = WORK_CLUB_CONFIG_SET_BYTES + (size_t)header->host_bytes + header->path_bytes + header->secret_name_bytes;
    if (total > buffer_bytes || !club_calls_parts_match(header, parts)) return 0u;
    memcpy(buffer, header, WORK_CLUB_CONFIG_SET_BYTES);
    if (header->host_bytes > 0u) memcpy(buffer + cursor, parts->host.ptr, header->host_bytes);
    cursor += header->host_bytes;
    if (header->path_bytes > 0u) memcpy(buffer + cursor, parts->path.ptr, header->path_bytes);
    cursor += header->path_bytes;
    if (header->secret_name_bytes > 0u) memcpy(buffer + cursor, parts->secret_name.ptr, header->secret_name_bytes);
    return club_calls_u32_of(total);
}

uint32_t club_calls_effective_base_s(const club_calls_config *config) {
    if (config == NULL || config->report_backoff_base_s == 0u) return WORK_CLUB_BACKOFF_BASE_DEFAULT_S;
    return config->report_backoff_base_s > WORK_CLUB_BACKOFF_BASE_MAX_S ? WORK_CLUB_BACKOFF_BASE_MAX_S : config->report_backoff_base_s;
}
uint32_t club_calls_effective_max_s(const club_calls_config *config) {
    uint32_t base = club_calls_effective_base_s(config);
    uint32_t limit = (config == NULL || config->report_backoff_max_s == 0u) ? WORK_CLUB_BACKOFF_MAX_DEFAULT_S : config->report_backoff_max_s;
    if (limit > WORK_CLUB_BACKOFF_MAX_LIMIT_S) limit = WORK_CLUB_BACKOFF_MAX_LIMIT_S;
    return limit < base ? base : limit;
}
uint32_t club_calls_effective_budget_ms(const club_calls_config *config) {
    if (config == NULL || config->budget_ms == 0u) return WORK_CLUB_BUDGET_DEFAULT_MS;
    return config->budget_ms > WORK_CLUB_BUDGET_MAX_MS ? WORK_CLUB_BUDGET_MAX_MS : config->budget_ms;
}
uint32_t club_calls_backoff_delay(const club_calls_config *config, uint32_t attempts) {
    uint32_t delay = club_calls_effective_base_s(config); uint32_t limit = club_calls_effective_max_s(config);
    uint32_t shift = attempts > 10u ? 10u : attempts;
    for (uint32_t step = 0u; step < shift; step++) { if (delay >= limit / 2u) return limit; delay *= 2u; }
    return delay > limit ? limit : delay;
}
uint32_t club_calls_next_call_id(const club_calls_state *state) { return state->next_call == 0u ? 1u : state->next_call; }

static int64_t club_calls_utc_minute(int64_t now_us) {
    int64_t secs = now_us / (int64_t)CLUB_USEC_PER_SEC; int64_t mins; int64_t day_min;
    if (now_us % (int64_t)CLUB_USEC_PER_SEC < 0) secs -= 1;
    mins = secs / (int64_t)CLUB_SEC_PER_MIN;
    if (secs % (int64_t)CLUB_SEC_PER_MIN < 0) mins -= 1;
    day_min = mins % (int64_t)CLUB_MIN_PER_DAY;
    return day_min < 0 ? day_min + (int64_t)CLUB_MIN_PER_DAY : day_min;
}

bool club_calls_hours_allow(const club_calls_state *state, int64_t time_us) {
    int64_t minute;
    if (state == NULL || state->hours_enabled == 0u) return true;
    if (state->work_start_min > WORK_UTC_MIN_MAX || state->work_end_min > WORK_UTC_MIN_MAX) return false;
    if (state->work_start_min == state->work_end_min) return true;
    minute = club_calls_utc_minute(time_us);
    if (state->work_start_min < state->work_end_min) return minute >= (int64_t)state->work_start_min && minute < (int64_t)state->work_end_min;
    return minute >= (int64_t)state->work_start_min || minute < (int64_t)state->work_end_min;
}

const char *club_calls_result_name(uint8_t result) {
    static const char *const names[4] = {"live", "failed", "unknown", "stopped"};
    return (result >= WORK_CLUB_RES_LIVE && result <= WORK_CLUB_RES_STOPPED) ? names[result - 1u] : "stopped";
}
const char *club_calls_report_reason_text(const work_club_report_queued *head) {
    static const char *const names[12] = {"", "playbook", "locked", "precond", "signin", "blocker",
                                          "control", "screen", "preview", "gate", "model_bad_reply", "io"};
    static const char *const details[7] = {"", "site waits person", "site resting", "outside hours",
                                           "too soon", "other run active", "dry run"};
    if (head->bad_job != 0u) return "bad job";
    if (head->reason_detail > 0u && head->reason_detail <= WORK_CLUB_REASON_MAX) return details[head->reason_detail];
    return head->stop_reason <= WORK_CLUB_STOP_MAX ? names[head->stop_reason] : "precond";
}
uint8_t club_calls_map_run_stop(uint8_t stop_reason) {
    static const uint8_t table[10] = {WORK_CLUB_STOP_PRECOND, WORK_CLUB_STOP_SIGNIN, WORK_CLUB_STOP_SCREEN,
                                      WORK_CLUB_STOP_PREVIEW, WORK_CLUB_STOP_IO, WORK_CLUB_STOP_LOCKED,
                                      WORK_CLUB_STOP_MODEL_BAD_REPLY, WORK_CLUB_STOP_GATE,
                                      WORK_CLUB_STOP_IO, WORK_CLUB_STOP_IO};
    return stop_reason <= WORK_STOP_MAX ? table[stop_reason] : WORK_CLUB_STOP_PRECOND;
}
uint8_t club_calls_map_site_refuse(uint8_t reason) {
    return (reason >= WORK_START_WAITS_PERSON && reason <= WORK_START_OTHER_ACTIVE) ? reason : WORK_CLUB_REASON_NONE;
}
uint8_t club_calls_map_reject(uint16_t reason) {
    if (reason >= WORK_REJECT_NO_PLAYBOOK && reason <= WORK_REJECT_BAD_PLAYBOOK) return WORK_CLUB_STOP_PLAYBOOK;
    return reason == WORK_REJECT_CONSOLE_LOCKED ? WORK_CLUB_STOP_LOCKED : WORK_CLUB_STOP_PRECOND;
}
uint8_t club_calls_phase(const club_calls_state *state) { return state == NULL ? CLUB_PHASE_IDLE : state->phase; }
bool club_calls_is_configured(const club_calls_state *state) { return state != NULL && state->config.configured != 0u; }
bool club_calls_console_locked(const club_calls_state *state) { return state == NULL || state->console_locked != 0u; }
bool club_calls_has_pending_report(const club_calls_state *state) { return state != NULL && state->has_report != 0u; }
uint64_t club_calls_pending_lease(const club_calls_state *state) { return (state == NULL || state->has_report == 0u) ? 0u : state->report.head.lease_seq; }
uint32_t club_calls_report_attempts(const club_calls_state *state) { return state == NULL ? 0u : state->report_attempts; }
const club_calls_counters *club_calls_get_counters(const club_calls_state *state) { return state == NULL ? NULL : &state->counters; }
