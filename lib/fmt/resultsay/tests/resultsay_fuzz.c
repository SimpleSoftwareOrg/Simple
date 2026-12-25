#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/fmt/resultsay/resultsay.h"

enum {
    FUZZ_ROWS = 70,
    FUZZ_BYTES = RESULTSAY_BYTES + 1
};

typedef struct fuzz_reader {
    const uint8_t *data;
    size_t size;
    size_t place;
} fuzz_reader;

static testrows_row fuzz_errors[FUZZ_ROWS];
static testrows_row fuzz_reds[FUZZ_ROWS];
static testrows_row fuzz_greens[FUZZ_ROWS];
static core_str_t fuzz_files[FUZZ_ROWS];
static resultsay_running fuzz_running[FUZZ_ROWS];
static char fuzz_out[FUZZ_BYTES];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void fuzz_require(bool holds) {
    if (!holds) {
        abort();
    }
}

static uint8_t fuzz_byte(fuzz_reader *reader) {
    if (reader->place >= reader->size) {
        return 0;
    }
    return reader->data[reader->place++];
}

static uint32_t fuzz_count(fuzz_reader *reader) {
    uint8_t value = fuzz_byte(reader);
    return (value & 7u) == 7u ? FUZZ_ROWS : (uint32_t)(value & 7u);
}

static core_str_t fuzz_text(fuzz_reader *reader) {
    size_t length = fuzz_byte(reader);
    const char *start = reader->size == 0u ? "" : (const char *)(reader->data + reader->place);
    if (reader->place >= reader->size) {
        return (core_str_t){NULL, 0};
    }
    if (length > reader->size - reader->place) {
        length = reader->size - reader->place;
    }
    reader->place += length;
    return (core_str_t){start, length};
}

static void fuzz_fill_rows(fuzz_reader *reader, testrows_row *rows, uint32_t count) {
    for (uint32_t index = 0; index < count; index++) {
        memset(&rows[index], 0, sizeof rows[index]);
        rows[index].status = (testrows_status)(fuzz_byte(reader) % 10u);
        rows[index].target = fuzz_text(reader);
        rows[index].name = fuzz_text(reader);
        rows[index].file = fuzz_text(reader);
        rows[index].text = fuzz_text(reader);
        rows[index].line = fuzz_byte(reader);
        rows[index].column = fuzz_byte(reader);
    }
}

static bool fuzz_starts_any(core_str_t line, const char *const *words, size_t count) {
    for (size_t index = 0; index < count; index++) {
        if (core_str_starts_with(line, core_str_from_cstr(words[index]))) {
            return true;
        }
    }
    return false;
}

static void fuzz_check_bytes(core_str_t out) {
    fuzz_require(out.len > 0u && out.len <= RESULTSAY_BYTES);
    fuzz_require(out.ptr[out.len - 1u] == '\n');
    for (size_t index = 0; index < out.len; index++) {
        unsigned char byte = (unsigned char)out.ptr[index];
        fuzz_require(byte == '\n' || (byte >= 0x20u && byte <= 0x7eu));
    }
}

static const char *const fuzz_heads[] = {
    "GREEN edit ",
    "RED edit ",
    "NOT PROVEN edit ",
    "MACHINE FAULT edit ",
    "NOT ON THE LATEST edit ",
    "RED BEFORE YOU edit ",
    "NO LONGER COUNTS edit ",
};

static const char *const fuzz_starts[] = {
    "> ",
    "error at ",
    "fail ",
    "pass ",
    "crash ",
    "timeout ",
    "skip ",
    "not_run ",
    "left_out ",
    "unknown ",
    "red as before: ",
    "changed on the latest: ",
    "to go on: ws move",
    "green again ",
    "still runs: ",
    "not covered: ",
    "left out: ",
};

static void fuzz_check_lines(core_str_t out, size_t max_quotes) {
    core_str_t rest = out;
    core_str_t line;
    size_t quotes = 0;
    fuzz_require(core_str_split_once(rest, core_str_from_cstr("\n"), &line, &rest));
    fuzz_require(line.len <= RESULTSAY_LINE_BYTES);
    fuzz_require(fuzz_starts_any(line, fuzz_heads, sizeof fuzz_heads / sizeof fuzz_heads[0]));
    while (rest.len != 0u) {
        fuzz_require(core_str_split_once(rest, core_str_from_cstr("\n"), &line, &rest));
        fuzz_require(line.len <= RESULTSAY_LINE_BYTES);
        fuzz_require(fuzz_starts_any(line, fuzz_starts, sizeof fuzz_starts / sizeof fuzz_starts[0]));
        if (core_str_starts_with(line, core_str_from_cstr("> "))) {
            quotes++;
        }
    }
    fuzz_require(quotes <= max_quotes);
}

static void fuzz_fill_extra(fuzz_reader *reader, resultsay_result *result) {
    for (uint32_t index = 0; index < result->file_count; index++) {
        fuzz_files[index] = fuzz_text(reader);
    }
    for (uint32_t index = 0; index < result->running_count; index++) {
        fuzz_running[index].what = fuzz_text(reader);
        fuzz_running[index].ends_in_ms = (uint64_t)fuzz_byte(reader) * 1000u + fuzz_byte(reader);
        fuzz_running[index].end_known = (fuzz_byte(reader) & 1u) != 0u;
    }
    result->files = fuzz_files;
    result->running = fuzz_running;
    result->not_covered = fuzz_text(reader);
}

static void fuzz_build(fuzz_reader *reader, resultsay_result *result) {
    memset(result, 0, sizeof *result);
    result->judged.verdict = (buildask_verdict)(fuzz_byte(reader) % 4u + 1u);
    result->where = (resultsay_where)(fuzz_byte(reader) % 5u + 1u);
    result->engine_class = (fuzz_byte(reader) & 1u) != 0u ? BUILDASK_QUICK : BUILDASK_JUDGE;
    result->judged.reason = (buildask_reason)(fuzz_byte(reader) % BUILDASK_REASONS);
    result->errors = (resultsay_list){fuzz_errors, fuzz_count(reader)};
    result->reds = (resultsay_list){fuzz_reds, fuzz_count(reader)};
    result->greens = (resultsay_list){fuzz_greens, fuzz_count(reader)};
    result->file_count = fuzz_count(reader);
    result->running_count = fuzz_count(reader);
    result->still_red = fuzz_byte(reader);
    result->edit = fuzz_byte(reader);
    result->edit_now = fuzz_byte(reader);
    result->version = fuzz_byte(reader);
    result->latest = fuzz_byte(reader);
    fuzz_fill_rows(reader, fuzz_errors, result->errors.count);
    fuzz_fill_rows(reader, fuzz_reds, result->reds.count);
    fuzz_fill_rows(reader, fuzz_greens, result->greens.count);
    fuzz_fill_extra(reader, result);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    fuzz_reader reader = {data, size, 0};
    resultsay_result result;
    core_buf_t into;
    core_str_t out;
    fuzz_build(&reader, &result);
    fuzz_require(core_buf_init(&into, fuzz_out, sizeof fuzz_out));
    fuzz_require(resultsay_write(&into, &result));
    out = core_buf_str(&into);
    fuzz_check_bytes(out);
    fuzz_check_lines(out, (size_t)result.errors.count + result.reds.count);
    return 0;
}
