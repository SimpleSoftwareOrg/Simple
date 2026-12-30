#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/view/rows/rows.h"
#include "systems/front/notify/notify_ask/tests/notify_ask_bench.h"
#include "systems/front/notify/notify_view/notify_view.h"
#include "systems/front/shared/front_people/front_people.h"

enum {
    NT_DONE_ERR_ASK_ROWS = 13,
    NT_DONE_ERR_ALERTS_ROWS = 2,
    NT_DONE_ERR_REPLY_MAX = 2048,
    NT_DONE_ERR_OUTS_MAX = 4,
    NT_DONE_ERR_ARGS_MAX = 256,
    NT_DONE_ERR_NOTE_ROOM = 2
};

enum nt_done_err_kind {
    NT_DONE_ERR_NORMAL = 0,
    NT_DONE_ERR_BAD_TAIL = 1,
    NT_DONE_ERR_NO_SCRATCH = 2,
    NT_DONE_ERR_NO_LIST = 3,
    NT_DONE_ERR_NOTE_161 = 4,
    NT_DONE_ERR_PERSON_ZERO = 5,
    NT_DONE_ERR_NOTES_FULL = 6
};

typedef struct nt_done_err_row {
    const char *label;
    const char *args;
    const char *expected;
    uint32_t setup;
} nt_done_err_row;

typedef struct nt_done_err_sink {
    uint16_t kinds[NT_DONE_ERR_OUTS_MAX];
    uint32_t lengths[NT_DONE_ERR_OUTS_MAX];
    unsigned char bytes[NT_DONE_ERR_OUTS_MAX][NT_DONE_ERR_REPLY_MAX];
    uint32_t reserves;
    uint32_t commits;
} nt_done_err_sink;

typedef struct nt_done_err_snap {
    alerts_list list;
    front_people_people people;
} nt_done_err_snap;

static const char nt_done_err_audit_selectors[] = "";

static const nt_done_err_row nt_done_err_ask_rows[NT_DONE_ERR_ASK_ROWS] = {
    {.label = "bad_json", .args = "{", .expected = "notifications are not available.\n",
     .setup = NT_DONE_ERR_NORMAL},
    {.label = "non_object", .args = "[]", .expected = "notifications are not available.\n",
     .setup = NT_DONE_ERR_NORMAL},
    {.label = "tail_mismatch", .args = "{}", .expected = "notifications are not available.\n",
     .setup = NT_DONE_ERR_BAD_TAIL},
    {.label = "scratch_missing", .args = "{\"notification_id\":1}",
     .expected = "notifications are not available.\n", .setup = NT_DONE_ERR_NO_SCRATCH},
    {.label = "unknown_arg", .args = "{\"notification_id\":1,\"extra\":1}",
     .expected = "unknown argument: extra.\n", .setup = NT_DONE_ERR_NORMAL},
    {.label = "missing_id", .args = "{}", .expected = "notification_id: required.\n",
     .setup = NT_DONE_ERR_NORMAL},
    {.label = "id_zero", .args = "{\"notification_id\":0}",
     .expected = "notification_id: give a whole number from 1 to 2048.\n", .setup = NT_DONE_ERR_NORMAL},
    {.label = "id_over_2048", .args = "{\"notification_id\":2049}",
     .expected = "notification_id: give a whole number from 1 to 2048.\n", .setup = NT_DONE_ERR_NORMAL},
    {.label = "id_not_found", .args = "{\"notification_id\":2}",
     .expected = "notification_id: no notification 2.\n", .setup = NT_DONE_ERR_NORMAL},
    {.label = "note_empty", .args = "{\"notification_id\":1,\"note\":\"\"}",
     .expected = "note: give 1 to 160 bytes of text without line breaks.\n", .setup = NT_DONE_ERR_NORMAL},
    {.label = "note_over_160", .args = "",
     .expected = "note: give 1 to 160 bytes of text without line breaks.\n", .setup = NT_DONE_ERR_NOTE_161},
    {.label = "note_line_break", .args = "{\"notification_id\":1,\"note\":\"a\\nb\"}",
     .expected = "note: give 1 to 160 bytes of text without line breaks.\n", .setup = NT_DONE_ERR_NORMAL},
    {.label = "list_missing", .args = "{\"notification_id\":1}",
     .expected = "notifications are not available.\n", .setup = NT_DONE_ERR_NO_LIST},
};

static const nt_done_err_row nt_done_err_alerts_rows[NT_DONE_ERR_ALERTS_ROWS] = {
    {.label = "person_zero", .args = "{\"notification_id\":1}",
     .expected = "Refused: the change is not valid (reason 1); nothing changed.\n",
     .setup = NT_DONE_ERR_PERSON_ZERO},
    {.label = "notes_full", .args = "{\"notification_id\":1,\"note\":\"abcd\"}",
     .expected = "Refused: there is no room left for notes (2 bytes free); mark it done without a note or with a "
                 "shorter one. Nothing changed.\n",
     .setup = NT_DONE_ERR_NOTES_FULL},
};

static nt_done_err_snap nt_done_err_before;
static front_people_people nt_done_err_people;
static nt_done_err_sink nt_done_err_alerts_sink;
static nt_done_err_sink nt_done_err_view_sink;
static bench_sink nt_done_err_ask_sink;
static char nt_done_err_args[NT_DONE_ERR_ARGS_MAX];
static char nt_done_err_rendered[ROWS_TEXT_MAX + 1];

static unsigned char *nt_done_err_reserve(ev_out *out, uint16_t kind, uint32_t length) {
    nt_done_err_sink *sink = out->host;
    uint32_t slot = sink->reserves;
    sink->reserves += 1u;
    if (slot >= NT_DONE_ERR_OUTS_MAX || length > NT_DONE_ERR_REPLY_MAX) return NULL;
    sink->kinds[slot] = kind;
    sink->lengths[slot] = length;
    memset(sink->bytes[slot], 0, length);
    return sink->bytes[slot];
}

static void nt_done_err_commit(ev_out *out) {
    nt_done_err_sink *sink = out->host;
    sink->commits += 1u;
}

static void *nt_done_err_no_scratch(ev_out *out, uint32_t *bytes) {
    (void)out;
    *bytes = 0u;
    return NULL;
}

static void nt_done_err_setup_base(ctest_t *test, uint32_t setup) {
    CHECK(test, notify_ask_bench_open());
    CHECK(test, ask_bench_raise_many(1u));
    memset(&nt_done_err_people, 0, sizeof nt_done_err_people);
    if (setup == NT_DONE_ERR_NOTES_FULL) {
        ask_bench_list()->note_used = ALERTS_NOTE_POOL - NT_DONE_ERR_NOTE_ROOM;
    }
    nt_done_err_before.list = *ask_bench_list();
    nt_done_err_before.people = nt_done_err_people;
}

static void nt_done_err_build_note_161(void) {
    size_t head = strlen("{\"notification_id\":1,\"note\":\"");
    memcpy(nt_done_err_args, "{\"notification_id\":1,\"note\":\"", head);
    memset(nt_done_err_args + head, 'a', 161u);
    memcpy(nt_done_err_args + head + 161u, "\"}", 3u);
}

static void nt_done_err_check_exact_same(ctest_t *test) {
    CHECK_EQ_U64(test, strlen(nt_done_err_audit_selectors), 0u);
    CHECK(test, memcmp(ask_bench_list(), &nt_done_err_before.list, sizeof nt_done_err_before.list) == 0);
    CHECK(test, memcmp(&nt_done_err_people, &nt_done_err_before.people, sizeof nt_done_err_before.people) == 0);
}

static void nt_done_err_check_only_refused_counter(ctest_t *test) {
    static alerts_list expected;
    expected = nt_done_err_before.list;
    if (expected.n_refused < UINT32_MAX) expected.n_refused += 1u;
    CHECK(test, memcmp(ask_bench_list(), &expected, sizeof expected) == 0);
    CHECK(test, memcmp(&nt_done_err_people, &nt_done_err_before.people, sizeof nt_done_err_before.people) == 0);
}

static void nt_done_err_run_view_with(ctest_t *test, const unsigned char *answered_bytes, uint32_t answered_len,
                                      const char *expected) {
    static const uint16_t indices[2] = {0u, 1u};
    ev_view_read reads[2] = {
        {.state = ask_bench_list(), .bytes = sizeof(alerts_list)},
        {.state = &nt_done_err_people, .bytes = sizeof nt_done_err_people},
    };
    ev_view view = {.reads = reads, .slots = indices, .read_count = 2u, .slot_count = 2u,
                    .tail = answered_bytes + NOTIFY_ANSWERED_BYTES,
                    .tail_bytes = answered_len - NOTIFY_ANSWERED_BYTES, .system = BENCH_SYSTEM};
    ev_out out = {.reserve = nt_done_err_reserve, .commit = nt_done_err_commit,
                  .scratch = nt_done_err_no_scratch, .host = &nt_done_err_view_sink};
    ev_head head = {.kind = NOTIFY_ANSWERED, .len = answered_len, .seq = 2u,
                    .time_us = (int64_t)BENCH_NOW_S * 1000000};
    call_reply fixed;
    core_buf_t buffer;
    memset(&nt_done_err_view_sink, 0, sizeof nt_done_err_view_sink);
    notify_view_module.handlers[0].handle(&view, &head, answered_bytes, &out);
    CHECK_EQ_U64(test, nt_done_err_view_sink.reserves, 1u);
    CHECK_EQ_U64(test, nt_done_err_view_sink.commits, 1u);
    CHECK_EQ_U64(test, nt_done_err_view_sink.kinds[0], MCP_CALL_REPLY);
    memcpy(&fixed, nt_done_err_view_sink.bytes[0], sizeof fixed);
    CHECK_EQ_U64(test, fixed.is_error, 1u);
    CHECK(test, core_buf_init(&buffer, nt_done_err_rendered, ROWS_TEXT_MAX + 1u));
    CHECK_EQ_I64(test, rows_render(nt_done_err_view_sink.bytes[0] + CALL_REPLY_BYTES, fixed.bytes, &buffer),
                 ROWS_RENDERED);
    nt_done_err_rendered[core_buf_str(&buffer).len] = '\0';
    CHECK_EQ_STR(test, nt_done_err_rendered, expected);
}

static void nt_done_err_run_view_no_list(ctest_t *test, const unsigned char *answered_bytes, uint32_t answered_len,
                                         const char *expected) {
    static const uint16_t indices[2] = {0u, 1u};
    ev_view_read reads[2] = {
        {.state = NULL, .bytes = 0u},
        {.state = &nt_done_err_people, .bytes = sizeof nt_done_err_people},
    };
    ev_view view = {.reads = reads, .slots = indices, .read_count = 2u, .slot_count = 2u,
                    .tail = answered_bytes + NOTIFY_ANSWERED_BYTES,
                    .tail_bytes = answered_len - NOTIFY_ANSWERED_BYTES, .system = BENCH_SYSTEM};
    ev_out out = {.reserve = nt_done_err_reserve, .commit = nt_done_err_commit,
                  .scratch = nt_done_err_no_scratch, .host = &nt_done_err_view_sink};
    ev_head head = {.kind = NOTIFY_ANSWERED, .len = answered_len, .seq = 2u,
                    .time_us = (int64_t)BENCH_NOW_S * 1000000};
    call_reply fixed;
    core_buf_t buffer;
    memset(&nt_done_err_view_sink, 0, sizeof nt_done_err_view_sink);
    notify_view_module.handlers[0].handle(&view, &head, answered_bytes, &out);
    CHECK_EQ_U64(test, nt_done_err_view_sink.reserves, 1u);
    CHECK_EQ_U64(test, nt_done_err_view_sink.commits, 1u);
    CHECK_EQ_U64(test, nt_done_err_view_sink.kinds[0], MCP_CALL_REPLY);
    memcpy(&fixed, nt_done_err_view_sink.bytes[0], sizeof fixed);
    CHECK_EQ_U64(test, fixed.is_error, 1u);
    CHECK(test, core_buf_init(&buffer, nt_done_err_rendered, ROWS_TEXT_MAX + 1u));
    CHECK_EQ_I64(test, rows_render(nt_done_err_view_sink.bytes[0] + CALL_REPLY_BYTES, fixed.bytes, &buffer),
                 ROWS_RENDERED);
    nt_done_err_rendered[core_buf_str(&buffer).len] = '\0';
    CHECK_EQ_STR(test, nt_done_err_rendered, expected);
}

static void nt_done_err_run_alerts(ctest_t *test, const unsigned char *mark_bytes, uint32_t mark_len) {
    static const uint16_t indices[1] = {0u};
    ev_view_read reads[1] = {{.state = ask_bench_list(), .bytes = sizeof(alerts_list)}};
    ev_view view = {.reads = reads, .slots = indices, .read_count = 1u, .slot_count = 1u,
                    .tail = mark_bytes + NOTIFY_MARK_DONE_BYTES,
                    .tail_bytes = mark_len - NOTIFY_MARK_DONE_BYTES, .system = BENCH_SYSTEM};
    ev_out out = {.reserve = nt_done_err_reserve, .commit = nt_done_err_commit,
                  .scratch = nt_done_err_no_scratch, .host = &nt_done_err_alerts_sink};
    ev_head head = {.kind = NOTIFY_MARK_DONE, .len = mark_len, .seq = 2u,
                    .time_us = (int64_t)BENCH_NOW_S * 1000000};
    memset(&nt_done_err_alerts_sink, 0, sizeof nt_done_err_alerts_sink);
    alerts_module.handlers[1].handle(&view, &head, mark_bytes, &out);
    CHECK_EQ_U64(test, nt_done_err_alerts_sink.reserves, 2u);
    CHECK_EQ_U64(test, nt_done_err_alerts_sink.commits, 2u);
    CHECK_EQ_U64(test, nt_done_err_alerts_sink.kinds[0], NOTIFY_REFUSED);
    CHECK_EQ_U64(test, nt_done_err_alerts_sink.kinds[1], NOTIFY_ANSWERED);
    CHECK(test, notify_ask_bench_fold(NOTIFY_REFUSED, nt_done_err_alerts_sink.bytes[0],
                                      nt_done_err_alerts_sink.lengths[0],
                                      (int64_t)BENCH_NOW_S * 1000000));
}

static void nt_done_err_run_ask_row(ctest_t *test, const nt_done_err_row *row) {
    const char *args = row->args;
    bench_scene scene;
    call_request call;
    nt_done_err_setup_base(test, row->setup);
    if (row->setup == NT_DONE_ERR_NOTE_161) {
        nt_done_err_build_note_161();
        args = nt_done_err_args;
    }
    scene = ask_bench_scene(args);
    if (row->setup == NT_DONE_ERR_NO_SCRATCH) scene.scratch_bytes = 0u;
    if (row->setup == NT_DONE_ERR_NO_LIST) scene.without_list = true;
    call = notify_ask_bench_call(NOTIFY_ASK_MARK,
                                 row->setup == NT_DONE_ERR_BAD_TAIL ? scene.tail_bytes + 1u : scene.tail_bytes);
    ask_bench_run(&scene, &call, &nt_done_err_ask_sink);
    CHECK_EQ_U64(test, nt_done_err_ask_sink.commits, 1u);
    CHECK_EQ_U64(test, nt_done_err_ask_sink.invalid, 0u);
    CHECK_EQ_U64(test, nt_done_err_ask_sink.kinds[0], NOTIFY_ANSWERED);
    nt_done_err_run_view_with(test, nt_done_err_ask_sink.bytes[0], nt_done_err_ask_sink.lengths[0], row->expected);
    nt_done_err_check_exact_same(test);
}

static void nt_done_err_run_alerts_row(ctest_t *test, const nt_done_err_row *row) {
    bench_scene scene;
    call_request call;
    nt_done_err_setup_base(test, row->setup);
    scene = ask_bench_scene(row->args);
    call = notify_ask_bench_call(NOTIFY_ASK_MARK, scene.tail_bytes);
    if (row->setup == NT_DONE_ERR_PERSON_ZERO) call.ticket.person = 0u;
    ask_bench_run(&scene, &call, &nt_done_err_ask_sink);
    CHECK_EQ_U64(test, nt_done_err_ask_sink.commits, 1u);
    CHECK_EQ_U64(test, nt_done_err_ask_sink.invalid, 0u);
    CHECK_EQ_U64(test, nt_done_err_ask_sink.kinds[0], NOTIFY_MARK_DONE);
    nt_done_err_run_alerts(test, nt_done_err_ask_sink.bytes[0], nt_done_err_ask_sink.lengths[0]);
    nt_done_err_run_view_with(test, nt_done_err_alerts_sink.bytes[1], nt_done_err_alerts_sink.lengths[1],
                              row->expected);
    nt_done_err_check_only_refused_counter(test);
}

static void t_notifications_mark_done_ask_errors_change_nothing(ctest_t *test) {
    for (uint32_t index = 0; index < NT_DONE_ERR_ASK_ROWS; index++) {
        nt_done_err_run_ask_row(test, &nt_done_err_ask_rows[index]);
    }
}

static void t_notifications_mark_done_alerts_errors_change_nothing(ctest_t *test) {
    for (uint32_t index = 0; index < NT_DONE_ERR_ALERTS_ROWS; index++) {
        nt_done_err_run_alerts_row(test, &nt_done_err_alerts_rows[index]);
    }
}

static void t_notifications_mark_done_direct_alerts_refusals(ctest_t *test) {
    notify_mark_done bad_note = {.call = notify_ask_bench_call(NOTIFY_ASK_MARK, 2u),
                                 .notification = 1u, .note_bytes = 161u};
    notify_mark_done missing = {.call = notify_ask_bench_call(NOTIFY_ASK_MARK, 2u),
                                .notification = 99u, .note_bytes = 0u};
    unsigned char raw[NOTIFY_MARK_DONE_BYTES];
    nt_done_err_setup_base(test, NT_DONE_ERR_NORMAL);
    memcpy(raw, &bad_note, sizeof bad_note);
    nt_done_err_run_alerts(test, raw, sizeof raw);
    nt_done_err_run_view_with(test, nt_done_err_alerts_sink.bytes[1], nt_done_err_alerts_sink.lengths[1],
                              "Refused: the change is not valid (reason 1); nothing changed.\n");
    nt_done_err_check_only_refused_counter(test);
    nt_done_err_setup_base(test, NT_DONE_ERR_NORMAL);
    memcpy(raw, &missing, sizeof missing);
    nt_done_err_run_alerts(test, raw, sizeof raw);
    nt_done_err_run_view_with(test, nt_done_err_alerts_sink.bytes[1], nt_done_err_alerts_sink.lengths[1],
                              "Refused: the change is not valid (reason 2); nothing changed.\n");
    nt_done_err_check_only_refused_counter(test);
}

static void t_notifications_mark_done_view_broken_plans(ctest_t *test) {
    unsigned char raw[NOTIFY_ANSWERED_BYTES + 1u];
    notify_answered answer = {.call = notify_ask_bench_call(NOTIFY_ASK_MARK, 2u), .notification = 1u,
                              .outcome = NOTIFY_OUTCOME_REFUSED, .reason = 0u, .text_bytes = 0u};
    nt_done_err_setup_base(test, NT_DONE_ERR_NORMAL);
    memset(raw, 0, sizeof raw);
    memcpy(raw, &answer, sizeof answer);
    nt_done_err_run_view_with(test, raw, NOTIFY_ANSWERED_BYTES,
                              "Not marked: the change could not be recorded.\n");
    nt_done_err_run_view_no_list(test, raw, NOTIFY_ANSWERED_BYTES,
                                 "notifications are not available.\n");
    answer.text_bytes = 5u;
    memcpy(raw, &answer, sizeof answer);
    nt_done_err_run_view_with(test, raw, NOTIFY_ANSWERED_BYTES,
                              "Not marked: the change could not be recorded.\n");
    answer.text_bytes = 0u;
    answer.outcome = NOTIFY_OUTCOME_CHANGED;
    answer.notification = 99u;
    memcpy(raw, &answer, sizeof answer);
    nt_done_err_run_view_with(test, raw, NOTIFY_ANSWERED_BYTES,
                              "Not marked: the change could not be recorded.\n");
    answer.notification = 1u;
    answer.outcome = NOTIFY_OUTCOME_READ;
    memcpy(raw, &answer, sizeof answer);
    nt_done_err_run_view_with(test, raw, NOTIFY_ANSWERED_BYTES,
                              "Not marked: the change could not be recorded.\n");
    nt_done_err_check_exact_same(test);
}

CTEST_SUITE("notifications_mark_done_errors_change_nothing",
            {"ask_errors_change_nothing", t_notifications_mark_done_ask_errors_change_nothing},
            {"alerts_errors_change_nothing", t_notifications_mark_done_alerts_errors_change_nothing},
            {"direct_alerts_refusals", t_notifications_mark_done_direct_alerts_refusals},
            {"view_broken_plans", t_notifications_mark_done_view_broken_plans})
