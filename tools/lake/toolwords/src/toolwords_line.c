#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "tools/lake/toolwords/src/toolwords_internal.h"

static void put_signed(core_buf_t *line, int64_t value) {
    uint64_t magnitude;
    if (value < 0) {
        core_buf_put_char(line, '-');
        magnitude = (uint64_t)(-(value + 1)) + 1;
    } else {
        magnitude = (uint64_t)value;
    }
    core_buf_put_u64(line, magnitude);
}

static const char *place_name(uint8_t where) {
    if (where == WORKTREE_IN_OUR_WORDS) return "own";
    if (where == WORKTREE_IN_BOX) return "box";
    return "";
}

static const char *state_name(const worktree_answered *answered) {
    static const char *const names[] = {"", "ended", "stopped", "late", "refused", "gone"};
    if (answered == NULL) return "open";
    if (answered->end < sizeof names / sizeof names[0]) return names[answered->end];
    return "";
}

static void put_head(core_buf_t *line, const toolwords_call *call) {
    core_buf_put_u64(line, call->call);
    core_buf_put_char(line, '\t');
    core_buf_put_u64(line, call->workspace);
    core_buf_put_char(line, '\t');
    put_signed(line, call->time_us);
    core_buf_put_char(line, '\t');
    if (call->began_known) put_signed(line, call->began_us);
    core_buf_put_char(line, '\t');
    core_buf_put(line, call->kind, call->kind_length);
    core_buf_put_char(line, '\t');
}

static void put_tail(core_buf_t *line, const toolwords_call *call, const worktree_answered *answered) {
    if (answered != NULL) core_buf_put_str(line, core_str_from_cstr(place_name(answered->where)));
    core_buf_put_char(line, '\t');
    core_buf_put_str(line, core_str_from_cstr(state_name(answered)));
    core_buf_put_char(line, '\t');
    if (answered != NULL && answered->end == WORKTREE_CALL_ENDED) put_signed(line, answered->code);
    core_buf_put_char(line, '\t');
    if (answered != NULL && answered->milliseconds != UINT32_MAX) core_buf_put_u64(line, answered->milliseconds);
    core_buf_put_char(line, '\t');
    if (answered != NULL) core_buf_put_u64(line, answered->bytes);
    core_buf_put_char(line, '\t');
    core_buf_put_char(line, call->is_short ? '1' : '0');
    core_buf_put_char(line, '\n');
}

bool toolwords_write_row(toolwords *words, const toolwords_call *call, const worktree_answered *answered) {
    char text[TOOLWORDS_LINE_BYTES];
    core_buf_t line;
    core_buf_init(&line, text, sizeof text);
    put_head(&line, call);
    put_tail(&line, call, answered);
    if (core_buf_overflow(&line) || !words->args.write(words->args.context, core_buf_cstr(&line), core_buf_len(&line))) {
        words->result = TOOLWORDS_OUTPUT;
        return false;
    }
    words->counts.rows++;
    return true;
}
