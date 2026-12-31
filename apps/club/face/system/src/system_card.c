#include <stddef.h>

#include "apps/club/face/system/src/system_card_internal.h"
#include "lib/base/core/buf.h"
#include "lib/io/reqtime/row/timerow.h"

enum { MICROS_IN_MILLI = 1000, HALF_MILLI = 500, SECONDS_IN_MINUTE = 60, CARD_OTHERS_BYTES = 256 };

static const int64_t MICROS = 1000000;

static const char *const card_rule_words[] = {"slow", "turn", "outside", "offline", "growth", "room", "failed"};
static const char *const card_part_words[SYSTEM_CARD_PARTS] = {"own", "disk", "sending", "queue", "services", "asleep"};
static const char *const card_service_words[SYSTEM_CARD_SERVICES] = {"till", "sign_in", "website", "cards"};
static const char *const card_answer_words[] = {"unknown", "not_yet", "answered", "refused", "late"};
static const char *const card_kind_words[TIMEROW_KINDS] = {
    [0] = "other",
    [TIMEROW_CALL] = "call",
    [TIMEROW_PAGE] = "page",
    [TIMEROW_PRESS] = "press",
    [TIMEROW_PICTURE] = "picture",
    [TIMEROW_MEASUREMENT] = "other",
    [TIMEROW_FILE] = "other",
    [TIMEROW_MEDIA] = "media",
    [TIMEROW_HOOK] = "hook",
    [TIMEROW_KEYS] = "other",
    [TIMEROW_TURN] = "other",
    [TIMEROW_AHEAD] = "other",
};

static void card_word(rows *builder, uint8_t key, const char *word) {
    rows_text_data(builder, key, core_str_from_cstr(word));
}

static void card_number(rows *builder, uint8_t key, int64_t value) {
    if (value >= 0) rows_signed(builder, key, value);
}

static void card_millis(rows *builder, uint8_t key, int64_t micros) {
    if (micros >= 0) rows_signed(builder, key, (micros + HALF_MILLI) / MICROS_IN_MILLI);
}

static void card_begin(rows *builder, uint16_t shape, const char *word, int64_t number) {
    char room[SYSTEM_CARD_ID_BYTES];
    core_buf_t words;
    CORE_BUF_START(&words, room);
    core_buf_put_str(&words, core_str_from_cstr(word));
    if (number >= 0) core_buf_put_u64(&words, (uint64_t)number);
    rows_begin(builder, shape);
    rows_text_data(builder, CARD_KEY_ID, core_buf_str(&words));
}

static void card_alarm(rows *builder, uint16_t shape, const watchbook_row *row, uint32_t place) {
    if (row == NULL || row->rule == 0 || row->rule > sizeof card_rule_words / sizeof card_rule_words[0]) return;
    card_begin(builder, shape, "alarm", place);
    card_word(builder, CARD_KEY_RULE, card_rule_words[row->rule - 1]);
    rows_signed(builder, CARD_KEY_VALUE, row->value);
    rows_signed(builder, CARD_KEY_LIMIT, row->limit);
    if (row->subject_bytes > 0) {
        rows_text(builder, CARD_KEY_SUBJECT, watchbook_subject(row));
        card_word(builder, CARD_KEY_THING, system_card_thing(watchbook_subject(row)));
    }
    rows_signed(builder, CARD_KEY_BEGAN, row->began_us / MICROS);
    if (shape == CARD_PAST) rows_signed(builder, CARD_KEY_ENDED, row->over_us / MICROS);
}

static void card_other(core_buf_t *others, const system_card_table *table) {
    if (core_buf_len(others) > 0) core_buf_put_str(others, core_str_from_cstr(", "));
    core_buf_put_str(others, table->name);
    if (table->percent < 0) return;
    core_buf_put_char(others, ' ');
    core_buf_put_u64(others, (uint64_t)table->percent);
    core_buf_put_str(others, core_str_from_cstr(" %"));
}

static void card_full(rows *builder, const system_card_facts *facts, core_str_t subject) {
    char room[CARD_OTHERS_BYTES];
    core_buf_t others;
    bool first = true;
    CORE_BUF_START(&others, room);
    for (uint32_t index = 0; index < facts->table_count && index < SYSTEM_CARD_TABLES; index++) {
        const system_card_table *table = &facts->tables[index];
        if (!system_card_covers(subject, table->name) || table->percent < 0) continue;
        if (first) rows_text(builder, CARD_KEY_FULLEST, table->name);
        if (!first) card_other(&others, table);
        first = false;
    }
    if (core_buf_len(&others) > 0 && !core_buf_overflow(&others)) rows_text(builder, CARD_KEY_OTHERS, core_buf_str(&others));
}

static void card_open(rows *builder, const system_card_facts *facts, uint32_t place) {
    const watchbook_row *row = watchbook_open_at(facts->alarms, place);
    card_alarm(builder, CARD_ALARM, row, place);
    if (row != NULL && row->rule == NOTIFY_WATCH_GROWTH && facts->growth_begins_parts > 0 && facts->growth_usual_parts > 0) {
        rows_signed(builder, CARD_KEY_USUAL, row->limit / facts->growth_begins_parts * facts->growth_usual_parts);
    }
    if (row != NULL && row->rule == NOTIFY_WATCH_ROOM && row->subject_bytes > 0) card_full(builder, facts, watchbook_subject(row));
}

void system_card_now(rows *builder, const system_card_facts *facts) {
    card_begin(builder, SYSTEM_CARD_SHAPE, "now", SYSTEM_CARD_NOT_KNOWN);
    if (facts->since_utc > 0) rows_signed(builder, CARD_KEY_SINCE, facts->since_utc);
    if (facts->day_began_utc > 0) rows_signed(builder, CARD_KEY_DAY_BEGAN, facts->day_began_utc);
    card_number(builder, CARD_KEY_UNREAD_DAY, facts->unread_day);
    if (facts->sums_known || facts->unread_count > 0) rows_signed(builder, CARD_KEY_UNREAD, facts->unread_count);
    card_number(builder, CARD_KEY_AWAY, facts->away_ms);
    card_number(builder, CARD_KEY_AWAY_MOST, facts->away_most_ms);
    if (facts->alarms == NULL) return;
    rows_unsigned(builder, CARD_KEY_OPEN, facts->alarms->open_count);
    for (uint32_t place = 0; place < facts->alarms->open_count; place++) card_open(builder, facts, place);
    card_alarm(builder, CARD_PAST, watchbook_past_at(facts->alarms, 0), 0);
}

static const char *card_day_state(const system_card_day *day) {
    if (day->count < 0) return "unknown";
    return day->whole ? "whole" : "part";
}

static void card_day(rows *builder, const system_card_day *day) {
    card_begin(builder, CARD_DAY, "day", day->day);
    rows_signed(builder, CARD_KEY_DAY, day->day);
    card_word(builder, CARD_KEY_DAY_STATE, card_day_state(day));
}

static void card_requests_day(rows *builder, const system_card_day *day) {
    card_day(builder, day);
    if (day->count < 0 || !day->whole) return;
    rows_signed(builder, CARD_KEY_DAY_COUNT, day->count);
    card_millis(builder, CARD_KEY_DAY_MOST, day->most_us);
}

static const char *card_today_state(const system_card_facts *facts) {
    if (facts->sums_known) return "running";
    return facts->unread_count > 0 ? "unread" : "unknown";
}

static void card_today(rows *builder, const system_card_facts *facts) {
    rows_signed(builder, CARD_KEY_COUNT, facts->count);
    rows_signed(builder, CARD_KEY_FAILED, facts->failed);
    rows_signed(builder, CARD_KEY_LEFT, facts->left);
    rows_signed(builder, CARD_KEY_BY_ITSELF, facts->by_itself);
    rows_signed(builder, CARD_KEY_BY_ITSELF_FAILED, facts->by_itself_failed);
    card_millis(builder, CARD_KEY_TYPICAL, facts->typical_us);
    card_millis(builder, CARD_KEY_MOST, facts->most_us);
}

static void card_part(rows *builder, const system_card_facts *facts, uint32_t part) {
    if (facts->parts[part] <= 0) return;
    card_begin(builder, CARD_PART, card_part_words[part], SYSTEM_CARD_NOT_KNOWN);
    card_word(builder, CARD_KEY_PART, card_part_words[part]);
    rows_signed(builder, CARD_KEY_SHARE, facts->parts[part]);
}

static void card_slow(rows *builder, const system_card_slow *slow, uint32_t place) {
    card_begin(builder, SYSTEM_CARD_SHAPE, "slow", place);
    card_word(builder, CARD_KEY_KIND, card_kind_words[slow->kind < TIMEROW_KINDS ? slow->kind : 0]);
    rows_text(builder, CARD_KEY_NAME, slow->name);
    if (slow->title.len > 0) rows_text(builder, CARD_KEY_TITLE, slow->title);
    rows_signed(builder, CARD_KEY_TIMES, slow->count);
    card_millis(builder, CARD_KEY_WORST, slow->worst_us);
}

void system_card_requests(rows *builder, const system_card_facts *facts) {
    card_begin(builder, SYSTEM_CARD_SHAPE, "requests", SYSTEM_CARD_NOT_KNOWN);
    card_word(builder, CARD_KEY_STATE, card_today_state(facts));
    if (facts->sums_known) card_today(builder, facts);
    if (!facts->sums_known && facts->unread_count == 0) return;
    for (uint32_t index = 0; index < SYSTEM_CARD_DAYS; index++) card_requests_day(builder, &facts->days[index]);
    for (uint32_t part = 0; part < SYSTEM_CARD_PARTS; part++) card_part(builder, facts, part);
}

void system_card_slowest(rows *builder, const system_card_facts *facts) {
    for (uint32_t index = 0; index < facts->slowest_count && index < SYSTEM_CARD_SLOWEST; index++) card_slow(builder, &facts->slowest[index], index);
}

static void card_service(rows *builder, const system_card_service *service, const char *word) {
    card_begin(builder, CARD_SERVICE, word, SYSTEM_CARD_NOT_KNOWN);
    card_word(builder, CARD_KEY_SERVICE, word);
    card_word(builder, CARD_KEY_ANSWER, card_answer_words[service->answer <= SYSTEM_CARD_LATE ? service->answer : SYSTEM_CARD_UNKNOWN]);
    if (service->answered_utc > 0) rows_signed(builder, CARD_KEY_ANSWERED, service->answered_utc);
    if (service->silent_s >= 0) rows_signed(builder, CARD_KEY_SILENT, service->silent_s / SECONDS_IN_MINUTE);
}

void system_card_outside(rows *builder, const system_card_facts *facts) {
    card_begin(builder, SYSTEM_CARD_SHAPE, "outside", SYSTEM_CARD_NOT_KNOWN);
    if (facts->sums_known) {
        rows_signed(builder, CARD_KEY_HOUR_MS, facts->outside_hour_ms);
        rows_signed(builder, CARD_KEY_DAY_MS, facts->outside_day_ms);
        rows_signed(builder, CARD_KEY_WORST_MS, facts->outside_worst_ms);
    }
    for (uint32_t index = 0; index < SYSTEM_CARD_SERVICES; index++) card_service(builder, &facts->services[index], card_service_words[index]);
}

static void card_room_day(rows *builder, const system_card_day *day) {
    card_day(builder, day);
    if (day->whole) card_number(builder, CARD_KEY_DAY_GROWN, day->grown_bytes);
}

static void card_table(rows *builder, const system_card_table *table, uint32_t place) {
    card_begin(builder, SYSTEM_CARD_SHAPE, "table", place);
    card_word(builder, CARD_KEY_TABLE_THING, system_card_thing(table->name));
    rows_text(builder, CARD_KEY_TABLE_NAME, table->name);
    rows_unsigned(builder, CARD_KEY_USED, table->used);
    rows_unsigned(builder, CARD_KEY_PLACES, table->places);
    card_number(builder, CARD_KEY_PERCENT, table->percent);
}

void system_card_room(rows *builder, const system_card_facts *facts) {
    card_begin(builder, SYSTEM_CARD_SHAPE, "room", SYSTEM_CARD_NOT_KNOWN);
    card_number(builder, CARD_KEY_FILE, facts->file_bytes);
    card_number(builder, CARD_KEY_GROWN, facts->grown_bytes);
    if (facts->counted_utc > 0) rows_signed(builder, CARD_KEY_COUNTED, facts->counted_utc);
    if (facts->counted_utc > 0) rows_unsigned(builder, CARD_KEY_TABLES, facts->tables_counted);
    for (uint32_t index = 1; index < SYSTEM_CARD_DAYS; index++) card_room_day(builder, &facts->days[index]);
}

void system_card_tables(rows *builder, const system_card_facts *facts) {
    for (uint32_t index = 0; index < facts->table_count && index < SYSTEM_CARD_TABLES; index++) card_table(builder, &facts->tables[index], index);
}
