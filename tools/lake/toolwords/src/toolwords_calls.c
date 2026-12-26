#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/mod/worktree/catalog/worktree_read.h"
#include "tools/lake/toolwords/src/toolwords_internal.h"

static bool find_call(const toolwords *words, uint64_t number, uint32_t *found) {
    uint32_t index;
    for (index = 0; index < words->count; index++) {
        if (words->calls[index].call != number) continue;
        *found = index;
        return true;
    }
    return false;
}

static void drop_call(toolwords *words, uint32_t index) {
    uint32_t after = words->count - index - 1;
    if (after > 0) memmove(&words->calls[index], &words->calls[index + 1], (size_t)after * sizeof words->calls[0]);
    words->count--;
}

static void store_call(toolwords *words, const rawfile_record *record, const worktree_called *called) {
    worktree_texts texts;
    ev_bytes text;
    toolwords_call *call = &words->calls[words->count];
    (void)worktree_texts_read(&worktree_called_entry, record->payload, record->head.len, &texts);
    text = texts.parts[WORKTREE_CALLED_TEXT];
    memset(call, 0, sizeof *call);
    call->call = record->head.seq;
    call->workspace = called->workspace;
    call->time_us = record->head.time_us;
    call->began_known = worktree_call_began(called, record->head.time_us, &call->began_us);
    call->is_short = worktree_command_is_cut(called);
    (void)toolwords_kind(&words->scan, (core_str_t){(const char *)text.bytes, text.len}, call->kind, &call->kind_length);
    words->count++;
}

void toolwords_take_called(toolwords *words, const rawfile_record *record) {
    worktree_called called;
    if (!ev_time_known(&record->head) || record->head.time_us < 0) {
        words->counts.without_time++;
        return;
    }
    if (words->count == TOOLWORDS_OPEN) {
        words->result = TOOLWORDS_TOO_MANY;
        return;
    }
    memcpy(&called, record->payload, sizeof called);
    store_call(words, record, &called);
}

void toolwords_take_answered(toolwords *words, const rawfile_record *record) {
    worktree_answered answered;
    uint32_t index = 0;
    memcpy(&answered, record->payload, sizeof answered);
    if (!find_call(words, answered.call, &index)) {
        words->counts.lone_answers++;
        return;
    }
    if (words->calls[index].workspace != answered.workspace) {
        words->result = TOOLWORDS_FOREIGN;
        return;
    }
    if (toolwords_write_row(words, &words->calls[index], &answered)) drop_call(words, index);
}

void toolwords_write_open(toolwords *words) {
    uint32_t index;
    for (index = 0; index < words->count; index++) {
        if (!toolwords_write_row(words, &words->calls[index], NULL)) return;
        words->counts.open++;
    }
}
