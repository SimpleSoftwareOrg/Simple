#include <string.h>

#include "systems/outside/icash/icash_lines/src/icash_lines_part.h"

enum { TOP_STATUS, TOP_DATA, TOP_KEYS };

static const char *const top_keys[TOP_KEYS] = {"status", "data"};

static void take_status(lines_run *run, jpull_kind_t kind) {
    core_str_t text;
    run->top_status = LINES_TOP_BAD;
    if (!icash_lines_scalar(&run->reader, kind, &text)) return;
    if (icash_lines_text_is(text, "0")) run->top_status = LINES_TOP_ZERO;
    if (icash_lines_text_is(text, "1")) run->top_status = LINES_TOP_ONE;
}

static bool top_member(lines_run *run, uint8_t key) {
    jpull_kind_t kind = icash_lines_reader_next(&run->reader);
    if (key == TOP_STATUS) take_status(run, kind);
    if (key == TOP_DATA && kind == JP_BEGIN_OBJ) {
        run->data_object = true;
        return icash_lines_receipt_object(run);
    }
    return icash_lines_reader_skip(&run->reader, kind);
}

static bool top_object(lines_run *run) {
    uint32_t seen = 0;
    if (icash_lines_reader_next(&run->reader) != JP_BEGIN_OBJ) return false;
    for (;;) {
        jpull_kind_t kind = icash_lines_reader_next(&run->reader);
        uint8_t key;
        if (kind == JP_END_OBJ) return icash_lines_reader_next(&run->reader) == JP_END;
        if (kind != JP_KEY) return false;
        key = icash_lines_key_index(&run->reader, top_keys, TOP_KEYS);
        if (key < TOP_KEYS && !icash_lines_take_key(&seen, key)) return false;
        if (!top_member(run, key)) return false;
    }
}

static icash_lines_rc verdict(const lines_run *run, bool parsed) {
    if (!parsed) return ICASH_LINES_BAD_ANSWER;
    if (run->top_status == LINES_TOP_ZERO) return ICASH_LINES_REFUSED;
    if (run->top_status != LINES_TOP_ONE || !run->data_object || run->bad) return ICASH_LINES_BAD_ANSWER;
    return ICASH_LINES_OK;
}

icash_lines_rc icash_lines_parse(const unsigned char *body, uint32_t bytes, icash_lines_receipt *receipt) {
    lines_run run;
    icash_lines_rc result;
    bool parsed;
    if (receipt == NULL) return ICASH_LINES_ARG;
    memset(receipt, 0, sizeof *receipt);
    if ((body == NULL && bytes > 0) || bytes > ICASH_LINES_BODY_MAX) return ICASH_LINES_ARG;
    memset(&run, 0, sizeof run);
    run.receipt = receipt;
    parsed = icash_lines_reader_open(&run.reader, body, bytes) && top_object(&run);
    result = verdict(&run, parsed);
    if (result != ICASH_LINES_OK) memset(receipt, 0, sizeof *receipt);
    return result;
}

uint8_t icash_lines_count(const icash_lines_receipt *receipt) {
    uint8_t held = 0;
    if (receipt == NULL) return 0;
    while (held < ICASH_LINES_MAX && held < receipt->count) held++;
    return held;
}
