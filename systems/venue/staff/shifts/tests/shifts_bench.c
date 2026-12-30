#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "systems/venue/staff/shifts/src/shifts_glue.h"

#include "lib/sim/testfit/testfit.h"
#include "rt/require.h"
#include "systems/venue/staff/shifts/src/shifts_glue.h"
#include "systems/venue/staff/shifts/tests/shifts_bench.h"

enum { AREA_BYTES = 65536, JOURNAL_BYTES = 4194304, SENT_BYTES = 512, EVENT_MARK = 0xE7, SERIES_MARK = 0x5E };

static _Alignas(8) unsigned char area[AREA_BYTES];
static _Alignas(8) unsigned char journal[JOURNAL_BYTES];
static _Alignas(8) unsigned char sent[SENT_BYTES];
static _Alignas(8) unsigned char expected[SENT_BYTES];
static shifts_state shifts_instance_state;
static venue_calendar_state calendar_state;
static venue_calendar_state calendar_image;
static evtest_kit kit;
static bool refusing;
static int64_t step_time_us;

static evtest_need bench_need(const evtest *bench, void *context, bool time_known) {
    const int64_t *step_time = context;
    clockwake_need need = shifts_need(&shifts_instance_state.roster, &calendar_state.calendar,
                                      time_known ? *step_time : INT64_MIN);
    evtest_need judged = {.seconds = need.seconds, .data_time = need.data_time};
    (void)bench;
    return judged;
}

static const uint16_t cross_kinds[] = {BENCH_CALENDAR_EVENT_SET, BENCH_CALENDAR_EVENT_SERIES_SET};

static const evtest_need_config need_config = {.need = bench_need, .context = &step_time_us,
                                               .wake_selector = "staff.roster",
                                               .wake_offset = offsetof(shifts_roster, wake_s),
                                               .tick_kind = STAFF_CLOCK_TICK, .wake_kind = STAFF_CLOCK_WAKE,
                                               .cross_kinds = cross_kinds,
                                               .cross_count = sizeof cross_kinds / sizeof cross_kinds[0]};

static const ev_entry *const foreign_entries[] = {&calendar_event_set_entry, &calendar_event_series_set_entry, &calendar_event_removed_entry};

static const ev_catalog foreign = {.name = "venue.foreign", .scope = EV_SCOPE_FOREIGN, .entries = foreign_entries,
                                   .entry_count = sizeof foreign_entries / sizeof foreign_entries[0]};

static void refuser_on_frozen(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    (void)view;
    (void)head;
    (void)payload;
    if (refusing) rigor_require(ev_reserve(out, STAFF_SHIFTS_PUT_POSITION, 8) == NULL);
}

static const ev_handler refuser_handlers[] = {
    {.kind = STAFF_SHIFTS_EVENT_FROZEN, .least = sizeof(staff_frozen), .entry = &staff_shifts_event_frozen_entry,
     .handle = refuser_on_frozen},
};

static const ev_module refuser_module = {.name = "staff.refuser", .handlers = refuser_handlers, .handler_count = 1};

static const ev_instance instances[] = {
    {.module = &shifts_module, .state = &shifts_instance_state, .state_bytes = sizeof shifts_instance_state},
    {.module = &refuser_module},
};

static const ev_selector calendar_selectors[] = {
    {.name = "venue.calendar", .offset = 0, .bytes = sizeof(venue_calendar_calendar)},
};

static const ev_module calendar_module = {.name = "venue.calendar", .selectors = calendar_selectors,
                                          .selector_count = 1, .state_bytes = sizeof(venue_calendar_state)};

static const ev_instance shared[] = {
    {.module = &calendar_module, .state = &calendar_state, .state_bytes = sizeof calendar_state},
};

static const ev_subsystem subsystem = {.name = "staff", .catalog = &staff_catalog, .instances = instances,
                                       .instance_count = 2};

static const ev_kind_ref inputs[] = {
    {STAFF_SHIFTS_PUT_POSITION, &staff_shifts_put_position_entry},
    {STAFF_SHIFTS_PUT_DEFAULTS, &staff_shifts_put_defaults_entry},
    {STAFF_CLOCK_TICK, &clock_tick_entry},
    {BENCH_CALENDAR_EVENT_SET, &calendar_event_set_entry},
    {BENCH_CALENDAR_EVENT_SERIES_SET, &calendar_event_series_set_entry},
};

bool shifts_bench_open(void) {
    evtest_config config = {.system_name = "venue", .subsystem = &subsystem, .foreign = &foreign,
                            .shared = shared, .shared_count = 1,
                            .module = "staff.shifts", .area = area, .area_bytes = sizeof area,
                            .system_number = BENCH_SYSTEM};
    evtest_kit_config extra = {.journal = journal, .journal_bytes = sizeof journal, .inputs = inputs,
                               .input_count = sizeof inputs / sizeof inputs[0], .need = &need_config};
    refusing = false;
    memset(&calendar_image, 0, sizeof calendar_image);
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

bool shifts_bench_reset(void) {
    static bool opened;
    if (!opened) {
        opened = shifts_bench_open();
        return opened;
    }
    refusing = false;
    kit.journal_used = 0;
    memset(&calendar_image, 0, sizeof calendar_image);
    return evtest_kit_refold(&kit) == EVTEST_OK;
}

evtest_kit *shifts_bench_kit(void) {
    return &kit;
}

const shifts_roster *bench_roster(void) {
    return &shifts_instance_state.roster;
}

shifts_roster *bench_roster_to_change(void) {
    return &shifts_instance_state.roster;
}

const venue_calendar_calendar *shifts_bench_calendar(void) {
    return &calendar_state.calendar;
}

shifts_reader shifts_bench_reader(void) {
    shifts_reader reader = {.roster = &shifts_instance_state.roster, .calendar = &calendar_state.calendar};
    return reader;
}

void bench_refusing(bool value) {
    refusing = value;
}

int64_t shifts_bench_seconds(int64_t seconds) {
    return seconds * 1000000;
}

static void numbered(uint8_t identity[STAFF_ID_BYTES], uint8_t mark, unsigned number) {
    memset(identity, 0, STAFF_ID_BYTES);
    identity[0] = mark;
    identity[14] = (number >> 8) & UINT8_MAX;
    identity[15] = number & UINT8_MAX;
}

void shifts_bench_id(uint8_t identity[STAFF_ID_BYTES], uint32_t number) {
    numbered(identity, EVENT_MARK, number);
}

void shifts_bench_series_id(uint8_t identity[STAFF_ID_BYTES], uint32_t number) {
    if (number == 0) {
        memset(identity, 0, STAFF_ID_BYTES);
        return;
    }
    numbered(identity, SERIES_MARK, number);
}

int64_t shifts_bench_start(uint32_t night) {
    return BENCH_NOW + (int64_t)night * BENCH_DAY;
}

static void shifts_fold_events(shifts_roster *roster, const ev_head *head, const unsigned char *raw) {
    if (head->kind == STAFF_SHIFTS_EVENT_FROZEN) {
        staff_frozen event;
        memcpy(&event, raw, sizeof event);
        shifts_roster_on_event_frozen(roster, head, &event);
    } else if (head->kind == STAFF_SHIFTS_REJECTED) {
        staff_shift_refusal event;
        memcpy(&event, raw, sizeof event);
        shifts_roster_on_rejected(roster, head, &event);
    } else if (head->kind == SHIFTS_SLOT_EVENT_SET) {
        calendar_event_set event;
        memcpy(&event, raw, sizeof event);
        shifts_roster_on_event_set(roster, head, &event);
    } else if (head->kind == SHIFTS_SLOT_EVENT_REMOVED) {
        calendar_drop_event event;
        memcpy(&event, raw, sizeof event);
        shifts_roster_on_event_removed(roster, head, &event);
    }
}

static void shifts_fold_rows(shifts_roster *roster, const ev_head *head, const unsigned char *raw) {
    if (head->kind == STAFF_SHIFTS_ROW_SET) {
        staff_shift_row event;
        memcpy(&event, raw, sizeof event);
        shifts_roster_on_row_set(roster, head, &event);
    } else if (head->kind == STAFF_SHIFTS_ROW_DROPPED) {
        staff_row_drop event;
        memcpy(&event, raw, sizeof event);
        shifts_roster_on_row_dropped(roster, head, &event);
    } else if (head->kind == STAFF_SHIFTS_NOTE_SET) {
        staff_note event;
        uint32_t fixed = sizeof event;
        memcpy(&event, raw, fixed);
        shifts_roster_on_note_set(roster, head, &event, (ev_bytes){raw + fixed, head->len - fixed, 0});
    } else {
        shifts_fold_events(roster, head, raw);
    }
}

static void shifts_fold_meta(shifts_roster *roster, const ev_head *head, const unsigned char *raw) {
    if (head->kind == STAFF_SHIFTS_POSITION_SET) {
        staff_position event;
        memcpy(&event, raw, sizeof event);
        shifts_roster_on_position_set(roster, head, &event);
    } else if (head->kind == STAFF_SHIFTS_DEFAULTS_SET) {
        staff_defaults event;
        uint32_t fixed = sizeof event;
        memcpy(&event, raw, fixed);
        shifts_roster_on_defaults_set(roster, head, &event, (ev_bytes){raw + fixed, head->len - fixed, 0});
    } else {
        shifts_fold_rows(roster, head, raw);
    }
}

void shifts_bench_fold_into(shifts_roster *roster, uint16_t kind, const void *payload, uint32_t bytes) {
    ev_head head = {.len = bytes, .kind = kind, .seq = 1, .time_us = shifts_bench_seconds(BENCH_NOW)};
    const unsigned char *raw = payload;
    if (kind == EV_KIND_STARTED) {
        ev_started event;
        memcpy(&event, raw, sizeof event);
        shifts_roster_on_started(roster, &head, &event);
    } else if (kind == STAFF_CLOCK_TICK) {
        clock_tick event;
        memcpy(&event, raw, sizeof event);
        shifts_roster_on_clock_tick(roster, &head, &event);
    } else if (kind == STAFF_CLOCK_WAKE) {
        clock_wake event;
        memcpy(&event, raw, sizeof event);
        shifts_roster_on_clock_wake(roster, &head, &event);
    } else {
        shifts_fold_meta(roster, &head, raw);
    }
}

bool shifts_bench_fold_at(uint16_t kind, const void *payload, uint32_t bytes, int64_t time_us) {
    evtest_event event = {.kind = kind, .len = bytes, .payload = payload, .time_us = time_us, .stored = true};
    return evtest_kit_fold(&kit, &event) == EVTEST_OK;
}

bool shifts_bench_fold(uint16_t kind, const void *payload, uint32_t bytes) {
    return shifts_bench_fold_at(kind, payload, bytes, shifts_bench_seconds(BENCH_NOW));
}

bool bench_position(uint8_t number, const char *name, int32_t pay_cents) {
    staff_position fact = {.position = number, .pay_cents = pay_cents};
    memcpy(fact.name, name, strlen(name) < sizeof fact.name ? strlen(name) : sizeof fact.name);
    return shifts_bench_fold(STAFF_SHIFTS_POSITION_SET, &fact, sizeof fact);
}

bool bench_positions(void) {
    return bench_position(BENCH_BARMAN, "barman", 7000) && bench_position(BENCH_HOST, "host", 6500) &&
           bench_position(BENCH_DOOR, "door", 6000) && bench_position(BENCH_DJ, "dj", SHIFTS_NO_PAY);
}

bool bench_defaults(uint32_t series, const shifts_line *lines, uint32_t count, int64_t since_s) {
    staff_defaults fact = {.line_count = testfit_u16(count)};
    uint32_t tail_bytes = testfit_u32(count * sizeof lines[0]);
    memset(sent, 0, sizeof sent);
    shifts_bench_series_id(fact.series, series);
    memcpy(sent, &fact, sizeof fact);
    if (tail_bytes > 0) memcpy(sent + sizeof fact, lines, tail_bytes);
    return shifts_bench_fold_at(STAFF_SHIFTS_DEFAULTS_SET, sent, testfit_u32(sizeof fact) + tail_bytes, shifts_bench_seconds(since_s));
}

staff_shift_row bench_row_fact(uint32_t event, shifts_place place, uint8_t flags, uint32_t person) {
    staff_shift_row row = {.position = place.position, .slot = place.slot, .flags = flags, .person = person,
                           .pay_cents = SHIFTS_NO_PAY};
    shifts_bench_id(row.event, event);
    return row;
}

bool bench_fold_row(const staff_shift_row *row) {
    return shifts_bench_fold(STAFF_SHIFTS_ROW_SET, row, sizeof *row);
}

bool bench_row(uint32_t event, shifts_place place, uint8_t flags, uint32_t person) {
    staff_shift_row row = bench_row_fact(event, place, flags, person);
    return bench_fold_row(&row);
}

bool bench_drop_row(uint32_t event, uint8_t position, uint8_t slot) {
    staff_row_drop drop = {.position = position, .slot = slot};
    shifts_bench_id(drop.event, event);
    return shifts_bench_fold(STAFF_SHIFTS_ROW_DROPPED, &drop, sizeof drop);
}

bool bench_note(uint32_t event, uint8_t position, uint8_t slot, const char *text) {
    staff_note note = {.position = position, .slot = slot, .note_bytes = testfit_u16(strlen(text))};
    shifts_bench_id(note.event, event);
    memset(sent, 0, sizeof sent);
    memcpy(sent, &note, sizeof note);
    memcpy(sent + sizeof note, text, note.note_bytes);
    return shifts_bench_fold(STAFF_SHIFTS_NOTE_SET, sent, testfit_u32(sizeof note) + note.note_bytes);
}

bool bench_frozen(uint32_t event, uint32_t series, int64_t start, int64_t end) {
    staff_frozen fact = {.start_utc = start, .end_utc = end};
    shifts_bench_id(fact.event, event);
    shifts_bench_series_id(fact.series, series);
    return shifts_bench_fold(STAFF_SHIFTS_EVENT_FROZEN, &fact, sizeof fact);
}

static venue_calendar_entry *calendar_slot(unsigned number) {
    uint8_t identity[STAFF_ID_BYTES];
    venue_calendar_calendar *image = &calendar_image.calendar;
    shifts_bench_id(identity, number);
    for (unsigned index = 0; index < VENUE_CALENDAR_EVENTS_CAP; index++) {
        if (image->events[index].used != 0 && memcmp(image->events[index].core.event_id, identity, sizeof identity) == 0) {
            return &image->events[index];
        }
    }
    for (unsigned index = 0; index < VENUE_CALENDAR_EVENTS_CAP; index++) {
        if (image->events[index].used == 0) return &image->events[index];
    }
    return NULL;
}

static bool place_event(unsigned number, int64_t start, int64_t end, uint8_t brand) {
    venue_calendar_entry *entry = calendar_slot(number);
    if (entry == NULL) return false;
    if (entry->used == 0) calendar_image.calendar.n_events++;
    entry->used = 1;
    entry->core.start_utc = start;
    entry->core.end_utc = end;
    entry->core.brand = brand;
    entry->core.status = 1;
    entry->core.kind = 1;
    shifts_bench_id(entry->core.event_id, number);
    return true;
}

bool bench_event(uint32_t number, int64_t start, int64_t end) {
    return place_event(number, start, end, 1);
}

bool shifts_bench_draft(uint32_t number) {
    return place_event(number, 0, 0, 0);
}

bool bench_series(uint32_t number) {
    venue_calendar_calendar *image = &calendar_image.calendar;
    for (unsigned index = 0; index < VENUE_CALENDAR_SERIES_CAP; index++) {
        if (image->series[index].series_id[0] != 0) continue;
        shifts_bench_series_id(image->series[index].series_id, number);
        memcpy(image->series[index].name, "Velvet Nights", 13);
        image->n_series++;
        return true;
    }
    return false;
}

bool bench_link(uint32_t event, uint32_t series) {
    venue_calendar_entry *entry = calendar_slot(event);
    if (entry == NULL || entry->used == 0) return false;
    shifts_bench_series_id(entry->series, series);
    return true;
}

bool bench_drop_event(uint32_t number) {
    venue_calendar_entry *entry = calendar_slot(number);
    if (entry == NULL || entry->used == 0) return false;
    memset(entry, 0, sizeof *entry);
    calendar_image.calendar.n_events--;
    return true;
}

bool bench_commit_calendar(void) {
    return evtest_kit_preset(&kit, "venue.calendar", &calendar_image.calendar, sizeof calendar_image.calendar) ==
           EVTEST_OK;
}

bool shifts_bench_scene(void) {
    shifts_line lines[2] = {{BENCH_BARMAN, 2, -60, 60}, {BENCH_HOST, 1, -30, 0}};
    if (!shifts_bench_open() || !bench_positions() || !bench_series(3)) return false;
    if (!bench_defaults(3, lines, 2, BENCH_NOW)) return false;
    if (!bench_event(1, shifts_bench_start(1), shifts_bench_start(1) + 7 * BENCH_HOUR) || !bench_link(1, 3)) return false;
    return bench_event(2, shifts_bench_start(2), shifts_bench_start(2) + 4 * BENCH_HOUR) && bench_commit_calendar();
}

call_request shifts_bench_call(uint16_t tool) {
    call_request call = {.starts = 1, .address = {.system = BENCH_SYSTEM, .slot = BENCH_SLOT}};
    call.ticket = (call_ticket){.conn = 0x1122334455667788u, .person = BENCH_PERSON, .tool = tool,
                                .caller = CALL_CALLER_PERSON};
    return call;
}

evtest_rc shifts_bench_send(uint16_t kind, const bench_payload *payload) {
    evtest_event event = {.kind = kind, .len = payload->fixed_bytes + payload->tail_bytes, .payload = sent,
                          .time_us = shifts_bench_seconds(BENCH_NOW), .stored = true};
    if (payload->fixed_bytes + payload->tail_bytes > sizeof sent) return EVTEST_ARG;
    step_time_us = event.time_us;
    memset(sent, 0, sizeof sent);
    memcpy(sent, payload->fixed, payload->fixed_bytes);
    if (payload->tail_bytes > 0) memcpy(sent + payload->fixed_bytes, payload->tail, payload->tail_bytes);
    return evtest_kit_step(&kit, &event);
}

evtest_rc bench_put_position(uint8_t number, const char *name, int32_t pay_cents, bool step) {
    staff_put_position request = {.call = shifts_bench_call(STAFF_TOOL_SET_POSITION), .position = number,
                                  .pay_cents = pay_cents};
    memcpy(request.name, name, strlen(name) < sizeof request.name ? strlen(name) : sizeof request.name);
    if (step) return shifts_bench_send(STAFF_SHIFTS_PUT_POSITION, &(bench_payload){&request, sizeof request, NULL, 0});
    memset(sent, 0, sizeof sent);
    memcpy(sent, &request, sizeof request);
    evtest_event event = {.kind = STAFF_SHIFTS_PUT_POSITION, .len = sizeof request, .payload = sent,
                          .time_us = shifts_bench_seconds(BENCH_NOW), .stored = true};
    return evtest_kit_deliver(&kit, &event);
}

evtest_rc bench_put_defaults(uint32_t series, const shifts_line *lines, uint32_t count, bool step) {
    staff_put_defaults request = {.call = shifts_bench_call(STAFF_TOOL_SET_DEFAULT_SHIFTS), .line_count = testfit_u16(count)};
    uint32_t tail_bytes = testfit_u32(count * sizeof lines[0]);
    shifts_bench_series_id(request.series, series);
    if (step) return shifts_bench_send(STAFF_SHIFTS_PUT_DEFAULTS, &(bench_payload){&request, sizeof request, lines, tail_bytes});
    memset(sent, 0, sizeof sent);
    memcpy(sent, &request, sizeof request);
    if (tail_bytes > 0) memcpy(sent + sizeof request, lines, tail_bytes);
    evtest_event event = {.kind = STAFF_SHIFTS_PUT_DEFAULTS, .len = testfit_u32(sizeof request) + tail_bytes,
                          .payload = sent, .time_us = shifts_bench_seconds(BENCH_NOW), .stored = true};
    return evtest_kit_deliver(&kit, &event);
}

evtest_rc shifts_bench_step(const evtest_event *event) {
    step_time_us = event->time_us;
    return evtest_kit_step(&kit, event);
}

evtest_rc shifts_bench_start_at(int64_t time_us) {
    step_time_us = time_us;
    return evtest_kit_start(&kit, 1, time_us);
}

evtest_rc shifts_bench_calendar_moved(uint32_t event, int64_t start) {
    calendar_event_set fact = {.start_utc = start, .end_utc = start + BENCH_HOUR, .brand = 1};
    evtest_event record = {.kind = BENCH_CALENDAR_EVENT_SET, .len = sizeof fact, .payload = &fact,
                           .time_us = shifts_bench_seconds(BENCH_NOW), .stored = false};
    shifts_bench_id(fact.event_id, event);
    return shifts_bench_step(&record);
}

evtest_rc shifts_bench_calendar_linked(uint32_t event, uint32_t series) {
    calendar_put_event_series fact;
    evtest_event record = {.kind = BENCH_CALENDAR_EVENT_SERIES_SET, .len = sizeof fact, .payload = &fact,
                           .time_us = shifts_bench_seconds(BENCH_NOW), .stored = false};
    shifts_bench_id(fact.event_id, event);
    shifts_bench_series_id(fact.series_id, series);
    return shifts_bench_step(&record);
}

evtest_rc bench_tick_us(int64_t time_us) {
    clock_tick tick = {.missed = 0};
    evtest_event event = {.kind = STAFF_CLOCK_TICK, .len = sizeof tick, .payload = &tick, .time_us = time_us,
                          .stored = true};
    step_time_us = time_us;
    return evtest_kit_step(&kit, &event);
}

evtest_rc shifts_bench_tick(int64_t seconds) {
    return bench_tick_us(shifts_bench_seconds(seconds));
}

uint32_t shifts_bench_count(void) {
    return evtest_output_count(&kit.bench);
}

uint16_t shifts_bench_kind(uint32_t index) {
    ev_head head;
    const unsigned char *payload = NULL;
    return evtest_output(&kit.bench, index, &head, &payload) ? head.kind : EV_NO_KIND;
}

static bool matches(uint32_t index, uint16_t kind, const void *fixed, uint32_t fixed_bytes) {
    evtest_expect want = {.kind = kind, .len = fixed_bytes, .payload = expected};
    if (fixed_bytes > sizeof expected) return false;
    memset(expected, 0, sizeof expected);
    memcpy(expected, fixed, fixed_bytes);
    return evtest_output_is(&kit.bench, index, &want);
}

bool bench_is_position_set(uint32_t index, uint8_t number, const char *name, int32_t pay_cents) {
    staff_position fact = {.position = number, .pay_cents = pay_cents};
    memcpy(fact.name, name, strlen(name) < sizeof fact.name ? strlen(name) : sizeof fact.name);
    return matches(index, STAFF_SHIFTS_POSITION_SET, &fact, sizeof fact);
}

bool bench_is_defaults_set(uint32_t index, uint32_t series, const shifts_line *lines, uint32_t count) {
    staff_defaults fact = {.line_count = testfit_u16(count)};
    uint32_t tail_bytes = testfit_u32(count * sizeof lines[0]);
    memset(sent, 0, sizeof sent);
    shifts_bench_series_id(fact.series, series);
    memcpy(sent, &fact, sizeof fact);
    if (tail_bytes > 0) memcpy(sent + sizeof fact, lines, tail_bytes);
    return matches(index, STAFF_SHIFTS_DEFAULTS_SET, sent, testfit_u32(sizeof fact) + tail_bytes);
}

bool bench_is_rejected(uint32_t index, uint8_t command, uint8_t reason) {
    ev_head head;
    const unsigned char *payload = NULL;
    staff_shift_refusal refusal;
    if (!evtest_output(&kit.bench, index, &head, &payload) || head.kind != STAFF_SHIFTS_REJECTED) return false;
    memcpy(&refusal, payload, sizeof refusal);
    return refusal.command == command && refusal.reason == reason;
}

bool bench_is_answered(uint32_t index, const bench_answer *answer) {
    staff_answered_shifts fact = {.call = shifts_bench_call(answer->tool), .outcome = answer->outcome,
                                  .reason = answer->reason, .position = answer->position,
                                  .holder = answer->holder};
    shifts_bench_series_id(fact.series, answer->series);
    return matches(index, STAFF_ANSWERED_SHIFTS, &fact, sizeof fact);
}

bool bench_is_frozen(uint32_t index, uint32_t event, uint32_t series, int64_t start) {
    ev_head head;
    const unsigned char *payload = NULL;
    staff_frozen fact;
    uint8_t identity[STAFF_ID_BYTES];
    uint8_t series_identity[STAFF_ID_BYTES];
    if (!evtest_output(&kit.bench, index, &head, &payload) || head.kind != STAFF_SHIFTS_EVENT_FROZEN) return false;
    memcpy(&fact, payload, sizeof fact);
    shifts_bench_id(identity, event);
    shifts_bench_series_id(series_identity, series);
    return memcmp(fact.event, identity, sizeof identity) == 0 && memcmp(fact.series, series_identity, sizeof identity) == 0 &&
           fact.start_utc == start;
}

const shifts_entry *shifts_bench_entry(uint32_t event) {
    uint8_t identity[STAFF_ID_BYTES];
    shifts_bench_id(identity, event);
    return shifts_entry_of(bench_roster(), identity);
}

bool bench_event_of(uint32_t event, shifts_event *found) {
    uint8_t identity[STAFF_ID_BYTES];
    shifts_reader reader = shifts_bench_reader();
    shifts_bench_id(identity, event);
    return shifts_event_of(&reader, identity, found);
}

size_t shifts_bench_view(uint32_t event, shifts_shift *shifts, size_t cap) {
    shifts_event found;
    if (!bench_event_of(event, &found)) return 0;
    return shifts_view(bench_roster(), &found, shifts, cap);
}

uint32_t shifts_bench_code(const shifts_shift *shift) {
    return shift->position * 1000u + shift->slot * 10u + shift->source;
}
