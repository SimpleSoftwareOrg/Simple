#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/fmt/wsframe/tests/wsframe_kit.h"
#include "lib/fmt/wsframe/wsframe.h"

enum {
    WSFRAME_FUZZ_STREAM_MAX = 4096,
    WSFRAME_FUZZ_MESSAGE_MAX = 2048,
    WSFRAME_FUZZ_CONTROL_MAX = 16
};

typedef struct wsframe_fuzz_plan {
    const uint8_t *control;
    size_t control_count;
    const uint8_t *stream;
    size_t stream_len;
} wsframe_fuzz_plan;

typedef struct wsframe_fuzz_run {
    wsframe_reader *reader;
    uint8_t *message_buf;
    wsframe_kit_trace *trace;
    size_t consumed_total;
    size_t emitted_total;
    size_t last_event_consumed;
    wsframe_read_rc terminal_rc;
    uint16_t terminal_code;
    bool ended;
} wsframe_fuzz_run;

static wsframe_reader whole_reader;
static wsframe_reader piece_reader;
static uint8_t whole_message[WSFRAME_FUZZ_MESSAGE_MAX];
static uint8_t piece_message[WSFRAME_FUZZ_MESSAGE_MAX];
static wsframe_kit_trace whole_trace;
static wsframe_kit_trace piece_trace;
static bool fuzz_seeded;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require_holds(bool holds) {
    if (!holds) {
        abort();
    }
}

static bool range_inside(const uint8_t *base, size_t base_len, const uint8_t *ptr, size_t len) {
    if (ptr == NULL) {
        return len == 0u;
    }
    if (base == NULL || ptr < base || ptr > base + base_len) {
        return false;
    }
    return len <= (size_t)(base + base_len - ptr);
}

static bool payload_inside(const wsframe_fuzz_run *run, const wsframe_event *event) {
    if (event->payload.len == 0u) {
        return event->payload.ptr == NULL;
    }
    if (event->kind == WSFRAME_EVENT_TEXT) {
        return range_inside(run->message_buf, WSFRAME_FUZZ_MESSAGE_MAX, event->payload.ptr, event->payload.len);
    }
    return range_inside((const uint8_t *)run->reader, sizeof *run->reader, event->payload.ptr, event->payload.len);
}

static void check_after_terminal(wsframe_fuzz_run *run) {
    static const uint8_t extra_bytes[] = {0x81u, 0x80u, 0u, 0u, 0u, 0u};
    wsframe_bytes extra = {extra_bytes, sizeof extra_bytes};
    wsframe_event event;
    wsframe_read_rc result = wsframe_read(run->reader, &extra, &event);
    require_holds(result == run->terminal_rc);
    require_holds(event.kind == WSFRAME_EVENT_NONE);
    require_holds(extra.ptr == extra_bytes && extra.len == sizeof extra_bytes);
    if (result == WSFRAME_READ_ERROR) {
        require_holds(event.close_code == run->terminal_code);
    }
}

static void handle_event(wsframe_fuzz_run *run, const wsframe_event *event) {
    require_holds(event->kind >= WSFRAME_EVENT_TEXT && event->kind <= WSFRAME_EVENT_CLOSE);
    require_holds(payload_inside(run, event));
    require_holds(run->consumed_total > run->last_event_consumed);
    run->last_event_consumed = run->consumed_total;
    require_holds(event->payload.len <= run->consumed_total - run->emitted_total);
    run->emitted_total += event->payload.len;
    wsframe_kit_record(run->trace, event);
    if (event->kind == WSFRAME_EVENT_CLOSE) {
        run->ended = true;
        run->terminal_rc = WSFRAME_READ_CLOSED;
        run->terminal_code = 0u;
        run->trace->last_rc = WSFRAME_READ_CLOSED;
    }
}

static void finish_terminal(wsframe_fuzz_run *run, wsframe_read_rc result, uint16_t close_code) {
    run->trace->last_rc = result;
    run->trace->close_code = close_code;
    run->ended = true;
    run->terminal_rc = result;
    run->terminal_code = close_code;
    check_after_terminal(run);
}

static void pump_piece(wsframe_fuzz_run *run, const uint8_t *start, size_t len) {
    wsframe_bytes piece = {len == 0u ? NULL : start, len};
    for (;;) {
        size_t before = piece.len;
        wsframe_event event;
        wsframe_read_rc result = wsframe_read(run->reader, &piece, &event);
        require_holds(range_inside(len == 0u ? NULL : start, len, piece.ptr, piece.len));
        run->consumed_total += before - piece.len;
        if (result == WSFRAME_READ_NEED_MORE) {
            require_holds(event.kind == WSFRAME_EVENT_NONE && piece.len == 0u);
            run->trace->last_rc = result;
            return;
        }
        if (result != WSFRAME_READ_EVENT) {
            finish_terminal(run, result, event.close_code);
            return;
        }
        require_holds(!run->ended);
        handle_event(run, &event);
        if (run->ended) {
            check_after_terminal(run);
            return;
        }
    }
}

static void start_run(wsframe_fuzz_run *run, wsframe_reader *reader, uint8_t *message_buf, wsframe_kit_trace *trace) {
    memset(run, 0, sizeof *run);
    memset(trace, 0, sizeof *trace);
    run->reader = reader;
    run->message_buf = message_buf;
    run->trace = trace;
    require_holds(wsframe_reader_init(reader, message_buf, WSFRAME_FUZZ_MESSAGE_MAX));
}

static void make_plan(const uint8_t *data, size_t size, wsframe_fuzz_plan *plan) {
    size_t control_count = 0u;
    size_t offset = 0u;
    if (size > 0u) {
        size_t available = (size - 1u) / 2u;
        control_count = (size_t)(data[0] % (WSFRAME_FUZZ_CONTROL_MAX + 1u));
        if (control_count > available) {
            control_count = available;
        }
        offset = 1u + 2u * control_count;
    }
    plan->control = data;
    plan->control_count = control_count;
    plan->stream = size == 0u ? NULL : data + offset;
    plan->stream_len = size - offset;
    if (plan->stream_len > WSFRAME_FUZZ_STREAM_MAX) {
        plan->stream_len = WSFRAME_FUZZ_STREAM_MAX;
    }
}

static size_t piece_len_at(const wsframe_fuzz_plan *plan, size_t index) {
    size_t low = plan->control[1u + 2u * index];
    size_t high = plan->control[2u + 2u * index];
    return low | (high << 8u);
}

static void run_pieces(wsframe_fuzz_run *run, const wsframe_fuzz_plan *plan) {
    size_t offset = 0u;
    for (size_t index = 0u; index < plan->control_count; index++) {
        size_t take = piece_len_at(plan, index);
        if (take > plan->stream_len - offset) {
            take = plan->stream_len - offset;
        }
        pump_piece(run, plan->stream == NULL ? NULL : plan->stream + offset, take);
        offset += take;
        if (run->ended) {
            return;
        }
    }
    pump_piece(run, plan->stream == NULL ? NULL : plan->stream + offset, plan->stream_len - offset);
}

static void check_input(const uint8_t *data, size_t size) {
    wsframe_fuzz_plan plan;
    wsframe_fuzz_run whole_run;
    wsframe_fuzz_run piece_run;
    make_plan(data, size, &plan);
    start_run(&whole_run, &whole_reader, whole_message, &whole_trace);
    pump_piece(&whole_run, plan.stream, plan.stream_len);
    start_run(&piece_run, &piece_reader, piece_message, &piece_trace);
    run_pieces(&piece_run, &plan);
    require_holds(!whole_trace.overflow && !piece_trace.overflow);
    require_holds(wsframe_kit_trace_equal(&whole_trace, &piece_trace));
    require_holds(whole_run.emitted_total <= plan.stream_len);
    require_holds(whole_run.terminal_rc == piece_run.terminal_rc);
    require_holds(whole_run.terminal_code == piece_run.terminal_code);
}

static void seed_samples(void) {
    static const uint8_t sample_text[] = {0x01u, 0x03u, 0x00u, 0x81u, 0x85u, 0x37u, 0xFAu, 0x21u, 0x3Du, 0x7Fu, 0x9Fu, 0x4Du, 0x51u, 0x58u};
    static const uint8_t sample_close[] = {0x02u, 0x02u, 0x00u, 0x01u, 0x00u, 0x88u, 0x82u, 0u, 0u, 0u, 0u, 0x03u, 0xE8u};
    static const uint8_t sample_big[] = {0x00u, 0x81u, 0xFEu, 0x20u, 0x00u};
    static const uint8_t sample_utf8[] = {0x01u, 0x04u, 0x00u, 0x81u, 0x82u, 0u, 0u, 0u, 0u, 0xC3u, 0x28u};
    check_input(sample_text, sizeof sample_text);
    check_input(sample_close, sizeof sample_close);
    check_input(sample_big, sizeof sample_big);
    check_input(sample_utf8, sizeof sample_utf8);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (!fuzz_seeded) {
        seed_samples();
        fuzz_seeded = true;
    }
    check_input(data, size);
    return 0;
}
