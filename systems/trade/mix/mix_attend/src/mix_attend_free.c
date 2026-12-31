#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/fmt/eutime/eutime.h"
#include "lib/view/argday/argday.h"
#include "lib/view/argtext/argtext.h"
#include "lib/view/words/words.h"
#include "systems/trade/mix/mix_attend/src/mix_attend_part.h"

enum { FREE_KEYS = 3, MICROS_PER_SECOND = 1000000 };

static const char *const free_names[FREE_KEYS] = {"date", "people", "reason"};

static const args_field date_field = {.name = "date", .missing = "date: required.", .wrong = "date: give a night as YYYY-MM-DD."};
static const args_field people_field = {.name = "people", .missing = "people: required.",
                                        .wrong = "people: give a whole number from 0 to 2000.", .low = 0,
                                        .high = MIX_FREE_PEOPLE_MAX};
static const args_field reason_field = {.name = "reason", .wrong = "reason: give at most 200 bytes of text.",
                                        .bad = "reason: give at most 200 bytes of text.", .low = 0,
                                        .high = MIX_FREE_REASON_MAX};

static void clear_free_scratch(mix_attend_scratch *scratch) {
    memset(scratch->reason, 0, sizeof scratch->reason);
    scratch->free_people = 0;
    scratch->free_before = 0;
    scratch->free_reason_bytes = 0;
    scratch->free_changed = 0;
}

static void read_people(args_reader *reader, mix_attend_scratch *scratch) {
    uint64_t number = 0;
    if (args_u64(reader, &people_field, &number) != ARGS_GIVEN) return;
    if (!core_narrow_u16(number, &scratch->free_people)) args_fail(reader, people_field.wrong);
}

static void read_reason(args_reader *reader, mix_attend_scratch *scratch) {
    core_str_t note = {NULL, 0};
    uint8_t length = 0;
    if (argtext_printable(reader, &reason_field, &note) != ARGS_GIVEN) return;
    if (!core_narrow_u8(note.len, &length) || length > MIX_FREE_REASON_MAX) {
        args_fail(reader, reason_field.wrong);
        return;
    }
    if (length > 0u) memcpy(scratch->reason, note.ptr, length);
    scratch->free_reason_bytes = length;
}

static void finish_free(mix_attend_run *run, int32_t night) {
    int32_t tonight = eutime_night(run->now_us / MICROS_PER_SECOND, MIX_SALES_UTC_OFFSET_S);
    if (night > tonight) {
        args_fail(run->reader, "date: must not be in the future.");
        return;
    }
    run->query.first = night;
    run->query.last = night;
    run->query.hour_given = 0;
    run->query.set_free = 1;
    run->scratch->free_before = mix_free_people_on(run->free_book, night);
    run->scratch->free_changed = run->scratch->free_before != run->scratch->free_people ? 1u : 0u;
    if (run->scratch->free_changed != 0u && !mix_free_has_room(run->free_book, night)) {
        args_fail(run->reader, "no more nights fit for free entrances; 512 are kept.");
    }
}

bool mix_attend_parse_free(mix_attend_run *run) {
    args_keys keys = {.names = free_names, .count = FREE_KEYS, .echo = ARGS_ECHO_QUESTION, .before = "unknown argument: ",
                      .after = "."};
    int32_t night = 0;
    clear_free_scratch(run->scratch);
    args_known(run->reader, &keys);
    if (args_failing(run->reader)) return false;
    if (argday_day_2000(run->reader, &date_field, &night) == ARGS_FAILED) return false;
    read_people(run->reader, run->scratch);
    read_reason(run->reader, run->scratch);
    if (args_failing(run->reader)) return false;
    finish_free(run, night);
    return !args_failing(run->reader);
}

static bool emit_free(const mix_attend_run *run, ev_out *out) {
    mix_free_set event = {.night = run->query.first, .people = run->scratch->free_people,
                          .reason_bytes = run->scratch->free_reason_bytes, .reserved = 0};
    unsigned char *tail = mix_attend_emit_free_set(out, &event, event.reason_bytes);
    if (tail == NULL) return false;
    if (event.reason_bytes > 0u) memcpy(tail, run->scratch->reason, event.reason_bytes);
    ev_commit(out);
    return true;
}

void mix_attend_set_free(mix_attend_run *run, ev_out *out) {
    rows_reply shown = {.fill = mix_attend_fill_free, .subject = run, .is_error = 0};
    if (!mix_attend_parse_free(run)) {
        mix_attend_fail(run->call, core_buf_str(run->reader->text), out);
        return;
    }
    if (run->scratch->free_changed != 0u && !emit_free(run, out)) {
        mix_attend_fail(run->call, core_str_from_cstr("the free entrances could not be kept."), out);
        return;
    }
    mix_attend_scan(run);
    mix_attend_reply(run->call, &shown, out);
}

static void put_free_change(rows *builder, const mix_attend_run *run) {
    const mix_attend_scratch *scratch = run->scratch;
    rows_begin(builder, MIX_ATTEND_SHAPE_LINE);
    rows_literal(builder, "Free entrances, night of ");
    words_put_date(builder, MIX_ATTEND_KEY_DAY, run->query.first);
    rows_literal(builder, ": was ");
    rows_unsigned(builder, MIX_ATTEND_KEY_COUNT, scratch->free_before);
    rows_literal(builder, scratch->free_changed == 0u ? ", still " : ", now ");
    rows_unsigned(builder, MIX_ATTEND_KEY_COUNT, scratch->free_people);
    rows_literal(builder, scratch->free_changed == 0u ? " (unchanged).\n" : ".\n");
}

void mix_attend_fill_free(rows *builder, const void *subject) {
    const mix_attend_run *run = subject;
    const mix_attend_scratch *scratch = run->scratch;
    put_free_change(builder, run);
    if (scratch->free_changed != 0u && scratch->free_reason_bytes > 0u) {
        rows_begin(builder, MIX_ATTEND_SHAPE_LINE);
        rows_literal(builder, "Reason: ");
        rows_text(builder, MIX_ATTEND_KEY_NAME, (core_str_t){.ptr = scratch->reason, .len = scratch->free_reason_bytes});
        rows_literal(builder, "\n");
    }
    rows_begin(builder, MIX_ATTEND_SHAPE_LINE);
    rows_literal(builder, "Attendance, night of ");
    words_put_date(builder, MIX_ATTEND_KEY_DAY, run->query.first);
    rows_literal(builder, ": ");
    mix_attend_put_visitors(builder, &scratch->totals.all);
    rows_literal(builder, "\n");
}
