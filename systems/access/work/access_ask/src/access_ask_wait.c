#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "systems/access/work/access_ask/src/access_ask_glue.h"

static const acts_open *find_open_same(const acts_waiting *waiting, const acts_asked *event, int64_t now_us) {
    uint32_t held = acts_held(waiting);
    for (uint32_t index = 0; index < held; index++) {
        const acts_open *row = acts_listed(waiting, index);
        if (row == NULL || row->person != 0u || acts_over(row, now_us)) continue;
        if (row->kind == event->kind && row->asking_part == event->asking_part &&
            memcmp(row->subject_digest, event->subject_digest, ACTS_DIGEST_BYTES) == 0) return row;
    }
    return NULL;
}

static void emit_asked_with_text(const access_ask_run *run, acts_asked *event) {
    core_str_t text = core_buf_str(run->reader->text);
    uint16_t text_bytes = core_at_most_u16(text.len, ACCESS_ASK_TEXT_BYTES);
    unsigned char *tail = NULL;
    event->text_bytes = text_bytes;
    access_ask_answer(run, ACCESS_WAITS, ACCESS_NOT_REFUSED, run->wish.number);
    tail = access_ask_emit_acts_asked(run->out, event, text_bytes);
    if (tail == NULL) return;
    if (text.len > 0u) memcpy(tail, text.ptr, text.len);
    ev_commit(run->out);
}

uint8_t access_ask_room(const access_ask_run *run, const acts_asked *event) {
    acts_asking result = acts_may_ask(run->facts.waiting, event, run->head->time_us);
    if (result == ACTS_IS_NEW) return ACCESS_NOT_REFUSED;
    if (result == ACTS_IS_KNOWN) return ACCESS_AGREED_ALREADY;
    if (result == ACTS_CAME_WITHOUT_TIME) return ACCESS_NO_TIME;
    return ACCESS_TOO_MANY;
}

uint8_t access_ask_wait(const access_ask_run *run, acts_asked *event) {
    const acts_open *existing = NULL;
    uint8_t refusal = 0;
    event->until_us = INT64_MAX;
    event->asker = run->asker.person;
    event->asker_class = run->asker.kind == ACTS_ASKER_PERSON ? ACTS_ASKER_PERSON : ACTS_ASKER_AGENT;
    event->scope_bytes = 0;
    existing = find_open_same(run->facts.waiting, event, run->head->time_us);
    if (existing != NULL) {
        access_ask_answer(run, ACCESS_OPEN_ALREADY, ACCESS_NOT_REFUSED, existing->act);
        return ACCESS_NOT_REFUSED;
    }
    refusal = access_ask_room(run, event);
    if (refusal != ACCESS_NOT_REFUSED) return refusal;
    emit_asked_with_text(run, event);
    return ACCESS_NOT_REFUSED;
}
