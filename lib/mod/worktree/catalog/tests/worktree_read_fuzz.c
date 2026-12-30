#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/mod/worktree/catalog/worktree_read.h"
#include "lib/rt/evcat/evcat.h"

enum { ROOM = 8192, CHOICES = 2 };

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static unsigned char room[ROOM];

static void require(bool holds) {
    if (!holds) abort();
}

static void fit_last_part(const ev_entry *entry, unsigned char *payload, uint32_t bytes) {
    uint32_t rest = bytes - entry->fixed_bytes;
    uint32_t last = 0;
    for (uint16_t index = 0; index < entry->field_count; index++) {
        uint16_t part = 0;
        if (entry->fields[index].role != EV_TAIL_PART) continue;
        last = entry->fields[index].offset;
        memcpy(&part, payload + last, sizeof part);
        rest = part <= rest ? rest - part : 0;
    }
    if (last == 0) return;
    payload[last] = (unsigned char)(payload[last] + (rest & UINT8_MAX));
    payload[last + 1] = (unsigned char)(payload[last + 1] + (rest >> 8u & UINT8_MAX));
}

static uint32_t expect_parts(const worktree_texts *texts, const unsigned char *first) {
    uint32_t length = 0;
    for (size_t index = 0; index < WORKTREE_PARTS_MOST; index++) {
        const ev_bytes *part = &texts->parts[index];
        require(part->bytes == NULL ? part->len == 0 : part->bytes == first + length);
        length += part->len;
    }
    return length;
}

static void expect_list(ev_bytes list) {
    ev_bytes rest = list;
    ev_bytes path;
    uint32_t count = 0;
    uint32_t used = 0;
    bool good = true;
    while (worktree_path_next(&rest, &path)) {
        require(path.bytes == list.bytes + used);
        good = good && worktree_path_holds(path);
        used += path.len + 1;
        count++;
    }
    require(used + rest.len == list.len);
    require(worktree_paths_hold(list, count) == (good && rest.len == 0));
    require(!worktree_paths_hold(list, count + 1));
}

static bool is_zero(const uint8_t *bytes, size_t count) {
    uint32_t together = 0;
    for (size_t index = 0; index < count; index++) together |= bytes[index];
    return together == 0;
}

static void expect_beginning(const unsigned char *payload, bool holds) {
    const int64_t longest_us = (int64_t)UINT32_MAX * 1000;
    worktree_called called;
    int64_t began_us = 0;
    memcpy(&called, payload, sizeof called);
    bool known = worktree_call_began(&called, longest_us, &began_us);
    require(!holds || is_zero(called.spare, WORKTREE_CALLED_BEHIND_AT));
    require(!known || (began_us > 0 && began_us < longest_us && began_us % 1000 == 0));
}

static void expect_taken_out(const unsigned char *payload, bool holds) {
    worktree_edited edited;
    memcpy(&edited, payload, sizeof edited);
    require(!holds || edited.taken_out == 0 || is_zero(edited.after, sizeof edited.after));
}

static void expect_record(const ev_entry *entry, const unsigned char *payload, uint32_t bytes) {
    worktree_texts texts;
    bool stored = evcat_layout(entry, payload, bytes) == EVCAT_VALID;
    bool holds = worktree_record_holds(entry, payload, bytes);
    require(worktree_texts_read(entry, payload, bytes, &texts) == stored);
    require(stored || !holds);
    if (!stored) return;
    if (entry == &worktree_called_entry) expect_beginning(payload, holds);
    if (entry == &worktree_edited_entry) expect_taken_out(payload, holds);
    require(expect_parts(&texts, payload + entry->fixed_bytes) == bytes - entry->fixed_bytes);
    for (size_t part = 0; part < WORKTREE_PARTS_MOST; part++) expect_list(texts.parts[part]);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    const ev_entry *entry;
    unsigned char *payload;
    uint32_t bytes;
    if (size < CHOICES || size - CHOICES > sizeof room) return 0;
    entry = worktree_library.entries[data[0] % worktree_library.entry_count];
    bytes = (uint32_t)(size - CHOICES);
    payload = room + sizeof room - bytes;
    if (bytes > 0) memcpy(payload, data + CHOICES, bytes);
    if ((data[1] & 1u) != 0 && bytes >= entry->fixed_bytes) fit_last_part(entry, payload, bytes);
    expect_record(entry, payload, bytes);
    return 0;
}
