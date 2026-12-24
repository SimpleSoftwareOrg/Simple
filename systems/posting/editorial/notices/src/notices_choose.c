#include <string.h>

#include "systems/posting/editorial/notices/notices.h"

enum { NOTICES_MINUTE_S = 60, NOTICES_DAY_S = 86400 };

static const int64_t MICROS = 1000000;
static const int64_t NOTICES_WEEK_NEWS_S = 3600;
static const uint8_t NOTICES_WEEK_OTHER_BRANDS = 2;

static const notices_class CLASSES[POSTING_ALERT_MAX + 1] = {
    [POSTING_ALERT_DRAFT_WAIT] = NOTICES_CLASS_DAILY, [POSTING_ALERT_PUB_WAIT] = NOTICES_CLASS_DAILY,
    [POSTING_ALERT_UNKNOWN_GAVE_UP] = NOTICES_CLASS_AT_ONCE, [POSTING_ALERT_CHANNEL_HALTED] = NOTICES_CLASS_AT_ONCE,
    [POSTING_ALERT_REFRESH_FAILED] = NOTICES_CLASS_AT_ONCE, [POSTING_ALERT_POST_GONE] = NOTICES_CLASS_DAILY,
    [POSTING_ALERT_REJECTED_AFTER] = NOTICES_CLASS_AT_ONCE, [POSTING_ALERT_MANUAL_PACK] = NOTICES_CLASS_DAILY,
    [POSTING_ALERT_DESK_JOB] = NOTICES_CLASS_NEVER, [POSTING_ALERT_DESK_STOPPED] = NOTICES_CLASS_AT_ONCE,
    [POSTING_ALERT_PUB_ATTENTION] = NOTICES_CLASS_AT_ONCE, [POSTING_ALERT_WEEK_BATCH_INCOMPLETE] = NOTICES_CLASS_DAILY,
    [POSTING_ALERT_POST_MISSED] = NOTICES_CLASS_AT_ONCE, [POSTING_ALERT_APPROVAL_LOST] = NOTICES_CLASS_DAILY,
    [POSTING_ALERT_POST_FAILED] = NOTICES_CLASS_AT_ONCE, [POSTING_ALERT_LOOK_FAILED] = NOTICES_CLASS_DAILY,
    [POSTING_ALERT_NOT_SEEN] = NOTICES_CLASS_AT_ONCE, [POSTING_ALERT_STAFF_BOT] = NOTICES_CLASS_NEVER,
    [POSTING_ALERT_WEEK_CHANGED] = NOTICES_CLASS_AT_ONCE,
};

bool notices_ready(const notices_facts *facts) {
    const posting_view_facts *words = &facts->words;
    if (words->alerts == NULL || words->content == NULL || words->posts == NULL || words->pubs == NULL) return false;
    return words->drafting != NULL && words->rules != NULL && facts->access != NULL && facts->state != NULL;
}

static uint32_t minute_of(const rules_local_time *local) {
    return local->hour * 60u + local->minute;
}

notices_moment notices_now(const notices_facts *facts) {
    const rules_state *rules = facts->words.rules;
    editorial_notices_set settings = notices_settings(facts->state);
    notices_moment now = {0};
    rules_local_time local;
    if (facts->now_us < MICROS || rules->zone_set == 0 || !rules_utc_to_local(&rules->zone, facts->now_us / MICROS, &local)) {
        return now;
    }
    now.is_known = 1u;
    now.local_day = local.local_day;
    now.minute = minute_of(&local);
    now.second = local.second;
    now.is_quiet = notices_is_quiet(&settings, now.minute) ? 1u : 0u;
    return now;
}

uint32_t notices_until(const notices_moment *now, uint32_t minute) {
    uint32_t gap = (minute + EDITORIAL_NOTICES_DAY_MINUTES - now->minute) % EDITORIAL_NOTICES_DAY_MINUTES;
    uint32_t seconds = gap * NOTICES_MINUTE_S;
    if (seconds == 0u) return NOTICES_DAY_S - now->second;
    return seconds - now->second;
}

static bool comes_soon(const notices_facts *facts, int64_t deadline) {
    notices_moment now = notices_now(facts);
    int64_t now_utc = facts->now_us / MICROS;
    int64_t next = now_utc + notices_until(&now, notices_settings(facts->state).daily_min) + NOTICES_SOON_S;
    return deadline > now_utc && deadline < next;
}

static bool is_stopped(const posting_alerts_state *alerts, uint8_t channel) {
    for (uint32_t slot = 0; slot < POSTING_ALERTS_CAP; slot++) {
        const posting_alert_record *record = &alerts->records[slot];
        if (record->active == 0 || record->channel != channel) continue;
        if (record->kind == POSTING_ALERT_CHANNEL_HALTED || record->kind == POSTING_ALERT_REFRESH_FAILED) return true;
    }
    return false;
}

static notices_class by_time(const notices_facts *facts, const posting_alert_record *record) {
    int64_t start = notice_words_start(&facts->words, record);
    int64_t now_utc = facts->now_us / MICROS;
    if (record->kind == POSTING_ALERT_APPROVAL_LOST) {
        return comes_soon(facts, record->due_utc) ? NOTICES_CLASS_AT_ONCE : NOTICES_CLASS_DAILY;
    }
    if (record->kind == POSTING_ALERT_POST_GONE) return start > now_utc ? NOTICES_CLASS_AT_ONCE : NOTICES_CLASS_DAILY;
    return comes_soon(facts, start) ? NOTICES_CLASS_AT_ONCE : NOTICES_CLASS_DAILY;
}

static bool came_back(const notices_facts *facts, const posting_alert_record *record) {
    for (uint32_t index = 0; index < facts->state->told_count; index++) {
        const editorial_notices_row *row = &facts->state->told[index];
        if (row->kind != record->kind || memcmp(row->subject, record->subject, EDITORIAL_ID_BYTES) != 0) continue;
        return row->opened_us != record->first_us && facts->now_us - row->told_us < NOTICES_AGAIN_S * MICROS;
    }
    return false;
}

static notices_class class_of_wait(const notices_facts *facts, const posting_alert_record *record) {
    bool has_no_key = record->reason == EDITORIAL_WAIT_AUTH_FAILED;
    if (record->reason == EDITORIAL_WAIT_UNKNOWN) return NOTICES_CLASS_AT_ONCE;
    if (has_no_key && is_stopped(facts->words.alerts, record->channel)) return NOTICES_CLASS_DAILY;
    return by_time(facts, record);
}

/* Other brands' events stay in the lists. A change older than an hour is no news: a deploy replays old ones. */
static notices_class class_of_week(const notices_facts *facts, const posting_alert_record *record) {
    if (record->reason == NOTICES_WEEK_OTHER_BRANDS) return NOTICES_CLASS_NEVER;
    if (record->reason == POSTING_ALERT_REASON_WEEK_LEFT_OUT) return NOTICES_CLASS_DAILY;
    return facts->now_us - record->first_us < NOTICES_WEEK_NEWS_S * MICROS ? NOTICES_CLASS_AT_ONCE : NOTICES_CLASS_DAILY;
}

static notices_class class_of_kind(const notices_facts *facts, const posting_alert_record *record) {
    if (record->kind > POSTING_ALERT_MAX || record->kind == POSTING_ALERT_WEEK_BATCH_INCOMPLETE) return NOTICES_CLASS_DAILY;
    if (posting_alerts_not_sent(record) || posting_rows_no_step(&facts->words, record) != NULL) return NOTICES_CLASS_DAILY;
    if (record->kind == POSTING_ALERT_WEEK_CHANGED) return class_of_week(facts, record);
    if (record->kind == POSTING_ALERT_PUB_WAIT) return class_of_wait(facts, record);
    if (CLASSES[record->kind] == NOTICES_CLASS_DAILY) return by_time(facts, record);
    return CLASSES[record->kind];
}

notices_class notices_class_of(const notices_facts *facts, const posting_alert_record *record) {
    notices_class found = class_of_kind(facts, record);
    if (record->kind == POSTING_ALERT_WEEK_CHANGED) return found;
    return found == NOTICES_CLASS_AT_ONCE && came_back(facts, record) ? NOTICES_CLASS_DAILY : found;
}

bool notices_is_shown(const notices_facts *facts, const posting_alert_record *record) {
    if (posting_alerts_not_sent(record)) return posting_alerts_in_line(record, record->channel, facts->words.now_utc);
    return posting_rows_alert_shown(&facts->words, record);
}

bool notices_is_told(const notices_state *state, const posting_alert_record *record) {
    for (uint32_t index = 0; index < state->told_count; index++) {
        const editorial_notices_row *row = &state->told[index];
        if (row->kind != record->kind || row->reason != record->reason || row->opened_us != record->first_us) continue;
        if (memcmp(row->subject, record->subject, EDITORIAL_ID_BYTES) == 0) return true;
    }
    return false;
}

void notices_pick(const notices_facts *facts, notices_class least, notice_words_list *list) {
    memset(list, 0, sizeof *list);
    if (least == NOTICES_CLASS_DAILY) list->unsure = notices_unsure(facts->state, facts->now_us);
    for (uint16_t slot = 0; slot < POSTING_ALERTS_CAP; slot++) {
        const posting_alert_record *record = &facts->words.alerts->records[slot];
        notices_class found;
        if (posting_rows_alert_shown(&facts->words, record)) list->open_total += 1u;
        if (!notices_is_shown(facts, record)) continue;
        found = notices_class_of(facts, record);
        if (found == NOTICES_CLASS_NEVER || found < least || notices_is_told(facts->state, record)) continue;
        list->slots[list->count] = slot;
        list->count += 1u;
    }
}
