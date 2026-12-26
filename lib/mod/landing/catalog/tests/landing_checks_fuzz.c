#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/mod/landing/catalog/landing_checks.h"

enum { ROOM = 224 + 4096 + 8, WORD_ROOM = 40, LEAST = 3 };

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static unsigned char room[ROOM];

static void require(bool holds) {
    if (!holds) abort();
}

static bool is_set(const uint8_t *digest) {
    uint32_t together = 0;
    for (uint32_t index = 0; index < LANDING_DIGEST_BYTES; index++) together |= digest[index];
    return together != 0;
}

static void check_told(ev_bytes payload) {
    landing_told event;
    memcpy(&event, payload.bytes, sizeof event);
    require(payload.len == sizeof event + event.named * sizeof(landing_red) && event.named <= event.reds);
    require((event.verdict == LANDING_VERDICT_RED) == (event.reds != 0));
    require((event.verdict == LANDING_VERDICT_NO_ANSWER) == !is_set(event.answer));
}

static void check_opened(ev_bytes payload) {
    landing_opened event;
    memcpy(&event, payload.bytes, sizeof event);
    require(payload.len == sizeof event + event.changes * sizeof(landing_opened_row) && event.before < event.landing);
    require(is_set(event.to_commit) && is_set(event.to_tree) && is_set(event.question) && is_set(event.answer));
    require((event.line == LANDING_LINE_LATEST) == (event.changes != 0));
}

static void check_asked(ev_bytes payload) {
    landing_asked event;
    memcpy(&event, payload.bytes, sizeof event);
    require(payload.len == sizeof event + event.question_bytes && is_set(event.key));
    require(is_set(event.question) == (event.form == LANDING_FORM_GREEN) && (event.check != 0) == (event.use == LANDING_USE_CHECK));
}

static void check_record(const uint8_t *data, uint32_t size) {
    const ev_entry *entry = landing_library.entries[data[0] % landing_library.entry_count];
    uint32_t length = (size - LEAST) % ROOM;
    unsigned char *start = room + ROOM - length;
    if (length != 0) memcpy(start, data + LEAST, length);
    ev_bytes payload = {.bytes = start, .len = length};
    if (!landing_sound(entry, payload)) return;
    require(length >= entry->fixed_bytes);
    if (entry == &landing_told_entry) check_told(payload);
    if (entry == &landing_opened_entry) check_opened(payload);
    if (entry == &landing_asked_entry) check_asked(payload);
}

static void check_word(const uint8_t *data, size_t size) {
    static const char *const starts[] = {"", "item-", "pr-", "push-"};
    char letters[WORD_ROOM];
    core_buf_t again;
    uint8_t kind = 0;
    uint64_t number = 0;
    core_str_t text = {(const char *)data, size};
    if (!landing_word_read(text, &kind, &number)) return;
    require(kind >= LANDING_WORD_ITEM && kind <= LANDING_WORD_PUSH && number != 0 && number <= INT64_MAX);
    require(core_buf_init(&again, letters, sizeof letters));
    core_buf_put_str(&again, core_str_from_cstr(starts[kind]));
    core_buf_put_u64(&again, number);
    require(core_str_eq(core_buf_str(&again), text));
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size < LEAST || size > UINT16_MAX) return 0;
    check_word(data, size);
    check_record(data, (uint32_t)size);
    return 0;
}
