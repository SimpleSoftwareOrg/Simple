#include "apps/club/face/night/tests/night_kit.h"

#include <string.h>

#include "apps/club/face/night/src/night_internal.h"
#include "lib/base/core/buf.h"
#include "lib/fmt/eutime/eutime.h"
#include "lib/fmt/jw/jw.h"
#include "lib/view/face/face_words.h"
#include "lib/view/pagelook/pagelook_clean.h"

enum { NIGHT_KIT_HOUR = 3600, NIGHT_KIT_MINUTE = 60 };

static venue_calendar_calendar night_kit_cal;
static venue_calendar_content night_kit_content;
static venue_people_people night_kit_people;
static shifts_roster night_kit_roster;
static calendar_view_scratch night_kit_cal_scratch;
static view_shifts_scratch night_kit_shift_scratch;
static view_shifts_overlaps night_kit_overlaps;
static char night_kit_json[NIGHT_KIT_JSON_BYTES];
static char night_kit_clean[NIGHT_KIT_CLEAN_BYTES];

static int32_t night_kit_digit(char digit) {
    static const char digits[] = "0123456789";
    for (int32_t value = 0; value < 10; value++) {
        if (digits[value] == digit) return value;
    }
    return 0;
}

static int32_t night_kit_pair(const char *digits) {
    return night_kit_digit(digits[0]) * 10 + night_kit_digit(digits[1]);
}

int64_t night_kit_local(const char *text) {
    int32_t day = 0;
    int32_t second = night_kit_pair(text + 11) * NIGHT_KIT_HOUR + night_kit_pair(text + 14) * NIGHT_KIT_MINUTE +
                     night_kit_pair(text + 17);
    if (!eutime_day_from_text((core_str_t){text, 10}, &day)) return 0;
    return eutime_local_to_utc(day, second, VENUE_CALENDAR_UTC_OFFSET_S);
}

int32_t night_kit_day(const char *date) {
    int32_t day = 0;
    if (!eutime_day_from_text(core_str_from_cstr(date), &day)) return -1;
    return day;
}

static uint8_t night_kit_low_byte(uint32_t value) {
    uint32_t masked = value & 0xFFu;
    uint8_t out = 0;
    if (masked <= 255u) memcpy(&out, &masked, sizeof out);
    return out;
}

void night_kit_event_id(uint8_t out[16], uint32_t number) {
    memset(out, 0, 16);
    out[0] = 0xE1;
    out[12] = night_kit_low_byte(number >> 24u);
    out[13] = night_kit_low_byte(number >> 16u);
    out[14] = night_kit_low_byte(number >> 8u);
    out[15] = night_kit_low_byte(number);
}

static void night_kit_add_person(uint32_t number, const char *name) {
    venue_people_person *person = &night_kit_people.person[night_kit_people.n_people];
    person->number = number;
    person->active = 1;
    memcpy(person->name, name, strlen(name));
    night_kit_people.n_people += 1;
}

void night_kit_reset(void) {
    memset(&night_kit_cal, 0, sizeof night_kit_cal);
    memset(&night_kit_content, 0, sizeof night_kit_content);
    memset(&night_kit_people, 0, sizeof night_kit_people);
    memset(&night_kit_roster, 0, sizeof night_kit_roster);
    night_kit_cal.brands[0].brand = 1;
    memcpy(night_kit_cal.brands[0].name, "Club", 4);
    night_kit_add_person(NIGHT_KIT_PERSON_SAM, "Sam");
    night_kit_add_position(NIGHT_KIT_POS_BARMAN, "barman", 1500);
    night_kit_add_position(NIGHT_KIT_POS_HOST, "host", 1400);
}

venue_calendar_entry *night_kit_add_event(const night_kit_event_spec *spec) {
    venue_calendar_entry *entry = &night_kit_cal.events[night_kit_cal.n_events];
    memset(entry, 0, sizeof *entry);
    night_kit_event_id(entry->core.event_id, spec->number);
    entry->core.brand = 1;
    entry->core.kind = 1;
    entry->core.status = spec->status;
    entry->core.flags = spec->flags;
    entry->core.start_utc = night_kit_local(spec->start);
    entry->core.end_utc = night_kit_local(spec->end);
    memcpy(entry->name, spec->name, strlen(spec->name));
    entry->used = 1;
    night_kit_cal.n_events += 1;
    return entry;
}

void night_kit_drop_cal_event(uint32_t number) {
    uint8_t target[16];
    night_kit_event_id(target, number);
    for (uint32_t index = 0; index < night_kit_cal.n_events; index++) {
        if (memcmp(night_kit_cal.events[index].core.event_id, target, 16) == 0) {
            night_kit_cal.events[index].used = 0;
        }
    }
}

venue_calendar_content_entry *night_kit_add_content(uint32_t event_number) {
    venue_calendar_content_entry *entry = &night_kit_content.entries[night_kit_content.n_entries];
    memset(entry, 0, sizeof *entry);
    night_kit_event_id(entry->event_id, event_number);
    entry->used = 1;
    entry->has_content = 1;
    night_kit_content.n_entries += 1;
    return entry;
}

void night_kit_add_ticket(venue_calendar_content_entry *entry, const char *name, int64_t price, uint8_t couple) {
    calendar_ticket_row *ticket = &entry->tickets[entry->tickets_count];
    size_t length = strlen(name);
    if (length > 255u || length > sizeof ticket->name_en) return;
    entry->has_tickets = 1;
    memcpy(&ticket->en_len, &length, sizeof ticket->en_len);
    memcpy(ticket->name_en, name, length);
    ticket->price = price;
    ticket->per_couple = couple;
    entry->tickets_count += 1;
}

void night_kit_set_djs(venue_calendar_content_entry *entry, const char *djs) {
    size_t length = strlen(djs);
    if (length > 65535u || length > sizeof entry->djs) return;
    memcpy(&entry->djs_bytes, &length, sizeof entry->djs_bytes);
    memcpy(entry->djs, djs, length);
}

void night_kit_set_short(venue_calendar_content_entry *entry, const char *text) {
    size_t length = strlen(text);
    if (length > 65535u || length > sizeof entry->short_description_en) return;
    memcpy(&entry->short_description_en_bytes, &length, sizeof entry->short_description_en_bytes);
    memcpy(entry->short_description_en, text, length);
}

void night_kit_set_dress(venue_calendar_content_entry *entry, const char *text) {
    size_t length = strlen(text);
    if (length > 65535u || length > sizeof entry->dress_code) return;
    memcpy(&entry->dress_code_bytes, &length, sizeof entry->dress_code_bytes);
    memcpy(entry->dress_code, text, length);
}

void night_kit_add_position(uint8_t number, const char *name, int32_t pay_cents) {
    shifts_position *pos = &night_kit_roster.position[number - 1];
    pos->number = number;
    pos->pay_cents = pay_cents;
    memcpy(pos->name, name, strlen(name));
}

static shifts_entry *night_kit_find_roster_event(const uint8_t identity[16]) {
    for (uint32_t index = 0; index < night_kit_roster.n_events; index++) {
        if (memcmp(night_kit_roster.event[index].identity, identity, 16) == 0) {
            return &night_kit_roster.event[index];
        }
    }
    shifts_entry *entry = &night_kit_roster.event[night_kit_roster.n_events];
    memset(entry, 0, sizeof *entry);
    memcpy(entry->identity, identity, 16);
    entry->state = SHIFTS_ENTRY_OPEN;
    night_kit_roster.n_events += 1;
    return entry;
}

void night_kit_add_shift(const night_kit_shift_spec *spec) {
    uint8_t identity[16];
    night_kit_event_id(identity, spec->event_number);
    shifts_entry *entry = night_kit_find_roster_event(identity);
    shifts_row *row = &entry->row[entry->n_rows];
    row->position = spec->position;
    row->slot = spec->slot;
    row->flags = spec->flags;
    row->person = spec->person;
    row->pay_cents = SHIFTS_NO_PAY;
    entry->n_rows += 1;
}

bool night_kit_collect_cal(const char *date, const char *now, night_kit_buf *out) {
    calendar_view_night_read read = {
        .calendar = &night_kit_cal,
        .content = &night_kit_content,
        .scratch = &night_kit_cal_scratch,
        .now_utc = night_kit_local(now),
        .night = night_kit_day(date),
    };
    return calendar_view_night_collect(&read, out->place, sizeof out->place, &out->bytes);
}

bool night_kit_collect_shifts(uint32_t person, const char *date, const char *now, night_kit_buf *out) {
    view_shifts_mine_read read = {
        .roster = &night_kit_roster,
        .calendar = &night_kit_cal,
        .people = &night_kit_people,
        .scratch = &night_kit_shift_scratch,
        .now_utc = night_kit_local(now),
        .person = person,
        .rows = 40,
        .from_night = night_kit_day(date),
        .to_night = night_kit_day(date),
        .overlaps = &night_kit_overlaps,
    };
    return view_shifts_mine_collect(&read, out->place, sizeof out->place, &out->bytes);
}

bool night_kit_collect_shifts_open(uint32_t person, const char *now, night_kit_buf *out) {
    view_shifts_mine_read read = {
        .roster = &night_kit_roster,
        .calendar = &night_kit_cal,
        .people = &night_kit_people,
        .scratch = &night_kit_shift_scratch,
        .now_utc = night_kit_local(now),
        .person = person,
        .rows = 40,
        .from_night = 0,
        .to_night = 0,
        .overlaps = &night_kit_overlaps,
    };
    return view_shifts_mine_collect(&read, out->place, sizeof out->place, &out->bytes);
}

bool night_kit_run_join(const night_ask *ask, night_kit_buf *out) {
    return night_join(ask, out->place, sizeof out->place, &out->bytes);
}

static core_str_t night_kit_count_text(void *state, const night_cell_ask *ask) {
    uint64_t *counter = state;
    *counter += 1;
    return rows_data_text(ask->data, ask->place, ask->name, ask->digits);
}

bool night_kit_run_join_counted(const night_ask *ask, night_kit_buf *out, uint64_t *cells_read) {
    uint64_t count = 0;
    night_target target = {.place = out->place, .capacity = sizeof out->place, .bytes = &out->bytes};
    night_probe probe = {.read_text = night_kit_count_text, .state = &count};
    bool result = night_join_probed(ask, &target, &probe);
    if (cells_read != NULL) *cells_read = count;
    return result;
}

bool night_kit_open_cal(const night_kit_buf *buf, rows_data *data) {
    return rows_data_open(data, buf->place, buf->bytes, &calendar_view_night_table);
}

bool night_kit_open_shifts(const night_kit_buf *buf, rows_data *data) {
    return rows_data_open(data, buf->place, buf->bytes, &view_shifts_mine_table);
}

static core_str_t night_kit_shown(void *context, uint8_t kind, core_str_t text) {
    static char night_kit_shown_place[NIGHT_KIT_CLEAN_BYTES];
    (void)context;
    (void)kind;
    return pagelook_clean(night_kit_shown_place, sizeof night_kit_shown_place, text);
}

static bool night_kit_write_rows(const rows_data *data, json_writer_t *writer) {
    face_words plain = {.base_offset_s = VENUE_CALENDAR_UTC_OFFSET_S};
    rows_words words = {.place = night_kit_clean, .capacity = sizeof night_kit_clean, .shown = night_kit_shown,
                        .context = &plain, .broken = core_str_from_cstr("?"), .told = face_words_told};
    rows_place place = {0};
    bool written = true;
    json_w_begin_array(writer);
    while (written && rows_data_next(data, &place)) written = rows_data_write(data, place, &words, writer);
    json_w_end_array(writer);
    return written && json_w_ok(writer);
}

const char *night_kit_to_json(const night_kit_buf *buf) {
    rows_data data;
    core_buf_t out;
    json_writer_t writer;
    if (!rows_data_open(&data, buf->place, buf->bytes, &night_table)) return "not open";
    if (!core_buf_init(&out, night_kit_json, sizeof night_kit_json)) return "no buf";
    if (!json_w_init(&writer, &out)) return "no writer";
    if (!night_kit_write_rows(&data, &writer)) return "not written";
    night_kit_json[core_buf_str(&out).len] = 0;
    return night_kit_json;
}

static const char *night_kit_quoted_end(const char *place) {
    const char *end = place + 1;
    while (*end != 0 && *end != '"') {
        if (*end == '\\' && end[1] != 0) end++;
        end++;
    }
    return end;
}

static bool night_kit_is(char letter, const char *letters) {
    return letter != 0 && strchr(letters, letter) != NULL;
}

static const char *night_kit_member_end(const char *place) {
    uint32_t depth = 0;
    for (; *place != 0; place++) {
        if (*place == '"') place = night_kit_quoted_end(place);
        if (*place == 0) return place;
        if (depth == 0 && night_kit_is(*place, ",]}")) return place;
        if (night_kit_is(*place, "[{")) depth++;
        if (night_kit_is(*place, "]}")) depth--;
    }
    return place;
}

static bool night_kit_object_holds(const char *object, core_str_t member) {
    const char *place = object + 1;
    for (;;) {
        const char *end = night_kit_member_end(place);
        if (core_str_eq((core_str_t){place, (size_t)(end - place)}, member)) return true;
        if (*end != ',') return false;
        place = end + 1;
    }
}

static bool night_kit_object_has(const char *object, const char *part) {
    const char *place = part;
    for (;;) {
        const char *end = night_kit_member_end(place);
        if (!night_kit_object_holds(object, (core_str_t){place, (size_t)(end - place)})) return false;
        if (*end != ',') return true;
        place = end + 1;
    }
}

bool night_kit_row_has(const char *json, const char *part) {
    for (const char *object = strstr(json, "{\""); object != NULL; object = strstr(object + 1, "{\"")) {
        if (night_kit_object_has(object, part)) return true;
    }
    return false;
}

bool night_kit_json_has(const char *json, const char *part) {
    return strstr(json, part) != NULL || (part[0] == '"' && night_kit_row_has(json, part));
}

bool night_kit_check_sound(const night_kit_buf *buf) {
    rows_data data;
    rows_place found = {0};
    if (!rows_table_sound(&night_table) || !rows_table_facts(&night_table)) return false;
    if (!rows_data_open(&data, buf->place, buf->bytes, &night_table)) return false;
    return !rows_data_unnamed(&data, &found) && !rows_data_idless(&data, &found);
}

bool night_kit_bytes_contain(const night_kit_buf *buf, const char *needle) {
    size_t needle_len = strlen(needle);
    if (needle_len == 0 || buf->bytes < needle_len) return false;
    for (uint32_t offset = 0; offset + needle_len <= buf->bytes; offset++) {
        if (memcmp(buf->place + offset, needle, needle_len) == 0) return true;
    }
    return false;
}

bool night_kit_troubled(const char *json, const char *why) {
    char wanted[NIGHT_KIT_WHY_BYTES];
    core_buf_t out;
    if (!core_buf_init(&out, wanted, sizeof wanted - 1u)) return false;
    core_buf_put_str(&out, core_str_from_cstr("\"why\":\""));
    core_buf_put_str(&out, core_str_from_cstr(why));
    core_buf_put_char(&out, '"');
    wanted[core_buf_str(&out).len] = 0;
    return night_kit_json_has(json, wanted);
}

uint32_t night_kit_count(const char *json, const char *part) {
    uint32_t count = 0;
    for (const char *found = strstr(json, part); found != NULL; found = strstr(found + 1, part)) count++;
    return count;
}
