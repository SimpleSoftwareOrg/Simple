#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "tools/parity/case/case.h"

enum { WHY_BYTES = 1024, HEAD_BYTES = 32, LINE_BYTES = 5242880, SCRATCH_BYTES = 1048576, JOIN_BYTES = 1048576, SEED_COUNT = 7 };

static const char *const seeds[SEED_COUNT] = {
    "# invented\ncase people-basic\nat 1767225600\ninitialize\ntools/list token:reader@example.com\n"
    "call token:a@example.com people.list {}\ncapture P_ID \"person \" \":\"\ncall - list_people {\"person\":$P_ID}\n"
    "ticks 3\nanswer icash items.pull 200 bodies/items.json\nat +10\ncrash\ncall raw:garbage people.add {\"n\":\"$$ $5\"}\n",
    "case c\nat 1\ncall raw:\"a b\\\\\\\"\\n\\r\\t\\x00\\xFf\" x {}\ncall raw:\"\" x {}\n",
    "case c\nat 1\ninitialize\ncapture A \"\" x\ncapture B \"\\n\" \" \"\ncall - x {\"a\":$A,\"b\":$B}\n",
    "case c\nat 253402300799\nticks 1\n",
    "case c\nat 1\ncall - x {$A}\n",
    "case c\nat 1\nanswer s o 200 ../x\n",
    "case c\nat 1\ncrash\r\n",
};

static case_file fuzz_file;
static case_values values;
static char why_memory[WHY_BYTES];
static char line_memory[LINE_BYTES];
static char scratch_memory[SCRATCH_BYTES];
static char join_memory[JOIN_BYTES];
static bool seeded;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) {
        abort();
    }
}

static bool span_inside(case_span span) {
    return span.offset <= fuzz_file.text_len && span.len <= fuzz_file.text_len - span.offset;
}

static bool printable(core_str_t text) {
    for (size_t index = 0; index < text.len; index++) {
        unsigned char byte = (unsigned char)text.ptr[index];
        if ((byte < 0x20u && byte != '\n') || byte == 0x7Fu) {
            return false;
        }
    }
    return true;
}

static void check_spans(const case_step *step) {
    const case_span spans[] = {step->call.who,         step->call.family,      step->call.action,
                               step->call.tool,        step->call.arguments,   step->answer.service,
                               step->answer.operation, step->answer.body,      step->capture.before,
                               step->capture.after};
    require(step->call.credential <= CASE_AS_RAW && step->call.form <= CASE_FORM_OLD_TOOL);
    for (size_t index = 0; index < sizeof spans / sizeof spans[0]; index++) {
        require(span_inside(spans[index]));
    }
}

static void check_step(const case_step *step) {
    bool answer_ok = step->answer.status >= CASE_STATUS_MIN && step->answer.status <= CASE_STATUS_MAX;
    bool capture_ok = step->capture.slot < fuzz_file.capture_count && step->capture.after.len > 0;
    require(step->kind >= CASE_CALL && step->kind <= CASE_INITIALIZE && step->line >= 1u);
    require(step->time >= 0 && step->time <= CASE_TIME_MAX && step->ticks <= CASE_TICKS_MAX);
    require(step->kind != CASE_TICKS || step->ticks >= 1u);
    require(step->kind != CASE_ANSWER || answer_ok);
    require(step->kind != CASE_CAPTURE || capture_ok);
    check_spans(step);
}

static void run_step(uint32_t index, core_str_t reply, core_buf_t *lines) {
    const case_step *step = &fuzz_file.step[index];
    core_buf_t scratch;
    if (step->kind == CASE_CAPTURE) {
        bool taken = case_capture_take(&fuzz_file, index, reply, &values);
        uint32_t len = values.len[step->capture.slot];
        require(taken ? len >= 1u && len <= CASE_CAPTURE_VALUE_MAX : len == 0u);
        require(memchr(values.value[step->capture.slot], '\n', len) == NULL);
    }
    if (step->kind == CASE_CALL) {
        require(core_buf_init(&scratch, scratch_memory, sizeof scratch_memory));
        require(case_substitute(&fuzz_file, &values, step->call.arguments, &scratch) || core_buf_overflow(&scratch));
    }
    case_put_line(lines, index + 1u, (index & 1u) != 0, case_text(&fuzz_file, step->call.arguments));
}

static void check_line(uint32_t step, core_str_t line) {
    char head_memory[HEAD_BYTES];
    core_buf_t head;
    require(core_buf_init(&head, head_memory, sizeof head_memory));
    core_buf_put_u64(&head, step);
    core_buf_put_char(&head, ' ');
    core_buf_put_char(&head, ((step - 1u) & 1u) != 0 ? '1' : '0');
    core_buf_put_char(&head, ' ');
    require(core_str_starts_with(line, core_buf_str(&head)));
}

static void check_lines(core_str_t text) {
    core_str_t line = {NULL, 0};
    core_str_t rest = text;
    require(core_str_split_once(rest, core_str_from_cstr("\n"), &line, &rest));
    require(core_str_starts_with(line, core_str_from_cstr("case ")));
    for (uint32_t step = 1; step <= fuzz_file.step_count; step++) {
        core_str_t from = rest;
        require(core_str_split_once(from, core_str_from_cstr("\n"), &line, &rest));
        check_line(step, line);
    }
    require(rest.len == 0);
}

static void run_case(core_str_t bytes) {
    core_buf_t why;
    core_buf_t lines;
    require(core_buf_init(&why, why_memory, sizeof why_memory));
    if (case_read(&fuzz_file, bytes, &why) != CASE_OK) {
        require(fuzz_file.step_count == 0 && fuzz_file.text_len == 0 && core_buf_len(&why) > 0);
        require(printable(core_buf_str(&why)));
        return;
    }
    require(core_buf_len(&why) == 0 && fuzz_file.step_count >= 1u && fuzz_file.step_count <= CASE_STEPS);
    require(fuzz_file.text_len <= bytes.len && fuzz_file.capture_count <= CASE_CAPTURES);
    require(core_buf_init(&lines, line_memory, sizeof line_memory));
    case_values_clear(&values);
    case_put_head(&lines, case_text(&fuzz_file, fuzz_file.case_id));
    for (uint32_t index = 0; index < fuzz_file.step_count; index++) {
        check_step(&fuzz_file.step[index]);
        run_step(index, bytes, &lines);
    }
    require(!core_buf_overflow(&lines) && printable(core_buf_str(&lines)));
    check_lines(core_buf_str(&lines));
}

static void run_after_a_seed(core_str_t bytes) {
    core_str_t seed;
    if (bytes.len < 1u) {
        return;
    }
    seed = core_str_from_cstr(seeds[(unsigned char)bytes.ptr[0] % SEED_COUNT]);
    if (seed.len + bytes.len - 1u > JOIN_BYTES) {
        return;
    }
    memcpy(join_memory, seed.ptr, seed.len);
    memcpy(join_memory + seed.len, bytes.ptr + 1, bytes.len - 1u);
    run_case((core_str_t){join_memory, seed.len + bytes.len - 1u});
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    core_str_t bytes = {(const char *)data, size};
    if (!seeded) {
        for (size_t index = 0; index < SEED_COUNT; index++) {
            run_case(core_str_from_cstr(seeds[index]));
        }
        seeded = true;
    }
    run_case(bytes);
    run_after_a_seed(bytes);
    return 0;
}
