#include "systems/factory_work/task/task_keep/tests/task_bench.h"

#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/view/rows/rows.h"

enum {
    AREA_BYTES = 262144,
    JOURNAL_BYTES = 1048576,
    SENT_BYTES = CALL_REQUEST_BYTES + TASK_BENCH_ARGS_MAX,
    ASKED_ROOM = TASK_ASKED_BYTES + TASK_TEXT_MAX,
    SAID_BYTES = 32768
};

static const uint64_t BENCH_CONN_BASE = UINT64_C(0x1122334455667700);

static _Alignas(8) unsigned char area[AREA_BYTES];
static _Alignas(8) unsigned char journal[JOURNAL_BYTES];
static _Alignas(16) unsigned char scratch[sizeof(task_ask_scratch)];
static _Alignas(8) unsigned char sent[SENT_BYTES];
static _Alignas(8) unsigned char asked_room[ASKED_ROOM];
static char said_room[SAID_BYTES];
static task_keep_state keep_state;
static evtest_kit kit;

static const ev_instance instances[] = {
    {.module = &task_ask_module},
    {.module = &task_keep_module, .state = &keep_state, .state_bytes = sizeof keep_state},
};

static const ev_subsystem subsystem = {.name = "task", .catalog = &factory_task_catalog, .instances = instances,
                                       .instance_count = 2};

static const ev_kind_ref inputs[] = {{TASK_CALL_ASKED, &call_asked_entry}, {TASK_ASKED, &task_asked_entry}};

bool task_bench_open(void) {
    evtest_config config = {.system_name = "factory", .subsystem = &subsystem, .module = "task.keep", .area = area,
                            .area_bytes = sizeof area, .scratch = scratch, .scratch_bytes = sizeof scratch,
                            .system_number = 1};
    evtest_kit_config extra = {.journal = journal, .journal_bytes = sizeof journal, .step_bytes = AREA_BYTES,
                               .inputs = inputs, .input_count = sizeof inputs / sizeof inputs[0]};
    memset(&keep_state, 0, sizeof keep_state);
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

evtest *task_bench_get(void) {
    return &kit.bench;
}

uint64_t task_bench_conn(uint32_t which) {
    return BENCH_CONN_BASE + which;
}

evtest_rc task_bench_call_as(uint8_t caller, uint16_t tool, uint32_t which, core_str_t args) {
    call_request call = {.ticket = {.conn = task_bench_conn(which), .person = TASK_BENCH_PERSON, .tool = tool,
                                    .caller = caller},
                         .starts = 1, .address = {.system = 1, .slot = 1}, .args_bytes = 0};
    evtest_event event = {.kind = TASK_CALL_ASKED, .payload = sent, .time_us = TASK_BENCH_TIME, .stored = false};
    if (args.len > TASK_BENCH_ARGS_MAX) return EVTEST_ARG;
    call.args_bytes = args.len & UINT32_MAX;
    event.len = CALL_REQUEST_BYTES + call.args_bytes;
    memcpy(sent, &call, sizeof call);
    if (args.len > 0u) memcpy(sent + CALL_REQUEST_BYTES, args.ptr, args.len);
    return evtest_kit_step(&kit, &event);
}

evtest_rc task_bench_call(uint16_t tool, uint32_t which, core_str_t args) {
    return task_bench_call_as(CALL_CALLER_PERSON, tool, which, args);
}

evtest_rc task_bench_asked(const task_asked *asked, core_str_t tail) {
    evtest_event event = {.kind = TASK_ASKED, .payload = asked_room, .time_us = TASK_BENCH_TIME, .stored = false};
    if (tail.len > TASK_TEXT_MAX) return EVTEST_ARG;
    event.len = (TASK_ASKED_BYTES + tail.len) & UINT32_MAX;
    memcpy(asked_room, asked, sizeof *asked);
    if (tail.len > 0u) memcpy(asked_room + TASK_ASKED_BYTES, tail.ptr, tail.len);
    return evtest_kit_step(&kit, &event);
}

evtest_rc task_bench_preset(const task_book *book) {
    return evtest_kit_preset(&kit, "task.book", book, sizeof *book);
}

evtest_rc task_bench_refold(void) {
    return evtest_kit_refold(&kit);
}

const task_book *task_bench_book(void) {
    uint32_t bytes = 0;
    const task_book *book = evtest_state(&kit.bench, "task.book", &bytes);
    return bytes == sizeof *book ? book : NULL;
}

bool task_bench_output(uint16_t kind, uint32_t nth, ev_head *head, const unsigned char **payload) {
    uint32_t seen = 0;
    for (uint32_t index = 0; index < evtest_output_count(&kit.bench); index++) {
        if (!evtest_output(&kit.bench, index, head, payload) || head->kind != kind) continue;
        if (seen == nth) return true;
        seen++;
    }
    return false;
}

uint32_t task_bench_count(uint16_t kind) {
    ev_head head;
    const unsigned char *payload = NULL;
    uint32_t count = 0;
    while (task_bench_output(kind, count, &head, &payload)) count++;
    return count;
}

bool task_bench_says(uint64_t conn, uint8_t is_error, const char *text) {
    ev_head head;
    const unsigned char *payload = NULL;
    call_reply fixed;
    core_buf_t said;
    if (!task_bench_output(TASK_CALL_REPLY, 0, &head, &payload) || head.len < CALL_REPLY_BYTES) return false;
    memcpy(&fixed, payload, sizeof fixed);
    if (fixed.conn != conn || fixed.is_error != is_error) return false;
    if (!core_buf_init(&said, said_room, sizeof said_room)) return false;
    if (rows_render(payload + CALL_REPLY_BYTES, head.len - CALL_REPLY_BYTES, &said) != ROWS_RENDERED) return false;
    return core_str_eq(core_buf_str(&said), core_str_from_cstr(text));
}
