#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/venue/staff/ask_labour/src/ask_labour_glue.h"

static const char *const ask_labour_approve_names[] = {"month"};

static const args_keys ask_labour_approve_keys = {.names = ask_labour_approve_names, .count = 1,
                                                  .echo = ARGS_ECHO_QUESTION, .before = "unknown argument: ",
                                                  .after = "."};

static const char ask_labour_changed[] = "Not approved: the shifts changed while approving; call again.";
static const char ask_labour_full[] = "Refused: the schedule store is full (240 approvals, 8192 rows); nothing approved.";

_Static_assert(CONTRACTS_APPROVALS_CAP == 240 && CONTRACTS_ROWS_CAP == 8192, "the full text says 240 and 8192");

static bool ask_labour_rule_refusal(const ask_labour_run *run, const contracts_world *world, int32_t month) {
    staff_answered_records answered = {.outcome = STAFF_OUTCOME_REFUSED, .month_day = month};
    contracts_breaks breaks = contracts_breaks_of(world, month);
    if (breaks.findings == 0u) return false;
    answered.shifts = breaks.findings;
    answered.minutes = breaks.rules;
    ask_labour_records(run, &answered);
    return true;
}

static void ask_labour_no_planned(const ask_labour_run *run, int32_t month) {
    core_buf_t *text = ask_labour_failure(run);
    if (text == NULL) return;
    ask_labour_put(text, "Refused: ");
    ask_labour_put_month(text, month);
    ask_labour_put(text, " has no planned shift of a declared person; nothing approved.");
}

static bool ask_labour_rows_ready(const ask_labour_run *run, ask_labour_rows *rows) {
    rows->rows = core_arena_alloc(run->arena, sizeof(staff_schedule_row) * ASK_LABOUR_ROWS_CAP,
                                  _Alignof(staff_schedule_row));
    rows->view = core_arena_alloc(run->arena, sizeof(shifts_shift) * SHIFTS_PER_EVENT, _Alignof(shifts_shift));
    return rows->rows != NULL && rows->view != NULL;
}

enum { ROW_BYTES = sizeof(staff_schedule_row) };

static void ask_labour_send_approve(const ask_labour_run *run, int32_t month, const contracts_print *print,
                                    const ask_labour_rows *rows) {
    int32_t today = eutime_local_day(run->now_s, CONTRACTS_UTC_OFFSET_S);
    staff_approve request = {.call = *run->call, .hash = print->hash, .month_day = month, .shifts = print->shifts,
                             .minutes = print->minutes, .row_count = core_at_most_u16(rows->count, ASK_LABOUR_ROWS_CAP),
                             .late = today >= month ? 1u : 0u};
    uint32_t bytes = rows->count * ROW_BYTES;
    unsigned char *tail = ask_labour_emit_approve(run->out, &request, bytes);
    if (tail == NULL) return;
    if (bytes > 0u) memcpy(tail, rows->rows, bytes);
    ev_commit(run->out);
}

static void ask_labour_approve_month(const ask_labour_run *run, int32_t month) {
    contracts_world world = {.book = run->book, .reader = &run->state};
    contracts_print print = {.shifts = 0};
    ask_labour_rows rows = {.count = 0};
    if (ask_labour_rule_refusal(run, &world, month)) return;
    if (!contracts_fingerprint(&world, month, &print) || !ask_labour_rows_ready(run, &rows)) {
        ask_labour_broken(run);
        return;
    }
    if (print.shifts == 0u) ask_labour_no_planned(run, month);
    if (!args_failing(run->reader)) ask_labour_collect_rows(run, month, &rows);
    if (rows.full) {
        args_fail(run->reader, ask_labour_full);
    } else if (rows.count != print.shifts) {
        args_fail(run->reader, ask_labour_changed);
    }
    if (ask_labour_refused(run)) return;
    ask_labour_send_approve(run, month, &print, &rows);
}

void ask_labour_approve_schedule(const ask_labour_run *run) {
    int32_t month = 0;
    args_rc read;
    if (!ask_labour_begin(run, &ask_labour_approve_keys)) return;
    read = ask_labour_month(run, "month", true, &month);
    if (ask_labour_refused(run) || read != ARGS_GIVEN) return;
    ask_labour_approve_month(run, month);
}
