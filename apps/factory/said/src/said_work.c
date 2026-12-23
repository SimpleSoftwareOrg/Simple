#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "apps/factory/said/src/said_event.h"

void said_begin(said_work *work, const scan_key *key, const said_list_head *head) {
    memset(&work->facts, 0, sizeof work->facts);
    work->key = key;
    work->tokens = NULL;
    work->facts.mark = said_facts_mark;
    work->facts.whole = head->whole;
    work->part_step = 0;
    work->used = 0;
    work->part_used = 0;
    work->skipping = head->whole == 0u;
    work->ended = head->ended == 1u;
    work->part_open = false;
    work->part_lost = false;
}

void said_begin_tokens(said_work *work, const scan_tokens *tokens, const said_list_head *head) {
    said_begin(work, NULL, head);
    work->tokens = tokens;
}

void said_lose_line(said_work *work) {
    work->facts.whole = 0;
    work->facts.message = SAID_MESSAGE_LOST;
    work->facts.message_bytes = 0;
    work->facts.message_shown = 0;
    work->part_used = 0;
    if (work->part_open) work->part_lost = true;
}

static void end_line(said_work *work) {
    if (!work->skipping) said_take_line(work, (core_str_t){work->line, work->used});
    work->skipping = false;
    work->used = 0;
}

static void add(said_work *work, const char *bytes, size_t len) {
    if (work->skipping || len == 0u) return;
    if (len > sizeof work->line - work->used) {
        said_lose_line(work);
        work->skipping = true;
        return;
    }
    memcpy(work->line + work->used, bytes, len);
    work->used += len & UINT32_MAX;
}

void said_feed(said_work *work, const char *bytes, size_t len) {
    size_t from = 0;
    while (from < len) {
        const char *end = memchr(bytes + from, '\n', len - from);
        size_t until = end == NULL ? len : (size_t)(end - bytes);
        add(work, bytes + from, until - from);
        if (end == NULL) return;
        end_line(work);
        from = until + 1u;
    }
}

static uint32_t first_listed(const said_work *work) {
    size_t used = sizeof work->facts + work->facts.message_shown;
    uint32_t first = work->facts.commands;
    while (first > 0u && work->facts.commands - first < SAID_COMMANDS_MAX) {
        const said_kept *kept = &work->kept[(first - 1u) % SAID_COMMANDS_MAX];
        used += sizeof kept->facts + kept->facts.shown;
        if (used > SAID_BYTES_MAX) return first;
        first--;
    }
    return first;
}

bool said_finish(said_work *work, core_buf_t *into) {
    uint32_t first;
    end_line(work);
    said_finish_message(work);
    if (!work->ended || (work->facts.whole == 0u && work->facts.message == SAID_NO_MESSAGE)) said_lose_line(work);
    first = first_listed(work);
    work->facts.listed = work->facts.commands - first;
    said_put_facts(into, &work->facts, work->message);
    for (uint32_t index = first; index < work->facts.commands; index++) {
        const said_kept *kept = &work->kept[index % SAID_COMMANDS_MAX];
        said_put_command(into, &kept->facts, kept->text);
    }
    return !core_buf_overflow(into);
}
