#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/mod/worktree/catalog/worktree_read.h"
#include "lib/rt/evcat/evcat.h"
#include "tools/lake/toolwords/src/toolwords_internal.h"

static bool args_valid(const toolwords_args *args) {
    if (args == NULL || args->write == NULL || args->memory == NULL || args->name.len == 0) return false;
    if (args->system == 0 || args->called_kind == 0 || args->answered_kind == 0) return false;
    return args->called_kind != args->answered_kind && args->memory_bytes >= TOOLWORDS_MEMORY_BYTES;
}

static const ev_entry *entry_for(const toolwords *words, uint16_t kind) {
    if (kind == words->args.called_kind) return &worktree_called_entry;
    if (kind == words->args.answered_kind) return &worktree_answered_entry;
    return NULL;
}

static bool record_valid(const ev_entry *entry, const unsigned char *payload, uint32_t bytes) {
    if (evcat_layout(entry, payload, bytes) != EVCAT_VALID) return false;
    if (evcat_values(entry, payload, bytes) != EVCAT_VALID) return false;
    return worktree_record_holds(entry, payload, bytes);
}

static void handle_record(toolwords *words, const rawfile_record *record) {
    const ev_entry *entry = entry_for(words, record->head.kind);
    if (record->type != RAWFILE_EVENT || record->system != words->args.system || entry == NULL) return;
    if (!record_valid(entry, record->payload, record->head.len)) {
        words->result = TOOLWORDS_FOREIGN;
        return;
    }
    if (record->head.kind == words->args.called_kind) toolwords_take_called(words, record);
    else toolwords_take_answered(words, record);
}

static bool visit_record(void *context, const rawfile_record *record) {
    toolwords *words = context;
    handle_record(words, record);
    return words->result == TOOLWORDS_OK;
}

static toolwords_rc result_of(const toolwords *words, rawfile_rc opened) {
    if (words->result != TOOLWORDS_OK || opened == RAWFILE_OK) return words->result;
    if (opened == RAWFILE_MISSING) return TOOLWORDS_MISSING;
    return opened == RAWFILE_CORRUPT || opened == RAWFILE_ARG ? TOOLWORDS_FOREIGN : TOOLWORDS_READ;
}

static rawfile_open_args make_open(toolwords *words, const toolwords_args *args) {
    return (rawfile_open_args){
        .files = args->files,
        .name = args->name,
        .guard = &words->guard,
        .read_only = true,
        .buffer = args->memory,
        .buffer_bytes = TOOLWORDS_MEMORY_BYTES,
        .visit = visit_record,
        .context = words,
    };
}

toolwords_rc toolwords_run(toolwords *words, const toolwords_args *args) {
    rawfile_open_args open;
    rawfile_rc opened;
    if (words == NULL || !args_valid(args)) return TOOLWORDS_USAGE;
    memset(words, 0, sizeof *words);
    words->args = *args;
    open = make_open(words, args);
    opened = rawfile_open(&words->file, &open, &words->opened);
    rawfile_close(&words->file);
    words->counts.torn_bytes = words->opened.torn_bytes;
    words->result = result_of(words, opened);
    if (words->result == TOOLWORDS_OK) toolwords_write_open(words);
    return words->result;
}
