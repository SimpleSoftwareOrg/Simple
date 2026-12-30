#include "apps/factory/panels/decision/src/decision_internal.h"
#include "lib/base/core/hex.h"

#include <string.h>

void decision_put(core_buf_t *line, const char *words) {
    core_buf_put_str(line, core_str_from_cstr(words));
}

bool decision_kind_known(uint8_t kind) {
    return kind == PANEL_ENTRY_READY || kind == PANEL_ENTRY_FAILED;
}

uint32_t decision_guarded_names(const decision_facts *facts) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < PANEL_GUARDED_MOST; index++) {
        if (facts->guarded[index].bytes > 0) count++;
    }
    return count;
}

bool decision_sound(const decision_facts *facts) {
    if (facts == NULL || !panel_sound(&facts->head) || !decision_kind_known(facts->kind)) return false;
    if (facts->change.opened > facts->change.parts || decision_digest_zero(facts->change.digest)) return false;
    return decision_guarded_names(facts) <= facts->guarded_total;
}

bool decision_all_opened(const decision_facts *facts) {
    if ((facts->has & PANEL_HAS_CHANGE) == 0) return false;
    return facts->change.parts > 0 && facts->change.opened == facts->change.parts;
}

bool decision_digest_zero(const uint8_t digest[PANEL_DIGEST_BYTES]) {
    static const uint8_t empty[PANEL_DIGEST_BYTES];
    return memcmp(digest, empty, PANEL_DIGEST_BYTES) == 0;
}

bool decision_digest_same(const uint8_t left[PANEL_DIGEST_BYTES], const uint8_t right[PANEL_DIGEST_BYTES]) {
    return memcmp(left, right, PANEL_DIGEST_BYTES) == 0;
}

void decision_put_hex(core_buf_t *line, const uint8_t digest[PANEL_DIGEST_BYTES]) {
    char text[PANEL_DIGEST_BYTES * 2];
    core_hex_write(text, digest, PANEL_DIGEST_BYTES);
    core_buf_put(line, text, sizeof text);
}

void decision_put_guarded_count(core_buf_t *line, const decision_facts *facts) {
    if ((facts->has & PANEL_HAS_GUARDED) == 0) {
        decision_put(line, "Not known whether it touches protected files.");
        return;
    }
    if (facts->guarded_total == 0) {
        decision_put(line, "No protected files touched.");
        return;
    }
    decision_put(line, "This change touches ");
    core_buf_put_u64(line, facts->guarded_total);
    decision_put(line, facts->guarded_total == 1 ? " protected file:" : " protected files:");
}

enum { DECISION_COMMA_BYTES = sizeof ", " - 1, DECISION_MORE_BYTES = sizeof ", 4294967295 more" - 1 };

static bool decision_fit_more(core_buf_t *line, uint32_t remaining, size_t need) {
    return core_buf_len(line) + need + (remaining > 0 ? DECISION_MORE_BYTES : 0U) < line->cap;
}

static void decision_append_more(core_buf_t *line, uint32_t remaining, uint32_t placed) {
    if (remaining == 0) return;
    decision_put(line, placed == 0 ? " " : ", ");
    core_buf_put_u64(line, remaining);
    decision_put(line, " more");
}

void decision_put_guarded_summary(core_buf_t *line, const decision_facts *facts) {
    uint32_t placed = 0;
    decision_put_guarded_count(line, facts);
    if ((facts->has & PANEL_HAS_GUARDED) == 0 || facts->guarded_total == 0) return;
    for (uint32_t index = 0; index < PANEL_GUARDED_MOST; index++) {
        core_str_t name = panel_words_str(&facts->guarded[index]);
        uint32_t left = facts->guarded_total - placed;
        if (name.len == 0) continue;
        if (!decision_fit_more(line, left - 1U, name.len + DECISION_COMMA_BYTES)) break;
        decision_put(line, placed == 0 ? " " : ", ");
        core_buf_put_str(line, name);
        placed++;
    }
    decision_append_more(line, facts->guarded_total - placed, placed);
}

void decision_set_sentence(char room[DECISION_SENTENCE_MOST], const char *words) {
    core_buf_t line;
    if (!core_buf_init(&line, room, DECISION_SENTENCE_MOST)) return;
    decision_put(&line, words);
}
